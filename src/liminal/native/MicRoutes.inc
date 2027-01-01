namespace liminal::mic {
void note(void*,unsigned,unsigned,unsigned);
// A single synchronous gesture. Only Hocket Note stacks latched Hum keys.
bool moveDirect(unsigned t,unsigned from,unsigned to,unsigned velocity) {
    auto* s=port::session();
    if (t>=8) return false;
    if (!s) {
        note(nullptr,t,from,0);
        note(nullptr,t,to,velocity);
        return true;
    }
    auto& feed=s->view();
    if (feed.moving) return false;
    namespace n=morphcapture::note;
    const unsigned mode=feed.target && !feed.paused && feed.target->enabled
        ? unsigned(feed.target->routes.row[t].enabled) : unsigned(n::Off);
    if (mode==n::Note) return false;
    n::HumMove shift{t,from,to};
    feed.moving=mode!=n::Off ? &shift : nullptr;
    note(nullptr,t,from,0);
    note(nullptr,t,to,velocity);
    feed.moving=nullptr;
    return true;
}
}
