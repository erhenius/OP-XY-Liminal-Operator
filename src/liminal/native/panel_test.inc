#include "SharedPage.hpp"
#include "Surface.hpp"
#include <cstring>
#if LO_PRINT
#include "TestEditor.hpp"
#endif
namespace liminal::modular {
static Presenters registered{};
bool installNotePages(FrameOwner draw,TurnOwner move) {
    return registered.installNotes(draw,move);
}
}
namespace liminal::port {
void playerReturn(u32);
bool playerPending();
void observePlayer(const u32*,u32,u32,bool,u32);
bool panelKey(const u32*,bool,bool,bool,u32,void (*)(const u32*),u32);
}
namespace panel_test {
namespace ui=liminal::ui;
using ui::Page;
ui::Focus focus{0,4,false};
bool available=true,canDraw=true;
unsigned paints{},closes{},boxes{},nodes{};
ui::Text shown[48]{};
bool has(const char* label) {
    for (const auto& text:shown) if (!std::strcmp(text.chars,label)) return true;
    return false;
}
void press(u32 k,u32 us=50000) { key(k,true,0);
    // Keep real controller ticks going during a hold, including stopped transport.
    while (us>=100000) { clock_time+=100000; wake(); us-=100000; }
    key(k,false,us); }
bool turn(u32 k,int n,bool alt=false) {
    const i32 event[]={0,n};
    return mod::registered.turn(focus.track,k,event,alt);
}
#if LO_PRINT
Editor editor;
unsigned starts{},ends{};
bool prefs=true;
void hold() { press(1,1000000); }
void pass(unsigned pitch) {
    auto& h=io::session()->take();
    const u32 at=ticks96;
    assert(attack(1,pitch)==77);
    ticks96=at+12;
    assert(lift(1,pitch)==77);
    ticks96=at+h.span;
    wake();
}
#endif
ui::Surface display() {
    ui::Surface out{};
    out.focus=[](void*,ui::Focus& f){ f=focus; return available; };
    out.begin=[](void*,Page){ boxes=0; return canDraw; };
    out.dismiss=[](void*){ ++closes; };
    out.present=[](void*,const ui::Node* p,u32 n,const ui::Text (&labels)[48]) {
        ++paints;
        nodes=n;
        assert((p!=nullptr)==bool(n));
        if (n) assert(n==89 && p[0].x==0 && p[0].y==0);
        __builtin_memcpy(shown,labels,sizeof shown);
        for (const auto& text:labels) assert(std::memchr(text.chars,0,sizeof text.chars));
        return true;
    };
#if LO_PRINT
    out.fill=[](void*,int,int,int w,int h,unsigned){ assert(w>0 && h>0); ++boxes; };
    out.preferences=[](void*,u32,bool){ return prefs; };
    out.editor={nullptr,
        [](void*,pp::Scene& s){return editor.scene(s);},
        [](void*,u32 t,const pp::Scene& s,pp::View& v){return editor.track(t,s,v);},
        [](void*,u32 t,u32 k){return editor.pitch_identity(t,k);},
        [](void*,const pp::Scene& s,u32 t,u32 i){return editor.other_ref(s,t,i);},
        [](void*){editor.sync_writes();},
        [](void*,const u8* rows,u32 tracks){editor.publish(rows,tracks); memory[0x99]=rows[1];}
    };
    out.listen={nullptr,[](void*,u32 t,pp::Gate g){assert(t==1 && g.key==61); ++starts;},
                        [](void*,u32 t,u32 k,u8){assert(t==1 && k==61); ++ends;}};
#endif
    return out;
}
#if LO_HOCKET
void hocket() {
    focus={0,3,false};
    const u32 down[]={9,1,0,0}, up[]={9,0,0,0};
    assert(!io::panelKey(down,true,true,false,0,nullptr,0));
    assert(!io::panelKey(down,true,true,false,0,nullptr,2));
    assert(!io::panelKey(down,true,false,true,0,nullptr,1));
    assert(io::panelKey(down,true,true,false,0,nullptr,1));
    assert(io::panelKey(up,true,false,false,1,nullptr,0));
    assert(ui::visible()==Page::Hocket && nodes==89);
    press(9);
    assert(ui::visible()==Page::None);
    press(14); assert(ui::visible()==Page::None);
    io::playerReturn(0); // stale return on M3
    assert(ui::visible()==Page::None);
    focus.module=1;
    io::playerReturn(1); // different track
    assert(ui::visible()==Page::None);
    io::playerReturn(0);
    assert(ui::visible()==Page::Hocket);
    io::playerReturn(0);
    assert(ui::visible()==Page::Hocket);
    press(9); assert(ui::visible()==Page::None);
    focus.module=4;
    // Stock takes screen 36 while the active instrument is held on M4.
    const u32 td[]={14,1,0,0}, tu[]={14,0,0,0};
    for (u32 duration=70000;duration<=150000;duration+=80000) {
        assert(!io::panelKey(td,true,true,false,0,nullptr,0) && io::playerPending());
        ui::disconnect();
        io::observePlayer(nullptr,36,0,true,40000);
        io::observePlayer(tu,36,0,true,duration);
        focus.module=1;
        assert(ui::connect(display()));
        io::observePlayer(nullptr,0,0,true,duration+10000);
        assert(!io::playerPending());
        assert(ui::visible()==(duration==70000 ? Page::Hocket : Page::None));
        if (duration==70000) press(9);
        focus.module=4;
    }
    press(14,150000); assert(ui::visible()==Page::None);
    shift=1; press(14); shift=0;
    assert(ui::visible()==Page::None);
    key(14,true); focus.module=1; key(14,false,149999);
    assert(ui::visible()==Page::Hocket && has("hocket") && nodes==89);
    assert(!turn(31,1));
    const i32 idleMotion[]={34,0};
    assert(mod::registered.turn(0,0,idleMotion,false));
    assert(io::session()->record().routes.row[0].enabled==hn::Note);
    assert(turn(0,-1));
    assert(io::session()->record().routes.row[0].enabled==hn::Off);
    assert(turn(0,3));
    assert(io::session()->record().routes.row[0].enabled==hn::Arp);
    assert(turn(0,1,true));
    assert(io::session()->record().routes.row[0].to[0]==3);
    key(11,true); assert(turn(1,1)); key(11,false);
    assert(!io::session()->view().editor.open);
    press(11); wake();
    assert(io::session() && has("Semitones") && io::session()->view().editor.open);
    assert(turn(0,3,true));
    assert(io::session()->record().routes.row[0].grid.pitch(4)==3);
    press(12); note(60); note(65); press(12);
    assert(io::session() && io::session()->record().routes.row[0].grid.pitch(1)==5);
    press(14);
    assert(ui::visible()==Page::None && !turn(1,1) && !io::session()->view().editor.open);
    assert(projectSave());
    projectReload(); wake();
    assert(io::session() && io::session()->record().routes.row[0].grid.pitch(1)==5);
    focus.module=4;
    press(14); assert(ui::visible()==Page::Hocket);
    // M4 toggles out. Its release must stay paired even though the page is gone.
    const u32 before=event_calls;
    press(9); assert(ui::visible()==Page::None && event_calls==before);
    press(14); assert(ui::visible()==Page::Hocket);
    canDraw=false; wake(); canDraw=true;
    assert(ui::visible()==Page::None && !turn(0,1));
    press(14); key(11,true); focus.track=1; wake();
    const u32 calls=event_calls;
    key(11,false);
    assert(ui::visible()==Page::None && event_calls==calls && !io::session()->view().editor.open);
    focus.track=0;
    press(14); assert(ui::visible()==Page::Hocket);
    key(10,true); project_records::leave(); key(10,false);
    assert(ui::visible()==Page::None && !io::session());
    projectReload(); wake();
    assert(!io::session()->view().editor.open);
}
#endif
#if LO_PRINT
void printing() {
    seed();
    focus={1,1,false};
    selected=1;
    const u32 calls=event_calls;
    key(1,true); available=false; key(1,false); available=true;
    assert(event_calls==calls && ui::visible()==Page::None);
    editor.init();
    auto& h=io::session()->take();
    assert(h.enabled && h.span==8*pp::Quarter);
    playing=1; ticks96=0; advance(0);
    pass(61);
    key(1,true,0);
    const auto* frozen=h.take();
    assert(frozen && frozen->lanes[1].notes[0].gate.key==61);
    pass(64);
    clock_time+=1000000;
    wake(); key(1,false,0);
    assert(ui::visible()==Page::Print && h.take()==frozen);
    assert(has("print player") && has("Current") && has("Raw") && !nodes && boxes);
    assert(turn(0,2));
    press(14); wake(); assert(has("Selected") && has("1") && has("2"));
    press(14); wake();
    const auto idlePaints=paints;
    const i32 motion[]={37,0};
    for (unsigned i=0;i<32;++i) {
        assert(mod::registered.turn(1,1,motion,false));
        wake();
    }
    assert(has("Raw") && paints==idlePaints);
    assert(turn(1,3) && turn(1,-2));
    wake(); assert(has("24 ticks") && paints==idlePaints+1);
    assert(frozen->lanes[1].notes[0].start==0);
    assert(turn(1,1)); // reset before the pending interval has painted
    press(11); wake(); assert(has("Raw"));
    playing=0; wake();
    press(8); wake(); assert(has("Stop") && starts==1 && !ends);
    sdk_extensions_stop(0x860c6adc);
    assert(ends==1 && h.take()==frozen);
    editor.permit=false; press(9); wake();
    assert(editor.count==1 && ui::visible()==Page::Print && has("Track transpose active"));
    editor.permit=true;
    assert(turn(1,1)); // Commit immediately, before the next panel tick.
    press(9);
    assert(ui::visible()==Page::None && editor.count==2 && editor.slot==1);
    assert(io::session()->binding().active()==2);
    pp::notes::Container copy{};
    __builtin_memcpy(&copy,editor.records[1].b+pp::NotesOffset,sizeof copy);
    assert(copy.count==1 && copy.slots[0].note.pitch==61);
    assert(copy.slots[0].note.position==480 && copy.slots[0].note.length==240);
    hold(); shift=1; press(7); shift=0;
    assert(ui::visible()==Page::None && editor.count==1 && editor.slot==0);
    assert(!io::session()->binding().active());
    hold(); press(7); wake(); assert(has("Capture"));
    prefs=false; press(6); wake(); assert(h.enabled && has("Save failed")); prefs=true;
    press(6); assert(!h.enabled && !h.take());
    press(6); assert(h.enabled);
    assert(turn(1,1)); assert(h.span==12*pp::Quarter);
    press(9); hold(); assert(ui::visible()==Page::None);
    focus.system=true; hold(); wake(); assert(ui::visible()==Page::Print && has("Capture"));
    press(9); assert(ui::visible()==Page::None); focus.system=false;
    hold(); press(9); wake();
    unsigned warnings=0;
    for (const auto& text:shown) warnings+=!std::strcmp(text.chars,"First pass incomplete");
    assert(warnings==1);
    project_records::leave();
    assert(ui::visible()==Page::None && !io::session());
    projectReload(); wake();
    assert(io::session() && !io::session()->take().take());
    hold(); shift=1; press(7); shift=0; wake(); assert(has("Undo unavailable"));
    hold();
    focus={0,4,false}; selected=0;
}
#endif
#include "PrintChecks.inc"
void run() {
    assert(mod::registered.notes && mod::registered.turn);
    seed();
    selected=shift=other_held=0;
    assert(!ui::connect({}) && ui::connect(display()) && !ui::connect(display()));
    auto calls=event_calls;
    shift=1; press(1,1100000); shift=0;
    assert(event_calls==calls+2 && ui::visible()==Page::None);
    calls=event_calls;
    press(1,999999);
    assert(event_calls==calls+2 && ui::visible()==Page::None);
    calls=event_calls;
    key(1,true); press(6); key(1,false);
    assert(event_calls==calls+4 && ui::visible()==Page::None);
    available=false;
    press(14); press(1,1000000);
    assert(ui::visible()==Page::None && !turn(0,1));
    available=true;
#if LO_HOCKET
    hocket();
#else
    press(14); assert(ui::visible()==Page::None);
#endif
#if LO_PRINT
    printing();
#else
    calls=event_calls; press(1,1100000);
    assert(event_calls==calls+2 && ui::visible()==Page::None);
#endif
    assert(closes && paints);
    ui::disconnect();
    calls=event_calls; press(14); press(1,1100000);
    assert(ui::visible()==Page::None && event_calls==calls+4);
    static mod::SharedPage shared{};
    auto context=[](u32& t,u32& m){t=focus.track; m=focus.module; return available;};
    focus={0,4,false};
    assert(!mod::registered.present(&shared,context));
#if LO_HOCKET
    press(14);
    assert(mod::registered.present(&shared,context) && shared.owner==mod::Panel::Hocket);
    assert(!std::strcmp(shared.frame.texts[0].chars,"hocket"));
    focus.track=1;
    assert(!mod::registered.present(&shared,context) && !shared.valid && ui::visible()==Page::None);
    focus.track=0;
#endif
#if LO_PRINT
    hold();
    assert(mod::registered.present(&shared,context) && shared.owner==mod::Panel::Print && shared.used);
#endif
    assert(!mod::registered.present(nullptr,context) && !shared.valid && ui::visible()==Page::None);
    assert(!mod::registered.present(&shared,context));
#if LO_HOCKET
    press(14);
#else
    hold();
#endif
    assert(mod::registered.present(&shared,context));
    projectReload(); wake();
    assert(!shared.valid && !mod::registered.present(&shared,context));
    ui::disconnect();
#if LO_PRINT
    printChecks(shared,context);
    auditionChecks(shared,context);
#endif
    std::printf("PASS panel queue Hocket=%d Print=%d, %u frames, %u exits\n",LO_HOCKET,LO_PRINT,paints,closes);
}
}
