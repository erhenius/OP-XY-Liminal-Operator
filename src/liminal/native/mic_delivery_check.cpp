// Bind the production gate tracker to host observers. Never call device functions.
#include "MicPort.hpp"
#include <cassert>
#include <cstdio>
#include <type_traits>
#include <vector>
namespace liminal::mic { bool injecting(); }
namespace {
using opxy::u32;
enum Route { DirectBus, StockPlayer, Plain };
struct Edge { unsigned track,key,velocity; Route route; bool moving; };
std::vector<Edge> edges;
bool hold=true, hasPlayer, loading, movement;
unsigned busy, begins, ends;
void push(unsigned t,unsigned k,unsigned v,Route r) {
    assert(t<8 && k<128 && v<128);
    assert(liminal::mic::injecting());
    assert(!liminal::mic::available(nullptr,t,k));
    edges.push_back({t,k,v,r,movement});
    // A re-entrant mic callback cannot take over the same physical key.
    liminal::mic::takeover(t,k);
}
void expect(unsigned i,unsigned key,unsigned velocity,Route route,bool moving=false) {
    assert(i<edges.size());
    const Edge& e=edges[i];
    assert(e.track==1 && e.key==key && e.velocity==velocity && e.route==route && e.moving==moving);
}
}
namespace morphcapture::note {
enum Mode { Off, Note, Arp, Spray };
struct HumMove { unsigned t,from,to; };
struct Target { bool enabled=true; struct { struct { Mode enabled; } row[8]; } routes{}; };
struct Feed { Target* target; bool paused; HumMove* moving; };
}
namespace liminal::port {
namespace n=morphcapture::note;
n::Target machine;
struct Session {
    n::Feed data{&machine,false,nullptr};
    n::Feed& view() { return data; }
} active;
Session* session() { return &active; }
bool player(unsigned) {return hasPlayer;}
enum Kind {on,off};
int queue() {return 1;}
unsigned begin(unsigned,unsigned,unsigned,const void*) {++begins; return 42;}
void end(unsigned state) {assert(state==42); ++ends;}
}
namespace liminal::mic {
namespace mic_source { enum State {loading,projectPtr}; }
bool heldHum() { return hold; }
unsigned word(mic_source::State slot) {return slot==mic_source::loading ? ::loading : 1;}
unsigned byte(unsigned) {return busy;}
#define OPXY_STOCK(label) 0u
namespace platform {
struct Terminal {
    void attack(int,port::Kind kind,const opxy::u8* b,unsigned len,int,int,int) const {
        assert(kind==port::on && len==8);
        movement=port::active.data.moving;
        push(b[0],b[1],b[2],DirectBus);
    }
    void release(int,port::Kind kind,const opxy::u8* b,unsigned len,int,int,int) const {
        assert(kind==port::off && len==3);
        movement=port::active.data.moving;
        push(b[0],b[1],0,DirectBus);
    }
};
Terminal finalNotes() {return {};}
}
template<class F> struct Fake;
template<class R,class... Args> struct Fake<R(Args...)> {
    R operator()(Args... args) const {
        if constexpr (!std::is_void_v<R>) return R(0);
        else {
            auto record=[](unsigned t,unsigned k,unsigned v,unsigned flags,const void* event) {
                assert(!event && (flags==0 || flags==10));
                movement=false;
                push(t,k,v,flags ? StockPlayer : Plain);
            };
            if constexpr (sizeof...(Args)==12)
                [=](auto,auto t,auto k,auto,auto,auto v,auto,auto,auto,auto,auto flags,auto e) {
                    record(t,k,v,flags,e);
                }(args...);
            else
                [=](auto,auto t,auto k,auto,auto flags,auto e) {record(t,k,0,flags,e);}(args...);
        }
    }
};
template<class F> Fake<F> stock(unsigned) { return {}; }
}
#include "MicDelivery.inc"
#undef OPXY_STOCK
#if LO_HOCKET
#include "MicRoutes.inc"
#endif
int main() {
    namespace m=liminal::mic;
    auto send=[](unsigned k,unsigned v){m::note(nullptr,1,k,v);};
    send(60,90);
    send(60,90);
    hasPlayer=true;
    assert(m::move(1,60,64,80));
    assert(!m::move(1,60,67,80));
    assert(edges.size()==3);
    expect(0,60,90,DirectBus); expect(1,60,0,DirectBus); expect(2,64,80,StockPlayer);
    hasPlayer=false;
    hold=false;
    m::takeover(1,64);
    send(64,0);
    expect(3,64,0,StockPlayer);
    send(67,72);
    hold=true;
    send(67,0);
    expect(4,67,72,Plain); expect(5,67,0,Plain);
    assert(edges.size()==6 && begins==ends && begins==3);
    edges.clear();
    for(unsigned i=0;i<32;++i) send(i,1);
    send(32,1);
    assert(edges.size()==32 && !m::available(nullptr,1,32));
    assert(m::move(1,31,32,1));
    assert(!m::move(1,32,30,1));
    assert(!m::move(1,32,128,1));
    assert(!m::move(8,32,36,1));
    assert(!m::move(1,32,36,0));
    for(unsigned i=0;i<=32;++i) send(i,0);
    assert(edges.size()==66 && m::available(nullptr,1,32));
    edges.clear();
    send(60,90);
    hasPlayer=true;
    busy=32;
    assert(!m::move(1,60,64,95) && edges.size()==1);
    busy=0;
    hasPlayer=false;
    loading=true;
    send(66,80);
    m::reset();
    loading=false;
    send(60,0);
    assert(edges.size()==1 && m::available(nullptr,1,60));
#if LO_HOCKET
    namespace n=morphcapture::note;
    auto& mode=liminal::port::machine.routes.row[1].enabled;
    for (auto next:{n::Note,n::Arp,n::Spray}) {
        mode=next;
        edges.clear();
        send(60,89);
        if (next==n::Note) {
            assert(!m::move(1,60,64,90) && edges.size()==1);
            send(64,90);
            send(60,0);
            expect(1,64,90,DirectBus); expect(2,60,0,DirectBus);
        } else {
            assert(m::move(1,60,64,90));
            expect(1,60,0,DirectBus,true); expect(2,64,90,DirectBus,true);
        }
        assert(!liminal::port::active.data.moving);
        send(64,0);
        assert(edges.size()==4);
        expect(3,64,0,DirectBus);
    }
#endif
    assert(!m::injecting() && begins==ends);
    std::printf("PASS mic delivery Hocket=%d, player change, held moves, key takeover, saturation and project reset\n",LO_HOCKET);
}
