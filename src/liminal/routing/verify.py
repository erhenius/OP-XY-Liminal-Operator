"""Recompile the exported service profiles. Only an Open-XY source checkout is required."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

PIN='e0a8538f386a5bcb6ecff92a0722e5bdf773e329'
ROOT=Path(__file__).resolve().parent


def verify(sdk):
    def git(*args):
        return subprocess.check_output(['git',*args],cwd=sdk,text=True).strip()
    if git('rev-parse','HEAD')!=PIN or git('status','--porcelain'):
        raise SystemExit('Use a clean checkout of Open-XY '+PIN)
    flags=[os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Werror','-O1',
           '-fno-exceptions','-fno-rtti','-I'+str(sdk/'sdk/include')]
    with tempfile.TemporaryDirectory(prefix='lo-verify-') as name:
        work=Path(name)
        probe=work/'probe.o'
        subprocess.run([*flags,'-DOPXY_PLAYER_INSTRUMENT=1','-I'+str(sdk/'tests/fixtures/machines'),
                        '-c',ROOT/'player_fixture.cpp','-o',probe],check=True,cwd=work)
        for profile in ('hocket','printplayer','hocket-printplayer'):
            src=ROOT/profile
            data=json.loads((src/'profile.json').read_text())
            files={p.relative_to(src).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
                   for p in src.rglob('*') if p.is_file() and p!=src/'profile.json'}
            if data['sdk']!=PIN or data['selected']!=profile.split('-') or files!=data['input_sha256']:
                raise SystemExit('Unexpected profile contents in '+profile)
            binary=work/(profile+'.exe')
            subprocess.run([*flags,'-DOPXY_SDK_V2=1','-I'+str(src),src/'routing/test.cpp',
                            probe,'-o',binary],check=True,cwd=work)
            subprocess.run([binary],check=True,cwd=work,timeout=30)
    print('PASS  Standalone source profiles without the RC3 tree, controller, artwork or SDK overlay.')


if __name__=='__main__':
    if len(sys.argv)!=2:
        raise SystemExit('Usage: python3.12 -IB verify.py /path/to/clean/open-xy')
    verify(Path(sys.argv[1]).resolve())
