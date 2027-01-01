#include "Native.hpp"
#include <PlayerPlans.hpp>
#include "Records.hpp"
#include <cassert>
#include <cstdio>
namespace io=liminal::port;
namespace hn=morphcapture::note;
namespace mod=liminal::modular;
extern "C" {
extern const volatile opxy::u32 stock_audio_tempo[]={0x42f00000u};
opxy::u32 sdk_voice_ticks() { return 100; }
void projectInit();
int renderProbe(bool);
bool projectSave();
void projectReload();
}
namespace {
alignas(4) u8 memory[0x1100]{}, activity[1024]{};
u32 patternCounts[8]={16,16,16,16,16,16,16,16};
u32 generation=1, ticks96=0, queueToken=0, sent=0;
bool hasPlayer=false, useProbe=false;
int renderedOn{}, renderedOff{};
u32 playerOn(u32) { return hasPlayer; }
struct Log {
    void* q;
    u32 t,n,f,s,d;
    u8 b[20];
};
Log logbook[256];
u32 sender(void* q,u32 t,const u8* b,u32 n,u32 f,u32 s,u32 d) {
    assert(sent<256 && n<=20);
    Log& out=logbook[sent++];
    out={q,t,n,f,s,d,{}};
    if (b) __builtin_memcpy(out.b,b,n);
    if (useProbe && q==&queueToken && b && n>=3 && b[0]==unsigned(LO_HOCKET) && b[1]==60) {
        if (t==io::on) renderedOn=renderProbe(true);
        if (t==io::off) renderedOff=renderProbe(false);
    }
    return 77;
}
void wake() { sdk_extensions_controller_update(0x860c6adc,17); }
}
#include "PrintFixture.inc"
#if LO_PRINT
static opxy::u16 projectRate;
static const volatile opxy::u16* testTempo() { return &projectRate; }
#endif
Address instrument_map(Address a) {
#if LO_PRINT
    if (a==0x8d584210) return reinterpret_cast<Address>(&testTempo);
    if (auto value=print_fixture::map(a)) return value;
#endif
    if (a>=0x10000 && a<0x10000+sizeof memory) return reinterpret_cast<Address>(memory)+a-0x10000;
    if (a>=0x86bda258 && a<0x86bda258+1024) return reinterpret_cast<Address>(activity)+a-0x86bda258;
    for (unsigned i=0;i<8;++i)
        if (a==0x10000+0x54cbc+i*0x53f44) return reinterpret_cast<Address>(&patternCounts[i]);
    switch(a) {
    case 0x840a0538: return reinterpret_cast<Address>(&generation);
    case 0x86bd0080: return reinterpret_cast<Address>(&ticks96);
    case 0x8d586150: return reinterpret_cast<Address>(&playerOn);
    case 0x841460b4: return reinterpret_cast<Address>(&queueToken);
    case 0x11a00ec0: return reinterpret_cast<Address>(&sender);
    default: return 0;
    }
}
extern "C" bool selected_player(unsigned,unsigned,unsigned&,unsigned&);
#if LO_HOCKET
#ifndef LO_VOICE_IN_ADAPTER
#include "SprayLevel.hpp"
#endif
#endif
namespace {
u32 attack(u32 t,u32 k,u32 v=95) {
    u8 data[]={u8(t),u8(k),u8(v),0xbe,0xad,0xde,31,9};
    return liminal::platform::finalNotes().attack(io::queue(),io::on,data,8,7,8,9);
}
u32 lift(u32 t,u32 k) {
    u8 data[]={u8(t),u8(k),78};
    return liminal::platform::finalNotes().release(io::queue(),io::off,data,3,7,8,9);
}
u32 clearTrack(u8 track) {
    return liminal::platform::finalNotes().clear(io::queue(),io::clear,&track,1,7,8,9);
}
unsigned count(u32 type,u32 t,u32 key) {
    unsigned n=0;
    for (unsigned i=0;i<sent;++i) {
        const auto& m=logbook[i];
        if (m.t==type && m.b[0]==t && m.b[1]==key) ++n;
    }
    return n;
}
#if LO_PRINT
const auto& lane(u32 n) {
    auto& h=io::session()->take();
    return h.banks[h.writing].lanes[n];
}
#endif
void seed(u8 delay=0) {
    playing=0;
    memory[0x99]=memory[0xa9]=memory[12]=memory[15]=0;
    clock_time+=1000;
    project_records::leave();
    wake();
    assert(!io::session());
    mod::NoteRecord data{};
    data.routes.row[0]={hn::Note,0,{2,0},{delay,0}};
    data.routes.row[2]={hn::Note,0,{2,0},{0,0}};
    data.routes.row[7]={hn::Spray,0,{0,0},{0,0}};
    data.marks.set(1,1,true);
    u32 bytes=0;
    u8 b[mod::record::maxTail]{};
    assert(mod::record::write(data,b,sizeof b,0,bytes) && bytes);
    assert(project_records::enter(b,bytes,false,0));
    assert(projectSave());
    projectReload();
    wake();
    assert(io::session() && io::session()->record().marks.bits[1]==2);
    assert(io::session()->record().routes.row[7].enabled==hn::Spray);
    sent=0;
}
void edges() {
    // At startup and while another key is down, stock retains ownership.
    wake();
    assert(!io::session());
    assert(attack(0,63)==77 && lift(0,63)==77 && sent==2);
    projectInit();
    activity[1023]=1;
    wake();
    assert(!io::session());
    activity[1023]=0;
    playing=1; wake();
    assert(!io::session());
    playing=0; wake();
    assert(io::session());
    seed();
    const u8 data[8]={0,60,99};
    assert(liminal::platform::finalNotes().attack(nullptr,io::on,data,8,11,12,13)==77);
    assert(liminal::platform::finalNotes().attack(io::queue(),io::on,data,7,11,12,13)==77);
    assert(liminal::platform::finalNotes().release(io::queue(),io::on,data,8,11,12,13)==77);
    assert(attack(8,60)==77 && attack(0,128)==77 && attack(0,60,128)==77);
    assert(sent==6 && !logbook[0].q && logbook[1].n==7 && logbook[2].f==11);
}
void players() {
    seed();
    // Feed the pitch actually produced by the staging player. Raw keyboard input alone must not print.
    playing=1; advance(0);
    assert(io::session());
    hasPlayer=true;
    note(61);
    assert(!sent);
    unsigned pitch{},vel{};
    assert(selected_player(61,104,pitch,vel) && pitch==60 && vel==104);
    // Use the SDK chord records and mute logic before the simulated stock scheduler.
    PlayerChord records[kPlayerChords]{};
    volatile u32 held=0;
    opxy::player::Plan plan{};
    plan.count=1;
    plan.tones[0].pitch=u8(pitch);
    plan.tones[0].velocity=u8(vel);
    auto unexpected=[](u32){assert(false);};
    player_store(records,held,61,plan,false,false,unexpected);
    assert(held==1 && records[0].count==1 && records[0].root==61);
    auto& due=records[0].tones[0];
    player_park_due(records,held);
    assert(player_parked(due.delay) && !sent);
    player_store(records,held,61,plan,true,true,unexpected);
    assert(!due.delay && due.pitch==60);
    useProbe=true;
    assert(attack(0,due.pitch,due.velocity)==77 && sent==1+LO_HOCKET);
    assert(renderedOn==1000 && !renderedOff);
    const auto& m=logbook[sent-1];
    assert(m.q==io::queue() && m.t==io::on && m.n==8 && m.f==7 && m.s==8 && m.d==9);
    const u8 expected[]={0,60,104,0xbe,0xad,0xde,31,9};
    assert(!__builtin_memcmp(m.b,expected,8));
    hasPlayer=false;
    assert(attack(2,60)==77 && count(io::on,1,60)==LO_HOCKET);
    ticks96+=7;
    assert(lift(0,60)==77 && !count(io::off,1,60));
    assert(renderedOff==(LO_HOCKET ? 0 : 100));
    ticks96+=6;
    assert(lift(2,60)==77 && count(io::off,1,60)==LO_HOCKET);
    assert(renderedOff==100);
    useProbe=false;
#if LO_PRINT
    assert(lane(0).count==1 && lane(1).count==LO_HOCKET && lane(2).count==1);
    const auto& n=lane(0).notes[0];
    assert(n.start==0 && n.length==7 && n.gate.key==60 && n.gate.packed==0xdeadbe68);
    assert(n.gate.manual==31 && n.gate.fifth==9 && n.release_tag==78);
    assert(lane(2).notes[0].length==13);
#endif
    assert(attack(0,62)==77 && clearTrack(0)==77 && count(io::off,1,62)==LO_HOCKET);
    assert(lift(0,62)==77 && count(io::off,1,62)==LO_HOCKET);
}
void timing() {
    seed(1);
    scale=5;
    playing=1; advance(0);
    assert(io::session() && attack(0,55)==77);
    ticks96+=3; wake();
    advance(60); advance(59);
    assert(!count(io::on,1,55));
    advance(1);
    assert(count(io::on,1,55)==LO_HOCKET);
    ticks96+=3; wake();
    assert(count(io::on,1,55)==LO_HOCKET);
    playing=0; sdk_extensions_stop(0x860c6adc);
    assert(io::session() && count(io::off,1,55)==LO_HOCKET);
    assert(lift(0,55)==77 && attack(0,56)==77);
    clock_time+=31249; wake();
    assert(!count(io::on,1,56));
    ++clock_time; wake();
    assert(count(io::on,1,56)==LO_HOCKET);
    sdk_extensions_stop(0x860c6adc);
    assert(count(io::off,1,56)==LO_HOCKET);
}
void patterns() {
    seed(1);
    playing=1; advance(0);
    assert(attack(0,62)==77);
    memory[12]=2; memory[15]=1; // Scene says unprinted, override plays the printed pattern.
    advance(120);
    assert(!count(io::on,1,62) && lift(0,62)==77);
    bridgeOn=[](u32 t,u32 k,u32 v){assert(attack(t,k,v)==77);};
    note(63); advance(120);
    assert(count(io::on,1,63)==LO_HOCKET);
    bridgeOn=nullptr;
    memory[0xa9]=2; wake();
    assert(count(io::off,1,63)==LO_HOCKET && lift(0,63)==77);
    memory[0xa9]=0;
    assert(attack(0,63)==77);
    advance(120);
    assert(count(io::on,1,63)==LO_HOCKET && lift(0,63)==77);
    memory[0x99]=1; memory[15]=0; // Scene says printed, override plays an unprinted pattern.
    assert(attack(0,64)==77); advance(120);
    assert(count(io::on,1,64)==LO_HOCKET);
    memory[12]=0; wake(); // Remove override. Retire held copies before the next clock step.
    assert(count(io::off,1,64)==LO_HOCKET && lift(0,64)==77);
    assert(attack(0,65)==77); advance(120);
    assert(!count(io::on,1,65) && lift(0,65)==77);
}
void lifecycle() {
    seed();
    assert(attack(0,67)==77);
    project_records::leave(); // No later wake is required to release the destination.
    assert(!io::session() && count(io::off,1,67)==LO_HOCKET);
    assert(lift(0,67)==77 && count(io::off,1,67)==LO_HOCKET);
    projectReload(); wake();
    assert(io::session());
    sent=0;
    assert(attack(0,67)==77);
    project_loading=1;
    wake();
    assert(!io::session() && count(io::off,1,67)==LO_HOCKET);
    ++generation;
    project_loading=0;
    wake(); wake();
    assert(!io::session() && !io::publish());
    assert(attack(0,68)==77 && lift(0,68)==77 && !count(io::on,1,68));
    projectReload(); wake();
    assert(io::session());
    memory[0x98]=16; wake();
    assert(!io::session());
    memory[0x98]=0;
    patternCounts[0]=17; wake();
    assert(!io::session());
    patternCounts[0]=1; memory[12]=1; memory[14]=1; wake();
    assert(!io::session());
    patternCounts[0]=16; memory[12]=0; wake();
    assert(io::session());
    assert(attack(0,65)==77);
    ++generation; wake(); wake();
    assert(!io::session() && count(io::off,1,65)==LO_HOCKET);
    projectReload(); wake();
    playing=1; advance(0);
    assert(attack(0,66)==77);
    advance(0xffffffffu);
    assert(!io::session() && count(io::off,1,66)==LO_HOCKET);
    wake();
    assert(!io::session());
}
#if LO_HOCKET
void editor() {
    seed();
    auto& notes=*io::session();
    assert(notes.edit(0,0,false,2));
    notes.click(0,1);
    notes.click(0,2);
    assert(notes.view().editor.armed);
    note(60);
    assert(attack(0,71)==0 && lift(0,71)==0);
    note(64);
    assert(notes.view().editor.count==2);
    notes.click(0,2);
    assert(notes.record().routes.row[0].grid.pitch(1)==4);
    notes.leavePage();
}
void phrases() {
    seed();
    assert(io::session()->edit(0,0,false,2));
    io::session()->click(0,1);
    assert(io::session()->edit(0,0,false,7));
    io::session()->leavePage();
    assert(io::publish() && projectSave());
    projectReload(); wake(); wake();
    assert(io::session() && io::session()->record().routes.row[0].grid.pitch(0)==7);
    playing=1; advance(0);
    assert(attack(0,48)==0);
    advance(16);
    assert(!count(io::on,0,48) && count(io::on,0,55)==1);
    assert(lift(0,48)==0);
    advance(160);
#if LO_PRINT
    assert(lane(0).count==1 && lane(0).notes[0].gate.key==55);
#endif
    seed();
    playing=1; advance(0);
    assert(attack(7,70)==0);
    advance(16);
    assert(sent && logbook[0].n==16);
    u8 frame[24]={0,0,0x98,16};
    __builtin_memcpy(frame+4,logbook[0].b,16);
    const auto tag=hprobe::decode(frame);
    assert(tag.owner && tag.source==7 && tag.dest==7);
    assert(lift(7,70)==0);
    advance(32);
    bool fade=false;
    for (unsigned i=0;i<sent;++i) {
        const auto& m=logbook[i];
        if (m.t==0xb5 && m.n==13 && m.b[3]==7 && m.b[4]=='F' && m.b[9]==7) fade=true;
    }
    assert(fade);
    hprobe::Watches watch{};
    watch.bind(&queueToken,tag,true);
    for (u32 j=0;j<sent;++j) {
        const auto& m=logbook[j];
        if (m.t!=0xb5 || m.n!=13 || m.b[9]!=7) continue;
        const u32 id=mod::record::word(m.b+5);
        assert(id==tag.owner);
        watch.release({id,m.b[3],m.b[9],m.b[10],100});
    }
    const int level=renderProbe(true);
    i32 audio[128];
    for (auto& sample:audio) sample=level;
    auto block=watch.begin(watch.find(&queueToken),500);
    block.apply(audio);
    assert(audio[0]>0 && audio[0]<level && audio[1]==audio[0]);
    block=watch.begin(watch.find(&queueToken),16000);
    block.apply(audio);
    for (auto sample:audio) assert(!sample);
    assert(renderProbe(false)==100);
}
#endif
}
#include "panel_test.inc"
int main(int argc,char**) {
    if (argc>1) return upstream();
    project_id=0x10000;
#if LO_PRINT
    print_fixture::enabled=true;
#endif
    edges(); players(); timing(); patterns(); lifecycle();
#if LO_HOCKET
    editor(); phrases();
#endif
    panel_test::run();
    project_records::leave(); wake();
    assert(!io::session());
}
