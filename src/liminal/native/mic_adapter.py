"""Generate one independent RC3 mic client. No Morph, AUX track, or Print menu dependencies."""
import json
from pathlib import Path
import shutil
import difflib
import hashlib
import subprocess
from profiles import MIC
from bindings import require

HERE=Path(__file__).resolve().parent
TELEMETRY='sdk/platform/opxy-1.2.1/telemetry/TelemetryNative.cpp'
N_UNITS=10
LOADER='sdk/platform/opxy-1.2.1/loadable/LoadEntries.hpp'

def platform(once,src,chosen):
    lines=(MIC/'controller.diff').read_text().splitlines()
    symbols=[]
    for name in ('loading','generation','projectPtr','playing','fileOpen','fileRead','fileWrite','fileClose'):
        decl,=[line[1:] for line in lines if line.startswith('+OPXY_STOCK_AT('+name+',')]
        symbols.append(decl)
    text=once((HERE/'MicPlatform.inc').read_text(),'@MIC_SETTINGS@','\n'.join(symbols))
    text=once(text,'@MIC_PORT@',(HERE/'MicPort.hpp').read_text().replace('#pragma once',''))
    text+='\n'+provider(once)+'\n'
    text+='\n#define LO_HOCKET '+str(int('hocket' in chosen))+'\n'
    text+=(HERE/'MicDelivery.inc').read_text()+'\n#undef LO_HOCKET\n'
    src=once(src,'/// @brief Publish the active editing context',text+'\n/// @brief Publish the active editing context')
    for before,after in (
        ('    liminal::port::tick(0,false,true);','    liminal::port::tick(0,false,true);\n    liminal::mic::update();'),
        ('    liminal::port::tick(0,true,false);','    liminal::mic::stop();\n    liminal::port::tick(0,true,false);'),
        ('void sdk_extensions_key(const u32* event) {','void sdk_extensions_key(const u32* event) {\n'
         '    if (liminal::mic::key(event,byte(kInputEnabled) && word(kScreen)==0,shift_held(),byte(kSelectedTrack))) return;'),
        ('    const u32 route = sdk_control_key_offer(track, note, 1, event);',
         '    if (a7==1 && !event && liminal::mic::piano(track,note,velocity)) return;\n'
         '    const u32 route = sdk_control_key_offer(track, note, 1, event);'),
        ('    const u32 route = sdk_control_key_offer(track, note, 0, event);',
         '    if (a3==1 && !event && liminal::mic::piano(track,note,0)) return;\n'
         '    const u32 route = sdk_control_key_offer(track, note, 0, event);')):
        src=once(src,before,after)
    return src

def adapt(once,root):
    file=root/'Performance.hpp'
    text=once(file.read_text(),'#include "../liminal_notes/FinalService.hpp"','#include <opxy/core/Types.hpp>')
    text=once(text,'void drawPrint(field::Grey& g);','')
    text=once(text,'{ drawPrint(canvas); return; }','return;')
    text=once(text,'tempoDown_=false, ','')
    # The shared page calls the instance directly. The old Tempo adapter needed
    # a static instance pointer in two units. GCC 8 Blackfin cannot merge those.
    text=once(text,'    static inline Controller* bound_{};','')
    text=once(text,'    static bool toggle(u32 track) {','    bool toggle(u32 track) {')
    text=once(text,'if (!bound_ || track>=8)','if (track>=8)')
    text=once(text,'auto& s=*bound_;','auto& s=*this;')
    a=text.index('    [[nodiscard]] bool attach(TempoPanel stock)')
    text=text[:a]+'''    bool attach() {
        return keyboard_.note!=nullptr;
    }
    bool open(u32 track) { return toggle(track); }
'''+text[text.index('    bool visible() const',a):]
    a=text.index('        if (code==1) {')
    text=text[:a]+'        (void)eligible;\n'+text[text.index('        if (code>=6',a):]
    text=once(text,'        if (tempoKey(e,eligible)) return true;\n','')
    text=once(text,'{ tempoTurn(knob,e); return; }','return;')
    file.write_text(once(text,'Keyboard output,TempoPanel stock','Keyboard output'))
    file=root/'Instance.cpp'
    text=once(file.read_text(),'Keyboard output,TempoPanel stock','Keyboard output')
    a=text.index(' || !stock.forward')
    text=text[:a]+text[text.index(') return nullptr;',a):]
    file.write_text(once(text,'service->attach(stock)','service->attach()'))
    file=root/'Front.hpp'
    file.write_text(once(once(file.read_text(),'Keyboard keyboard,TempoPanel input,','Keyboard keyboard,'),
                         'attach(keyboard,input)','attach(keyboard)'))

