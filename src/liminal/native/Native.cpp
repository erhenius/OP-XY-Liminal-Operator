#include "Native.hpp"
#include <opxy/experimental/lo_delivery/Context.hpp>
#include "routing/Sequencer.hpp"
#include "Client.hpp"
#include "Gui.hpp"
#include "SharedPage.hpp"
#if LO_HOCKET
#include "SprayState.hpp"
#include "SprayLevel.hpp"
extern "C" opxy::u32 sdk_voice_ticks() __asm__("sdk_voice_ticks");
#endif

namespace liminal::port {
namespace {
using namespace liminal::routing;
struct Bank {
    Endpoint endpoint;
    Terminal terminal;
    Session notes;
    ui::Gui gui;
    Sequencer<Session> seq;
    u32 project{}, generation{}, epoch{};
    u8 slots[8]{};
    bool running{};
    Bank():notes(terminal),gui(notes),seq(endpoint,notes) {}
};
struct Arena { alignas(Bank) u8 bytes[sizeof(Bank)]; };
Arena arena;
Bank* bank{};
modular::Client client;
bool installed{},expired{};
delivery::Lease token{};
u32 blockedEpoch{};
#if LO_HOCKET
namespace spray=morphcapture::note::spray;
void fade(void* ctx,const spray::Mark& mark) {
    if (ctx!=bank || !bank || !bank->running || !mark.id || !mark.tail || mark.tail>6 ||
        mark.track>=8 || mark.source>=8) return;
    alignas(4) u8 b[13]={'H','K',1,u8(mark.source),'F'};
    for (u32 i=0;i<4;++i) b[5+i]=u8(mark.id>>(8*i));
    b[9]=u8(mark.track);
    b[10]=u8(mark.tail);
    const u32 age=hprobe::wire_age(sdk_voice_ticks(),mark.stamp);
    b[11]=u8(age);
    b[12]=u8(age>>8);
    delivery::fade(token,b);
}
#endif
void retire() {
    if (!bank || !bank->running) return;
    bank->gui.retire(bank->notes);
    bank->seq.disconnect();
    bank->running=false;
#if LO_HOCKET
    if (spray::port.session==bank) spray::port={};
#endif
}
bool sample(Reading& r) {
    if (!installed || !project_records::active() || !client.store().ready() || !read(r)) return false;
    if (expired && client.store().epoch()==blockedEpoch) return false;
    expired=false;
    if (bank && bank->epoch==client.store().epoch() &&
        (r.project!=bank->project || r.generation!=bank->generation)) {
        // An intervening loading notification may already have disconnected the session.
        // Do not reattach the previous owner's record to a different project.
        blockedEpoch=bank->epoch;
        expired=true;
        return false;
    }
    if (bank && bank->running && !bank->notes.attached()) return false;
    return true;
}
Snapshot snapshot(const Reading& r) {
    return {r.generation,r.position,r.tempo,r.muted,r.playing,r.micros};
}
// Apply a changed pattern before scheduling notes due at this timestamp.
bool select(const Reading& r) {
    unsigned t=0;
    while (t<8 && bank->slots[t]==r.slots[t]) ++t;
    if (t==8) return true;
    if (!bank->seq.select(r.slots)) return false;
    __builtin_memcpy(bank->slots,r.slots,8);
    return true;
}
} // namespace
} // namespace liminal::port

// No global constructors, allocator, or reliance on static initialization guards.
inline void* operator new(__SIZE_TYPE__,liminal::port::Arena& a) noexcept { return a.bytes; }

