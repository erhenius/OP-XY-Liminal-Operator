#include "Entries.hpp"
#include "Port.hpp"
#include <opxy/experimental/lo_delivery/Delivery.hpp>
#include <cassert>
#include <cstdio>

namespace io=liminal::port;
namespace service=liminal::delivery;
using namespace service;
namespace {
int link;
u32 sent{}, callbacks{}, clocks{}, closes{}, listens{};
bool nested{}, replace{}, generate{}, closing{}, observer{};
Lease lease{};
Event received{};
u8 attackBytes[8]={4,64,114,0xe,0xad,0xd1,9,10};
u8 offBytes[3]={4,64,77};
u8 copy[8]={5,127,99};
u32 fire() { return liminal_final_attack(&link,io::on,attackBytes,8,7,8,9); }
u32 lift() { return liminal_final_release(&link,io::off,offBytes,3,7,8,9); }
u32 clearTrack(u8 track) { return liminal_final_clear(&link,io::clear,&track,1,7,8,9); }
u32 ends{};
bool flood{};
bool open[8][128]{};
u32 active{};
void clocked(u32 delta,bool stop,bool acquire) {
    ++clocks;
    assert(!idle(lease) && !detach(lease));
    io::tick(delta,stop,acquire); // No nested callback.
}
void listen(u32 track,u32 key) { assert(track==4 && key==64); ++listens; }
void close() {
    ++closes;
    assert(!detach(lease) && !attack(lease,copy,8));
    if (closing) release(lease,5,127);
}
bool callback(const Event& e) {
    ++callbacks;
    received=e;
    assert(!idle(lease) && !detach(lease));
    if (nested) {
        nested=false;
        const u32 before=callbacks;
        assert(lift()==96 && callbacks==before);
    }
    assert(!attack(lease,copy,7) && !attack(lease,nullptr,8));
    if (observer) assert(!attack(lease,copy,8));
    u8 bad[20]={5,127,99};
    assert(!attack(lease,bad,16) && !attack(lease,bad,20));
    if (flood && e.kind==Kind::Attack) {
        for (u8 track=0;track<8;++track) {
            for (u32 key=0;key<128;++key) {
                u8 note[8]={track,u8(key),127};
                assert(attack(lease,note,8));
                assert(!attack(lease,note,8));
            }
        }
        assert(active==1024);
    }
    if (generate) {
        assert(attack(lease,copy,8));
        assert(!attack(lease,copy,8));
    }
    return replace;
}
} // namespace
namespace liminal::port {
void* queue() { return &link; }
u32 forward(const Packet& p) {
    ++sent;
    assert(!delivery::attack(lease,copy,8));
    if (flood && !p.flags) {
        assert(p.queue==&link && p.bytes[0]<8 && p.bytes[1]<128);
        auto& bit=open[p.bytes[0]][p.bytes[1]];
        if (p.type==on) { assert(!bit); bit=true; ++active; }
        else { assert(p.type==off && bit); bit=false; --active; }
    } else if (!p.flags) {
        assert(p.queue==&link && p.src==255 && p.dst==255 && p.bytes[0]==5 && p.bytes[1]==127);
        if (p.type==off) { ++ends; assert(p.size==3 && !p.bytes[2]); }
        else assert(p.type==on && p.size==8 && p.bytes[2]==99);
    } else assert(p.flags==7 && p.src==8 && p.dst==9);
    return 96;
}
}
int main() {
    assert(fire()==96 && lift()==96 && clearTrack(4)==96 && sent==3);
    io::tick(16,false,true);
    assert(!clocks && !callbacks && !idle(0) && !detach(0));
    Client c{version,Role::Observe,clocked,callback,close,listen};
    auto bad=c;
    bad.abi++;
    assert(!attach(bad));
    bad=c; bad.close=nullptr; assert(!attach(bad));
    bad=c; bad.role=Role(5); assert(!attach(bad));
    lease=attach(c);
    assert(idle(lease) && !attach(c) && !attack(lease,copy,8));
    observer=true; replace=true;
    nested=true;
    const auto old=io::begin(4,64,1,nullptr);
    assert(fire()==96 && received.origin==Origin::Keyboard && callbacks==1);
    assert(received.packed==0xd1ad0e72 && received.manual==9 && received.fifth==10);
    const auto inner=io::begin(4,64,1,&link);
    assert(fire()==96 && received.origin==Origin::Midi);
    io::end(inner);
    assert(fire()==96 && received.origin==Origin::Keyboard && listens==1);
    io::end(old);
    assert(fire()==96 && received.origin==Origin::Unknown);
    assert(lift()==96 && received.kind==Kind::Release && received.tag==77);
    assert(clearTrack(4)==96 && received.kind==Kind::Clear);
    io::tick(5,false,false);
    assert(clocks==1 && detach(lease) && closes==1);
    const auto stale=lease;
    observer=false; c.role=Role::Transform;
    lease=attach(c);
    assert(idle(lease) && lease!=stale && !detach(stale));
    generate=true;
    assert(!fire());
    generate=false;
    assert(!lift() && !ends);
    assert(clearTrack(6)==96 && !ends);
    assert(clearTrack(5)==96 && ends==1);
    generate=true;
    assert(!fire());
    io::tick(0,true,false); io::tick(0,true,false);
    assert(ends==2);
    assert(!fire() && detach(lease) && ends==3);
    lease=attach(c);
    closing=true;
    assert(!fire() && detach(lease) && ends==4);
    assert(!detach(lease) && fire()==96 && closes==3);
    closing=false;
    generate=false;
    flood=true;
    lease=attach(c);
    assert(!fire() && active==1024);
    assert(clearTrack(3)==96 && active==896);
    assert(clearTrack(3)==96 && active==896);
    assert(detach(lease) && !active);
    const u32 before=sent;
    lease=attach(c);
    assert(!fire());
    io::tick(0,true,false);
    assert(!active && detach(lease) && sent-before==2048);
    std::puts("PASS 1024 pitch reservations, track clear, teardown, repeated Stop, no duplicate releases");
    std::puts("PASS base only, transparent delivery, scoped input, re-entry, clear, Stop, lease rollover and release drain");
}
