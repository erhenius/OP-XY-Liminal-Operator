"""Private SDK 2 full-memory loader, module only. No inputs or outputs for firmware."""
import argparse
import ast
from contextlib import contextmanager
from dataclasses import replace
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
from types import SimpleNamespace
import zipfile

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'native')]
import bindings
from bindings import require
from loader import loader
from stage import PIN,once
import mic_adapter
from profiles import BASE,MIC,NOTES,check_sources

TOOLS=('hocket','printplayer','mictriggers','morph')
PERFORMANCE=('sdk_aux_midi_control','sdk_aux_pitch_contact')
CASES=((),TOOLS[:1],TOOLS[1:2],TOOLS[:2])
MIC_CASES=tuple(case+('mictriggers',) for case in CASES)
CORE=('fm2op','macroosc','ringmod','timestretch')


def checked_sdk(sdk):
    def git(*args):
        return sp.check_output(['git','-C',sdk,*args],text=True).strip()
    require(git('rev-parse','HEAD')==PIN and not git('status','--porcelain'),
            'Use clean SDK staging at '+PIN)
    check_sources()
    os.chdir(sdk)
    sys.path[:0]=[str(sdk),str(sdk/'tests')]
    bindings.reviewed_contract(sdk)
    verify_contract()


def locked(name):
    with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
        return archive.read('sdk/tooling/native/'+name+'.py').decode()


def verify_contract():
    import contract
    settings=locked('settings')
    shared=settings[settings.index('LIMINAL_SERVICE ='):settings.index('def liminal_profile(')]
    common=settings[settings.index('    names = {name for name, _, _ in LIMINAL_SITES}'):
                    settings.index('    result = spray_profile(result, item)')]
    expected=shared.replace('from ..formats import sha','from tooling.formats import sha')
    expected+='def declarations(profile, item):\n'+common+'    return spray_profile(result, item) if item else result\n'
    actual=Path(contract.__file__).read_text()
    require(actual[actual.index('LIMINAL_SERVICE ='):]==expected,'RC3 contract drift')


def preflight(plan):
    """Run the SDK checks shared by all hosts before starting a cross-compiler."""
    from tooling import native
    from tooling.loadable import loader_source
    from tooling.native.units import lfo_built_in
    for machine in plan.collection:
        if machine.display!='stock':
            native.validate_panel(machine)
    native.check_sources(plan.collection)
    native.check_track_controls(plan.collection)
    native.check_l2_services(plan.services)
    native.check_companion_room(plan.collection,plan.services)
    native.provenance(plan.collection)
    require(not lfo_built_in(plan.collection),'Four LFOs belongs to the loader')
    require(native.selected_services(plan.profile,plan.collection)==set(plan.services),
            'Native compiler would use different services')
    require(len(loader_source.export_symbols(plan.services))>0,'Missing loader ABI')


def source_ids(collection):
    # Recheck the extracted companions, as well as the archive.
    ids={}
    for m in collection:
        files={}
        for path in m.root.rglob('*'):
            name=path.relative_to(m.root).as_posix()
            require(not path.is_symlink() and (path.is_dir() or path.is_file()) and '\n' not in name,
                    'Unexpected source in '+m.id)
            if path.is_file():
                files[name]=sha256(path.read_bytes()).hexdigest()
        ids[m.id]=sha256(''.join(f'{k} {v}\n' for k,v in sorted(files.items())).encode()).hexdigest()
    declarations=ast.parse(locked('liminal_loader')).body
    rows=[ast.literal_eval(node.value) for node in declarations if isinstance(node,ast.Assign)
          and any(isinstance(t,ast.Name) and t.id=='SOURCE' for t in node.targets)]
    require(len(rows)==1 and set(ids)-{'morphcapture'}==set(CORE) and all(ids[k]==rows[0][k] for k in CORE),'Companion source changed')
    return ids


def voice_source():
    # Keep stock-facing code inside the SDK platform adapter. No client imports the stock ABI.
    lines=(MIC/'controller.diff').read_text().splitlines()
    result=['#define LO_VOICE_IN_ADAPTER 1','#include <Stock.hpp>', 'namespace opxy::platform::r31 {']
    for name in ('renderVoice','dispatch','guiRole'):
        hits=[line[1:] for line in lines if line.startswith('+OPXY_STOCK_AT('+name+',')]
        require(len(hits)==1,'Expected one RC3 binding for '+name)
        result+=hits
    result+=['}',once((NOTES/'SprayAudio.cpp').read_text(),'#include "SprayLevel.hpp"',
                      once((NOTES/'SprayLevel.hpp').read_text(),'#pragma once',''))]
    return '\n'.join(result)+'\n'


