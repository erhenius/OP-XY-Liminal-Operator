// Platform handoff. Clock work is skipped when both interfaces are idle.
namespace liminal::port {
namespace {
struct Guard {
    ui::Gui& gui;
    explicit Guard(ui::Gui& panel):gui(panel) { gui.busy=true; }
    ~Guard() { gui.busy=false; }
};
Session* borrow(Reading& r) {
    auto* s=session();
    if (!s || !sample(r) || bank->project!=r.project || bank->generation!=r.generation)
        return nullptr;
    return s;
}
}
bool panelActive() {
    return bank && !bank->gui.busy && (bank->gui.mounted || bank->gui.owned);
}
bool panelNeedsFrame() {
    if (!bank || !bank->running) return false;
    const auto& g=bank->gui;
    return !g.busy && g.mounted && (g.page!=ui::Page::None || g.pending || g.tapping);
}
void panelTick(u32 now,bool shift) {
    Reading r{};
    auto* s=borrow(r);
    if (!s || !panelNeedsFrame()) return;
    auto& g=bank->gui;
    Guard lock(g);
    g.refresh(*s,r,now,shift);
}
bool panelKey(const u32* e,bool enabled,bool plain,bool shift,u32 now,void (*replay)(const u32*),u32 hudTrack) {
    if (!e || !panelActive()) return false;
    auto& g=bank->gui;
    const auto bit=e[0]<=21?1u<<e[0]:0;
    const bool paired=(bit&g.owned)!=0;
    if (e[1] && paired) return true;
    if (!e[1] && !paired && (e[0]<14 || e[0]>21)) return false;
    if (!e[1]) g.owned&=~bit;
    if (paired && e[0]==1 && !g.pending) return true;
    Reading r{};
    auto* s=borrow(r);
    if (!s || !g.mounted) return paired;
    Guard lock(g);
    if (!enabled) { g.close(*s); return paired; }
    // A swallowed release from the old presentation must never fire a new click.
    if (!e[1] && paired && e[0]>=14) return true;
    bool taken=g.key(*s,r,e,plain,shift,now,replay,hudTrack);
#if LO_HOCKET
    if (e[1] && e[0]>=14 && e[0]<=21 && g.tapping && g.page==ui::Page::None) {
        g.playerKey=e[0];
        g.playerSince=now;
        g.returning=false;
    }
    if (!e[1] && g.page==ui::Page::Hocket) g.playerKey=0;
#endif
    if (taken && e[1]) g.owned|=bit;
    if (!e[1] && e[0]==1) return taken;
    return e[1]?taken:paired;
}
#if LO_HOCKET
// Called only for a validated short tap on the active M4 instrument.
void playerReturn(u32 track) {
    if (track>=8 || !panelActive()) return;
    auto& g=bank->gui;
    if (!g.mounted || g.owned || g.pending || g.page!=ui::Page::None) return;
    Reading r{};
    auto* s=borrow(r);
    if (!s) return;
    Guard lock(g);
    ui::Focus f{};
    if (!g.context(f) || f.system || f.track!=track || (f.module!=1 && f.module!=4)) return;
    g.tapping=false;
    g.system=false;
    g.track=track;
    g.page=ui::Page::Hocket;
    g.paint(*s,false);
}
bool playerPending() {
    return bank && bank->running && bank->gui.playerKey;
}
void observePlayer(const u32* e,u32 screen,u32 selected,bool plain,u32 now) {
    if (!playerPending()) return;
    auto& g=bank->gui;
    const auto track=g.playerKey-14;
    if (!plain || selected!=track || (screen!=0 && screen!=36) ||
        (g.returning ? now-g.playerUp>=100000 : now-g.playerSince>=150000)) {
        g.playerKey=0;
        return;
    }
    if (e) {
        if (e[1] || e[0]!=g.playerKey || g.returning) { g.playerKey=0; return; }
        g.returning=true;
        g.playerUp=now;
        return; // Give stock its original key up before painting anything.
    }
    if (g.returning && screen==0 && g.mounted && !g.busy) {
        g.playerKey=0;
        playerReturn(track);
    }
}
#endif
bool panelTurn(u32 track,u32 slot,const opxy::i32* event,bool shift) {
    if (!panelNeedsFrame() || !event || (slot>=24 && (slot<32 || slot>=36))) return false;
    Reading r{};
    auto* s=borrow(r);
    if (!s) return false;
    Guard lock(bank->gui);
    const int raw=event[1];
    // Word 1 is signed. Motion between clicks still cancels a held push,
    // but must never edit, republish routes or advance the Print grid.
    const int steps=raw < -8 ? -8 : raw > 8 ? 8 : raw;
    return bank->gui.turn(*s,track,slot%4,steps,shift);
}
}
namespace liminal::ui {
bool connect(const Surface& surface) {
    if (!port::session() || port::bank->gui.busy || port::bank->gui.mounted ||
        !surface.focus || !surface.begin || !surface.present || !surface.dismiss) return false;
#if LO_PRINT
    if (!surface.fill) return false;
#endif
    port::bank->gui.out=surface;
    port::bank->gui.mounted=true;
    return true;
}
void disconnect() {
    if (!port::bank || port::bank->gui.busy) return;
    auto& g=port::bank->gui;
    port::Guard lock(g);
    // A foreground handoff ends audition but keeps undo until project retirement.
    g.close(port::bank->notes);
    g.mounted=false;
    g.out={};
}
Page visible() { return port::session()?port::bank->gui.page:Page::None; }
}
