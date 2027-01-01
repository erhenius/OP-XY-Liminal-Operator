// The same serialized producer handles regular and preview output. Audition
// bypasses capture and routing. A real gate always has priority over preview.
namespace liminal::printing {
namespace {
u8 sounding[8][128];
u32 preview[8][4];
u32 bit(u32 key) { return 1u<<(key%32); }
void off(u32 track,u32 key,u8 tag) {
    auto& mask=preview[track][key/32];
    if (!(mask&bit(key))) return;
    mask&=~bit(key);
    const u8 data[]={u8(track),u8(key),tag};
    port::sendFinal({port::queue(),port::off,data,sizeof data,0,255,255});
}
}
void arm() {
    // The session acquires only after the SDK reports complete silence.
    __builtin_memset(sounding,0,sizeof sounding);
    __builtin_memset(preview,0,sizeof preview);
}
void start(u32 track,u32 key,u32 packed,u8 manual,u8 fifth) {
    if (track>=8 || key>=128 || !u8(packed) || u8(packed)>=128 || sounding[track][key]) return;
    auto& mask=preview[track][key/32];
    if (mask&bit(key)) return;
    mask|=bit(key);
    const u8 data[]={u8(track),u8(key),u8(packed),u8(packed>>8),u8(packed>>16),u8(packed>>24),manual,fifth};
    port::sendFinal({port::queue(),port::on,data,sizeof data,0,255,255});
}
void release(void*,u32 track,u32 key,u8 tag) {
    if (track<8 && key<128) off(track,key,tag);
}
void observe(const port::Packet& p) {
    const auto* b=p.bytes;
    if (!b || !p.size || b[0]>=8 || p.queue!=port::queue()) return;
    const u32 track=b[0];
    if (p.type==port::clear && p.size==1) {
        __builtin_memset(sounding[track],0,sizeof sounding[track]);
        __builtin_memset(preview[track],0,sizeof preview[track]);
        return;
    }
    const bool attack=p.type==port::on && (p.size==8 || p.size==16 || p.size==20);
    if ((!attack && !(p.type==port::off && p.size==3)) || b[1]>=128 || (attack && b[2]>=128)) return;
    const u32 key=b[1];
    auto& count=sounding[track][key];
    if (attack && b[2]) {
        off(track,key,0);
        if (count<255) ++count;
    } else {
        // Even a late release can silence this pitch. Retire our claim in sync.
        preview[track][key/32]&=~bit(key);
        if (count) --count;
    }
}
}
namespace liminal::port {
u32 forward(const Packet& p) {
    printing::observe(p);
    return sendFinal(p);
}
}
