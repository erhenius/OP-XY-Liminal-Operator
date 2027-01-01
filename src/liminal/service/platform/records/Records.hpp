#pragma once
#include <opxy/core/Types.hpp>

// Test contract for serialized project operations. All names and callbacks live for the build.
// One owner can accept an old key as an alias. No implicit registration, heap or AUX state.
namespace project_records {
using opxy::u8;
using opxy::u32;
struct Owner {
    const char* key;
    const char* previous;
    u32 limit;
    void (*leave)();
    bool (*enter)(const u8* data, u32 bytes, bool previous, u32 copy);
    bool (*save)(u8* data, u32 capacity, u32& bytes);
    void (*copied)(u32 copy);
};
bool install(Owner owner);
void leave();
const char* key(bool previous);
u32 capacity();
bool enter(const u8* data, u32 bytes, bool previous, u32 copy);
void copied(u32 copy);
const char* active();
bool save(u8* data, u32 capacity, u32& bytes);
}
