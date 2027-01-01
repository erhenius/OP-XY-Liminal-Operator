"""Assemble the public, source-only release from pinned Git objects."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess as sp
import tempfile
import zipfile
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
import build
from build import PIN, MORPH_PIN, MORPH_TREE, check, git, checkout


def generate(target):
    with tempfile.TemporaryDirectory() as d:
        base=Path(d)
        sdk=base/"sdk"
        morph=base/"morph"
        checkout(sdk,"etcetc000/open-xy",PIN)
        checkout(morph,"erhenius/OP-XY-MORPH",MORPH_PIN)
        check(git(sdk,"rev-list","--count","HEAD")=="1","Expected only the pinned SDK tree")
        check(git(morph,"rev-parse","HEAD:sdk2")==MORPH_TREE,"Controller source changed")
        kit=base/"Liminal-Operator-0.9.7-dev"
        kit.mkdir()
        git(sdk,"bundle","create",str(kit/"open-xy.bundle"),"HEAD")
        for p in ("build.py","README.md","LICENSE","VALIDATION.md","TOOLS.md","OPEN-XY-LICENSE","CATALOG.md"):
            shutil.copyfile(ROOT/p,kit/p)
        shutil.copytree(morph/"sdk2",kit/"sdk2")
        shutil.copytree(morph/"LICENSES",kit/"LICENSES")
        shutil.copytree(ROOT/"src",kit/"src",ignore=shutil.ignore_patterns("__pycache__","*.pyc"))
        for path in kit.rglob("*"):
            check(not path.is_symlink() and path.suffix.lower() not in
                  {".ldr",".tfw",".wav",".oxy",".xy",".bin",".elf",".o",".pyz"},"Unexpected file "+str(path))
        names=sorted(p for p in kit.rglob("*") if p.is_file())
        (kit/"SHA256SUMS").write_bytes("".join(
            hashlib.sha256(p.read_bytes()).hexdigest()+"  "+p.relative_to(kit).as_posix()+"\n"
            for p in names).encode())
        with zipfile.ZipFile(target,"x",compression=zipfile.ZIP_DEFLATED) as z:
            for path in [*names,kit/"SHA256SUMS"]:
                z.write(path,path.relative_to(base).as_posix())
        with zipfile.ZipFile(target) as z:
            check(not z.testzip(),"Corrupt ZIP")
            z.extractall(base/"roundtrip")
        location=base/"roundtrip"/kit.name
        for tools in ([],["--tools","hocket","printplayer"],["--tools","morph"],["--tools","mictriggers"]):
            sp.run([sys.executable,"-IB","build.py","--check",*tools],cwd=location,check=True)
        print("PASS",target,hashlib.sha256(target.read_bytes()).hexdigest())


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination",type=Path)
    generate(parser.parse_args().destination.resolve())