def validate(plan):
    from contract import SPRAY_SERVICE
    plan.require_final_delivery()
    mic_adapter.review_input(plan)
    require(('morphcapture' in {m.id for m in plan.collection})==plan.morph,'Controller selection mismatch')
    require(not plan.performance_pair or (plan.morph and plan.performance_pair==PERFORMANCE),'Partial Morph inputs')
    for calls in (plan.callers,bindings.selected(plan.profile,plan.services)):
        require([row for row in calls if row[0] in PERFORMANCE]==[(n,None,True) for n in plan.performance_pair],
                'Wrong Morph performance callers')
    voice='hocket' in plan.chosen
    require((SPRAY_SERVICE in plan.services)==voice and bindings.SERVICE in plan.services,
            'Wrong service selection')
    calls=[name for name,svc,call in plan.callers if svc==SPRAY_SERVICE]
    expected=[row[-1] for row in json.loads((NOTES/'SpraySites.json').read_bytes())] if voice else []
    require(sorted(calls)==sorted(expected) and not (voice and 'idle' in plan.services),
            'Wrong voice renderer or incomplete voice callbacks')


@contextmanager
def private_plan(sdk,work,chosen,*,mic_reference=None,morph=False):
    from tooling import full_memory,native,pipeline
    from contract import declarations,SPRAY_SERVICE
    require(chosen in CASES+MIC_CASES,'Unknown or duplicate tool')
    voice='hocket' in chosen
    with loader(sdk,work,chosen,with_core=True,morph=morph,audio_source=voice_source() if voice else None) as base:
        source_ids(base.collection)
        original=pipeline.config()
        require(base.profile==full_memory.full_profile(original),'Unexpected base configuration')
        require(not any(c[0] in bindings.NAMES for c in base.callers),'Staging now owns the service')
        extended=declarations(original,SimpleNamespace(root=NOTES) if voice else None)
        added=3+(5 if voice else 0)
        pair=()
        performance=()
        if morph:
            extended,performance=mic_adapter.checked_inputs(extended,mic_reference,
                BASE/'morphcapture/platform/auxperformance',PERFORMANCE)
            added+=len(performance)
        if 'mictriggers' in chosen:
            extended,pair=mic_adapter.input_profile(extended,mic_reference)
            added+=len(pair)
        else:
            require(mic_reference is None or morph,'Reference without a matching input provider')
        pipeline.check_patch_boundaries(extended,len(original['patches'])+added)
        profile=full_memory.full_profile(extended)
        pipeline.check_patch_boundaries(profile,len(base.profile['patches'])+added)
        services=frozenset(native.active_services(profile,native.service_users(base.collection)))
        expected={bindings.SERVICE}|({SPRAY_SERVICE} if voice else set())
        require(services==base.services|expected,'Existing SDK services changed')
        plan=replace(base,profile=profile,services=services,input_pair=pair,performance_pair=performance,
                     callers=bindings.selected(profile,services))
        validate(plan)
        preflight(plan)
        yield plan
        validate(plan)


