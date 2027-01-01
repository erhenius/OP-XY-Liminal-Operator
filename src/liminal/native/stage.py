"""Generate a development-only local SDK source prototype. No firmware or address edits."""
from pathlib import Path
import difflib
import hashlib
import json
import shutil
import sys

HERE=Path(__file__).resolve().parent
RESIDENT=HERE.parent/'resident'
sys.path.insert(0,str(HERE.parent))
from display.stage_display import ORDER,order_patch,platform
from profiles import assemble,check_sources,NOTES
from bindings import require
import print_adapter
import mic_adapter
import morph_adapter
PIN='e0a8538f386a5bcb6ecff92a0722e5bdf773e329'
ADAPTER='sdk/platform/opxy-1.2.1/extension/ExtensionStock.cpp'
PROJECT='sdk/platform/opxy-1.2.1/track/TrackControlProject.cpp'
HASH='c39ede0fca39554e4b233d8eb5eef638167a55d7a4aaf081e9382503086df77a'


def once(s,old,new):
    if s.count(old)!=1:
        raise ValueError('Staging adapter changed near '+old)
    return s.replace(old,new)


def adapter(sdk,audio_source=None,chosen=(),morph=False):
    # This unit already owns the SDK clock, stock symbols and delivery ABI.
    src=(sdk/ADAPTER).read_bytes()
    if hashlib.sha256(src).hexdigest()!=(morph_adapter.EXT if morph else HASH):
        raise ValueError('ExtensionStock baseline changed')
    original=src.decode()
    context=(RESIDENT/'include/opxy/experimental/lo_delivery/Context.hpp').read_text()
    registry=(RESIDENT/'Registry.hpp').read_text().replace('#pragma once','').replace(
        '#include "Entries.hpp"',(RESIDENT/'Entries.hpp').read_text().replace('#pragma once',''))
    registry+='\n'+(RESIDENT/'Registry.inc').read_text()
    board=(RESIDENT/'Board.inc').read_text()
    if 'printplayer' in chosen:
        board=print_adapter.platform(once,board)
    dst=once(original,'extern "C" {',context+'\n'+(RESIDENT/'Port.hpp').read_text()+
             '\n'+registry+'\n'+board+'\nextern "C" {')
    dst=once(dst,'void sdk_extensions_controller_update(u32 controller, u32 elapsed) {',
             'void sdk_extensions_controller_update(u32 controller, u32 elapsed) {\n'
             '    liminal::port::tick(0,false,true);')
    dst=once(dst,'    extensions_recording_tick(delta);',
             '    liminal::port::tick(delta,false,false);\n    extensions_recording_tick(delta);')
    dst=once(dst,'    // Observe Stop even', '    liminal::port::tick(0,true,false);\n    // Observe Stop even')
    dst=once(dst,'    const LiveNoteOn previous = live_note_on;',
             '    const u32 origin=liminal::port::begin(track,note,a7,event);\n    const LiveNoteOn previous = live_note_on;')
    dst=once(dst,'    live_note_on = previous;', '    live_note_on = previous;\n    liminal::port::end(origin);')
    if set(chosen)&{'hocket','printplayer'}:
        gui=(HERE/'GuiAdapter.inc').read_text()
        if 'hocket' in chosen:
            gui='#define LIMINAL_PLAYER_TAP 1\n'+gui+'\n#undef LIMINAL_PLAYER_TAP\n'
        if morph and 'hocket' in chosen:
            gui='namespace liminal { opxy::u32 visibleControllerTrack(opxy::u32); }\n'+gui
            gui=once(gui,'    const u32 hudTrack=0;',
                    '    const u32 hudTrack=key==9 && event[1] ? liminal::visibleControllerTrack(228) : 0;')
        dst=once(dst,'/// @brief Publish the active editing context',gui+'\n/// @brief Publish the active editing context')
        dst=once(dst,'    liminal::port::tick(0,false,true);',
                 '    liminal::port::tick(0,false,true);\n    liminalGuiFrame();')
        key='    if (sdk_instrument_input.key && sdk_instrument_input.key(event[0], event[1] != 0, true))' if morph else '    if (sdk_control_record_key(event)'
        dst=once(dst,key,'    if (liminalGuiKey(event,forward_control)) return;\n'+key)
    if 'mictriggers' in chosen:
        dst=mic_adapter.platform(once,dst,chosen)
    if audio_source is not None:
        dst+='\n'+audio_source
    return ''.join(difflib.unified_diff(original.splitlines(True),dst.splitlines(True),
                   fromfile='a/'+ADAPTER,tofile='b/'+ADAPTER,n=0))


