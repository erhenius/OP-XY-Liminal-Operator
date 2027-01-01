"""Build the proposed project-record service against a clean, pinned Open-XY checkout."""
import argparse
import base64
from contextlib import contextmanager
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import companion
from profiles import BASE, assemble, check_sources

PIN = 'c7c1f64c4cfa2803d5a7877c591c8a400192d60b'
TARGET = 'sdk/platform/opxy-1.2.1/track/TrackControlProject.cpp'
CONTROL = 'open-xy.control'
OLD, NEW = 'morphcapture', 'liminalnotes'


@contextmanager
def stage(root, work, sanitize):
    os.chdir(root)
    sys.path[:0]=[str(root),str(root/'tests')]
    from tooling import local_platform, platform_files
    from tooling import native
    from tooling.native.units import UNIT_SERVICES
    import test_projects
    import test_multi_lfo

    class LoaderBase(list):
        inputs={native.LOADABLE_BASE:True}

    def linked(machines):
        return native.active_services(native.config(),native.service_users(machines))
    assert UNIT_SERVICES['track_control_project']=='control'
    assert 'control' in linked(LoaderBase()) and 'control' not in linked([])
    assert "'--loader-base'" in (BASE/'build.py').read_text()
    print('PASS  RC3 loader-base option selects control service with zero named machines',flush=True)
    owner=work/'fixture'
    owner.mkdir()
    # Only the declaration needed by prepare(). This fixture isn't an installable extension.
    (owner/'extension.json').write_text(json.dumps({'platformExtensions':['platform/records']}))
    shutil.copytree(HERE/'platform',owner/'platform')
    owners,items=local_platform.prepare([{'extension':str(owner)}])
    staged=local_platform.Stage(work/'stage',owners,items,None)
    assert list(staged.patched)==[TARGET]
    staged.verify()
    print('PASS  SDK local prototype parser, exact baseline and single-file patch',flush=True)
    (unit,_),=staged.units.values()
    # The selected clients now use only public staging headers and local contracts.
    assemble(('hocket','printplayer'), work/'pair')
    flags=['-DOPXY_SDK_V2=1','-DOPXY_MULTI_LFO','-I'+str(work/'pair'),str(unit)]
    if sanitize:
        flags+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    with patch.object(platform_files,'PLATFORM',staged.root/'sdk/platform/opxy-1.2.1'):
        binary=test_projects.host_writer(work,str(HERE/'check.cpp'),flags)
        print('PASS  Staging host project reader and writer linked with the project service',flush=True)
        yield binary,test_projects,unit,test_multi_lfo
    staged.verify()


def regressions(projects,unit,multi_lfo):
    # Reuse the official tests and unchanged platform callbacks. No registered owner.
    original=projects.host_writer
    def linked(folder, fixture='project_companion.cpp', flags=()):
        return original(folder,fixture,[*flags,str(unit)])
    names=['writes_the_companion_the_reference_writes_after_a_save',
           'track_control_keeps_its_bytes_with_the_project',
           'a_save_keeps_the_data_of_machines_that_are_not_running',
           'a_machine_hears_that_its_project_is_a_copy',
           'aux_entries_the_firmware_skips_are_skipped',
           'the_role_controls_of_aux_patterns_a_machine_holds_are_kept_with_the_project',
           'a_companion_larger_than_the_write_buffer_is_written_whole',
           'a_failed_save_or_other_name_writes_nothing']
    with patch.object(projects,'host_writer',linked):
        tests=unittest.TestSuite(projects.FirmwareWriter('test_'+name) for name in names)
        tests.addTest(multi_lfo.MultiLfo("test_copies_round_trip_through_the_project_companion"))
        result=unittest.TextTestRunner(verbosity=1,stream=sys.stdout).run(tests)
        assert result.wasSuccessful() and not result.skipped and result.testsRun==len(names)+1
        print('PASS  9 upstream writer, load, copy, absent-machine, AUX, Multi LFO and failed-save tests',flush=True)


