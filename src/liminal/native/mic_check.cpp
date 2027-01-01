/// End-to-end test through the RC3 detector and the SDK packet codec.
/// Only board I/O, time and the interprocessor queue are simulated.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "MicPort.hpp"
#include "MicLink.hpp"
#include "MicWire.hpp"
extern "C" bool liminal_mic_work();
#include "PhysicalMic.hpp"
#include "SharedPage.hpp"
namespace mic=liminal::mic;
namespace mod=liminal::modular;
namespace wire=liminal::performance::micwire;
namespace linkup=liminal::performance::link;
namespace sdk=opxy_transport::telemetry;
namespace {
mod::Presenters owners{};
mod::SharedPage page{};
unsigned ms{},samples{},track{},project=1,revision=1,stored{},on{},off{},packets{};
unsigned char prefs[2][sizeof(field::Saved)]{};
bool held[8][128]{};
unsigned clockMs() {return ms;}
bool focus(unsigned& t,unsigned& m) { t=track; m=3; return true; }
sdk::Critical critical{nullptr,[](void*){return 0u;},[](void*,unsigned){}};
bool send(void*,const wire::Packet& p) {
    sdk::Header h{};
    assert(sdk::decode(p.bytes,p.size,h));
    const bool gui=h.command==wire::observations;
    assert(linkup::receive(gui,h,p.bytes,p.size,ms,critical));
    // Retransmission must never generate a second note.
    assert(linkup::receive(gui,h,p.bytes,p.size,ms,critical));
    ++packets;
    return true;
}
void draw() {
    mic::frame(project,revision,track,true,true,true);
    owners.present(&page,focus);
}
void tone(double hz,unsigned blocks) {
    for (unsigned b=0;b<blocks;++b) {
        opxy::i32 pcm[128]{};
        for (unsigned i=0;i<64;++i,++samples)
            pcm[i*2]=pcm[i*2+1]=opxy::i32(260000000*std::sin(6.283185307179586*hz*samples/44100.));
        ms=samples*10/441;
        liminal::input::block(pcm,samples,0);
        liminal::input::block(pcm,samples,0);
        if (liminal_mic_work()) linkup::audio(ms,critical,send,nullptr,clockMs);
        if (!(b%5)) draw();
    }
    draw();
}
void tap(unsigned key,bool shifted=false,bool shiftFirst=true) {
    const unsigned down[]{key,1,0,0}, up[]{key,0,0,0};
    assert(mic::key(down,true,shifted,track));
    assert(mic::key(down,true,shifted,track));
    assert(mic::key(up,true,shifted && !shiftFirst,track));
    draw();
}
}
namespace liminal::modular {
bool installPage(Panel id,FrameOwner handler) { return owners.install(id,handler); }
}
namespace liminal::mic {
bool current(unsigned p,unsigned gen) { return project==p && revision==gen; }
int lowest(unsigned) {return 53;}
bool settings(unsigned i,void* data,unsigned n,bool write) {
    assert(i<2 && n==sizeof(field::Saved));
    if (write) {++stored; std::memcpy(prefs[i],data,n);}
    else std::memcpy(data,prefs[i],n);
    return true;
}
bool available(void*,unsigned t,unsigned k) {return !held[t][k];}
void note(void*,unsigned t,unsigned k,unsigned v) {
    assert(t<8 && k<128 && v<128);
    assert(held[t][k]==!v);
    held[t][k]=v;
    if (v) ++on; else ++off;
}
bool move(unsigned t,unsigned before,unsigned after,unsigned v) {
    note(nullptr,t,before,0);
    note(nullptr,t,after,v);
    return true;
}
void takeover(unsigned t,unsigned k) { if (held[t][k]) note(nullptr,t,k,0); }
void reset() { std::memset(held,0,sizeof held); }
}
extern "C" unsigned liminal_panel_ms() {return ms;}
extern "C" void liminal_mic_panel_update() {linkup::panel(ms,critical,send,nullptr);}
int main() {
    draw();
    assert(!liminal_mic_work());
    const unsigned down[]={1,1},up[]={1,0};
    assert(!mic::key(down,true,false,0) && !mic::key(up,true,true,0));
    assert(!mic::key(down,false,true,0) && !mic::key(up,true,false,0));
    tap(1,true);
    assert(page.owner==mod::Panel::Mic && page.lines>0);
    const int between[]={-37,0};
    assert(!owners.present(nullptr,focus));
    assert(!mic::turn(0,0,between,false));
    assert(!owners.present(&page,[](unsigned&,unsigned&){return false;}));
    draw();
    assert(page.valid && page.owner==mod::Panel::Mic);
    assert(mic::turn(0,0,between,false));
    draw();
    tap(11);
    const int right[]={0,1},left[]={0,-1};
    assert(mic::turn(0,0,right,false)); draw(); tap(11);
    assert(mic::heldHum() && liminal_mic_work());
    tap(7); assert(page.owner==mod::Panel::Mic && page.lines);
    assert(mic::turn(0,1,right,false)); draw();
    assert(!mic::turn(0,31,right,false));
    tap(9); tap(1,true,false);
    assert(!page.valid && stored==1);
    tone(0,50); tone(261.625565,220); tone(0,140);
    assert(packets && held[1][60] && !held[0][60]);
    tone(329.627557,220); tone(0,140);
    assert(held[1][64] && !held[1][60] && !held[0][64]);
    mic::stop(); assert(!held[1][64] && on==off);
    tap(1,true); tap(7);
    assert(mic::turn(0,1,left,false)); draw();
    tap(1,true);
    track=2; draw();
    tone(0,70); tone(261.625565,240); tone(0,100);
    assert(held[2][60] && !held[1][60]);
    liminal::input::block(nullptr,0,0);
    tone(0,40); assert(on==off);
    tap(1,true);
    assert(mic::turn(track,0,right,false)); draw(); tap(11);
    assert(!mic::heldHum() && page.valid); // Hit
    ++revision; draw(); assert(!page.valid);
    tone(261.625565,210); assert(on==off);
    tap(1,true); ms+=360; draw(); assert(!page.valid);
    std::puts("PASS Mic Shift+Tempo, retained frame, Hum Hold C to E, fixed/follow, loss, stop, Hit, project reset");
}
