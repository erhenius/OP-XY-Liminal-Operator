/// GUI producer. Keep the original route of each gate through changes of player or mode.
namespace liminal::mic {
using opxy::u8;
using opxy::u32;
#if LO_HOCKET
bool moveDirect(unsigned,unsigned,unsigned,unsigned);
#endif
namespace {
enum Path : u8 { Empty, Direct, Player, Normal };
struct Gates { u8 path[8][128]; unsigned direct; };
Gates gates{};
bool sending{};
bool ready(unsigned t,unsigned key) {
    return t<8 && key<128 && !word(mic_source::loading) && word(mic_source::projectPtr);
}
void emit(unsigned t,unsigned k,unsigned v,Path path) {
    sending=true;
    const u32 previous=v ? port::begin(t,k,1,nullptr) : 0;
    if (path==Direct) {
        alignas(4) const u8 bytes[8]={u8(t),u8(k),u8(v)};
        const auto& terminal=platform::finalNotes();
        if (v) terminal.attack(port::queue(),port::on,bytes,8,0,255,255);
        else terminal.release(port::queue(),port::off,bytes,3,0,255,255);
    } else {
        // RC3 stock player owns the key. Neither a second dry root nor a record request.
        const u32 flags=path==Player ? ((1u<<1)|(1u<<3)) : 0;
        const u32 owner=OPXY_STOCK(860c6adc);
        if (v) {
            using Wide=__UINT64_TYPE__;
            const Wide now=stock<Wide(u32)>(OPXY_STOCK(8d59357c))(owner);
            using On=void(u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32,const void*);
            stock<On>(OPXY_STOCK(8d595738))(owner,t,k,0xf0,0,v,0,1,u32(now),u32(now>>32),flags,nullptr);
        } else {
            using Off=void(u32,u32,u32,u32,u32,const void*);
            stock<Off>(OPXY_STOCK(8d595420))(owner,t,k,1,flags,nullptr);
        }
    }
    if (v) port::end(previous);
    sending=false;
}
}
bool injecting() { return sending; }
void reset() { gates={}; }
int lowest(unsigned t) {
    if (!ready(t,0)) return -1;
    const auto octave=stock<opxy::i32(u32)>(OPXY_STOCK(8d58f65c))(t);
    return octave>=-4 && octave<=4 ? 53+12*int(octave) : -1;
}
bool available(void*,unsigned t,unsigned k) {
    if (sending || !ready(t,k) || gates.path[t][k]) return false;
    if (heldHum() && !port::player(t)) return gates.direct<32;
    return byte(OPXY_STOCK(860c9b24))<32;
}
void note(void*,unsigned t,unsigned k,unsigned v) {
    if (sending || !ready(t,k) || v>=128) return;
    auto& owner=gates.path[t][k];
    Path path=Path(owner);
    if (v) {
        if (!available(nullptr,t,k)) return;
        path=heldHum() ? (port::player(t) ? Player : Direct) : Normal;
        owner=path;
        if (path==Direct) ++gates.direct;
    } else {
        if (path==Empty) return;
        owner=Empty;
        if (path==Direct) --gates.direct;
    }
    emit(t,k,v,path);
}
bool move(unsigned t,unsigned from,unsigned to,unsigned v) {
    if (sending || !ready(t,from) || to>=128 || gates.path[t][to] ||
        !v || v>=128 || !heldHum()) return false;
    const auto path=gates.path[t][from];
    if (path!=Direct && path!=Player) return false;
    const bool player=port::player(t);
    if (player && byte(OPXY_STOCK(860c9b24))>=32) return false;
    if (!player && path!=Direct && gates.direct>=32) return false;
#if LO_HOCKET
    if (!player && path==Direct) return moveDirect(t,from,to,v);
#endif
    note(nullptr,t,from,0);
    note(nullptr,t,to,v);
    return gates.path[t][to]!=Empty;
}
void takeover(unsigned t,unsigned k) {
    if (!sending && t<8 && k<128 && gates.path[t][k]) note(nullptr,t,k,0);
}
}
