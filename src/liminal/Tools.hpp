#pragma once
#include "SharedPage.hpp"
#include <opxy/core/Types.hpp>
#if LO_MORPH
#include "Project.hpp"
#include "Motion.hpp"
#endif
#if LO_MIC
#include "menu.hpp"
#include "MicPage.hpp"
#endif
#if LO_HOCKET || LO_PRINT
#include "NoteSession.hpp"
#endif
#if LO_PRINT
#include "SessionWriter.hpp"
#include "PrintPanel.hpp"
#endif

namespace liminal::modular {
static_assert(LO_MORPH || LO_HOCKET || LO_PRINT || LO_MIC);

// Receive resolved gestures, never raw track-down edges. The platform retains hold/chord handling.
struct Panels {
    Panel latched{Panel::Stock};
    unsigned owner{8};
    void close() { latched=Panel::Stock; owner=8; }
    void select(unsigned track) { if (owner!=track) close(); }
    Panel tap(unsigned track,unsigned page,bool plainShortActiveTap) {
        select(track);
        if (!plainShortActiveTap || track>=8) return Panel::Stock;
        if (latched!=Panel::Stock) { close(); return Panel::Stock; }
        if (LO_MORPH && page>=1 && page<=3) latched=Panel::Morph;
        if (LO_HOCKET && page==4) latched=Panel::Hocket;
        if (latched!=Panel::Stock) owner=track;
        return latched;
    }
    static constexpr Panel tempo(bool shiftAtPress,opxy::u32 elapsedUs) {
        const bool held=elapsedUs>=1000000;
        return shiftAtPress ? (LO_MIC ? Panel::Mic : Panel::Stock)
                            : (LO_PRINT && held ? Panel::Print : Panel::Stock);
    }
};
#if LO_MORPH
using MorphProject=morphcapture::storage::Project;
static_assert(morphcapture::storage::kDefaultSavedBytes==7136);
#endif
#if LO_MIC
struct Mic {
    field::Music music;
    field::Menu menu{};
    performance::Route route{};
    explicit Mic(field::NotePort out):music(out) {}
};
#endif
} // namespace liminal::modular
