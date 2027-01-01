"""Run an additional cross-version check in a disposable copy of the RC3 host fixture."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parent))
from profiles import BASE, HERE, check_sources


def once(text, key, replacement):
    if text.count(key) != 1:
        raise ValueError(f'Unexpected host fixture near {key}')
    return text.replace(key, replacement)


def run(bridge=None, sanitize=False):
    check_sources()
    with tempfile.TemporaryDirectory(prefix='lo-compat-') as name:
        work = Path(name)
        with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
            archive.extractall(work)
        kit = work/'host'
        kit.mkdir()
        shutil.copytree(BASE/'morphcapture',kit/'morphcapture')
        shutil.copytree(BASE/'tests',kit/'tests')
        # A renamed C++ main needs an explicit return statement.
        fixture = (BASE/'tests/controller_test.cpp').read_text()
        fixture = once(fixture,'int main(int argc, char** argv)','int rc3Main(int argc, char** argv)')
        if not fixture.rstrip().endswith('}'):
            raise ValueError('Invalid controller test')
        (kit/'tests/controller_fixture.cpp').write_text(fixture.rstrip()[:-1]+'    return 0;\n}\n')
        harness = (BASE/'test_host.py').read_text()
        harness = once(harness, "HERE/'tests/controller_test.cpp'", "HERE/'tests/companion.cpp'")
        harness = once(harness, "folder/'screen_order.cpp'],runs)", "folder/'screen_order.cpp'],[()])")
        if bridge:
            harness = once(harness, "        sp.run([*flags,*units,'-o',binary],check=True)",
                           "        binary=Path(os.environ['LO_BRIDGE'])\n        sp.run([*flags,*units,'-o',binary],check=True)\n        return")
        (kit/'test_host.py').write_text(harness)
        for part in ('companion.cpp','NoteRecord.hpp','Storage.hpp'):
            shutil.copyfile(HERE/part,kit/'tests'/part)
        # Exercise the unchanged RC3 controller with its original contract namespace.
        record=kit/'tests/NoteRecord.hpp'
        record.write_text(once(record.read_text(), '::liminal::routing;', 'opxy::routing;'))
        args = [sys.executable,'-IB',str(kit/'test_host.py'),'--controller']
        if sanitize:
            args.append('--sanitize')
        env=dict(os.environ)
        if bridge:
            shutil.copyfile(HERE/'service/rc3_bridge.cpp',kit/'tests/companion.cpp')
            env['LO_BRIDGE']=str(bridge)
        env.setdefault('ASAN_OPTIONS','detect_leaks=0')
        subprocess.run(args,cwd=work/'sdk',env=env,check=True)


if __name__ == '__main__':
    run(sanitize='--sanitize' in sys.argv)
