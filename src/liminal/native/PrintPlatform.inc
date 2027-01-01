// Included only in the SDK platform adapter of Print selections.
#include <Barrier.hpp>
@DECLARATIONS@
@TYPES@
namespace opxy::platform::r31 {
@SYMBOLS@
}
#ifdef OPXY_LIMINAL_BARS
extern "C" bool sdk_bar_has_parked(const void*,unsigned) __asm__("sdk_bar_has_parked");
#endif
namespace liminal::printing {
u32 projectTempo() { return opxy::platform::project_bpm_x10(); }
namespace {
using namespace opxy::platform;
using namespace pp;

bool unavailable(const Scene& scene,u32 track) {
    if (track>=8 || !scene.project || word(r31::loading) ||
        word(r31::projectPtr)!=scene.project || word(r31::generation)!=scene.generation)
        return true;
#ifdef OPXY_LIMINAL_BARS
    // A parked BAR bank assumes a single pattern. Do not append or delete here.
    return sdk_bar_has_parked(at<const void>(scene.project),track);
#else
    return false;
#endif
}

@EDITOR@
Editor editor;
unsigned setting,listen;
@PREFERENCES@
}
bool scene(void*,pp::Scene& s) { return editor.scene(s); }
bool view(void*,u32 t,const pp::Scene& s,pp::View& v) { return editor.track(t,s,v); }
bool identity(void*,u32 t,u32 k) { return t<8 && k<128 && editor.pitch_identity(t,k); }
bool shared(void*,const pp::Scene& s,u32 t,u32 slot) {
    return slot>=pp::MaxSlots || unavailable(s,t) || editor.other_ref(s,t,slot);
}
void sync(void*) { editor.sync_writes(); }
void commit(void*,const u8* rows,u32 tracks) { editor.publish(rows,tracks); }

// Re-read both RC3 slots once, with transport stopped, before accepting notes.
void restore(u32& span,bool& enabled) {
    pref_slot=seq=0;
    setting=4;
    listen=1;
    load_prefs();
    span=setting;
    enabled=listen!=0;
}
bool persist(void*,u32 span,bool enabled) { return span<13 && save(span,enabled); }
}
