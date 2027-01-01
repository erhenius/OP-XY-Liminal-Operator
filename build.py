"""Liminal Operator 0.9.7-dev. Local build only. Never opens an instrument."""
import argparse
import importlib.util
import shutil
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parent
NOTES = ROOT / "src/liminal"
PIN = "e0a8538f386a5bcb6ecff92a0722e5bdf773e329"
VERSION = "0.9.7"
MORPH_PIN = "cb3e950ef1498e872d292e530a617bfb2504b39b"
MORPH_TREE = "a106ea59615176ac9319b255a85be9147375dc61"
MIGRATION_REFERENCE = "3d9d6aca7972a776dcdc318a63337b87b1769adfe20cc8138749d360e8efa566"
TOOLS = ("hocket", "printplayer", "mictriggers", "morph")
STOCK_ID = "60358afdaa9b58ed40411602f6d5d4e1e3e02553ff2da7e25038e71dd002b52f"
RC3_ID = "5bd39c34f134d9c12d3b1582cae594c0260bd0abc9760e22a2975dc94c3af8f6"
MORPH = "content/display/morphcapture.svg"
PANEL = "content/display/liminal.svg"
UPGRADE = (MORPH, PANEL, "os.ldr")
REFERENCE = {
    "content/op1_factory.json", "content/aux_presets/cv/init.json",
    "content/display/fm2op.svg", "content/display/macroosc.svg",
    "content/presets/fm2op/default.json", "content/presets/macroosc/default.json",
    "content/presets/timestretch/default.json",
}
ART = {
    MORPH: "f3ccb25ae4fec0ae2d4eab65c6b5b39545352665f9b3da187e4e8f1c63326488",
    PANEL: "369c1326c9fbe9ad5a8c4294a4863061d129610053227a2e62cfeb6f874d4c66",
}


def check(condition, message):
    if not condition:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def encode(obj):
    return (json.dumps(obj, sort_keys=True, indent=2) + "\n").encode()



def git(root, *args):
    return sp.check_output(["git", "-C", root, *args], text=True).strip()


def checkout(path, repo, pin, bundle=None):
    if not path.exists():
        path.mkdir()
        git(path, "init", "-q")
        if bundle and bundle.is_file():
            # The bundled pack contains just one commit and its source tree.
            (path / ".git/shallow").write_text(pin + "\n", encoding="ascii")
            git(path, "bundle", "unbundle", str(bundle))
            git(path, "fsck", "--full", "--no-dangling", pin)
        else:
            git(path, "fetch", "--no-tags", "--depth=1", "https://github.com/" + repo + ".git", pin)
        git(path, "-c", "core.autocrlf=false", "checkout", "-q", "--detach", pin)
    check(git(path, "rev-parse", "HEAD") == pin and not git(path, "status", "--porcelain"),
          "Expected a clean checkout of " + repo + " at " + pin)


def prepare(work, sdk):
    if sdk:
        sdk = sdk.resolve(strict=True)
    else:
        sdk = work / "sdk"
    checkout(sdk, "etcetc000/open-xy", PIN, ROOT/"open-xy.bundle")
    check((sdk/"VERSION").read_text().strip()==VERSION, "Wrong SDK version")
    if not (ROOT/"sdk2").exists():
        base = work/"morph"
        checkout(base, "erhenius/OP-XY-MORPH", MORPH_PIN)
        check(git(base,"rev-parse","HEAD:sdk2")==MORPH_TREE, "Wrong controller tree")
        shutil.copytree(base/"sdk2", ROOT/"sdk2")
    check(sha((ROOT/"sdk2/build.py").read_bytes())=="0eebf06fb3d5b61d21bd90be5ab54e15ce1d978e66ebbeef3bdd91ae8dda8b1e",
          "Unexpected source validator")
    spec=importlib.util.spec_from_file_location("locked", ROOT/"sdk2/build.py")
    old=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(old)
    old.verify_files(ROOT/"sdk2")
    check((old.IMAGE,old.STOCK)==(RC3_ID, STOCK_ID),"Source reference mismatch")
    return sdk,old


