// Private, synchronous SDK 2 GUI boundary. One owner. No callbacks from audio.
#pragma once
#include "Selection.hpp"
#include <opxy/ui/Frame.hpp>
#if LO_PRINT
#include "SessionWriter.hpp"
#endif
namespace liminal::ui {
using opxy::u8;
using opxy::u32;
using opxy::i32;
using opxy::draw::Node;
using opxy::draw::Text;
enum class Page : u8 { None, Hocket, Print };
struct Focus {
    u32 track, module; // instrument 0..7, M1..4. Report the physical page before stock handles down.
    bool system;       // explicit Print settings entry
};
#if LO_PRINT
// The editor grants short-lived views only inside a serialized transaction.
// A sink must provide isolated audition voices, never feed the capture tap.
struct Editor {
    void* ctx;
    bool (*read)(void*,pp::Scene&);
    bool (*view)(void*,u32,const pp::Scene&,pp::View&);
    bool (*identity)(void*,u32,u32);
    bool (*shared)(void*,const pp::Scene&,u32,u32);
    void (*sync)(void*);
    void (*commit)(void*,const u8*,u32);
    bool ready() const { return read && view && identity && shared && sync && commit; }
    bool scene(pp::Scene& s) const { return ready() && read(ctx,s); }
    bool track(u32 t,const pp::Scene& s,pp::View& v) const { return view(ctx,t,s,v); }
    bool pitch_identity(u32 t,u32 k) const { return identity(ctx,t,k); }
    bool other_ref(const pp::Scene& s,u32 t,u32 slot) const { return shared(ctx,s,t,slot); }
    void sync_writes() const { sync(ctx); }
    void publish(const u8* rows,u32 tracks) const { commit(ctx,rows,tracks); }
};
struct Listen {
    void* ctx;
    void (*start)(void*,u32,pp::Gate);
    void (*release)(void*,u32,u32,u8);
    bool ready() const { return start && release; }
    void on(u32 t,pp::Gate g) const { start(ctx,t,g); }
    void off(u32 t,u32 k,u8 tag) const { release(ctx,t,k,tag); }
};
#endif
struct Surface {
    void* ctx;
    bool (*focus)(void*,Focus&); // false if another menu owns the surface
    bool (*begin)(void*,Page);
    bool (*present)(void*,const Node*,u32,const Text (&)[48]); // copied before return
    void (*dismiss)(void*);
#if LO_PRINT
    void (*fill)(void*,int,int,int,int,unsigned);
    Editor editor;
    Listen listen;
    bool (*preferences)(void*,u32,bool); // success requires verified persistence
#endif
};
bool connect(const Surface&); // bind once, before key dispatch
void disconnect();
Page visible();
}