namespace liminal::port {
Session* session() {
    return delivery::idle(token) && bank && bank->running && bank->notes.attached() ? &bank->notes : nullptr;
}
bool publish() {
    auto* active=session();
    return active && active->publish(client);
}

static void update(u32 delta,bool stop,bool acquire) {
    Reading r{};
    if (!sample(r)) { retire(); return; }
    if (!bank || !bank->running) {
        if (!acquire || r.playing || stop || !silent()) return;
#if LO_HOCKET
        if (spray::port.session) return;
#endif
        if (!bank) bank=new(arena) Bank;
        if (!bank->seq.start(client.store(),r.slots,snapshot(r))) return;
        bank->project=r.project;
        bank->generation=r.generation;
        bank->epoch=client.store().epoch();
        __builtin_memcpy(bank->slots,r.slots,8);
#if LO_PRINT
        printing::arm();
        u32 span{};
        bool enabled{};
        printing::restore(span,enabled);
        bank->notes.take().init(span,enabled);
#endif
        bank->running=true;
#if LO_HOCKET
        spray::port={bank,sdk_voice_ticks,fade};
#endif
        return;
    }
#if LO_PRINT
    auto& preview=bank->gui.printing;
    if (preview.audition.playing && (stop || preview.following!=r.playing ||
        (preview.audition.tracks&r.muted))) preview.stop(bank->gui.out);
#endif
    if (!select(r) || !bank->seq.advance(snapshot(r),delta,stop)) retire();
}

#if LO_HOCKET
static void listen(u32 track,u32 key) {
    if (bank && bank->running && bank->notes.attached()) bank->notes.listen(track,key);
}
#endif

bool Terminal::sendOn(u32 track,u32 key,u32 velocity) {
    if (!bank || !bank->running || track>=8 || key>=128 || !velocity || velocity>=128) return false;
    alignas(4) u8 b[20]={u8(track),u8(key),u8(velocity)};
    u32 size=8;
#if LO_HOCKET
    const auto tag=spray::current;
    if (tag.id && tag.track==track && spray::port.session==bank) {
        b[2]=u8(tag.original);
        size=hprobe::encode(b,{tag.id,u8(tag.source),u8(track),u8(tag.tail),tag.stamp},
                            tag.tail ? sdk_voice_ticks() : 0);
    }
#endif
    return delivery::attack(token,b,size);
}
void Terminal::sendOff(u32 track,u32 key) { delivery::release(token,track,key); }

static bool receive(const delivery::Event& e) {
    if (!bank || !bank->running) return false;
    Reading r{};
    if (!sample(r) || !select(r)) { retire(); return false; }
    const auto now=snapshot(r);
    if (e.kind==delivery::Kind::Clear) {
#if LO_PRINT
        auto& preview=bank->gui.printing;
        if (preview.audition.playing && (preview.audition.tracks&(1u<<e.track)))
            preview.stop(bank->gui.out);
#endif
        if (!bank->seq.advance(now) || !bank->seq.clear(e.track)) retire();
        return false;
    }
    Gate g{e.track,e.key,e.velocity,e.velocity && player(e.track) ? Source::Player : Source::Direct};
    if (e.kind==delivery::Kind::Attack) {
        g.packed=e.packed;
        g.manual=e.manual;
        g.fifth=e.fifth;
        if (e.origin==delivery::Origin::Keyboard) g.origin=opxy::player::NoteSource::KeyboardNote;
        if (e.origin==delivery::Origin::Midi) g.origin=opxy::player::NoteSource::MidiNote;
    } else g.tag=e.tag;
    const auto decision=bank->seq.receive(now,g);
    if (!bank->notes.attached()) retire();
    return decision==Decision::Replaced;
}

// Bind at the project boundary, before the next record is read. Drop the old
// lease before invalidating storage so even an interrupted reload silences our copies.
bool foreground(modular::SharedPage*,modular::FocusReader);
bool panelTurn(u32,u32,const opxy::i32*,bool);
void prepare() {
    // Registration is idempotent and binds resident functions, never project data.
    // The musical service can still run if another client owns the screen.
    modular::installNotePages(foreground,panelTurn);
    if (token) {
        if (!delivery::detach(token)) return;
        token=0;
    }
#if LO_HOCKET
    constexpr auto role=delivery::Role::Transform;
    constexpr auto editor=listen;
#else
    constexpr auto role=delivery::Role::Observe;
    constexpr auto editor=nullptr;
#endif
    token=delivery::attach({delivery::version,role,update,receive,retire,editor});
    if (!token || installed) return;
    installed=project_records::install(modular::description<client>());
    if (!installed && delivery::detach(token)) token=0;
}
} // namespace liminal::port
#include "GuiBridge.inc"
#include "Endpoint.inc"
