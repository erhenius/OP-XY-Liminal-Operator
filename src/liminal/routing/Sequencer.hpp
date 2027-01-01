// One serialized provider per instrument bank. Supply resolved gates, never raw player input.
#pragma once
#include "FinalNotes.hpp"
#include "FreeClock.hpp"

namespace liminal::routing {
struct Snapshot {
    u32 generation, position96, bpm10;
    u8 muted;
    bool playing;
    __UINT64_TYPE__ micros;
};

// Only Replaced gives the client ownership of the original event.
enum class Decision { Ignored, Forward, Replaced };

class Endpoint {
    template<class> friend class Sequencer;
    const void* owner_{};
    bool busy_{};
public:
    Endpoint()=default;
    Endpoint(const Endpoint&)=delete;
    Endpoint& operator=(const Endpoint&)=delete;
};

// Owner, session, terminal and storage must outlive the connection. No locking or allocation.
// Ported from the RC3 NativeNotes clock policy. The caller supplies both time sources.
template<class Session> class Sequencer {
    using Wide=__UINT64_TYPE__;
    static constexpr u32 maxDelta=0x007fffffu;
    static constexpr u32 ratio=hardware::kStockTicksPerQuarter/hardware::kTicksPerQuarter96;
    static constexpr u32 divisor=hardware::kStockTicksPerQuarter/hardware::kPlayerStepsPerQuarter;
    static_assert(ratio==20 && divisor==8);
    Endpoint& endpoint_;
    Session& session_;
    Snapshot last_{};
    FreeClock clock_{};
    Wide recorder_{}, song_{};
    u32 step_{}, phase_{};

    struct Guard {
        Endpoint& endpoint;
        explicit Guard(Endpoint& e):endpoint(e) { e.busy_=true; }
        ~Guard() { endpoint.busy_=false; }
    };
    bool available() const { return endpoint_.owner_==this && !endpoint_.busy_; }
    static bool valid(const Snapshot& s) { return s.bpm10>=200 && s.bpm10<=3000; }
    bool detach() {
        session_.close();
        endpoint_.owner_=nullptr;
        return false;
    }
    bool update(Snapshot now, u32 delta, bool stop) {
        if (!session_.attached() || !valid(now) || now.generation!=last_.generation ||
            delta>maxDelta || (!now.playing && !last_.playing && now.micros<last_.micros)) return detach();
        if (stop) now.playing=false;
        if (now.playing || last_.playing || stop) {
            clock_.reset(now.micros,now.bpm10);
            if (!now.playing) delta=0;
        } else if (!clock_.elapsed(now.micros,now.bpm10,delta)) return detach();
        if (!last_.playing || !now.playing) recorder_=song_=0;
        if (now.playing) {
            const u32 ticks=last_.playing ? now.position96-last_.position96 : 0;
            if (ticks>maxDelta/ratio) return detach();
            // The two clocks cover the same interval. Advance only the high-water mark.
            const Wide before=recorder_>song_ ? recorder_ : song_;
            recorder_+=delta;
            song_+=ticks*ratio;
            delta=u32((recorder_>song_ ? recorder_ : song_)-before);
        }
        phase_+=delta;
        step_+=phase_/divisor;
        phase_%=divisor;
        last_=now;
        if (!session_.advance({step_,now.position96,now.bpm10,now.muted,now.playing,0,stop}))
            return detach();
        return true;
    }

public:
    Sequencer(Endpoint& e,Session& s):endpoint_(e),session_(s) {}
    Sequencer(const Sequencer&)=delete;
    Sequencer& operator=(const Sequencer&)=delete;
    ~Sequencer() { disconnect(); }
    template<class Store>
    [[nodiscard]] bool start(const Store& project,const u8 (&slots)[8],Snapshot now,u32 phase=0) {
        if (endpoint_.owner_ || endpoint_.busy_ || session_.attached() || !valid(now) || phase>=divisor)
            return false;
        Guard guard(endpoint_);
        if (!session_.open(project,slots)) return false;
        endpoint_.owner_=this;
        clock_.reset(now.micros,now.bpm10);
        recorder_=song_=step_=0;
        phase_=phase;
        last_=now;
        return update(now,0,false);
    }
    void disconnect() {
        if (!available()) return;
        Guard guard(endpoint_);
        detach();
    }
    [[nodiscard]] bool advance(Snapshot now,u32 delta1920=0,bool stop=false) {
        if (!available()) return false;
        Guard guard(endpoint_);
        return update(now,delta1920,stop);
    }
    [[nodiscard]] Decision receive(Snapshot now,const Gate& g) {
        if (!available() || (g.source!=Source::Player && g.source!=Source::Direct))
            return Decision::Ignored;
        Guard guard(endpoint_);
        bool replaced=false;
        if (!update(now,0,false) || !session_.observe(g,replaced)) return Decision::Ignored;
        return replaced ? Decision::Replaced : Decision::Forward;
    }
    [[nodiscard]] bool select(const u8 (&slots)[8]) {
        if (!available()) return false;
        Guard guard(endpoint_);
        return session_.select(slots) || detach();
    }
    [[nodiscard]] bool clear(u32 track) {
        if (!available() || track>=hardware::kInstrumentTracks) return false;
        Guard guard(endpoint_);
        if (!session_.attached()) return detach();
        session_.clear(track);
        return true;
    }
};
} // namespace liminal::routing
