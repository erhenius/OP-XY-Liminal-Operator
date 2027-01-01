"""Private, source-only rebase of the six RC3 controller services on pinned staging.

Runs in a disposable tree and a fresh interpreter. Never mix two versions of tooling
in sys.modules or add optional services to a collection that did not select Morph.
"""
import hashlib
from pathlib import Path
import re
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent),str(HERE.parent/'native')]
from profiles import BASE,check_sources
from bindings import require

PLATFORM='sdk/platform/opxy-1.2.1/'
COMPANION=PLATFORM+'project/ProjectCompanion.cpp'
TRACK=PLATFORM+'track/TrackControl.cpp'
# Only the API, GUI, project and generator dependencies of the resident controller.
# In particular, do not bring back RC3's installer, settings or collection policy.
FILES={
    COMPANION,
    'sdk/include/opxy/detail/abi/TrackControl.hpp',
    'tooling/adapters/controls.py','tooling/definitions.py','tooling/machines/features.py',
    'tooling/native/units.py','tooling/native/artwork.py','tooling/platform_files.py',
    'tests/fixtures/track_control.cpp','tests/fixtures/aux_tracks.cpp',
    'tests/fixtures/guarded_edits.inc','tests/fixtures/performance_sources.inc',
    'tests/fixtures/preset_storage.inc','tests/fixtures/instrument_mapping.cpp',
    'tests/fixtures/control_interaction.cpp','tests/fixtures/drum_controls.cpp',
    'tests/fixtures/extension_stock.cpp'
}
FILES.update('sdk/include/opxy/track_control/'+name+'.hpp' for name in
             'GuardedEdits InstrumentInput InstrumentLayout InstrumentScreen PerformanceSources PresetStorage Views'.split())
FILES.update(PLATFORM+path for path in (
    'display/ExtendedDrawing.hpp display/InstrumentOffer.hpp display/ScreenOrder.hpp '
    'display/screen_order.cpp.in drum/DrumControlsStock.cpp extension/ExtensionStock.cpp '
    'runtime/Stock.hpp synth/SynthControls.cpp synth/SynthControls.hpp synth/SynthPages.cpp '
    'track/AuxTracks.cpp track/GuardedEdits.inc track/InstrumentPanel.hpp track/PerformanceSources.inc '
    'track/PresetStorage.inc track/TrackControl.cpp track/TrackControl.hpp track/TrackControlProject.cpp').split())


def overlay(sdk,root,pin):
    from stage import once
    check_sources()
    require(not root.exists(),'Expected a new SDK sandbox')
    sp.run(['git','clone','-q','--no-local','--no-hardlinks','--no-checkout',sdk,root],check=True)
    sp.run(['git','checkout','-q','--detach',pin],cwd=root,check=True)
    chunks={}
    for section in (BASE/'rc3-sdk.patch').read_text().split('diff --git ')[1:]:
        name=section.split()[0][2:]
        if name not in FILES:
            continue
        hunks=re.split(r'(?m)(?=^@@ -)',section)
        if name==COMPANION:
            # Only the incoming controller project identity. No Bar Controls,
            # custom file reader or additional storage provider.
            require('@@ -45,7 ' in hunks[1] and '@@ -2420,6 ' in hunks[-1],'Project loader drift')
            declaration=re.sub(r'\+#ifdef OPXY_LIMINAL_BARS\n.*?\+#endif\n','',hunks[1],flags=re.S)
            hunks=[hunks[0],declaration.replace(' +45,15 ',' +45,10 '),hunks[-1].replace(' +2487,8 ',' +2423,8 ')]
        if name==TRACK:
            # Staging now has a different return-on-instrument path. Both old
            # hunks only renamed the page constant. Retain the new branches.
            hunks=[h for h in hunks if not h.startswith(('@@ -1323,','@@ -1612,'))]
        if name=='tooling/native/units.py':
            hunks=hunks[:2]
        if name=='tooling/platform_files.py':
            hunks=[h for h in hunks if '+    \'bar\':' not in h]
        if name==PLATFORM+'runtime/Stock.hpp':
            hunks=hunks[:2]  # no bundled board declarations
        chunks[name]='diff --git '+''.join(hunks)
    require(set(chunks)==FILES,'Missing RC3 controller input')
    sp.run(['git','apply','-'],cwd=root,input=''.join(chunks.values()),text=True,check=True)
    path=root/TRACK
    data=path.read_text()
    require(data.count('kInstrumentPageWord')==2,'Unexpected instrument-page rebase')
    path.write_text(data.replace('kInstrumentPageWord','kInstrumentPage'))
    path=root/'tooling/native/units.py'
    path.write_text(path.read_text().replace(
        "    if 'liminal_bars' in active_services(profile, service_users(machines)):\n"
        "        defines += ('-DOPXY_LIMINAL_BARS=1',)\n",''))
    path=root/'tooling/definitions.py'
    path.write_text(path.read_text().replace('(371, 4, 64, 8, 48)','(282, 4, 64, 8, 32)').replace("        if name == 'texts' and kind == 'controller' and compact_canvas(display):\n            high = 48\n",''))
    path=root/PLATFORM/'display/ExtendedDrawing.hpp'
    path.write_text(path.read_text().replace('Frame::node_count == 371 && Frame::text_count == 48',
                                              'Frame::node_count == 282 && Frame::text_count == 32'))
    # Read-only foreground identity. Asking for an activation token here
    # would consume a track change before the renderer could see it.
    path=root/PLATFORM/'display/screen_order.cpp.in'
    data=path.read_text()
    data=once(data,'opxy::u32 instrumentSource;', '''opxy::u32 instrumentSource;
opxy::u32 visibleInstrumentTrack;''')
    data=once(data,'    if (offer.selected) offer.selected(','''    visibleInstrumentTrack = instrumentSource && offer.track ? offer.track.value().number() : 0;
    if (offer.selected) offer.selected(''')
    path.write_text(data+'''
#ifdef OPXY_INSTRUMENT_SCREEN
namespace liminal {
opxy::u32 visibleControllerTrack(opxy::u32 page) {
    return activation.page == page ? visibleInstrumentTrack : 0;
}
}
#endif
''')
    # The generated controller code really is compiled from this source, not a local SDK cache.
    return hashes(root)


