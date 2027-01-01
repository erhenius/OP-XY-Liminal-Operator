// Use Open-XY's generated synth and release-test engine. The host chooses one probe voice.
// The stock allocator and the transport across the two processors are deliberately absent.
#include "voice.cpp"
#include <cassert>
opxy::u32 sdk_synth_title_slot(opxy::u32,opxy::u32 i) { return i; }

namespace {
void* handle{};
}
extern "C" int renderProbe(bool attack) {
    if (attack) {
        assert(!handle);
        handle=probe_factory(0);
        probe_start(handle);
    } else {
        assert(handle);
        const auto table=*static_cast<const void* const* const*>(handle);
        reinterpret_cast<int(*)(void*)>(const_cast<void*>(table[7]))(handle);
    }
    opxy::i32 block[64]{},params[8]{};
    probe_render(handle,block,params);
    for (auto sample:block) assert(sample==block[0]);
    if (!attack) {
        probe_destroy(handle);
        handle=nullptr;
    }
    return block[0];
}
