namespace liminal::port {
bool panelActive();
#ifdef LIMINAL_PLAYER_TAP
bool playerPending();
void observePlayer(const u32*,u32,u32,bool,u32);
#endif
bool panelNeedsFrame();
bool panelKey(const u32*,bool,bool,bool,u32,void (*)(const u32*),u32);
void panelTick(u32,bool);
bool panelTurn(u32,u32,const i32*,bool);
}
namespace {
u32 liminalGuiTime() {
    extensions::Time now{};
    stock<void(extensions::Time*)>(OPXY_STOCK(8d5be3a0))(&now);
    return u32(now);
}
#ifdef LIMINAL_PLAYER_TAP
void liminalObserve(const u32* e) {
    if (!liminal::port::playerPending()) return;
    const bool plain=byte(kInputEnabled) && !shift_held() && (!e || (!e[1] && unmodified(e[0])));
    liminal::port::observePlayer(e,word(kScreen),byte(kSelectedTrack),plain,liminalGuiTime());
}
#endif
void liminalGuiFrame() {
#ifdef LIMINAL_PLAYER_TAP
    liminalObserve(nullptr);
#endif
    if (liminal::port::panelNeedsFrame())
        liminal::port::panelTick(liminalGuiTime(),shift_held());
}
bool liminalGuiKey(const u32* event,void (*replay)(const u32*)) {
#ifdef LIMINAL_PLAYER_TAP
    if (event) liminalObserve(event);
#endif
    if (!event || !liminal::port::panelActive()) return false;
    const u32 key=event[0];
    const u32 hudTrack=0;
    const bool plain=hudTrack || (key>=14 && key<=21) || (key>=10 && key<=13 && event[1]);
    return liminal::port::panelKey(event,byte(kInputEnabled)!=0,plain && unmodified(key),
                                   shift_held(),liminalGuiTime(),replay,hudTrack);
}
}