def hashes(sdk):
    return {f:hashlib.sha256((sdk/f).read_bytes()).hexdigest() for f in sorted(FILES)}


def worker(sdk,snapshot,compiler,reference,selection):
    cmd=[sys.executable,'-IB',str(HERE/'morph_sdk.py'),str(sdk)]
    for key,value in (('--snapshot',snapshot),('--compiler',compiler),('--reference',reference)):
        if value is not None:
            cmd.extend((key,str(value.resolve())))
    if selection is not None:
        cmd+=['--select',*selection]
    sp.run(cmd,check=True)


def main():
    import argparse,json,os,shutil,tempfile
    import build
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk',type=Path)
    parser.add_argument('--snapshot',type=Path)
    parser.add_argument('--compiler',type=Path)
    parser.add_argument('--reference',type=Path)
    parser.add_argument('--select',nargs='+',choices=build.TOOLS)
    args=parser.parse_args()
    require(not args.select or (args.snapshot and args.select.count('morph')==1),'Choose Morph')
    sdk=args.sdk.resolve()
    require(not sp.check_output(['git','-C',sdk,'status','--porcelain']) and
            sp.check_output(['git','-C',sdk,'rev-parse','HEAD'],text=True).strip()==build.PIN,'Expected clean staging')
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)/'sdk'
        inputs=overlay(sdk,root,build.PIN)
        os.chdir(root)
        sys.path[:0]=[str(root),str(root/'tests')]
        build.bindings.reviewed_contract(root)
        build.verify_contract()
        if args.compiler:
            from tooling import toolchain
            toolchain.verify(args.compiler)
        cases=list(build.CASES+build.MIC_CASES)
        if args.select:
            cases=[tuple(t for t in args.select if t!='morph')]
        if not args.snapshot:
            import importlib.util
            import morph_test
            spec=importlib.util.spec_from_file_location('lo_tests',HERE/'test.py')
            test=importlib.util.module_from_spec(spec)
            spec.loader.exec_module(test)
            # One actual host link per selection. Exercise the controller once,
            # then compare identity, storage, and loader exports across all sets.
            digests=set()
            exports=set()
        tree=None
        from tooling import screen
        from tooling.native.artwork import page_artwork
        for case in cases:
            label='-'.join((*case,'morph'))
            with tempfile.TemporaryDirectory() as name:
                work=Path(name)
                with build.private_plan(root,work,case,mic_reference=args.reference,morph=True) as plan:
                    controller=next(m for m in plan.collection if m.id=='morphcapture')
                    svg=screen.compose(page_artwork(controller),full_canvas=True,kit=False)
                    report=build.record(plan)
                    ident=report['source_ids']['morphcapture']
                    if not tree:
                        tree=ident
                    require(ident==tree and controller.identity=={'engine':68,'page':228},'Controller drift')
                    report['controller']=dict(engine=68,page=228,aux=4,nodes=282,captions=32,
                        sdk_changes=inputs,display_sha256=hashlib.sha256(svg).hexdigest(),
                        input_registered=bool(plan.performance_pair),hardware_tested=False)
                    if not args.snapshot:
                        exports.add(test.verify_plan(plan))
                        test.check_report_validation(plan)
                        digest,_=test.host_objects(root,work,plan)
                        digests.add(digest)
                        if not case:
                            morph_test.run(root,work,plan)
                        print('PASS host',label,digest[:12],flush=True)
                        continue
                    report['blackfin_rebuild']=build.compile_twice(plan,work,args.compiler) if args.compiler else None
                    if args.select:
                        directory=args.snapshot/label
                    else:
                        directory=args.snapshot/('-'.join(t for t in case if t!='mictriggers') or 'base')
                        if 'mictriggers' in case:
                            directory/='with-mic'
                        directory/='with-morph'
                    directory.mkdir(parents=True)
                    shutil.copytree(work/'owner',directory/'owner')
                    shutil.copytree(controller.root,directory/'morphcapture')
                    display=directory/'content/display'
                    display.mkdir(parents=True)
                    (display/'morphcapture.svg').write_bytes(svg)
                    if case:
                        shutil.copyfile(directory/'owner/platform/display/liminal.svg',display/'liminal.svg')
                        require(hashlib.sha256((display/'liminal.svg').read_bytes()).hexdigest()==
                            report['panels']['display_sha256'],'Wrong shared display')
                    (directory/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
                    print('PASS',label,report['blackfin_rebuild'] or 'source only',flush=True)
        if not args.snapshot:
            require(len(exports)==len(digests)==1,'Morph profile ABI mismatch')
        require(hashes(root)==inputs,'SDK changed during controller tests')
        os.chdir(sdk)


if __name__=='__main__':
    try:
        main()
    except sp.CalledProcessError as error:
        detail=error.stderr or error.stdout
        if detail:
            print((detail.decode(errors='replace') if isinstance(detail,bytes) else detail)[-3500:],file=sys.stderr)
        raise
