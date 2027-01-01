// Final instrument adapter. This code belongs to the existing SDK platform translation unit.
namespace liminal::port {
using namespace opxy::platform;
bool read(Reading& state) {
    if (word(OPXY_STOCK(840a0528))) return false;
    const u32 project=word(OPXY_STOCK(840a0524));
    if (!project) return false;
    const u32 generation=word(OPXY_STOCK(840a0538));
    const u32 scene=byte(project+6);
    if (scene>=100) return false;
    const u32 rows=project+0x98+33*scene;
    // A linked pattern override can differ from the scene. Follow the SDK's
    // MultiLfoSend selection rule for the eight instrument tracks.
    const u32 overrides=byte(project+12);
    state.project=project;
    state.generation=generation;
    state.muted=0;
    for (u32 t=0;t<8;++t) {
        const u32 count=word(project+0x54cbc+t*0x53f44);
        const u32 selected=byte(rows+t);
        const u32 slot=(overrides & (1u<<t)) ? byte(project+14+t) : selected;
        if (count>16 || (count && (slot>=count || selected>=count))) return false;
        state.slots[t]=count ? u8(slot) : 0;
        if (byte(rows+16+t)&2) state.muted|=u8(1u<<t);
    }
    const auto clock=audio_transport();
    state.tempo=clock.bpm_x10 ? clock.bpm_x10 : project_bpm_x10();
    state.playing=clock.playing;
    state.position=clock.ticks96;
    // The monotonic clock is only needed at rest. The sequencer rebases at edges.
    if (!state.playing) stock<void(__UINT64_TYPE__*)>(OPXY_STOCK(8d5be3a0))(&state.micros);
    return !word(OPXY_STOCK(840a0528)) && word(OPXY_STOCK(840a0524))==project &&
           word(OPXY_STOCK(840a0538))==generation && byte(project+6)==scene &&
           byte(project+12)==overrides;
}
bool silent() {
    // At acquisition only. Never scan 1,024 pitches on a note or an ordinary wake.
    for (u32 i=0;i<8*128;i+=4)
        if (word(OPXY_STOCK(86bda258)+i)) return false;
    return true;
}
bool player(u32 track) { return stock<u32(u32)>(kPlayerOn)(track)!=0; }
void* queue() { return at<void>(OPXY_STOCK(841460b4)); }
u32 forward(const Packet& p) {
    using Sender=u32(void*,u32,const u8*,u32,u32,u32,u32);
    return stock_whole<Sender,0x11a00ec0>()(p.queue,p.type,p.bytes,p.size,p.flags,p.src,p.dst);
}
} // namespace liminal::port
