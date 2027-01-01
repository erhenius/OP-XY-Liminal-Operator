"""Host tests for the platform export, slot selection and retained SDK draw calls."""
import argparse
from pathlib import Path
import shutil
import subprocess as sp
import tempfile
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from export import export,build,TOOLS,TRACK


def check(sdk,selected):
    from tooling import local_platform,platform_files
    from test_extension_runtime import map_stock
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        package=root/'display'
        report=export(sdk,selected,package)
        assert tuple(report['tools'])==tuple(selected) and not report['device_ready']
        item=local_platform.parse(package/'platform/display')
        stage=local_platform.Stage(root/'screen',{},[item],None)
        stage.verify()
        # The fixture runs the generated page against the upstream SDK's host stock map.
        mock=root/'mock'
        shutil.copytree(stage.root/'sdk/platform/opxy-1.2.1',mock)
        map_stock(mock/'runtime')
        code=(stage.root/TRACK).read_text()
        body=code[code.rindex('#include "../display/ScreenOrder.hpp"'):]
        names=[next(l for l in code.splitlines() if l.startswith(x))
               for x in ('OPXY_STOCK_AT(kProjectLoading,','const u32 kInstrumentPageWord =')]
        f=mock/'track/page_test.cpp'
        f.write_text('#include "../runtime/Stock.hpp"\nusing opxy::u32;\n'+'\n'.join(names)+'\n'+body+
                     '\n'+(HERE/'platform_test.inc').read_text())
        flags=['g++','-std=c++17','-Wall','-Werror','-O1','-fno-exceptions','-fno-rtti','-no-pie',
               '-fsanitize=address,undefined','-fno-sanitize-recover=all','-I'+str(mock/'runtime'),
               '-I'+str(sdk/'sdk/include'),'-I'+str(stage.root/'sdk/platform'),*platform_files.FLAGS]
        sp.run([*flags,f,'-o',mock/'probe'],check=True)
        for scenario in range(7):
            sp.run([mock/'probe',str(scenario)],check=True)
        stage.verify()
        print('PASS display export and 7 platform cases for','+'.join(selected),flush=True)


def run(sdk):
    for selected in [(name,) for name in TOOLS]+[tuple(TOOLS)]:
        check(sdk,selected)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',type=Path,required=True)
    sdk=parser.parse_args().sdk.resolve()
    build.checked_sdk(sdk)
    run(sdk)
