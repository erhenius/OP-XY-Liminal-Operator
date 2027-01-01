// Feed the RC3 drawing body from a snapshot. All edits remain on the serialized note owner.
#pragma once
#include "Grey.hpp"
#include "pp_engine.hpp"
namespace liminal::modular {
struct PrintPanel {
    const pp::Pass* pass{};
    const char* status{};
    unsigned selected{},setting{},scope{},shift_ticks{},origin{};
    bool settings{},listen{},shiftHeld{};
    struct Preview { bool playing{}; unsigned phase{}; } preview;
    unsigned tracks() const { return selected; }
    const pp::Pass* panel_take() const { return pass; }
    bool draw(field::Grey& g) const {
        using namespace pp;
        using G=field::Grey;
        constexpr const char* labels[]={"1/4","1/2","3/4","1","2","3","4","5","6","7","8","12","16"};
        constexpr U cell=0xff232323,grey=0xffaaaaaa,white=0xffeeeeee;
        if (scope>=3 || setting>=sizeof(labels)/sizeof(*labels) || origin>=8) return false;
        if (pass && (!pass->length || pass->length>16*384 || shift_ticks>=pass->length)) return false;
        if (pass) for (const auto& lane:pass->lanes) if (lane.count>Capacity) return false;
#include "PrintBody.inc"
        return g.valid;
    }
};
} // namespace liminal::modular