def panel_report(plan):
    import xml.etree.ElementTree as ET
    items=[x for x in plan.sources.items if x.name=='lo_final_notes']
    displays=[x for x in plan.sources.items if x.name=='lo_display']
    mics=[x for x in plan.sources.items if x.name=='lo_mic']
    require(len(displays)==int(bool(plan.chosen)) and len(mics)==int('mictriggers' in plan.chosen)
            and len(items)==int(bool(set(plan.chosen)&{'hocket','printplayer'})),'Wrong panel owner count')
    if not displays:
        return None
    item=(items or mics)[0]
    asset='panel.svg.fragment'
    raw=(item.root/asset).read_bytes()
    require(sha256(raw).hexdigest()==item.files[asset],'Panel changed')
    root=ET.fromstring(raw)
    nodes=89 if 'hocket' in plan.chosen else 0
    expected={f'liminal_node_{i}' for i in range(nodes)} | {f'liminal_text_{i}' for i in range(48)}
    require(len(root)==len(expected) and {e.get('id') for e in root}==expected,'Panel leaf mismatch')
    for el in root:
        if el.get('id').startswith('liminal_text_'):
            require(el.get('font-family')=='UniversNextPro-Light' and el.get('font-size')=='15',
                    'Unexpected caption style')
    for tool,fn in (('hocket','HocketPanel.hpp'),('printplayer','PrintPanel.hpp')):
        require((fn in item.files)==(tool in plan.chosen),'Incorrect panel selection')
    require(('PrintPort.hpp' in item.files)==('printplayer' in plan.chosen),
            'Wrong platform editor selection')
    from display.matrix import check_asset
    page=displays[0]
    for f in ('Selection.hpp','SharedPage.hpp'):
        require(all(client.files[f]==page.files[f] for client in items+mics),'Mismatched display client ABI')
    check_asset(page.root/"liminal.svg")
    svg=(page.root/'liminal.svg').read_bytes()
    ids=[e.get('id') for e in ET.fromstring(svg)]
    declared=[line.strip().strip('",') for line in (page.root/'DisplayIds.inc').read_text().splitlines()]
    require(len(ids)==len(set(ids))==len(declared)==max(1,nodes)+48+8 and set(ids)==set(declared)
            and sha256(svg).hexdigest()==page.files['liminal.svg'],'Display asset changed')
    return dict(artwork_sha256=item.files[asset],nodes=nodes,captions=48,
                display_sha256=sha256(svg).hexdigest(),display='content/display/liminal.svg',
                editor_attached='printplayer' in plan.chosen,audition_attached='printplayer' in plan.chosen,
                preferences_attached='printplayer' in plan.chosen,
                mic_panel=bool(mics),mic_transport=bool(mics),physical_input_registered=bool(plan.input_pair),
                platform_surface_attached=True,hardware_tested=False)


def record(plan):
    selection=plan.chosen+(('morph',) if plan.morph else ())
    return dict(sdk=PIN,selection=selection,morph_inputs=plan.performance_pair,source_ids=source_ids(plan.collection),panels=panel_report(plan),
                services=sorted(plan.services),units=plan.units,
                mic=mic_adapter.review_input(plan),
                source_patches=plan.sources.patched,
                source_owners=[i.name for i in plan.sources.items],
                provider_sha256={i.name:sha256(json.dumps(i.files,sort_keys=True).encode()).hexdigest()
                                 for i in plan.sources.items},
                delivery=[x[0] for x in plan.callers if x[1]==bindings.SERVICE],
                spray=[x[0] for x in plan.callers if x[1]=='liminal_spray_voice'],
                hardware_tested=False,device_operations=False,firmware_created=False,
                profile_sha256=sha256(json.dumps(plan.profile,sort_keys=True).encode()).hexdigest())


def source_stamp(receipt):
    """Match the compiler inputs across private reference and no-reference checks.
    The input-pair registration and module result are deliberately reported separately.
    """
    fields=('selection','sdk','units','source_ids','source_patches','provider_sha256',
            'services','delivery','spray')
    sources={key:receipt[key] for key in fields}
    sources['display']=receipt['panels']['display_sha256']
    return sha256(json.dumps(sources,sort_keys=True).encode()).hexdigest()


def verify_module(plan,module,report):
    from tooling.loadable import xymod
    validate(plan)
    require(report['module_sha256']==sha256(module).hexdigest(),'Module digest mismatch')
    expected=CORE+(('morphcapture',) if plan.morph else ())
    require(set(report['linked'])==set(expected) and len(report['linked'])==len(expected),
            'Wrong resident machine set')
    require(set(report['services'])==plan.services and not report['profiling'],'Service or mode mismatch')
    loading=report['loadable']
    require(loading.get('base') and not loading['order'] and set(loading['exports'])==set(xymod.EXPORT_NAMES)
            and loading['abi']==[xymod.ABI_MAJOR,xymod.ABI_MINOR],'Loader ABI mismatch')
    names=set(bindings.NAMES)|set(record(plan)['spray'])
    registered={s for s in report['hooks'] if s.startswith(('liminal_final_','sdk_hprobe_'))}
    require(registered==names and all(report['hooks'][s] for s in names),'Unresolved or extra callbacks')
    require(len({report['hooks'][s] for s in bindings.NAMES})==3,'Aliased final note entries')
    capture={s for s in report['hooks'] if s in mic_adapter.mic_names()}
    points=[report['hooks'][s] for s in capture]
    require(capture==set(plan.input_pair) and all(points) and len(set(points))==len(points)
            and not set(points).intersection(report['hooks'][s] for s in names),
            'Missing, unexpected or aliased mic callback')
    perf={s for s in report['hooks'] if s in PERFORMANCE}
    require(perf==set(plan.performance_pair) and all(report['hooks'][k] for k in perf) and
            len({report['hooks'][k] for k in names|capture|perf})==len(names|capture|perf),
            'Missing or aliased performance callback')
    return {k:report[k] for k in ('module_sha256','elf_sha256','services','linked','hooks','loadable')}