def mic_tick(once,root,sdk,pin):
    # Only the Mic selection adds a resident consumer. Preserve the stock
    # machine and tape checks and skip telemetry work while Mic is disarmed.
    path=sdk/LOADER
    before=path.read_bytes()
    require(before==subprocess.check_output(['git','-C',str(sdk),'show',pin+':'+LOADER]),
            'Loader tick baseline changed')
    source=before.decode()
    updated=once(source,'void sdkLoaderTick()\n{',
                 'extern "C" bool liminal_mic_work();\nvoid sdkLoaderTick()\n{')
    updated=once(updated,'if (sdk_audio_owner_count || sdkTapeNumber()) {',
                 'if (sdk_audio_owner_count || sdkTapeNumber() || liminal_mic_work()) {')
    diff=difflib.unified_diff(source.splitlines(True),updated.splitlines(True),
                              fromfile='a/'+LOADER,tofile='b/'+LOADER,n=0)
    (root/'mic-tick.diff').write_text(''.join(diff))
    header=root/'MicExchange.hpp'
    text=once(header.read_text(),'    bool full;', '    volatile bool full;')
    header.write_text(once(text,'    bool audio(MicAudio& dsp,','    bool audioWork() const;\n    bool audio(MicAudio& dsp,'))
    impl=root/'MicExchange.cpp'
    impl.write_text(impl.read_text()+'''
namespace liminal::performance {
// A late interrupt can defer processing to the next tick. The existing
// guarded pop still owns the packet. Only the audio service creates dsp_.
bool MicExchange::audioWork() const {
    return audio_.full || (dsp_ && dsp_->active());
}
}
extern "C" bool liminal_mic_work() {
    return liminal::performance::micExchange.audioWork();
}
''')
    return dict(file='mic-tick.diff',baseline={LOADER:hashlib.sha256(before).hexdigest()})


def stage(once,owner,source,pin,notes,sdk):
    root=owner/'platform/mic'
    root.mkdir()
    doc=json.loads((MIC/'platform-extension.json').read_text())
    doc.update(id='lo_mic',sdk=dict(version='2.0.0',commit=pin),
               requires=['lo_delivery','lo_display']+(['lo_final_notes'] if notes else []))
    units=doc['units']
    require(units.pop()=={'source':'NativePanel.cpp','role':'gui'},'Unexpected RC3 controller')
    units.extend([dict(source='Input.cpp',role='audio'),dict(source='Mic.cpp',role='gui')])
    require(len(units)==N_UNITS,'Unexpected mic units')
    doc['patches']=[p for p in doc['patches'] if p['file']=='transport.diff']
    require(len(doc['patches'])==1 and not doc['hooks'],'Wrong mic service contract')
    for name in ('SharedPage.hpp Selection.hpp panel.svg.fragment menu.hpp music.hpp MicPage.hpp Route.hpp '
                 'Grey.hpp Eyes.hpp FieldRows.hpp menu.cpp music.cpp').split():
        shutil.copyfile(source/name,root/name)
    shutil.copytree(source/'core',root/'core')
    for name in ('transport.diff MicAudio.cpp MicAudio.hpp MicWire.hpp MicController.hpp MicController.cpp '
                 'MicInput.hpp MicProtocol.hpp MicLink.hpp MicExchange.cpp MicExchange.hpp Instance.cpp '
                 'Performance.hpp Front.hpp').split():
        shutil.copyfile(MIC/name,root/name)
    for name in ('MicPort.hpp','Mic.cpp'):
        shutil.copyfile(HERE/name,root/name)
    adapt(once,root)
    doc['patches'].append(mic_tick(once,root,sdk,pin))
    # The source-only SDK plan has no OS or live input. Keep the RC3 observer's
    # actual listener registry and use a typed stereo block boundary for tests.
    provider=MIC.parent/'liminal_mic'
    header='opxy/experimental/liminal_mic/PhysicalMic.hpp'
    declaration=(provider/'include'/header).read_text()
    (root/'PhysicalMic.hpp').write_text(declaration+'''
namespace liminal::input {
void block(const opxy::i32* pairs,opxy::u32 low,opxy::u32 high);
}
''')
    text=(provider/'aux_lfo_element.cpp').read_text()
    text=text[:text.index('#include "element_stock.hpp"')]
    text=once(text,'<'+header+'>','"PhysicalMic.hpp"')
    (root/'Input.cpp').write_text(text+'''
namespace liminal::input {
void block(const i32* pairs,u32 low,u32 high) {
    struct Stamp { u32 low,high; };
    observe(pairs,[=](){return Stamp{low,high};});
}
}
''')
    file=root/'MicInput.hpp'
    file.write_text(once(file.read_text(),'<'+header+'>','"PhysicalMic.hpp"'))
    (root/'platform-extension.json').write_text(json.dumps(doc,indent=2)+'\n')