TRACK='sdk/platform/opxy-1.2.1/track/TrackControl.cpp'
TRACK_HASH='cad1315d702fa7d7108780d97d901c6e5f70deacc1bfee97c7ad724328e08329'


PLAYER='sdk/platform/opxy-1.2.1/player/Players.cpp'
SYNTH='sdk/platform/opxy-1.2.1/synth/SynthControls.cpp'
SAMPLE='sdk/platform/opxy-1.2.1/drum/DrumControlsStock.cpp'
TURN_DECL='namespace liminal::panel { bool offerTurn(opxy::u32,opxy::u32,const opxy::i32*,bool); }'


def input_units(morph):
    # Morph already unifies synth and sample motion in panelTurn.
    return (PLAYER,) if morph else (PLAYER,SYNTH,SAMPLE)


def turn_router(chosen):
    clients=[]
    if 'mictriggers' in chosen:
        clients.append('mic')
    if set(chosen)&{'hocket','printplayer'}:
        clients.append('panel')
    declarations=''.join('namespace liminal::'+c+' { bool turn(opxy::u32,opxy::u32,const opxy::i32*,bool); }\n'
                         for c in clients)
    offers=' ||\n           '.join('::liminal::'+c+'::turn(t,k,e,shift)' for c in clients)
    return declarations+'''namespace liminal::panel {
bool offerTurn(opxy::u32 t,opxy::u32 k,const opxy::i32* e,bool shift) {
    if (!e || t>=8 || (k>=24 && (k<32 || k>=36)) || !(e[0] || e[1])) return false;
    return '''+offers+''';
}
}
'''


def input_patch(sdk,root,unit):
    # Use existing SDK callbacks only. A decline continues stock processing unchanged.
    source=(sdk/unit).read_text()
    if unit==PLAYER:
        anchor='u32 sdk_player_turn(u32 index, const opxy::i32* event) {\n    if (index >= 8 || !event) return 0;'
        args='selected_track(),index,event'
    elif unit==SYNTH:
        anchor='u32 sdk_synth_turn(u32 project, u32 track, u32 index, u32 event) {'
        args='track,index,event ? at<const opxy::i32>(event) : nullptr'
    else:
        anchor=('u32 sdk_sample_page_turn(u32 object, u32 encoder, const u32* event) {\n'
                '    if (replaying) return stock<u32()>(OPXY_STOCK(8d5b7c28))();\n'
                '    const u32 track = byte(kSelectedTrack);')
        args='track,encoder,reinterpret_cast<const opxy::i32*>(event)'
    updated=once(source,anchor,TURN_DECL+'\n'+anchor+'\n'
                 '    if (::liminal::panel::offerTurn('+args+',shift_held())) return 1;')
    return morph_adapter.patch(root,Path(unit).stem+'.diff',unit,source,updated,
                               hashlib.sha256((sdk/unit).read_bytes()).hexdigest())


