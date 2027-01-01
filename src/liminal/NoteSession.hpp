#pragma once
#include "Selection.hpp"
#if LO_HOCKET || LO_PRINT
#include "routing/FinalNotes.hpp"
#include "Storage.hpp"
#endif
#if LO_HOCKET
#include "HocketRoutes.hpp"
#endif
#if LO_PRINT
#include "FinalCapture.hpp"
#endif

namespace liminal::modular {
#if LO_HOCKET || LO_PRINT
template<class Output> class Notes {
#if LO_HOCKET
    note::Feed feed_{};
    note::HocketRoutes routes_{};
#else
    routing::NoRoutes routes_{};
    routing::PrintBinding binding_{};
#endif
#if LO_PRINT
    pp::History history_{};
    pp::FinalCapture capture_{history_};
#else
    routing::NoCapture capture_{};
#endif
    routing::FinalNotes<decltype(routes_),decltype(capture_),Output,LO_HOCKET!=0> bus_;
    NoteRecord project_{};
    const Storage* store_{};
    opxy::u32 epoch_{};
    bool bound_{};
    bool current() const {
        return bound_ && store_ && store_->ready() && epoch_==store_->epoch();
    }
    bool ready() {
        if (current()) return true;
        close();
        return false;
    }

public:
    explicit Notes(Output& terminal):bus_(routes_,capture_,terminal) {
#if LO_PRINT
        constexpr unsigned defaultPass=4; // RC3 starts with two bars.
        static_assert(sizeof(pp::sizes)>defaultPass);
        history_.init(defaultPass,true);
#endif
    }
    Notes(const Notes&)=delete;
    Notes& operator=(const Notes&)=delete;
    routing::PrintBinding& binding() {
#if LO_HOCKET
        return feed_.prints;
#else
        return binding_;
#endif
    }
    bool attached() const { return current(); }
    const NoteRecord& record() const { return project_; }
#if LO_PRINT
    pp::History& take() { return history_; }
#endif
#if LO_HOCKET
    const note::Feed& view() const { return feed_; }
    bool edit(unsigned t,unsigned knob,bool shift,int delta) {
        if (!ready() || t>=8 || knob>=4 || !delta) return false;
        project_.routes.row[t].edit(feed_.editor,knob,shift,delta);
        feed_.invalidate();
        return feed_.flush(project_.routes);
    }
    void listen(unsigned track,unsigned key) {
        if (ready()) feed_.editor.listen(track,key);
    }
    void leavePage() { feed_.editor={}; }
    void click(unsigned t,unsigned knob) {
        if (!ready() || t>=8 || knob>=4) return;
        project_.routes.row[t].click(feed_.editor,t,knob);
        feed_.invalidate();
        feed_.flush(project_.routes);
    }
#endif
    // Deliberately independent of the existence, preset state and activation of AUX Morph.
    // Storage must outlive the session. Its epoch invalidates all old save and playback rights.
    bool open(const Storage& storage,const opxy::u8 (&slots)[8]) {
        close();
        if (!storage.ready()) return false;
        const auto& validated=storage.settings();
        for (auto slot:slots) if (slot>=16) return false;
        for (auto& row:validated.routes.row) {
            if (!validRoute(row)) return false;
        }
        project_=validated;
#if LO_HOCKET
        if (!routes_.connect(feed_)) return false;
        feed_.flush(project_.routes);
#endif
        binding().follow(project_.marks,slots,true);
        store_=&storage;
        epoch_=storage.epoch();
        bound_=true;
        return true;
    }
    void close() {
        if (!bound_) return;
        bus_.reset();
        binding().detach();
#if LO_HOCKET
        routes_.disconnect(feed_);
#endif
        bound_=false;
        store_=nullptr;
    }
    bool select(const opxy::u8 (&slots)[8]) {
        if (!ready()) return false;
        for (auto slot:slots) if (slot>=16) { close(); return false; }
        binding().follow(project_.marks,slots,true);
        bus_.selectPrinted(binding().active());
        return true;
    }
    template<class Owner> bool publish(Owner& client) const {
        return current() && &client.store()==store_ && client.publish(epoch_,
                      LO_HOCKET ? &project_.routes : nullptr,
                      LO_PRINT ? &project_.marks : nullptr);
    }
    bool save(const Storage& storage,opxy::u8* bytes,opxy::u32 capacity,opxy::u32& count) const {
        return current() && store_==&storage && storage.save(bytes,capacity,count,
                                      LO_HOCKET ? &project_.routes : nullptr,
                                      LO_PRINT ? &project_.marks : nullptr);
    }
    bool advance(routing::Frame frame) {
        if (!ready()) return false;
        frame.printed=binding().active();
        return bus_.advance(frame);
    }
    bool observe(const routing::Gate& gate,bool& replaced) {
        replaced=false;
        if (!ready()) return false;
        bus_.selectPrinted(binding().active());
        return bus_.observe(gate,&replaced);
    }
    void clear(unsigned track) { if (ready() && track<8) bus_.clear(track); }
};
#endif
} // namespace liminal::modular
