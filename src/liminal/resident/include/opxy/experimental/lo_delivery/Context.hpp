#ifndef LIMINAL_DELIVERY_CONTEXT_HPP
#define LIMINAL_DELIVERY_CONTEXT_HPP
#include <opxy/core/Types.hpp>

// Read-only timing and track state. Project selection is serialized with note delivery.
namespace liminal::port {
using opxy::u8;
using opxy::u32;
struct Reading {
    u32 project, generation, position, tempo;
    __UINT64_TYPE__ micros;
    u8 slots[8], muted;
    bool playing;
};
bool read(Reading&);
bool silent();
bool player(u32 track);
}
#endif