def add_display(sdk,source,owner,chosen,*,resident=False,morph=False):
    """The display service has no project, controller or delivery dependency."""
    root=owner/'platform/display'
    root.mkdir(parents=True)
    for name in ('SharedPage.hpp','Selection.hpp','liminal.svg','DisplayIds.inc'):
        shutil.copyfile(source/name,root/name)
    doc=dict(schema=1,id='lo_display',profile='opxy-1.2.1',sdk=dict(version='2.0.0',commit=PIN),
             status='prototype',requires=[],units=[])
    original=(sdk/ADAPTER).read_bytes()
    require(hashlib.sha256(original).hexdigest()==(morph_adapter.EXT if morph else HASH),'ExtensionStock baseline changed')
    flags=[line for line in original.decode().splitlines() if line.startswith('const u32 kInputEnabled = ')]
    require(len(flags)==1,'Expected one SDK input guard')
    raw=(sdk/TRACK).read_bytes()
    require(hashlib.sha256(raw).hexdigest()==(morph_adapter.TRACK if morph else TRACK_HASH),'TrackControl baseline changed')
    source=raw.decode()
    # A mapped synth slot need not equal its physical encoder. Handle each
    # gesture once, before machine lookup or slot remapping.
    updated=source
    if resident and chosen:
        anchor='#include "TrackControl.hpp"'
        updated=once(source,anchor,anchor+'\n'+turn_router(chosen))
        if morph:
            signature='bool panelTurn(u32 track, u32 index, const i32* values, bool physical) {'
            updated=once(updated,signature,signature+'\n'
                         '    if (::liminal::panel::offerTurn(track,index,values,shift_held())) return true;')
            require('sdk_instrument_input = {panelKey, panelTurn};' in updated,
                    'Missing Morph raw turn registration')
    updated+=once(platform(root),'@INPUT@',flags[0])
    if morph:
        updated=once(updated,'word(kInstrumentPageWord)','word(kInstrumentPage)')
    diff=difflib.unified_diff(source.splitlines(True),updated.splitlines(True),
                              fromfile='a/'+TRACK,tofile='b/'+TRACK,n=0)
    (root/'turns.diff').write_text(''.join(diff))
    doc['patches']=[dict(file='turns.diff',baseline={TRACK:morph_adapter.TRACK if morph else TRACK_HASH}),
                    (morph_adapter.order_patch if morph else order_patch)(sdk,root,once)]
    if resident and chosen:
        for unit in input_units(morph):
            doc['patches'].append(input_patch(sdk,root,unit))
    (root/'platform-extension.json').write_text(json.dumps(doc,indent=2)+'\n')


def add_tools(sdk,work,owner,chosen,morph=False):
    check_sources()
    source=work/'inputs'
    assemble(chosen,source)
    add_display(sdk,source,owner,chosen,resident=True,morph=morph)
    notes=bool(set(chosen)&{'hocket','printplayer'})
    if 'mictriggers' in chosen:
        mic_adapter.stage(once,owner,source,PIN,notes,sdk)
    if not notes:
        return
    root=owner/'platform/notes'
    root.mkdir(parents=True)
    records=owner/'platform/records'
    shutil.copytree(HERE.parent/'service/platform/records',records)
    # The first project load/clear must have a registered owner before the reader selects a key.
    # This prototype links both services in the same resident collection.
    code=records/'Records.cpp'
    code.write_text(once('namespace liminal::port { void prepare(); }\n'+code.read_text(),
                         'void leave() {','void leave() {\n    liminal::port::prepare();'))
    shutil.copyfile(HERE.parent/'display/Endpoint.inc',root/'Endpoint.inc')
    names='SharedPage.hpp panel.svg.fragment Tools.hpp Selection.hpp NoteSession.hpp Storage.hpp NoteRoutes.hpp NoteRecord.hpp FreeClock.hpp'
    if 'hocket' in chosen:
        names+=' HocketPanel.hpp NoteArtwork.hpp HocketAxis.hpp HocketView.hpp HocketRoutes.hpp Phrases.hpp PostPlayer.hpp NoteRouter.hpp SpraySend.hpp SprayState.hpp'
        shutil.copyfile(NOTES/'SprayLevel.hpp',root/'SprayLevel.hpp')
    if 'printplayer' in chosen:
        names+=' FinalCapture.hpp pp_engine.hpp SessionWriter.hpp pp_writer.hpp note_container.hpp'
        names+=' PrintPanel.hpp Grey.hpp PrintBody.inc PrintChart.inc'
        shutil.copyfile(HERE/'Print.hpp',root/'Print.hpp')
    for name in names.split():
        shutil.copyfile(source/name,root/name)
    if 'printplayer' in chosen:
        shutil.copyfile(HERE/'PrintPort.hpp',root/'PrintPort.hpp')
        print_adapter.checked_writer(once,root)
    shutil.copytree(source/'routing',root/'routing')
    clock=root/'routing/Sequencer.hpp'
    clock.write_text(once(clock.read_text(),'"FreeClock.hpp"','"../FreeClock.hpp"'))
    for name in ('Native.hpp','Native.cpp','Surface.hpp','Gui.hpp','GuiBridge.inc'):
        shutil.copyfile(HERE/name,root/name)
    if {'mictriggers','hocket'}<=set(chosen):
        mic_adapter.hocket(once,root)
    client=(HERE.parent/'service/Client.hpp').read_text()
    # Use an exact local copy of the owner's declaration, with no extra include path.
    shutil.copyfile(records/'Records.hpp',root/'Records.hpp')
    (root/'Client.hpp').write_text(once(client,'"platform/records/Records.hpp"','"Records.hpp"'))
    doc=dict(schema=1,id='lo_final_notes',profile='opxy-1.2.1',sdk=dict(version='2.0.0',commit=PIN),
             status='prototype',requires=['lo_delivery','project_records','lo_display'],
             units=[dict(source='Native.cpp',role='sequencer')])
    (root/'platform-extension.json').write_text(json.dumps(doc,indent=2)+'\n')