def hocket(once,root):
    file=root/'Native.cpp'
    src='namespace liminal::mic { bool injecting(); }\n'+file.read_text()
    src=once(src,'static void listen(u32 track,u32 key) {',
             'static void listen(u32 track,u32 key) {\n    if (liminal::mic::injecting()) return;')
    file.write_text(src+'\n'+(HERE/'MicRoutes.inc').read_text())
    file=root/'NoteSession.hpp'
    file.write_text(once(file.read_text(),'    const note::Feed& view() const',
                         '    note::Feed& view() { return feed_; }\n    const note::Feed& view() const'))

def provider(once):
    """Reuse the locked RC3 input implementation in an SDK platform unit.
    Only the SDK may register its two original callbacks with authenticated stock.
    The private module-only link simply checks that the provider is available.
    """
    folder=MIC.parent/'liminal_mic'
    raw=(folder/'aux_lfo_element.cpp').read_text()
    tail=raw[raw.index('#include "element_stock.hpp"'):]
    header=(folder/'element_stock.hpp').read_text()
    header=header[header.index('extern "C"'):]
    header=(folder/'element.hpp').read_text().replace('#pragma once','')+'\n'+header
    refs=(MIC/'controller.diff').read_text().splitlines()
    symbols=[]
    for name in ('micLane','observeInput'):
        decl,=[line[1:] for line in refs if line.startswith('+OPXY_STOCK_AT('+name+',')]
        symbols.append(decl)
    header+='\nnamespace opxy::platform::r31 {\n'+'\n'.join(symbols)+'\n}\n'
    header+='namespace liminal::input { void block(const opxy::i32*,opxy::u32,opxy::u32); }\n'
    tail=once(tail,'#include "element_stock.hpp"',header)
    return once(tail,'''    if (source == 14)
        liminal::input::observe(internal ? pairs : nullptr, capture_stamp);''',
                '''    if (source == 14) {
        const auto stamp=internal ? capture_stamp() : aux_lfo::CaptureStamp{};
        liminal::input::block(internal ? pairs : nullptr,stamp.low,stamp.high);
    }''')

def mic_names():
    doc=json.loads((MIC.parent/'liminal_mic/platform-extension.json').read_text())
    pair=doc['hooks']
    names=tuple(h['to'] for h in pair)
    require(names==('aux_lfo_mic_input_lane','aux_lfo_observe_mic') and
            all(h['kind']=='call' for h in pair),'Unexpected RC3 input contract')
    return names

def input_profile(profile,stock=None):
    """Use only the two locked RC3 callbacks, through the SDK's own validator.
    This is metadata for a module plan. Never modify the reference or emit firmware.
    """
    return checked_inputs(profile,stock,MIC.parent/'liminal_mic',mic_names())


def checked_inputs(profile,stock,provider,names):
    from tooling import local_platform,full_memory
    import tempfile
    item=local_platform.parse(provider)
    require(tuple(h['to'] for h in item.redirects)==names and not item.symbols,'Wrong input provider')
    require(not any(p.get('symbol') in names for p in profile['patches']),'Duplicate input owner')
    spans=[(int(p['address'],16),p['length']) for p in profile['patches']]
    spans+=[(int(row['at'],16),4) for row in item.redirects]
    for place in (lambda x:x,full_memory.place_for(full_memory.full_profile(profile))):
        intervals=sorted((place(a),place(a)+length) for a,length in spans)
        require(all(a[1]<=b[0] for a,b in zip(intervals,intervals[1:])),'Performance provider overlap')
    if stock is None:
        return profile,()
    # The SDK authenticates the original first. Only the SDK may translate the result.
    with tempfile.TemporaryDirectory() as tmp:
        check=local_platform.Stage(Path(tmp),{},[item],stock)
        validated=check.profile(profile)
        check.verify()
    require(len(validated['patches'])==len(spans),'Incomplete input validation')
    return validated,names


def review_input(plan):
    """The live-profile declaration and compiler-facing caller list must agree."""
    from bindings import selected
    chosen='mictriggers' in plan.chosen
    names=mic_names()
    if chosen:
        require({'telemetry','audio_tick'}<=plan.services,'Expected the ordinary SDK transport')
    require(plan.input_pair==() or (chosen and plan.input_pair==names),'Wrong Mic selection')
    expected=[(name,None,True) for name in plan.input_pair]
    for calls in (plan.callers,selected(plan.profile,plan.services)):
        require([row for row in calls if row[0] in names]==expected,'Wrong microphone caller set')
    if not chosen:
        return None
    return dict(provider='liminal_mic',callbacks=names,authenticated=bool(plan.input_pair),
                registered=bool(plan.input_pair),hardware_tested=False)