def baseline():
    sys.path.insert(0,str(ROOT/"sdk2"))
    import build as old
    with tempfile.TemporaryDirectory() as tmp:
        _, _, _, _, assets = old.unpack(Path(tmp))
        check(set(assets)==REFERENCE|{MORPH}, "RC3 file list changed")
        print(json.dumps({k:sha(v) for k,v in assets.items()}))


def verify_content(files):
    check(set(files) == REFERENCE | set(UPGRADE),"Unexpected deployment set")
    for path in REFERENCE:
        check(sha(files[path]) == ORIGINAL[path],"Reference content changed " + path)
    for path in UPGRADE:
        if path in ART and (path==MORPH or "hocket" in SELECTED):
            check(sha(files[path]) == ART[path],"Unexpected artwork " + path)
    image = files["os.ldr"]
    check(0 < len(image) <= 8 * 1024**2 and sha(image) not in (RC3_ID, STOCK_ID), "Invalid image")
    if SELECTED == TOOLS:
        check(sha(image)==MIGRATION_REFERENCE,"Output differs from the verified Linux 0.9.7 migration build")


def compile_once(sdk, plan, work, compiler, stock, label):
    import build
    from tooling import native, full_memory, startup_label
    from tooling.formats import elf32
    from tooling.native import package as pkg

    profile, machines = plan.profile, plan.collection
    catalog = (sdk / "profiles/opxy-1.2.1/content/op1_factory.json").read_bytes()
    check(sha(catalog) == profile["stock_catalog_sha256"], "Unexpected catalog")
    check(sha(stock) == profile["full_memory"]["stock_sha256"] == STOCK_ID, "Unexpected stock OS")
    base = full_memory.base_image(stock, profile)
    dest = work / label
    dest.mkdir()
    plan.sources.verify()
    version = startup_label.release_version()
    module, report, patch = native.compile_collection(
        dest, compiler / "bin", compiler, profile, machines, plan.definitions, version, profiling=False)
    plan.sources.verify()
    linked = build.verify_module(plan, module, report)
    elf = (dest / "module.elf").read_bytes()
    check(sha(elf) == linked["elf_sha256"], "Linker output changed")
    sections, symbols = elf32(elf)
    build.verify_display_link(symbols, plan.chosen)
    for key in ("morphcapture_control", "morphcapture_control_save", "morphcapture_control_load",
                "morphcapture_display_render"):
        check(any(k.lstrip("_")==key for k in symbols)==plan.morph, "Incorrect Morph entry " + key)
    microphone = build.capture_functions(plan, sections, symbols, report)
    check(len(microphone) == 2*("mictriggers" in plan.chosen), "Incomplete microphone path")
    data = build.record(plan)
    inputs = (*plan.performance_pair, *plan.input_pair)
    callbacks = (*inputs, *data["delivery"], *data["spray"])
    voice = "hocket" in plan.chosen
    check(len(inputs)==2*plan.morph+len(microphone) and len(data["delivery"])==3 and len(data["spray"])==6*voice,
          "Incomplete service set")
    active = [p for p in profile["patches"] if pkg.patch_active(p, set(report["services"]), False)]
    # Dispatch has two call sites and one linked function. Keep both active.
    expected = Counter(callbacks)
    check(len(expected)==len(callbacks)-int(voice) and expected["sdk_hprobe_dispatch"]==2*voice, "Spray dispatch mismatch")
    actual = Counter(p["symbol"] for p in active if p.get("symbol") in expected)
    check(actual == expected, "Inactive or duplicated service registration")
    for name in inputs:
        sym = symbols.get(name)
        check(sym and sym["value"] == report["hooks"][name] and sym["type"] == 2 and sym["size"] > 0,
              "Input does not resolve to the linked function " + name)
    loader = report["loadable"]
    check(list(loader["abi"]) == [1, 8] and len(loader["exports"]) == 288, "Loader ABI drift")

    # Use the same SDK post-link steps as native.package for this local platform plan.
    files = pkg.prepare_assets(catalog, profile, pkg.linked_in(machines, report))
    span = report["sizes"]["allocated_span_bytes"]
    hot = pkg.hot_code.Facts(profile).home_bytes if pkg.hot_code_on(machines, profile) else 0
    sized, sized_patch, pool, available = full_memory.sized_profile(profile, patch, span, hot)
    check(available and available > 0, "Full-memory pool missing")
    image = pkg.assemble(base, module, sized_patch, sized, len(sized["patches"]),
                         set(report["services"]), False)
    image = full_memory.expand_heap_fill(image, sized, pool)
    files["os.ldr"], evidence = pkg.hot_code_step(dest, base, image, sized, sized_patch, machines,
                                                 orig_stock=stock)
    files.update(pkg.loadable_files(dest, machines, report, profile))
    display = data["panels"]
    if plan.chosen:
        check(display["display"] == PANEL and PANEL not in files,"Shared page path collision")
        files[PANEL]=(work / "owner/platform/display/liminal.svg").read_bytes()
        check(sha(files[PANEL])==display["display_sha256"],"Shared display mismatch")
    verify_content(files)
    stats = dict(version=version, sdk=build.PIN, selection=data["selection"],
                 sources=data["source_ids"], profile=data["profile_sha256"],
                 controller={"aux": 4, "engine": 68, "page": 228} if plan.morph else None, registered_inputs=inputs,
                 delivery=data["delivery"], spray=data["spray"], services=data["services"],
                 loader_abi=loader["abi"], exports=len(loader["exports"]), memory="full",
                 pool_bytes=available, allocated_span_bytes=span, bss_bytes=sections[".bss"]["size"],
                 module_bytes=len(module), module_sha256=sha(module), elf_sha256=sha(elf),
                 os_bytes=len(files["os.ldr"]), os_sha256=sha(files["os.ldr"]))
    print("PASS", label, stats["os_bytes"], stats["os_sha256"])
    return files, stats, module, elf, report, evidence