def verify_display_link(symbols,chosen):
    """Use one identical test for native objects and the Blackfin ELF."""
    for name in ('scene','view','identity','shared','sync','commit','restore','persist','start','release','arm'):
        symbol='7liminal8printing'+str(len(name))+name+'E'
        require(any(symbol in k for k in symbols)==('printplayer' in chosen),'Wrong Print link for '+name)
    for name in ('panelTick','panelKey','panelTurn','liminalPage','foreground','installNotePages'):
        prefix='4opxy8platform' if name=='liminalPage' else (
            '7liminal7modular' if name=='installNotePages' else '7liminal4port')
        symbol=prefix+str(len(name))+name+'E'
        wanted=bool(chosen) if name=='liminalPage' else bool(set(chosen)&{'hocket','printplayer'})
        require(any(symbol in k for k in symbols)==wanted,'Wrong GUI link for '+name)
    for symbol in ('7liminal3mic5frameE','7liminal3mic3keyE','7liminal3mic4turnE',
                   '7liminal5input9subscribeE','liminal_mic_panel_update',*mic_adapter.mic_names()):
        require(any(symbol in k for k in symbols)==('mictriggers' in chosen),'Wrong mic link for '+symbol)


def capture_functions(plan,sections,symbols,report):
    """Check actual target symbol types and section bounds even without a reference."""
    text=sections['.text']
    start=text['address']
    end=start+text['size']
    found={}
    for name in mic_adapter.mic_names():
        if 'mictriggers' not in plan.chosen:
            require(name not in symbols,'Mic code in unselected module')
            continue
        entry=symbols.get(name)
        require(entry and entry['type']==2 and entry['size']>0 and
                start<=entry['value']<entry['value']+entry['size']<=end,
                'Mic input function missing or outside text')
        if plan.input_pair:
            require(report['hooks'].get(name)==entry['value'],'Mic target does not match the linker')
        found[name]=(entry['value']-start,entry['size'])
    if found:
        lo,hi=sorted(found.values())
        require(lo[0]+lo[1]<=hi[0],'Overlapping mic functions')
    return {name:length for name,(_,length) in found.items()}


