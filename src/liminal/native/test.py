"""Drive the staged SDK's own controller, recorder, stop, live input and project code on the host."""
import argparse
import os
from dataclasses import replace
from pathlib import Path
import subprocess as sp
import sys
import tempfile
from types import SimpleNamespace
import shutil
import json
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parent))
from stage import ADAPTER, HERE, PIN, once
from loader import loader
import bindings


def fixtures(sdk,staged,folder,owner):
    from tooling import platform_files
    from tooling.extensions import extension_at,generate_extension,generate_collection
    from test_extension_runtime import map_stock
    from platform_fixture import copy_unit
    tests=sdk/'tests/fixtures'
    map_stock(folder)
    (folder/'project_master.hpp').write_text((tests/'project_master.hpp').read_text().replace('sdkExtensionsMaster(', 'unusedMasterDouble('))
    with patch.object(platform_files,'PLATFORM',staged.root/'sdk/platform/opxy-1.2.1'):
        for name in ('StockBrowser.hpp','ProjectCompanion.cpp','TrackControlProject.cpp',
                     'ProjectFiles.hpp','FileDelete.hpp','PlayerProject.cpp','PlayerLoops.cpp','PlayerGlobal.cpp'):
            copy_unit(folder,name)
    probe=replace(extension_at(tests/'extension_probe'),motion=True)
    generate_collection(folder,[probe,owner])
    generate_extension(folder,owner)
    generate_extension(folder,probe)
    project=(tests/'project_companion.cpp').read_text()
    project=once(project,'Address opxy::platform::host_stock_address(', 'Address project_map(')
    project=once(project,'int main(', 'int project_main(')
    (folder/'project.cpp').write_text(project+"""
extern "C" void projectInit() {
    sdk_aux={}; sdk_control_machine_count=0; sdk_control_machines=nullptr;
    saving="native.xy"; save_result=1;
    sdk_project_clear(0,0,0);
}
extern "C" bool projectSave() { return sdk_project_save(nullptr,saving)==1; }
extern "C" void projectReload() { sdk_control_kept_load(saving); }
""")
    # Keep upstream's test suite and map. Only the test doubles share an address map.
    host=(tests/'extension_stock.cpp').read_text()
    host=once(host,'#include <extension_collection.cpp>',
              '#include <extension_lo_notes.cpp>\n#include <extension_collection.cpp>')
    host=once(host,'#define CHECK(value)',"""
opxy::platform::Address project_map(opxy::platform::Address);
opxy::platform::Address instrument_map(opxy::platform::Address);
void (*bridgeOn)(opxy::u32,opxy::u32,opxy::u32){};
#define CHECK(value)""")
    host=once(host,'    switch (address) {','    if (const auto extra=::instrument_map(address)) return extra;\n    switch (address) {')
    host=once(host,'    __builtin_trap();','    return ::project_map(address);')
    host=once(host,'    if (!reject_note) sdk_extensions_note_accepted(a1,a2);',
              '    if (!reject_note) sdk_extensions_note_accepted(a1,a2);\n    if (!reject_note && bridgeOn) bridgeOn(a1,a2,a5);')
    host=once(host,'int main() {','int upstream() {')
    shutil.copyfile(HERE.parent/'TestEditor.hpp',folder/'TestEditor.hpp')
    for name in ('panel_test.inc','PrintFixture.inc','PrintChecks.inc'):
        shutil.copyfile(HERE/name,folder/name)
    (folder/'host.cpp').write_text(host+'\n'+(HERE/'check.cpp').read_text())


