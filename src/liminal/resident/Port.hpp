#ifndef LIMINAL_NATIVE_PORT_HPP
#define LIMINAL_NATIVE_PORT_HPP
#include <opxy/core/Types.hpp>

// Only the platform adapter may read stock state or submit to the audio queue.
// Neither the provider nor a tool looks up an OS symbol.
namespace liminal::port {
using opxy::u8;
using opxy::u32;
struct Packet {
    void* queue;
    u32 type;
    const u8* bytes;
    u32 size, flags, src, dst;
};
constexpr u32 on=0x98, off=0x99, clear=0xa7;
void* queue();
u32 forward(const Packet&);
void tick(u32 delta,bool stop,bool acquire);
u32 begin(u32 track,u32 key,u32 source,const void* event);
void end(u32 previous);
}
#endif
