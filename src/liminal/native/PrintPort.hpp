#pragma once
#include <opxy/core/Types.hpp>

namespace pp { struct Scene; struct View; }
namespace liminal::printing {
using opxy::u8;
using opxy::u32;
// Serialized GUI operations only. No machine sees the platform functions or queue.
u32 projectTempo();
bool scene(void*,pp::Scene&);
bool view(void*,u32,const pp::Scene&,pp::View&);
bool identity(void*,u32,u32);
bool shared(void*,const pp::Scene&,u32,u32);
void sync(void*);
void commit(void*,const u8*,u32);
void restore(u32& setting,bool& enabled);
bool persist(void*,u32 setting,bool enabled);
void start(u32 track,u32 key,u32 packed,u8 manual,u8 fifth);
void release(void*,u32 track,u32 key,u8 tag);
void arm();
}
