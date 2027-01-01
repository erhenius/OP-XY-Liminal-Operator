#pragma once
#include <opxy/experimental/lo_delivery/Delivery.hpp>
#include "NoteSession.hpp"

namespace liminal::port {
using opxy::u32;
// A frontend may borrow its live session only within the serialized dispatch context.
struct Terminal {
    bool sendOn(u32 track,u32 key,u32 velocity);
    void sendOff(u32 track,u32 key);
};
using Session=modular::Notes<Terminal>;
Session* session();
[[nodiscard]] bool publish();
}