def prepare(sdk,work,chosen,*,audio_source=None,morph=False):
    if len(set(chosen))!=len(chosen) or not set(chosen)<={'hocket','printplayer','mictriggers'}:
        raise ValueError('Choose each known tool at most once')
    require(audio_source is None or 'hocket' in chosen,'Unexpected audio provider')
    owner=work/'owner'
    delivery=owner/'platform/delivery'
    delivery.mkdir(parents=True)
    for name in ('Delivery.cpp','Port.hpp','Entries.hpp','Registry.hpp','platform-extension.json'):
        shutil.copyfile(RESIDENT/name,delivery/name)
    shutil.copytree(RESIDENT/'include',delivery/'include')
    (delivery/'adapter.diff').write_text(adapter(sdk,audio_source,chosen,morph))
    if morph:
        doc=delivery/'platform-extension.json'
        doc.write_text(once(doc.read_text(),HASH,morph_adapter.EXT))
    folders=['platform/delivery']
    notes=bool(set(chosen)&{'hocket','printplayer'})
    mic='mictriggers' in chosen
    if chosen:
        add_tools(sdk,work,owner,chosen,morph)
        folders+=(['platform/records','platform/display','platform/notes'] if notes else ['platform/display'])
        if mic:
            folders.append('platform/mic')
    if morph:
        morph_adapter.add_records(sdk,owner,once,notes)
        if not notes:
            folders.insert(1,'platform/records')
    (owner/'extension.json').write_text(json.dumps(dict(id='lo_notes',sdk='^2.0',name='Note service',
        description='Resident final note delivery',claims=[],actions=[],
        platformExtensions=folders),indent=2)+'\n')
    (owner/'extension.cpp').write_text('#include <opxy/extension.hpp>\nnamespace opxy::extensions::lo_notes { constexpr Hooks hooks{}; }\n')
    tests=owner/'tests'
    tests.mkdir()
    check=once((RESIDENT/'check.cpp').read_text(),'#include "Entries.hpp"',
               '#include "platform/delivery/Delivery.cpp"')
    (tests/'delivery.cpp').write_text(once(check,'#include "Port.hpp"',''))
    from tooling import local_platform
    owners,items=local_platform.prepare([{'extension':str(owner)}])
    staged=local_platform.Stage(work/'stage',owners,items,None)
    patches=[ADAPTER]+([PROJECT] if notes or morph else [])+([TRACK,ORDER] if chosen else [])
    if chosen:
        patches.extend(input_units(morph))
    names=['lo_delivery']+(['project_records'] if notes or morph else [])+(['lo_display'] if chosen else [])
    if notes:
        names.append('lo_final_notes')
    if mic:
        names.append('lo_mic')
        patches.extend((mic_adapter.TELEMETRY,mic_adapter.LOADER))
    require(list(staged.patched)==patches,'Unexpected SDK source changes '+str(list(staged.patched)))
    require([i.name for i in items]==names,'Wrong service order')
    require(all(not i.redirects for i in items),'The source prototype must not add target redirects')
    staged.verify()
    return staged
