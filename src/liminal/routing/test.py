"""Compile the service and real selected clients against a clean pinned staging checkout."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from profiles import assemble,check_sources,LOCK

PIN='c7c1f64c4cfa2803d5a7877c591c8a400192d60b'


def run(sdk,sanitize,export):
    if not __debug__:
        raise SystemExit('Run tests with assertions enabled')
    def git(*args):
        return subprocess.check_output(['git',*args],cwd=sdk,text=True).strip()
    if git('rev-parse','HEAD')!=PIN or git('status','--porcelain'):
        raise SystemExit('Use a clean checkout of Open-XY '+PIN)
    if export and export.exists():
        raise SystemExit('Export requires a new directory')
    check_sources()
    include=sdk/'sdk/include'
    flags=['-std=c++17','-DOPXY_SDK_V2=1','-I.','-I'+str(include),'-Wall','-Werror','-O1',
           '-fno-exceptions','-fno-rtti','-MMD','-MF','deps.d']
    if sanitize:
        flags+=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        if sys.platform.startswith('linux'):
            flags.append('-no-pie')
    print('Open-XY',PIN,'| sanitized' if sanitize else '| normal',flush=True)
    env=dict(os.environ)
    env.setdefault('ASAN_OPTIONS','detect_leaks=0')
    with tempfile.TemporaryDirectory(prefix='lo-sequencer-') as name:
        cxx=os.environ.get('CXX','g++')
        # Probe Pads is upstream schema 1. Compile it unchanged, separately from v2 consumers.
        probe=Path(name)/'probe.o'
        subprocess.run([cxx,*[x for x in flags if x!='-DOPXY_SDK_V2=1'],
                        '-DOPXY_PLAYER_INSTRUMENT=1','-I'+str(sdk/'tests/fixtures/machines'),
                        '-c',HERE/'player_fixture.cpp','-o',probe],cwd=name,check=True)
        for selected in [('hocket',),('printplayer',),('hocket','printplayer')]:
            folder=Path(name)/'-'.join(selected)
            assemble(selected,folder)
            shutil.copyfile(HERE/"test.cpp",folder/"routing/test.cpp")
            subprocess.run([cxx,*flags,'routing/test.cpp',probe,'-o','test'],
                           cwd=folder,check=True)
            deps=shlex.split((folder/'deps.d').read_text().replace('\\\n',' '))[1:]
            filenames={Path(f).name for f in deps}
            for f in deps:
                path=(folder/f).resolve()
                assert path.is_relative_to(folder) or path.is_relative_to(include),f
            assert not filenames.intersection({'Tools.hpp','Project.hpp','Motion.hpp','MicPage.hpp',
                       'HocketPanel.hpp','PrintPanel.hpp','NativeNotes.hpp','Stock.hpp','SessionWriter.hpp'})
            assert ('HocketRoutes.hpp' in filenames)==('hocket' in selected)
            assert ('pp_engine.hpp' in filenames)==('printplayer' in selected)
            subprocess.run([folder/'test'],env=env,cwd=folder,check=True,timeout=30)
            if export:
                # Take exactly the local compilation dependencies. Leave the SDK in its checkout.
                destination=Path(name)/'export'/folder.name
                inputs={}
                for file in deps:
                    src=(folder/file).resolve()
                    if not src.is_relative_to(folder):
                        continue
                    key=src.relative_to(folder).as_posix()
                    dst=destination/key
                    dst.parent.mkdir(parents=True,exist_ok=True)
                    shutil.copyfile(src,dst)
                    inputs[key]=hashlib.sha256(dst.read_bytes()).hexdigest()
                manifest=dict(selected=selected,kind='note-service-host-test',sdk=PIN,
                              rc3_lock=LOCK,input_sha256=inputs)
                (destination/'profile.json').write_text(json.dumps(manifest,indent=2,sort_keys=True)+'\n')
        if export:
            for file in ('player_fixture.cpp','verify.py'):
                shutil.copyfile(HERE/file,Path(name)/'export'/file)
            subprocess.run([sys.executable,'-IB',Path(name)/'export/verify.py',sdk],check=True)
            shutil.copytree(Path(name)/'export',export)
    assert not git('status','--porcelain')
    print('PASS  All three note services use staging headers and local sources only.')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',type=Path,required=True)
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--export',type=Path,help='Save minimal, tested C++ source profiles in a new directory')
    args=parser.parse_args()
    run(args.sdk.resolve(),args.sanitize,args.export)
