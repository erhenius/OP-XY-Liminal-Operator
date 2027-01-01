// Service client tests. No panel, controller, transport implementation or private SDK header.
#include "NoteSession.hpp"
#include "routing/Sequencer.hpp"
#if LO_HOCKET
#include "SprayState.hpp"
#endif
#include <cassert>
#include <cstdio>
using namespace liminal::modular;
using namespace liminal::routing;
static_assert(!LO_MORPH && !LO_MIC && (LO_HOCKET || LO_PRINT));

struct Terminal {
    u32 attempts{}, on[8]{}, off[8]{}, lastKey{};
    bool refuse{};
    void (*nested)(){};
    bool sendOn(u32 t,u32 k,u32 v) {
        assert(t<8 && k<128 && v && v<128);
        ++attempts;
        if (nested) nested();
        if (refuse) return false;
        lastKey=k; ++on[t]; return true;
    }
    void sendOff(u32 t,u32 k) {
        assert(t<8 && k<128 && off[t]<on[t]);
        if (nested) nested();
        ++off[t];
    }
    void balanced() const { for (u32 t=0;t<8;++t) assert(on[t]==off[t]); }
};
static Terminal out;
static Storage store;
static Notes<Terminal> session(out);
static Endpoint endpoint;
static Sequencer seq(endpoint,session);
static Snapshot now{1,0,1200,0,true,0};
static u8 slots[8]{};
static constexpr Gate attack{0,55,104,Source::Player,0xdeadbe00,31,9};
static constexpr Gate release{0,55,0,Source::Player,0,0,0,78};

