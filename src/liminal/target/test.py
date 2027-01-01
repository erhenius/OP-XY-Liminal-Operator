"""Host checks for the exact SDK source plan. The native compiler step stays separate."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import argparse
import importlib.util
from dataclasses import replace
import subprocess as sp
import tempfile
import build
from build import HERE,bindings,require


def rejected(fn,*args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError('Expected rejection')


def check_report_validation(plan):
    # Synthetic reports exercise refusal paths only. Never write these to the build output.
    from tooling.loadable import xymod
    module=b'host test only'
    names=(*bindings.NAMES,*build.record(plan)['spray'],*plan.input_pair,*plan.performance_pair)
    if 'mictriggers' in plan.chosen:
        from tooling import pipeline
        rejected(build.mic_adapter.input_profile,pipeline.config(),Path(__file__))
        rejected(build.validate,replace(plan,input_pair=build.mic_adapter.mic_names()[:1]))
    if plan.morph:
        rejected(build.validate,replace(plan,performance_pair=build.PERFORMANCE[:1]))
    report=dict(linked=list(build.CORE)+(['morphcapture'] if plan.morph else []),services=sorted(plan.services),profiling=False,
                module_sha256=build.sha256(module).hexdigest(),elf_sha256='fixture',
                hooks={n:i+1 for i,n in enumerate(names)},
                loadable=dict(base=True,order=[],exports=dict.fromkeys(xymod.EXPORT_NAMES,1),
                              abi=[xymod.ABI_MAJOR,xymod.ABI_MINOR]))
    build.verify_module(plan,module,report)
    section={'.text':dict(address=0,size=128)}
    funcs={key:dict(type=2,value=report['hooks'].get(key,i+1),size=1)
           for i,key in enumerate(build.mic_adapter.mic_names())}
    active='mictriggers' in plan.chosen
    build.capture_functions(plan,section,funcs if active else {},report)
    rejected(build.capture_functions,plan,section,{} if active else funcs,report)
    if active:
        a,b=funcs
        for bad in (dict(type=0),dict(size=0),dict(value=128),dict(value=funcs[b]['value'])):
            damaged={**funcs,a:{**funcs[a],**bad}}
            rejected(build.capture_functions,plan,section,damaged,report)
    rejected(build.verify_module,plan,b'changed',report)
    pair=build.mic_adapter.mic_names()
    for keys in (pair[:1],pair):
        forged={**report['hooks'],**dict.fromkeys(keys,1)}
        rejected(build.verify_module,plan,module,dict(report,hooks=forged))
    for k in set(names):
        hooks=report['hooks'].copy()
        del hooks[k]
        rejected(build.verify_module,plan,module,dict(report,hooks=hooks))
    for override in (dict(profiling=True),dict(services=[]),dict(linked=list(build.CORE[:-1])),
                     dict(loadable=dict(report['loadable'],exports={})),
                     dict(hooks=dict(report['hooks'],liminal_final_extra=1)),
                     dict(hooks=dict(report['hooks'],liminal_final_clear=1))):
        rejected(build.verify_module,plan,module,{**report,**override})


def verify_plan(plan):
    from tooling import native
    from tooling.loadable import loader_source
    from contract import declarations
    rejected(declarations,plan.profile,None)
    relevant=(*bindings.NAMES,*build.record(plan)['spray'],*plan.input_pair,*plan.performance_pair)
    for i,entry in enumerate(plan.callers):
        if entry[0] in relevant:
            rejected(build.validate,replace(plan,callers=plan.callers[:i]+plan.callers[i+1:]))
            rejected(build.validate,replace(plan,callers=plan.callers+(entry,)))
    changed=replace(plan,services=plan.services-{bindings.SERVICE})
    rejected(build.validate,changed)
    require(native.selected_services(plan.profile,plan.collection)==set(plan.services),
            'Native compiler would use different services')
    return tuple(loader_source.export_symbols(plan.services))


def test_order(sdk,work,source,paths,defines):
    # Use the generated SDK compositor and the staged include paths from the link plan.
    fixture=(sdk/'tests/fixtures/screen_order.cpp').read_text()
    fixture=build.once(fixture,'int main() {','int upstream() {')
    (work/'test_order.cpp').write_text(fixture+'\n'+(HERE.parent/'display/order_test.inc').read_text())
    sp.run(['g++','-std=c++17','-Wall','-Werror','-O1','-I'+str(Path(source).parent),
            *['-I'+s for s in paths if not s.endswith('blackfin/freestanding')],*defines,work/'test_order.cpp','-o',work/'order'],cwd=sdk,check=True)
    sp.run([work/'order'],check=True)


def host_objects(sdk,work,plan):
    from tooling import native,full_memory,startup_label
    import encoder_check
    encoder_check.check(plan,work)
    objects=[]
    generate=native.sdk_unit_source(plan.collection,native.sdk_unit_defines(plan.profile,plan.collection),
        native.shared_headers(plan.collection),plan.services,startup_label.release_version(),
        native.unit_sources(plan.collection,plan.profile),engine_records=full_memory.table_addresses(plan.profile)[1])
    for step in plan.units:
        kind,source,paths,defines=plan.sources.compile_input(generate(work,step))
        require(kind=='cxx','Unexpected source unit')
        if step=='telemetry_native':
            require('liminal::performance::link::audio(' in Path(source).read_text() and
                    'liminal::performance::link::receive(' in Path(source).read_text(),
                    'Missing microphone transport in Blackfin driver')
            source=HERE.parent/'native/MicClockFixture.cpp'
        if step=='screen_order' and (not plan.morph or plan.chosen):
            test_order(sdk,work,source,paths,defines)
        obj=work/(step+'.o')
        cmd=['g++',*[f for f in native.CXX_FLAGS if not f.startswith('-mcpu=')],
             *['-I'+x for x in paths],*defines,'-c',source,'-o',obj]
        sp.run(cmd,cwd=sdk,check=True)
        objects.append(obj)
    digest=bindings.audit(work,objects,plan.chosen)
    symbols=set(bindings.symbols(work/'resident-linked.o','-g','--defined-only'))
    if plan.morph:
        require(sum('controllerDestination' in sym for sym in symbols)==1 and
                not any('controllerDestination' in sym for sym in bindings.symbols(work/'resident-linked.o','-u')),
                'Project destination missing from the actual SDK link')
    build.verify_display_link(symbols,plan.chosen)
    expected={'sdk_hprobe_'+name for name in ('render','dispatch','promote','fresh','pending')}
    require({s for s in symbols if s.startswith('sdk_hprobe_')}==
            (expected if 'hocket' in plan.chosen else set()),'Unexpected audio integration')
    return digest,objects


def test_voice(sdk):
    from tooling import platform_files
    from test_extension_runtime import map_stock
    with tempfile.TemporaryDirectory() as tmp:
        folder=Path(tmp)
        map_stock(folder)
        src=folder/'audio.cpp'
        src.write_text(build.voice_source()+(HERE/'voice_test.cpp').read_text())
        flags=['g++','-std=c++17','-Wall','-Werror','-O1','-fsanitize=address,undefined',
               '-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie','-I'+str(folder),
               '-I'+str(sdk/'sdk/include'),'-I'+str(sdk/'sdk/platform'),*platform_files.FLAGS]
        sp.run([*flags,src,'-o',folder/'voice'],cwd=sdk,check=True)
        sp.run([folder/'voice'],check=True)
        print('PASS Spray release, half gain, silence, destination isolation, reuse and promotion',flush=True)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--sdk',type=Path,required=True)
    parser.add_argument('--mic-reference',type=Path,help='Check the authenticated RC3 pair with local stock')
    args=parser.parse_args()
    sdk=args.sdk.resolve()
    build.checked_sdk(sdk)
    import morph_sdk
    morph_sdk.worker(sdk,None,None,args.mic_reference,None)
    test_voice(sdk)
    from display.test_platform import run as test_display
    test_display(sdk)
    spec=importlib.util.spec_from_file_location('integration',HERE.parent/'native/test.py')
    integration=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(integration)
    digests=set()
    exports=set()
    for chosen in build.CASES+build.MIC_CASES:
        with tempfile.TemporaryDirectory() as tmp:
            work=Path(tmp)
            reference=args.mic_reference if 'mictriggers' in chosen else None
            with build.private_plan(sdk,work,chosen,mic_reference=reference) as plan:
                require(bool(plan.input_pair)==bool(reference),'Unexpected physical input registration')
                exports.add(verify_plan(plan))
                check_report_validation(plan)
                digest,objects=host_objects(sdk,work,plan)
                if 'mictriggers' in chosen:
                    import mic_test
                    mic_test.exercise(sdk,work,chosen)
                else:
                    require(integration.exercise(sdk,work,chosen,True,plan.sources,plan.collection,objects)==digest,
                        'Integration used a different provider')
                digests.add(digest)
                print('PASS','+'.join(chosen) or 'base','SDK plan, linked host units, delivery',
                      digest[:16],flush=True)
    require(len(digests)==len(exports)==1,'Resident logic or loader export selection drifted')
    print('PASS All selections preserve one resident object and',len(exports.pop()),'loader exports')


if __name__=='__main__':
    main()