def candidate(sdk_source, stock_path, compiler, workdir, out):
    sys.path.insert(0,str(NOTES/"target"))
    import morph_sdk
    import build
    check(build.PIN==PIN and not os.environ.get("OPXY_BUILD_CACHE"),"Wrong pin or build cache enabled")
    with tempfile.TemporaryDirectory() as tmp:
        morph = "morph" in SELECTED
        chosen = tuple(t for t in SELECTED if t!="morph")
        sdk = Path(tmp)/"sdk"
        if morph:
            inputs=morph_sdk.overlay(sdk_source,sdk,PIN)
        else:
            git(workdir,"clone","-q","--no-local","--no-hardlinks","--no-checkout",str(sdk_source),str(sdk))
            git(sdk,"checkout","-q","--detach",PIN)
        os.chdir(sdk)
        sys.path[:0]=[str(sdk), str(sdk/"tests")]
        from tooling import toolchain
        build.bindings.reviewed_contract(sdk)
        build.verify_contract()
        toolchain.verify(compiler)
        stock = stock_path.read_bytes()
        check(sha(stock)==STOCK_ID,"Wrong OS reference")
        work = Path(tmp) / "selected"
        work.mkdir()
        reference = stock_path if morph or "mictriggers" in chosen else None
        with build.private_plan(sdk, work, chosen, mic_reference=reference, morph=morph) as plan:
            layout=json.loads((build.BASE/"layout.json").read_bytes())
            if not morph:
                del layout["machines"]["morphcapture"]
            check(layout["memory"]=="full" and {m.id:m.identity for m in plan.collection}==layout["machines"],
                  "Resident assignments changed")
            check(plan.performance_pair==(build.PERFORMANCE if morph else ()) and
                  plan.input_pair==(build.mic_adapter.mic_names() if "mictriggers" in chosen else ()),
                  "Input pair mismatch")
            first = compile_once(sdk, plan, work, compiler, stock, "primary")
            second = compile_once(sdk, plan, work, compiler, stock, "rebuild")
            for key, a, b in zip(("files", "stats", "module", "ELF", "provenance", "placement"),
                                 first, second, strict=True):
                check(a == b, "Rebuild differs in " + key)
            files, stats = first[:2]
            plan.sources.verify()
        check(not morph or morph_sdk.hashes(sdk)==inputs, "Controller source drift")
        check(morph or not git(sdk,"status","--porcelain"),"SDK changed")
        license_text = (sdk / "sdk/platform/blackfin/runtime.LICENSE").read_bytes()
        os.chdir(ROOT)

    stats.update(release="0.9.7-dev", matches_hardware_image=False,
                 matches_linux_build=stats["os_sha256"]==MIGRATION_REFERENCE,
                 rebuilds=2,rc3_os_sha256=RC3_ID,stock_sha256=STOCK_ID,layout=layout)
    pack(files,stats,license_text)
    readback()
    out.mkdir()
    dst=archive_path(stats)
    dest=out/dst.name
    with dest.open("xb") as target:
        target.write(dst.read_bytes())
    check(sha(dest.read_bytes())==sha(dst.read_bytes()),"Output copy mismatch")
    print("Verified local package",dest)


