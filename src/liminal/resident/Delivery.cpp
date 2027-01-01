#include "Entries.hpp"
#include "Port.hpp"
#include <opxy/experimental/lo_delivery/Delivery.hpp>

namespace liminal::delivery {
namespace {
Client client{};
Lease serial{}, owner{};
u32 held[8][4]{};
u32 provenance{};
enum class State : u8 { Idle, Dispatch, Closing, Sending };
State state{};
struct Scope {
    State previous;
    explicit Scope(State next):previous(state) { state=next; }
    ~Scope() { state=previous; }
};
bool owns(Lease id) { return id && owner==id; }
bool canWrite(Lease id) {
    return owns(id) && client.role==Role::Transform && state==State::Dispatch;
}
u32 send(const port::Packet& packet) {
    Scope lock(State::Sending);
    return port::forward(packet);
}
void unhold(u32 track,u32 key) {
    auto& word=held[track][key/32];
    const u32 bit=1u<<(key%32);
    if (!(word&bit)) return;
    word&=~bit;
    const u8 data[]={u8(track),u8(key),0};
    send({port::queue(),port::off,data,sizeof data,0,255,255});
}
void drain(u32 track) {
    for (u32 block=0;block<4;++block) {
        if (!held[track][block]) continue;
        for (u32 i=0;i<32;++i) unhold(track,block*32+i);
    }
}
bool validTag(const u8* b,u32 size) {
    if (size==8) return true;
    if ((size!=16 && size!=20) || b[8]!='H' || b[9]!='K' || b[11]>=8 ||
        !(b[12]|b[13]|b[14]|b[15])) return false;
    return size==16 ? b[10]==1 : b[10]==2 && b[16]>0 && b[16]<=6 && !b[17];
}
} // namespace

Lease attach(Client next) {
    if (owner || state!=State::Idle || serial==~u32(0) || next.abi!=version ||
        (next.role!=Role::Observe && next.role!=Role::Transform) ||
        !next.clock || !next.event || !next.close) return 0;
    client=next;
    owner=++serial;
    return owner;
}
bool idle(Lease id) { return owns(id) && state==State::Idle; }
bool detach(Lease id) {
    if (!idle(id)) return false;
    Scope lock(State::Closing);
    client.close(); // A normal close sends its own releases first.
    for (u32 t=0;t<8;++t) drain(t);
    owner=0;
    client={};
    return true;
}
bool attack(Lease id,const u8* data,u32 size) {
    if (!canWrite(id) || !data || size<8 || data[0]>=8 || data[1]>=128 ||
        !data[2] || data[2]>=128 || !validTag(data,size)) return false;
    auto& word=held[data[0]][data[1]/32];
    const u32 bit=1u<<(data[1]%32);
    if (word&bit) return false;
    word|=bit; // A reservation promises a release, not an audio acknowledgement.
    send({port::queue(),port::on,data,size,0,255,255});
    return true;
}
void release(Lease id,u32 track,u32 key) {
    if (owns(id) && (state==State::Dispatch || state==State::Closing) && track<8 && key<128)
        unhold(track,key);
}
void fade(Lease id,const u8 (&b)[13]) {
    if (canWrite(id) && b[0]=='H' && b[1]=='K' && b[2]==1 && b[3]<8 && b[4]=='F' &&
        (b[5]|b[6]|b[7]|b[8]) && b[9]<8 && b[10] && b[10]<=6)
        send({port::queue(),0xb5,b,sizeof b,0,255,255});
}

u32 dispatch(u32 expected,const port::Packet& p) {
    const auto* b=p.bytes;
    if (!owner || state!=State::Idle || p.type!=expected || !b || p.queue!=port::queue() ||
        p.size!=(expected==port::on ? 8u : expected==port::off ? 3u : 1u) || b[0]>=8 ||
        (expected!=port::clear && b[1]>=128) || (expected==port::on && b[2]>=128)) return send(p);
    Scope lock(State::Dispatch);
    Event e{};
    e.track=b[0];
    if (expected==port::clear) {
        e.kind=Kind::Clear;
        client.event(e);
        drain(e.track);
        return send(p);
    }
    e.key=b[1];
    if (expected==port::on) {
        e.kind=Kind::Attack;
        e.velocity=b[2];
        e.packed=u32(b[2])|(u32(b[3])<<8)|(u32(b[4])<<16)|(u32(b[5])<<24);
        e.manual=b[6];
        e.fifth=b[7];
        if (provenance && (provenance&1023u)==e.track*128u+e.key)
            e.origin=(provenance&1024u) ? Origin::Keyboard : Origin::Midi;
    } else {
        e.kind=Kind::Release;
        e.tag=b[2];
    }
    return client.event(e) && client.role==Role::Transform ? 0 : send(p);
}
} // namespace liminal::delivery

namespace liminal::port {
using namespace delivery;
void tick(u32 delta,bool stop,bool acquire) {
    if (!owner || state!=State::Idle) return;
    Scope lock(State::Dispatch);
    client.clock(delta,stop,acquire);
    if (stop) for (u32 t=0;t<8;++t) drain(t);
}
u32 begin(u32 track,u32 key,u32 source,const void* event) {
    const auto previous=provenance;
    const bool live=source==1 && track<8 && key<128;
    if (live && !event && owner && state==State::Idle && client.listen) {
        Scope lock(State::Dispatch);
        client.listen(track,key);
    }
    provenance=live ? ((event?2048u:1024u)|(track*128+key)) : 0;
    return previous;
}
void end(u32 previous) { provenance=previous; }
} // namespace liminal::port
extern "C" {
opxy::u32 liminal_final_attack(void* q,opxy::u32 t,const opxy::u8* b,opxy::u32 n,
                               opxy::u32 flags,opxy::u32 src,opxy::u32 dst) {
    return liminal::delivery::dispatch(liminal::port::on,{q,t,b,n,flags,src,dst});
}
opxy::u32 liminal_final_release(void* q,opxy::u32 t,const opxy::u8* b,opxy::u32 n,
                                opxy::u32 flags,opxy::u32 src,opxy::u32 dst) {
    return liminal::delivery::dispatch(liminal::port::off,{q,t,b,n,flags,src,dst});
}
opxy::u32 liminal_final_clear(void* q,opxy::u32 t,const opxy::u8* b,opxy::u32 n,
                              opxy::u32 flags,opxy::u32 src,opxy::u32 dst) {
    return liminal::delivery::dispatch(liminal::port::clear,{q,t,b,n,flags,src,dst});
}
}
