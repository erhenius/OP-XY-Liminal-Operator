// Compiled after the selected RC3 voice implementation with the SDK's host stock map.
// No device, board memory or live audio. Only the external voice allocator and DSP are doubles.
#include <cassert>
#include <cstring>

namespace {
u32 ticks = 100;
constexpr i32 level = 1 << 26;
u8 a[160]{}, b[160]{};
bool reuse = false;
u32 audioRole() { return 0; }
u32 deliver(void* v,const u8* message) {
    u8 state[13]{};
    state[1]=message[4];
    auto ptr=static_cast<u8*>(v);
    if (reuse) sdk_hprobe_pending(v,state[1]);
    else sdk_hprobe_fresh(ptr+0x64,state,13);
    return 17;
}
i32 render(u8* voice) {
    i32 out[128]{};
    assert(!sdk_hprobe_render(voice,out));
    for (unsigned i=0;i<64;i++) assert(out[2*i]==out[2*i+1]);
    return out[0];
}
void attack(u8* voice,u32 id,u8 src,u8 dst) {
    u8 msg[24]{};
    msg[2]=0x98;
    msg[4]=dst;
    msg[3]=hprobe::encode(msg+4,{id,src,dst,0,0});
    assert(sdk_hprobe_dispatch(voice,msg)==17);
}
void release(u8 src,u8 dst) {
    u8 msg[]={0,0,0xb5,13,'H','K',1,src,'F',42,0,0,0,dst,1,0,0};
    assert(sdk_hprobe_dispatch(nullptr,msg)==1);
}
}
extern "C" opxy::u32 sdk_voice_ticks() { return ticks; }
extern "C" int sdk_idle_render(unsigned char*,opxy::i32* out) {
    for(unsigned i=0;i<128;i++) out[i]=level;
    return 0;
}
namespace opxy::platform {
Address host_stock_address(Address address) {
    if (address==r31::guiRole) return reinterpret_cast<Address>(&audioRole);
    if (address==r31::dispatch) return reinterpret_cast<Address>(&deliver);
    if (address==0x040230c4) return reinterpret_cast<Address>(&std::memcpy);
    __builtin_trap();
}
}
int main() {
    attack(a,42,1,3);
    attack(b,42,1,4);
    assert(render(a)==level && render(b)==level);
    release(2,3);
    ticks+=700;
    assert(render(a)==level && render(b)==level);
    release(1,3);
    assert(render(a)==level);
    ticks+=1526;
    auto half=render(a);
    assert(half>level*48LL/100 && half<static_cast<long long>(level)*52/100);
    assert(render(b)==level);
    ticks+=1600;
    assert(render(a)==0 && render(b)==level);
    // Reusing a fading voice keeps the old tag until promotion.
    reuse=true;
    attack(a,43,1,3);
    assert(render(a)==0);
    sdk_hprobe_promote(a+0x54,a+0x64,13);
    release(1,3);
    ticks+=3100;
    assert(render(a)==level && render(b)==level);
    return 0;
}
