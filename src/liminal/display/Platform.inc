// Inside the SDK GUI unit. Only this boundary knows the stock screen registry.
// These operations use the same screen constructor, lazy artwork load and
// solid-line primitive as the SDK master panel. No machine or player record.
#include "../runtime/Registration.hpp"
#include "../display/ExtendedRetained.hpp"
namespace liminal::panel {
namespace {
using opxy::u32;
using opxy::i32;
using opxy::platform::Address;
namespace screen=opxy::screen;
using Page=modular::SharedPage;
using Renderer=screen::ExtendedRetained<Page::Frame>;
using Object=Renderer::Object;
struct Art {
    inline static constexpr const char* ids[]={
@IDS@    };
};
static_assert(sizeof(Art::ids)/sizeof(*Art::ids)==Page::Frame::node_count+48+8);
constexpr char asset[]="liminal.svg";
@INPUT@
Page canvas;
modular::Presenters presenters;
Object object;
u32 slot;
bool attempted,bound,show;
const screen::Document* document;
bool focus(u32& t,u32& m) {
    using namespace opxy::platform;
    if (word(kProjectLoading) || word(kScreen) || !byte(kInputEnabled)) return false;
    t=byte(kSelectedTrack);
    m=word(kInstrumentPageWord)+1;
    return t<8 && m && m<=4;
}
void init(Object* o) {
    bound=false;
    screen::clear(o);
    if (!o->base.svg) return;
    Renderer::bind<Art>(o);
    for (auto* node:o->nodes) if (!node) return;
    for (auto* text:o->texts) if (!text) return;
#if LO_MORPH
    for (u32 i=0;i<4;++i) if (!o->geometry[i]) return;
#endif
    document=o->base.svg;
    bound=true;
}
#if LO_PRINT || LO_MIC
void line(int x,int y,int w,unsigned grey) {
    const u32 color=0xff000000u|(0x010101u*grey);
    // RC3 Print and Mic use inclusive horizontal spans. Input is clipped
    // by SharedPage before it reaches the renderer.
    i32 a[2]={1024*x,1024*y}, b[2]={1024*(x+w-1),1024*y};
    opxy::platform::stock<void(i32*,i32*,const u32*)>(OPXY_STOCK(8d51f97e))(a,b,&color);
}
#endif
void frame(Object* o,i32) {
    if (!show || o!=&object || !bound || o->base.svg!=document || !canvas.valid) return;
    show=false;
#if LO_PRINT || LO_MIC
    for (u32 i=0;i<canvas.used;++i) {
        const auto& box=canvas.boxes[i];
        for (int j=0;j<box.h;++j) line(box.x,box.y+j,box.w,box.shade);
    }
#if LO_MIC
    for (u32 i=0;i<canvas.lines;++i) {
        const auto& r=canvas.eye[i];
        for (int j=0;j<r.n;) {
            const int start=j;
            const int grey=r.pixels[j++]>>4;
            while (j<r.n && (r.pixels[j]>>4)==grey) ++j;
            line(r.x+start,r.y,j-start,grey*17);
        }
    }
#endif
#endif
    Renderer::apply(o,canvas.frame);
    screen::draw(&o->base);
}
screen::VTable<Renderer> methods;
char* construct(char* memory,u32 number) {
    if (memory!=reinterpret_cast<char*>(&object)) return nullptr;
    return reinterpret_cast<char*>(screen::construct(&object,number,256,asset,&methods));
}
const opxy::platform::Screen display={reinterpret_cast<char*>(&object),sizeof(Object),
    reinterpret_cast<const char*>(&methods),asset,construct};
opxy::platform::Record record(u32 id) {
    return {nullptr,nullptr,"liminal",nullptr,reinterpret_cast<const char*>(Address(id)),0};
}
bool available() {
    if (!attempted) {
        attempted=true;
        methods={&screen::destroy<Object>,&screen::destroy<Object>,
                 screen::kStock8.pointer(),frame,init,screen::kStock20.pointer()};

        // The build excludes reservations. The live registry is authoritative.
        static constexpr opxy::u8 candidates[]={@SLOTS@};
        for (u32 id:candidates) {
            const auto r=record(id);
            if (sdk_register_screen(&r,&display)==1) { slot=id; break; }
            if (object.base.vtable || object.base.loader) return false;
        }
        if (!slot) return false;
        if (!object.base.svg)
            opxy::platform::stock<void(screen::Base*)>(OPXY_STOCK(8d520ce0))(&object.base);
        if (object.base.svg && !bound) {
            // Match the loader's letter spacing pass on newly parsed captions.
            opxy::platform::stock<void(const void*)>(OPXY_STOCK(8d521028))(object.base.svg);
            init(&object);
        }
    }
    if (!slot || !bound || !document || document!=object.base.svg) return false;
    const auto r=record(slot);
    return sdk_screen_ready(&r,&display)==1;
}
u32 select(u32 selected) {
    show=false;
    u32 t{},m{};
    const bool ok=selected && (selected<255 || selected>=opxy::platform::kFirstModPage) && focus(t,m) && available() && selected!=slot;
    show=presenters.present(ok?&canvas:nullptr,focus) && ok && canvas.showing(t);
    return show?slot:0;
}
}
}
#if LO_HOCKET || LO_PRINT
bool liminal::modular::installNotePages(FrameOwner draw,TurnOwner move) {
    return liminal::panel::presenters.installNotes(draw,move);
}
namespace liminal::panel {
bool turn(u32 track,u32 slot,const i32* event,bool shift) {
    const auto offer=presenters.turn;
    return offer && offer(track,slot,event,shift);
}
}
#endif
#if LO_MORPH || LO_MIC
bool liminal::modular::installPage(Panel tool,FrameOwner client) {
    return liminal::panel::presenters.install(tool,client);
}
#endif
opxy::u32 opxy::platform::liminalPage(opxy::u32 selected) {
    return liminal::panel::select(selected);
}