def exercise(work,binary,projects,sanitize):
    folder=work/'data'
    folder.mkdir()
    def run(program,*args):
        subprocess.run([program,*args],cwd=folder,check=True,timeout=60)
    def use(project,command):
        run(binary,command,project+'.xy')
    def data(project):
        raw=(folder/(project+'.oxy')).read_bytes()
        doc=json.loads(raw)
        ctl=doc['sections'][CONTROL]
        assert not ctl.get('aux') and list(ctl['machines'])==sorted(ctl['machines'])
        return projects.projects.kept_data(doc,(folder/(project+'.xy')).read_bytes())
    def seed(name,machines=None):
        path=folder/(name+'.xy')
        path.write_bytes(b'123456789')
        path.with_suffix('.oxy').write_bytes(projects.companion(path.read_bytes(),projects.SAVED,kept=machines))
    def reject(name):
        p=folder/(name+'.oxy')
        before=p.read_bytes() if p.exists() else None
        use(name,'reject')
        assert (p.read_bytes() if p.exists() else None)==before
    use('fresh','create')
    notes=data('fresh')[NEW]
    assert notes[:4]==b'HKN3' and len(notes)==188
    for cmd in ['invalid','switch','copy','absent','late','latealias']:
        use('fresh',cmd)
        assert data('fresh')=={NEW:notes}
    use('fresh','route')
    use('fresh','commit')
    before=data('fresh')
    use('fresh','play')
    assert data('fresh')==before
    print('PASS  Player to Arp to Print, project reload, same-slot protection and stale-session teardown',flush=True)
    use('fresh','verify')
    assert set(data('fresh'))=={NEW}
    print('PASS  Zero controllers, no AUX. New, reopen, clear, stale edits, copy, absent owner, return and late conflicts',flush=True)
    seed('empty')
    use('empty','initialize')
    assert data('empty')=={NEW:notes}
    others={'alpha':b'left','zebra':b'right'}
    seed('mixed',others)
    use('mixed','mixed')
    assert data('mixed')=={**others,NEW:notes,'morph':b'stat\xff'}
    seed('collision',{NEW:notes})
    use('collision','collision')
    assert data('collision')=={NEW:notes,'morph':b'stat\xff'}
    print('PASS  Empty section, ordinary controllers, namespace conflicts and unrelated saved records',flush=True)

    bridge=work/'baseline'
    companion.run(bridge,sanitize)
    run(bridge,'produce')
    for n in (0,44,60,188):
        name='rc3-'+str(n)
        (folder/(name+'.xy')).write_bytes(b'123456789')
        legacy=data(name)[OLD]
        prefix=int.from_bytes(legacy[8:12],'little')
        assert prefix+n==len(legacy) and prefix<=7136
        use(name,'keep')
        assert data(name)=={OLD:legacy}
        if n==188:
            for cmd in ['route','print','verify']:
                use(name,cmd)
                after=data(name)
                assert set(after)=={OLD} and after[OLD][:prefix]==legacy[:prefix]
            assert after[OLD]!=legacy
    run(bridge,'consume')
    print('PASS  RC3 -> staging -> RC3. Four layouts, same A/B/S, one key, Arp and print edits',flush=True)

    for name,payload in [('corrupt',notes[:-1]+bytes([notes[-1]^1])),('truncated',notes[:-3]),
                         ('oversize',bytes(7325)),('future',b'unknown version')]:
        seed(name,{NEW:payload})
        reject(name)
        use(name,'passthrough')
        assert data(name)=={NEW:payload}
    seed('ambiguous',{OLD:legacy,NEW:notes})
    reject('ambiguous')
    use('ambiguous','passthrough')
    assert data('ambiguous')=={OLD:legacy,NEW:notes}
    for name in ('duplicate','trailing','escaped'):
        seed(name,{NEW:notes})
        p=folder/(name+'.oxy')
        content=p.read_bytes()
        k=b'"liminalnotes"'
        assert content.count(k)==1
        if name=='duplicate':
            content=content.replace(k,k+b':"AA==",'+k)
        elif name=='escaped':
            content=content.replace(k,br'"liminalnote\u0073"')
        else:
            content+=b'broken'
        p.write_bytes(content)
        reject(name)
    seed('wrongkey',{OLD:notes})
    reject('wrongkey')
    seed('crc',{NEW:notes})
    (folder/'crc.xy').write_bytes(b'123456788')
    reject('crc')
    missing=folder/'missing.xy'
    missing.write_bytes(b'missing')
    reject('missing')
    seed('partial',{NEW:notes})
    p=folder/'partial.oxy'
    p.write_bytes(p.read_bytes()[:-20])
    reject('partial')
    seed('bad64',{NEW:notes})
    p=folder/'bad64.oxy'
    p.write_bytes(p.read_bytes().replace(base64.b64encode(notes),b'???='))
    reject('bad64')
    print('PASS  Refused conflicting, damaged, oversized, unavailable and mismatched input before edits',flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',required=True,type=Path)
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    root=args.sdk.resolve()
    if not __debug__:
        raise SystemExit('Run tests with assertions enabled')
    def git(*args):
        return subprocess.check_output(['git',*args],cwd=root,text=True).strip()
    if git('rev-parse','HEAD')!=PIN or git('status','--porcelain','--untracked-files=normal'):
        raise SystemExit('Use a clean checkout of Open-XY '+PIN)
    check_sources()
    os.environ.setdefault('ASAN_OPTIONS','detect_leaks=0')
    print('Open-XY',PIN,'| sanitized' if args.sanitize else '| normal',flush=True)
    with tempfile.TemporaryDirectory(prefix='lo-records-') as name:
        work=Path(name)
        with stage(root,work,args.sanitize) as (binary,projects,unit,multi_lfo):
            exercise(work,binary,projects,args.sanitize)
            regressions(projects,unit,multi_lfo)
    assert not git('status','--porcelain','--untracked-files=normal')
    print('PASS  Clean upstream checkout. Host tests only.',flush=True)


if __name__=='__main__':
    main()