def test(sdk,work,chosen,sanitize,export,core=False):
    from tooling import native
    from tooling.native.units import sdk_unit_source, sdk_unit_defines
    with loader(sdk,work,chosen,with_core=core) as plan:
        active=plan.sources
        profile,machines,services=plan.profile,plan.collection,plan.services
        assert not set(bindings.NAMES).intersection(c[0] for c in plan.callers)
        try:
            plan.require_final_delivery()
        except ValueError as exc:
            assert 'Missing or conflicting resident caller' in str(exc)
        else:
            raise AssertionError('Unmodified staging unexpectedly accepted for device use')
        objects=[]
        generate=sdk_unit_source(machines,sdk_unit_defines(profile,machines),[],services,profile['id'])
        for step in plan.units:
            kind,source,paths,defines=active.compile_input(generate(work,step))
            assert kind=='cxx'
            cmd=['g++',*[f for f in native.CXX_FLAGS if not f.startswith('-mcpu=')],
                 *['-I'+x for x in paths],*defines,'-c',source,'-o',work/(step+'.o')]
            sp.run(cmd,cwd=sdk,check=True)
            objects.append(work/(step+'.o'))
        owner=work/'owner'
        if core:
            digest=bindings.audit(work,objects,chosen)
            print('PASS RC3 machine assignments',', '.join(m.id for m in machines),
                  'one resident note service, no Morph, no player or AUX assignment',flush=True)
            return digest
        sp.run([sys.executable,'-B','sdk.py','test','--extension',owner,
                '--allow-local-platform-extensions'],cwd=sdk,check=True)
        digest=exercise(sdk,work,chosen,sanitize,active,machines,objects)
        if export:
            shutil.copytree(owner,export/('-'.join(chosen) or 'base'))
        return digest


def exercise(sdk,work,chosen,sanitize,staged,machines,objects):
    from tooling import platform_files
    delivery=work/'owner/platform/delivery'
    digest=bindings.audit(work,objects,chosen)
    print('PASS', '+'.join(chosen) or 'base only', 'SDK loader,',len(machines),'machine rows, delivery',digest[:16],flush=True)
    folder=work/'fixture'
    folder.mkdir()
    if chosen:
        fixtures(sdk,staged,folder,machines.extensions[0])
    flags=['g++','-std=c++17','-Wall','-Werror','-O1','-I'+str(folder),
           '-I'+str((staged.root/ADAPTER).parent),'-I'+str(sdk/'sdk/include'),
           '-I'+str(sdk/'sdk/platform'),*platform_files.FLAGS,'-I'+str(sdk/'tests/fixtures'),
           '-I'+str(delivery),'-I'+str(delivery/'include'),'-I'+str(work/'owner/platform/notes')]
    if sanitize:
        flags+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    def run(cmd):
        sp.run(cmd,cwd=folder,check=True)
    objects=[]
    for source,item in staged.units.values():
        obj=folder/(source.stem+'.o')
        run([*flags,'-fno-exceptions','-fno-rtti','-c',source,'-o',obj])
        # Sanitizers add a host registration constructor. Inspect the release objects only.
        if not sanitize:
            assert '.init_array' not in sp.check_output(['readelf','-SW',obj],text=True)
        assert 'stock_' not in sp.check_output(['nm','-u',obj],text=True)
        objects.append(obj)
    assert len(objects)==(3 if chosen else 1)
    if not chosen:
        run([*flags,HERE.parent/'resident/check.cpp',*objects,'-o','test'])
        run(['./test'])
        staged.verify()
        return digest
    # Compile both stock extension runtime variants, including headers in the target order.
    base=['g++','-std=c++17','-Wall','-Werror','-O1','-fno-rtti','-fno-exceptions',
          '-I'+str(sdk/'sdk/include'),'-I'+str(staged.root/'sdk/platform'),*platform_files.FLAGS]
    for variant in ([],['-DOPXY_PLAIN_EXTENSIONS']):
        run([*base,*variant,'-c',staged.root/ADAPTER,'-o','platform.o'])
    run([*flags,'-DOPXY_PLAYER_INSTRUMENT=1','-I'+str(sdk/'tests/fixtures/machines'),
         '-c',HERE.parent/'routing/player_fixture.cpp','-o','player.o'])
    from test_synth_release import definition, CORE, ENGINE
    from tooling.adapters import generate_voice
    voice=folder/'instrument'
    voice.mkdir()
    (voice/'core.h').write_text(CORE)
    (voice/'engine.cpp').write_text(ENGINE)
    generate_voice(voice,SimpleNamespace(definition=definition(),prefix='probe',native_name='probe',kind='synth'))
    shutil.copyfile(HERE/'voice.cpp',voice/'output.cpp')
    run([*flags,'-c',voice/'output.cpp','-o','voice.o'])
    run([*flags,'-DOPXY_LIMINAL_BARS','host.cpp','project.cpp','player.o','voice.o',*objects,'-o','test'])
    run(['./test','upstream'])
    run(['./test'])
    staged.verify()
    print('PASS','+'.join(chosen),'SDK extension regression, project, 2 clocks, release, mute, pattern, player, rendered voice',flush=True)
    return digest