GUIDE="""Liminal Operator · 0.9.7-dev · Open-XY 0.9.7 · OP-XY OS 1.2.1
Read the installation guide before copying files. Preserve your current OS, content,
projects and their companions. File transfer alone does not install firmware.
Use only the files for your selected configuration. The receipt lists all hashes.
Host and Blackfin validation only. No configuration has passed on hardware on 0.9.7.
This package contains locally reconstructed firmware. Keep it private.
"""

def archive_path(stats):
    return TEMP / "release" / ("Liminal-Operator-0.9.7-dev-" + stats["os_sha256"][:12] + ".zip")


def pack(files, stats, license_text):
    stats["files"] = {k: sha(v) for k, v in files.items()}
    members = {"UPGRADE/" + k: files[k] for k in UPGRADE}
    members.update({"REFERENCE/" + k: files[k] for k in sorted(REFERENCE)})
    members["READ-ME.txt"] = GUIDE.encode()
    members["RECORDS/receipt.json"] = encode(stats)
    members["RECORDS/runtime.LICENSE"] = license_text
    members["SHA256SUMS"] = "".join(f"{sha(v)}  {k}\n" for k, v in sorted(members.items())).encode()
    dst = archive_path(stats)
    dst.parent.mkdir()
    with zipfile.ZipFile(dst, "x") as archive:
        for path, data in members.items():
            archive.writestr(zipfile.ZipInfo(path), data, compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(dst) as archive:
        check(archive.namelist() == list(members) and all(archive.read(k) == v for k, v in members.items()),
              "Archive did not round-trip")
    (TEMP / "rc4.sha256").write_text(sha(dst.read_bytes()))


def readback():
    dst, = (TEMP / "release").iterdir()
    digest = sha(dst.read_bytes())
    check(digest == (TEMP / "rc4.sha256").read_text(), "Artifact changed")
    with zipfile.ZipFile(dst) as archive:
        check(archive.testzip() is None, "Corrupt archive")
        stats = json.loads(archive.read("RECORDS/receipt.json"))
        check(dst == archive_path(stats), "Stale build")
        paths = {f"UPGRADE/{n}" for n in UPGRADE} | {f"REFERENCE/{n}" for n in REFERENCE}
        expected = paths | {"READ-ME.txt", "RECORDS/receipt.json", "RECORDS/runtime.LICENSE"}
        check(sorted(archive.namelist()) == sorted(expected | {"SHA256SUMS"}), "Unexpected ZIP contents")
        sums = "".join(f"{sha(archive.read(k))}  {k}\n" for k in sorted(expected))
        check(sums.encode() == archive.read("SHA256SUMS"), "Digest mismatch")
        files = {path.split("/", 1)[1]: archive.read(path) for path in paths}
        verify_content(files)
        check(stats["files"] == {k: sha(v) for k, v in files.items()}, "Receipt mismatch")
    print("Verified ZIP SHA-256",digest)


def main():
    global ORIGINAL,SELECTED,UPGRADE,TEMP
    parser=argparse.ArgumentParser(description=__doc__)
    mode=parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check",action="store_true",help="Verify all source inputs and plan the selected tools")
    mode.add_argument("--stock-os",type=Path,help="Local original OP-XY 1.2.1 image")
    parser.add_argument("--tools",nargs="+",choices=TOOLS,default=TOOLS)
    parser.add_argument("--sdk",type=Path,help="Optional clean pinned Git checkout")
    parser.add_argument("--out",type=Path,help="New local folder outside source control")
    choice=parser.add_mutually_exclusive_group()
    choice.add_argument("--compiler",type=Path,help="Pinned Blackfin toolchain folder")
    choice.add_argument("--archive",type=Path,help="Pinned Mac or Windows compiler archive")
    args=parser.parse_args()
    check(sys.version_info[:2]==(3,12) and __debug__,"Use Python 3.12 without -O")
    check(len(set(args.tools))==len(args.tools),"Select each tool once")
    SELECTED=tuple(t for t in TOOLS if t in args.tools)
    UPGRADE=tuple(p for p in UPGRADE if (p!=MORPH or "morph" in SELECTED) and (p!=PANEL or SELECTED!=("morph",)))
    check(not args.check or not (args.out or args.compiler or args.archive),"Build flags need --stock-os")
    check(args.check or args.out,"Set a new --out folder")
    if args.stock_os:
        check(args.stock_os.is_file() and args.stock_os.stat().st_size==2373336 and
              sha(args.stock_os.read_bytes())==STOCK_ID,"Use your original OP-XY OS 1.2.1")
    print("Liminal Operator 0.9.7-dev | Open-XY",VERSION,"|",", ".join(SELECTED),flush=True)
    os.environ["GIT_TERMINAL_PROMPT"]="0"
    os.environ["GIT_CONFIG_COUNT"]="1"
    os.environ["GIT_CONFIG_KEY_0"]="core.autocrlf"
    os.environ["GIT_CONFIG_VALUE_0"]="false"
    with tempfile.TemporaryDirectory() as tmp:
        TEMP=Path(tmp)
        sdk,old=prepare(TEMP,args.sdk)
        base=sp.check_output([sys.executable,"-IB",__file__,"_reference"],text=True)
        ORIGINAL=json.loads(base.splitlines()[-1])
        if args.check:
            check_plan(sdk,TEMP)
            print("PASS source plan | No firmware or device access")
            return
        stock,out=old.stock_file(args.stock_os),old.destination(args.out)
        if args.archive:
            args.archive=args.archive.resolve(strict=True)
        if args.compiler:
            args.compiler=args.compiler.resolve(strict=True)
        compiler=Path(sp.check_output([sys.executable,"-IB",__file__,"_tools",str(sdk),
            str(args.compiler or ""),str(args.archive or "")],text=True).splitlines()[-1])
        candidate(sdk,stock,compiler,TEMP,out)


def check_plan(sdk,work):
    sys.path.insert(0,str(NOTES/"target"))
    import build,morph_sdk
    morph="morph" in SELECTED
    if morph:
        sdk2=work/"overlay"
        morph_sdk.overlay(sdk,sdk2,PIN)
        sdk=sdk2
    os.chdir(sdk)
    sys.path[:0]=[str(sdk),str(sdk/"tests")]
    build.bindings.reviewed_contract(sdk)
    build.verify_contract()
    folder=work/"plan"
    folder.mkdir()
    with build.private_plan(sdk,folder,tuple(t for t in SELECTED if t!="morph"),morph=morph) as plan:
        print("Services",", ".join(build.record(plan)["source_owners"]))
        plan.sources.verify()
    os.chdir(ROOT)


if __name__=="__main__":
    try:
        if sys.argv[1:]==["_reference"]:
            baseline()
        elif len(sys.argv)==5 and sys.argv[1]=="_tools":
            sdk=Path(sys.argv[2])
            sys.path[:0]=[str(ROOT/"sdk2"),str(sdk)]
            import build as old
            print(old.compiler(sdk,argparse.Namespace(compiler=sys.argv[3] and Path(sys.argv[3]),
                                                      archive=sys.argv[4] and Path(sys.argv[4]))))
        else:
            main()
    except (ValueError,OSError,sp.CalledProcessError) as e:
        print("STOP |",e,file=sys.stderr)
        raise SystemExit(1)
