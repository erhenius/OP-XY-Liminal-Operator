/// Mic Triggers owns its menu and listening state separately. The shared screen
/// borrows a frame only while this explicit menu is open.
#include "Front.hpp"
#include "MicPort.hpp"
#include "SharedPage.hpp"
namespace liminal::mic {
namespace {
using namespace modular;
using opxy::u32;
performance::Front front{};
bool captured,tempoDown,drawn;
u32 last;
bool file(unsigned index,field::Saved& data,bool write) {
    return settings(index,&data,sizeof data,write);
}
bool ready() {
    return front.live && current(front.project,front.revision);
}
void dismiss() {
    drawn=false;
    front.panel->dismiss();
}
bool present(SharedPage* page,FocusReader focus) {
    if (!front.live || !front.panel->visible()) return false;
    u32 track,module;
    if (!ready()) { dismiss(); return false; }
    // A transient compositor miss during Shift/Tempo release revokes editing,
    // not the request to show the menu. Never renew the deadline on a miss.
    if (!page || !focus || !focus(track,module) || track>=8) {
        drawn=false;
        return false;
    }
    const auto ticket=page->begin(Panel::Mic,track);
    if (!ticket) { drawn=false; return false; }
    field::Grey canvas{page->frame.texts,page,SharedPage::fill,SharedPage::span};
    front.panel->draw(canvas,liminal_panel_ms());
    drawn=canvas.active && canvas.valid && page->present(ticket,nullptr,0,page->frame.texts);
    if (drawn) last=liminal_panel_ms();
    else { page->release(ticket); dismiss(); }
    return drawn;
}
bool writable() {
    if (!front.panel->visible()) return false;
    if (!ready() || liminal_panel_ms()-last>=350u) { dismiss(); return false; }
    return drawn;
}
}

void frame(unsigned project,unsigned generation,unsigned track,bool instrument,bool playable,bool idle) {
    if (front.live && (!project || front.project!=project || front.revision!=generation)) {
        // Old gates belong to the previous project. Do not send offs to its successor.
        reset();
        front.reset();
        drawn=false;
        liminal_mic_panel_update();
    }
    if (!project) return;
    if (!front.panel) {
        if (!idle || !modular::installPage(modular::Panel::Mic,present) ||
            !front.begin({nullptr,note,available,move},file)) return;
    }
    front.update(project,generation,track,instrument,playable,idle,file,lowest);
    if (front.panel->visible() && liminal_panel_ms()-last>=350u) dismiss();
    liminal_mic_panel_update();
}
bool key(const opxy::u32* event,bool eligible,bool shift,unsigned track) {
    if (!event || !front.panel) return false;
    const auto code=event[0];
    const bool down=event[1]!=0;
    if (code==1) {
        // Decide on first press. Even if Shift, page or project changes, the
        // same owner receives the release. Never steal an ordinary Tempo hold.
        if (!down) {
            const bool used=captured;
            captured=tempoDown=false;
            return used;
        }
        if (tempoDown) return captured;
        tempoDown=true;
        if (front.panel->visible()) { dismiss(); captured=true; return true; }
        if (!shift || !eligible || track>=8 || !ready()) return false;
        drawn=false;
        last=liminal_panel_ms();
        front.requested=true;
        captured=front.panel->open(track); return captured;
    }
    if (down && code>=6 && code<=13 && front.panel->visible() && !writable()) return false;
    return front.key(event,eligible);
}
bool turn(opxy::u32 track,opxy::u32 slot,const opxy::i32* event,bool) {
    if (track>=8 || !event || !front.panel || !writable()) return false;
    if (slot>23 && (slot<32 || slot>35)) return false;
    // The original menu bounds signed detents and ignores partial movement.
    return front.turn(slot,event,false);
}
bool piano(unsigned track,unsigned pitch,unsigned velocity) {
    if (!front.panel || track>=8 || pitch>=128 || velocity>127) return false;
    const bool mayLearn=!velocity || !front.panel->visible() || writable();
    if (mayLearn && front.piano(track,pitch,velocity)) return true;
    if (velocity) takeover(track,pitch);
    return false;
}
bool heldHum() {
    if (!front.live) return false;
    const auto& music=front.panel->mic();
    return music.cfg.mode==field::Hum && music.cfg.hold && !music.step;
}
void stop() {
    if (front.live) front.panel->stopNotes();
}
}