def compile_twice(plan,root,compiler):
    from tooling import native,startup_label
    require(not os.environ.get('OPXY_BUILD_CACHE'),'Disable the object cache for independent builds')
    results=[]
    for run in ('first','second'):
        dest=root/run
        dest.mkdir()
        plan.sources.verify()
        module,report,_=native.compile_collection(dest,compiler/'bin',compiler,plan.profile,
            plan.collection,plan.definitions,startup_label.release_version(),profiling=False)
        plan.sources.verify()
        from tooling.formats import elf32
        sections,symbols=elf32((dest/'module.elf').read_bytes())
        verify_display_link(symbols,plan.chosen)
        for key in ('morphcapture_control','morphcapture_control_save','morphcapture_control_load',
                    'morphcapture_display_render'):
            require(any(k.lstrip('_')==key for k in symbols)==plan.morph,'Wrong controller link for '+key)
        result=verify_module(plan,module,report)
        result['mic_function_bytes']=capture_functions(plan,sections,symbols,report)
        result['module_bytes']=len(module)
        result['bss_bytes']=sections['.bss']['size']
        results.append(result)
    require(results[0]==results[1],'Independent module builds disagree')
    return dict(module_bytes=results[0]['module_bytes'],bss_bytes=results[0]['bss_bytes'],
                module=results[0]['module_sha256'],elf=results[0]['elf_sha256'],
                mic_function_bytes=results[0]['mic_function_bytes'],
                loader_abi=results[0]['loadable']['abi'],exports=len(results[0]['loadable']['exports']))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',required=True,type=Path)
    parser.add_argument('--reference','--mic-reference',dest='mic_reference',type=Path,help='Check the selected RC3 input pairs using a local stock reference')
    parser.add_argument('--compiler',type=Path,help='SDK-pinned toolchain root. Omit for source planning.')
    parser.add_argument('--out',required=True,type=Path,help='New folder for source and receipts only')
    group=parser.add_mutually_exclusive_group()
    group.add_argument('--select',nargs='*',choices=TOOLS,default=[])
    group.add_argument('--all',action='store_true',help='Check all sixteen configurations')
    args=parser.parse_args()
    sdk=args.sdk.resolve()
    out=args.out.resolve()
    compiler=args.compiler.resolve() if args.compiler else None
    require(not out.exists() and out.parent.is_dir() and not out.is_relative_to(sdk) and not out.is_relative_to(BASE),
            'Choose a new folder outside the SDK and RC3')
    require(len(set(args.select))==len(args.select),'Duplicate tool')
    cases=[c for pair in zip(CASES,MIC_CASES,strict=True) for c in pair] if args.all else [tuple(t for t in TOOLS if t in args.select)]
    reference=args.mic_reference.resolve(strict=True) if args.mic_reference else None
    require(not reference or any(set(case)&{'mictriggers','morph'} for case in cases),'Reference without Mic or Morph')
    checked_sdk(sdk)
    if compiler:
        from tooling import toolchain
        toolchain.verify(compiler)
    import shutil
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        clients=None
        if args.all:
            from display.matrix import matrix
            clients=matrix(Path(tmp),compiler)
        snapshot=Path(tmp)/'profiles'
        snapshot.mkdir()
        if args.all or 'morph' in args.select:
            import morph_sdk
            morph_sdk.worker(sdk,snapshot,compiler,reference,None if args.all else cases[0])
        for case in cases:
            if 'morph' in case:
                continue
            label='-'.join(case) or 'base'
            stock=reference if 'mictriggers' in case else None
            with tempfile.TemporaryDirectory() as work, private_plan(sdk,Path(work),case,mic_reference=stock) as plan:
                receipt=record(plan)
                if clients and not case:
                    receipt['display_compile_only']=clients
                receipt['blackfin_rebuild']=compile_twice(plan,Path(work),compiler) if compiler else None
                paired=args.all and 'mictriggers' in case
                parent=snapshot/('-'.join(case[:-1]) or 'base')
                folder=parent/'with-mic' if paired else snapshot/label
                shutil.copytree(Path(work)/'owner',folder/'owner',dirs_exist_ok=False)
                if case:
                    art=folder/receipt['panels']['display']
                    art.parent.mkdir(parents=True)
                    shutil.copyfile(folder/'owner/platform/display/liminal.svg',art)
                    require(sha256(art.read_bytes()).hexdigest()==receipt['panels']['display_sha256'],
                            'Wrong shared screen output')
                if args.all:
                    path=folder/'with-morph/receipt.json'
                    partner=json.loads(path.read_bytes())
                    require(tuple(partner['selection'])==case+('morph',),'Wrong controller partner')
                    receipt['with_morph']=partner
                (folder/'receipt.json').write_text(json.dumps(receipt,sort_keys=True,indent=2)+'\n')
                if paired:
                    # Preserve the four existing artifact paths. Each carries both full receipts.
                    path=parent/'receipt.json'
                    original=json.loads(path.read_bytes())
                    require(tuple(original['selection'])==case[:-1],'Wrong paired receipt')
                    original['with_mic']=receipt
                    path.write_text(json.dumps(original,sort_keys=True,indent=2)+'\n')
                if compiler and paired:
                    print('Mic pair',label,receipt['blackfin_rebuild'],flush=True)
                if 'mictriggers' in case:
                    print('Mic inputs',label,source_stamp(receipt),flush=True)
                print('PASS',label,'module rebuilt' if compiler else 'source plan only',
                      '3 final sends,',len(receipt['spray']),'Spray calls',flush=True)
        checked_sdk(sdk)
        require(not out.exists(),'Output path appeared during the run')
        snapshot.rename(out)


if __name__=='__main__':
    try:
        main()
    except sp.CalledProcessError as error:
        detail=error.stderr or error.stdout
        if detail:
            if isinstance(detail,bytes):
                detail=detail.decode(errors='replace')
            print(detail[-3500:],file=sys.stderr,flush=True)
        raise