static void seed(u8 delay=0) {
    seq.disconnect();
    out.balanced();
    out={};
    slots[1]=0;
    assert(store.load(Storage::Kind::New,nullptr,0));
    note::Routes routes{};
    routes.row[0]={note::Note,0,{2,0},{delay,0}};
    routes.row[2]={note::Note,0,{2,0},{0,0}};
    PrintedPatterns marks{};
    marks.set(1,1,true);
    assert(store.publish(store.epoch(),&routes,&marks));
}
#if LO_PRINT
static const auto& lane(u32 n) { auto& h=session.take(); return h.banks[h.writing].lanes[n]; }
#endif
static void ownerAndCapture() {
    seed();
    assert(seq.receive(now,attack)==Decision::Ignored);
    assert(!seq.start(store,slots,now,8));
    assert(seq.start(store,slots,now));
    static Notes<Terminal> other(out);
    Sequencer duplicate(endpoint,other);
    assert(!duplicate.start(store,slots,now) && !other.attached());
    assert(!duplicate.advance(now) && !duplicate.clear(0));
    assert(seq.receive(now,{0,55,92,Source::Routed})==Decision::Ignored);
    assert(seq.receive(now,{0,55,92,Source::Audition})==Decision::Ignored);
    assert(seq.receive(now,{8,55,92,Source::Player})==Decision::Ignored);
    assert(seq.receive(now,{0,128,92,Source::Direct})==Decision::Ignored);
    assert(seq.receive(now,release)==Decision::Ignored);
    out.nested=[] {
        assert(seq.receive(now,{2,66,100,Source::Direct})==Decision::Ignored);
        assert(!seq.advance(now) && !seq.clear(0));
        seq.disconnect();
    };
    assert(seq.receive(now,attack)==Decision::Forward);
    assert(out.on[1]==LO_HOCKET);
    now.position96=12;
    assert(seq.receive(now,release)==Decision::Forward);
    assert(seq.receive(now,release)==Decision::Ignored);
    out.balanced();
#if LO_PRINT
    assert(lane(0).count==1 && lane(1).count==LO_HOCKET && !lane(2).count);
    const auto& n=lane(0).notes[0];
    assert(n.start==0 && n.length==12 && n.gate.packed==0xdeadbe68);
    assert(n.gate.manual==31 && n.gate.fifth==9 && n.release_tag==78);
    if (LO_HOCKET) assert(lane(1).notes[0].length==12);
#endif
    out.refuse=true;
    assert(seq.receive(now,attack)==Decision::Forward);
    ++now.position96;
    assert(seq.receive(now,release)==Decision::Forward);
    assert(out.attempts==2*LO_HOCKET && out.on[1]==LO_HOCKET);
#if LO_PRINT
    assert(lane(1).count==LO_HOCKET && lane(0).count==2);
#endif
    assert(seq.clear(0) && !seq.clear(8));
    seq.disconnect();
    assert(duplicate.start(store,slots,now));
    duplicate.disconnect();
}
extern "C" bool selected_player(unsigned,unsigned,unsigned&,unsigned&);
static void playerOutput() {
    seed();
    now={3,0,1200,0,true,0};
    assert(seq.start(store,slots,now));
    unsigned pitch{}, velocity{};
    assert(selected_player(61,99,pitch,velocity));
    assert(pitch==60 && velocity==99);
    Gate event{0,pitch,velocity,Source::Player};
    assert(seq.receive(now,event)==Decision::Forward);
    // Two distinct sources, one sounding unison on the same destination.
    assert(seq.receive(now,{2,60,95,Source::Direct})==Decision::Forward);
    assert(out.on[1]==LO_HOCKET && (!LO_HOCKET || out.lastKey==60));
    now.position96=7;
    event.velocity=0;
    assert(seq.receive(now,event)==Decision::Forward);
    assert(!out.off[1]);
    now.position96=13;
    assert(seq.receive(now,{2,60,0,Source::Direct})==Decision::Forward);
    out.balanced();
#if LO_PRINT
    assert(lane(0).count==1 && lane(0).notes[0].gate.key==60);
    assert(lane(0).notes[0].length==7 && lane(2).notes[0].length==13);
    assert(lane(1).count==LO_HOCKET);
    if (LO_HOCKET) assert(lane(1).notes[0].length==13 && lane(1).notes[0].gate.key==60);
#endif
}
static void clocks() {
    seed(1); // delay of 15 player steps = 120 raw ticks at 1920 PPQN
    now={3,0xfffffffcu,1200,0,true,0};
    assert(seq.start(store,slots,now));
    assert(seq.receive(now,attack)==Decision::Forward);
    now.position96+=3;
    assert(seq.advance(now));
    assert(seq.advance(now,60)); // same interval, late recorder notification
    assert(!out.on[1]);
    assert(seq.advance(now,59));
    assert(!out.on[1]);
    now.position96+=3; // wraps
    assert(seq.advance(now) && out.on[1]==LO_HOCKET);
    assert(seq.advance(now,1) && out.on[1]==LO_HOCKET);
    assert(seq.advance(now,0,true));
    out.balanced();
    now.playing=false;
    assert(seq.receive(now,release)!=Decision::Replaced);
    assert(seq.receive(now,attack)==Decision::Forward);
    now.micros=31249;
    assert(seq.advance(now) && out.on[1]==LO_HOCKET);
    ++now.micros;
    assert(seq.advance(now) && out.on[1]==2*LO_HOCKET);
    assert(seq.advance(now,0,true)); // second Stop retires live sends
    out.balanced();
    now.micros+=1000001;
    assert(!seq.advance(now) && !session.attached());
    assert(seq.start(store,slots,now));
    --now.micros;
    assert(!seq.advance(now));
    now.playing=true;
    assert(seq.start(store,slots,now));
    --now.position96;
    assert(!seq.advance(now) && !session.attached());
    assert(seq.start(store,slots,now));
    assert(!seq.advance(now,0x00800000u));
}
static void printedAndLifecycle() {
    seed(1);
    now={5,0,1200,0,true,0};
    assert(seq.start(store,slots,now));
    assert(seq.receive(now,attack)==Decision::Forward);
    slots[1]=1;
    assert(seq.select(slots));
    now.position96+=6;
    assert(seq.advance(now) && out.on[1]==0);
    assert(seq.receive(now,release)==Decision::Forward);
    Gate key{0,63,100,Source::Direct};
    key.origin=opxy::player::NoteSource::KeyboardNote;
    assert(seq.receive(now,key)==Decision::Forward);
    now.position96+=6;
    assert(seq.advance(now) && out.on[1]==LO_HOCKET);
    now.muted=2;
    assert(seq.advance(now));
    out.balanced();
    key.velocity=0;
    assert(seq.receive(now,key)==Decision::Forward);
    now.muted=0;
    slots[1]=0;
    assert(seq.select(slots));
    assert(seq.receive(now,attack)==Decision::Forward);
    now.position96+=6;
    assert(seq.advance(now) && out.on[1]==2*LO_HOCKET);
    store.invalidateTickets();
    assert(!seq.advance(now) && !session.attached());
    out.balanced();
    assert(seq.start(store,slots,now));
    ++now.generation;
    assert(seq.receive(now,attack)==Decision::Ignored && !session.attached());
    assert(seq.start(store,slots,now));
    slots[1]=16;
    assert(!seq.select(slots) && !session.attached());
}
int main() {
    ownerAndCapture();
    playerOutput();
    clocks();
    printedAndLifecycle();
    std::printf("PASS Hocket=%d Print=%d | SDK player 61->60, unison, ownership, clock overlap, capture, protection, teardown | "
                "host session %zu B, sequencer %zu B\n",LO_HOCKET,LO_PRINT,sizeof session,sizeof seq);
}