def rejected(records):
    try:
        bindings.require_callers(records)
    except ValueError:
        return
    raise AssertionError('An incomplete or ambiguous caller set passed')


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--sdk',required=True,type=Path)
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--export',type=Path,help='Save the four source-only SDK dev examples')
    args=parser.parse_args()
    export=args.export.resolve() if args.export else None
    if export and (export.exists() or export.is_relative_to(args.sdk.resolve())):
        raise SystemExit('Choose a new directory outside the SDK')
    sdk=args.sdk.resolve()
    if not __debug__:
        raise SystemExit('Run tests with assertions enabled')
    def git(*args):
        return sp.check_output(['git','-C',sdk,*args],text=True).strip()
    if git('rev-parse','HEAD')!=PIN or git('status','--porcelain'):
        raise SystemExit('Use clean staging at '+PIN)
    hooks=json.loads((sdk/'profiles/opxy-1.2.1/hooks.json').read_text())['hooks']
    assert set(hooks)=={'player.note_on','player.note_off','recorder.tick'}
    print('Open-XY',PIN,'sanitized' if args.sanitize else 'normal',flush=True)
    print('SDK host callbacks, Probe Pads and generated synth. Simulated stock sends and audio link.',flush=True)
    import zipfile
    from profiles import BASE
    with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
        settings=archive.read('sdk/tooling/native/settings.py').decode()
        review=archive.read('sdk/tooling/native/liminal_loader.py').decode()
        assert "m.id == 'morphcapture'" in settings and "length=8, before=" in settings
        assert all('liminal_final_'+event in settings for event in ('attack','release','clear'))
        assert '== list(IDENTITIES)' in review and 'tree_hash(i.files)' in review
    assert 'four-byte expected instruction' in (sdk/'tooling/local_platform.py').read_text()
    os.chdir(sdk)
    sys.path[:0]=[str(sdk),str(sdk/'tests')]
    bindings.reviewed_contract(sdk)
    cases=[(name,bindings.SERVICE,True) for name in bindings.NAMES]
    bindings.require_callers(cases)
    for i,c in enumerate(cases):
        rejected(cases[:i]+cases[i+1:])
        rejected(cases+[c])
        rejected(cases[:i]+[(c[0],'other',True)]+cases[i+1:])
        rejected(cases[:i]+[(c[0],c[1],False)]+cases[i+1:])
    print('PASS RC3 service names, profile, full memory map and tools. Absent, partial and duplicate calls refused.',flush=True)
    digests=set()
    with tempfile.TemporaryDirectory() as tmp:
        snapshot=Path(tmp)/'examples' if export else None
        for chosen in [(),('hocket','printplayer'),('hocket',),('printplayer',)]:
            with tempfile.TemporaryDirectory() as work:
                digests.add(test(sdk,Path(work),chosen,args.sanitize,snapshot))
        with tempfile.TemporaryDirectory() as work:
            digests.add(test(sdk,Path(work),('hocket','printplayer'),args.sanitize,None,core=True))
        assert len(digests)==1
        if export:
            shutil.copytree(snapshot,export)

    print('DEVICE BLOCKED  Unmodified SDK staging lacks all three post-player registrations.')
    print('PASS One byte-identical resident object in all four SDK tool selections and the RC3 companion plan',digests.pop())


if __name__=='__main__':
    main()
