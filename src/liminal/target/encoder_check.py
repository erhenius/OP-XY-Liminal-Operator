"""Run the actual staged encoder entry prefixes with instrument and stock spies."""
import subprocess as sp
from stage import PLAYER,SYNTH,SAMPLE,TRACK,turn_router
from bindings import require


def check(plan,work):
    if not plan.chosen:
        return
    root=plan.sources.root
    track=(root/TRACK).read_text()
    router=turn_router(plan.chosen)
    require(track.count(router)==1,'Shared encoder route missing')
    calls=['#include <cassert>', '''
// Model Blackfin's distinct overloads for unsigned vs SDK u32 here.
namespace opxy { using i32=int; using u32=unsigned long; }
using namespace opxy;
static unsigned selected=2, offers=0, fallback=0;
static bool shifted, claim, routed;
static const int eventWords[]={0,-2};
static bool shift_held(){return shifted;}
static unsigned selected_track(){return selected;}
static bool receive(unsigned t,unsigned k,const int* e,bool shift){
    ++offers;
    assert(t==2 && (k%4)==1 && shift==shifted && e==eventWords && e[1]==-2);
    return claim;
}
''',router]
    for client in ('mic','panel'):
        if 'namespace liminal::'+client+' { bool turn(' in router:
            # When both are present the note menu claims after a mic decline.
            body='return receive(t,k,e,s);'
            if client=='mic' and len(plan.chosen)>1:
                body='if (!(routed && claim)) return false; return receive(t,k,e,s);'
            calls.append('namespace liminal::'+client+' { bool turn(u32 t,u32 k,const int* e,bool s){'+body+'} }')

    def prefix(unit,begin,end):
        src=(root/unit).read_text()
        start=src.index(begin)
        part=src[start:src.index(end,start)]
        require(part.count('::liminal::panel::offerTurn(')==1,'Wrong encoder dispatch '+unit)
        return part+'    ++fallback; return 0;\n}\n'

    if 'mictriggers' in plan.chosen:
        for unit in ('MicPort.hpp','Mic.cpp'):
            text=(work/'owner/platform/mic'/unit).read_text()
            line,=[l for l in text.splitlines() if l.startswith('bool turn(')]
            signature=line.split(')')[0]+');'
            calls.append('namespace liminal::mic { '+signature+' }')
            calls.append('static_assert(__is_same(decltype(&liminal::mic::turn),'
                         'bool(*)(u32,u32,const i32*,bool)));')
    calls.append(prefix(PLAYER,'u32 sdk_player_turn(u32 index, const opxy::i32* event) {',
                        '    const Player* p = player_owned('))
    if plan.morph:
        calls.append(prefix(TRACK,'bool panelTurn(u32 track, u32 index, const i32* values, bool physical) {',
                            '    return panel.turn('))
        require('sdk_instrument_input.turn(track, index,' in (root/SYNTH).read_text() and
                'sdk_instrument_input.sampleTurn(track, encoder,' in (root/SAMPLE).read_text(),
                'SDK raw encoder registration missing')
        invocations=['panelTurn(2,9,eventWords,false)','panelTurn(2,1,eventWords,true)']
    else:
        calls.append('''template<class T> T* at(unsigned){return eventWords;}
static bool replaying;
static constexpr unsigned kSelectedTrack=0;
static unsigned byte(unsigned){return selected;}
#define OPXY_STOCK(x) 0
template<class T> T* stock(unsigned){return nullptr;}
''')
        calls.append(prefix(SYNTH,'u32 sdk_synth_turn(u32 project, u32 track, u32 index, u32 event) {',
                            '    Track* t;'))
        calls.append(prefix(SAMPLE,'u32 sdk_sample_page_turn(u32 object, u32 encoder, const u32* event) {',
                            '    const u32 id = track'))
        invocations=['sdk_synth_turn(0,2,9,1)','sdk_sample_page_turn(0,1,reinterpret_cast<const u32*>(eventWords))']
    invocations+=['sdk_player_turn(1,eventWords)','sdk_player_turn(5,eventWords)']
    calls.append('''int main(){
    const int zero[]={0,0};
    assert(!liminal::panel::offerTurn(2,1,nullptr,false));
    assert(!liminal::panel::offerTurn(2,1,zero,false));
    assert(!liminal::panel::offerTurn(8,1,eventWords,false));
    assert(!liminal::panel::offerTurn(2,31,eventWords,false));
    assert(offers==0);
    for (int i=0;i<8;++i) {
        routed=i&1; shifted=i&2; claim=i&4;''')
    for call in invocations:
        calls.append('        fallback=offers=0; assert(bool('+call+')==claim);'
                     ' assert(offers==1 && fallback==unsigned(!claim));')
    calls.append('    }\n}')
    source=work/'encoder-check.cpp'
    source.write_text('\n'.join(calls))
    exe=work/'encoder-check'
    sp.run(['g++','-std=c++17','-Wall','-Werror','-O1',source,'-o',exe],check=True)
    sp.run([exe],check=True)
    print('PASS raw encoder routing',plan.chosen,'Morph' if plan.morph else 'standalone',flush=True)
