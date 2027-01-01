"""Export one local SDK 2 display extension and artwork. No OS, build or device."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'target'))
import build
from profiles import TOOLS,assemble
from stage import add_display,TRACK,ORDER
from display.matrix import check_asset


def export(sdk,chosen,out):
    if not chosen or len(set(chosen))!=len(chosen) or set(chosen)-TOOLS.keys():
        raise ValueError('Choose distinct tools')
    chosen=tuple(x for x in TOOLS if x in chosen)
    if (out.exists() or out.is_symlink() or not out.parent.is_dir() or
        out.is_relative_to(sdk) or out.is_relative_to(build.BASE)):
        raise ValueError('Choose a new directory outside the SDK and RC3')
    from tooling import local_platform
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        tmp=Path(tmp)
        src=tmp/'inputs'
        assemble(chosen,src)
        ready=tmp/'package'
        add_display(sdk,src,ready,chosen)
        platform=ready/'platform/display'
        definition=local_platform.parse(platform)
        if definition.name!='lo_display' or definition.redirects or definition.record.get('requires'):
            raise ValueError('Unexpected display dependency')
        stage=local_platform.Stage(tmp/'plan',{},[definition],None)
        if stage.units or set(stage.patched)!={TRACK,ORDER}:
            raise ValueError('Unexpected display source changes')
        asset=ready/'content/display/liminal.svg'
        asset.parent.mkdir(parents=True)
        shutil.copyfile(platform/'liminal.svg',asset)
        if check_asset(asset)!=definition.files['liminal.svg']:
            raise ValueError('Unexpected artwork')
        stage.verify()
        report=dict(kind='SDK 2 display source only',sdk=build.PIN,tools=chosen,
                    platformExtensions=['platform/display'],source=definition.files,
                    artwork='content/display/liminal.svg',artwork_sha256=sha256(asset.read_bytes()).hexdigest(),
                    device_ready=False)
        (ready/'display.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
        if out.exists() or out.is_symlink():
            raise ValueError('Output path appeared during export')
        ready.rename(out)
    return report


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',required=True,type=Path)
    parser.add_argument('--out',required=True,type=Path)
    parser.add_argument('--select',required=True,nargs='+',choices=TOOLS)
    args=parser.parse_args()
    sdk=args.sdk.resolve()
    out=args.out.absolute()
    if out.is_symlink():
        parser.error('Output may not be a symlink')
    out=out.resolve()
    build.checked_sdk(sdk)
    report=export(sdk,args.select,out)
    print('PASS','+'.join(report['tools']),report['artwork_sha256'][:12],out)
    print('Local display sources only. No tools installed. No device access.')


if __name__=='__main__':
    main()
