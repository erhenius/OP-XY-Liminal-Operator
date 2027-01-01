// Device-free regression fixture. Only the mocks at the platform boundary are synthetic.
#include "Tools.hpp"
#include "Clients.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#if LO_MORPH
#include "MorphSweep.hpp"
#endif
#include <cstring>
#if LO_HOCKET
#include "SprayState.hpp"
#include "HocketPanel.hpp"
#endif
using namespace liminal::modular;
using opxy::u8;
using opxy::u32;
#include "frame_test.inc"
#if LO_MORPH
namespace opxy::detail {
struct StorageAccess {
    static void validate(track_control::ProjectSelection& s) {
        s.check_=[](const track_control::ProjectSelection&){ return true; };
    }
};
}
static u32 morphBody(u8* bytes,u32 capacity) {
    static MorphProject p{};
    p.reset();
    p.ready=true;
    p.captured_mask[0]=p.captured_mask[1]=1;
    p.scene[0][0][0]=123;
    p.scene[1][0][0]=456;
    p.base[0][0]=789;
    opxy::track_control::ProjectSelection s{};
    opxy::detail::StorageAccess::validate(s);
    for (auto& row:s.rows) row.engine=1;
    const auto len=p.save(s,bytes,capacity);
    assert(len>0);
    static MorphProject decoded{};
    assert(decoded.load(bytes,len));
    assert(decoded.scene[0][0][0]==123 && decoded.scene[1][0][0]==456 && decoded.base[0][0]==789);
    morphcapture::performance::Motion motion{};
    motion.reset();
    assert(!motion.atInstantOrigin());
    return len;
}
#endif
#if LO_PRINT
#include "TestEditor.hpp"
#endif
#if LO_HOCKET || LO_PRINT
struct Output {
    u32 attacks[8]{},offs[8]{};
    bool sendOn(u32 t,u32 key,u32 v) {
        assert(t<8 && key<128 && v>0 && v<128);
        ++attacks[t]; return true;
    }
    void sendOff(u32 t,u32 key) { assert(t<8 && key<128); ++offs[t]; }
};
using Source=routing::Source;
static void testNotes() {
    static Output out{};
    static Notes<Output> notes(out);
    u8 slots[8]{};
    NoteRecord state{};
    state.routes.row[0]={note::Note,0,{2,0},{0,0}};
    state.routes.row[7]={note::Spray,0,{0,0},{0,0}};
    state.routes.row[7].grid.pitch(3,-17);
    bool replaced=true;
    auto gate=[&](u32 track,u32 key,u32 v,Source source,bool keyboard=false) {
        routing::Gate g{track,key,v,source,v};
        if (keyboard) g.origin=opxy::player::NoteSource::KeyboardNote;
        return notes.observe(g,replaced);
    };
    auto tick=[&](u32 i,u8 muted=0) { assert(notes.advance({i*5/2,i,1200,muted,true})); };
    assert(!gate(0,60,100,Source::Direct) && !replaced);
    u32 seeds=0;
    u8 seed[188]{};
    assert(record::write(state,seed,sizeof seed,0,seeds));
    static Storage source{};
    assert(source.bind({},{seed,seeds,true},true));
    assert(notes.open(source,slots));
    tick(0);
    assert(!gate(0,60,80,Source::Audition));
    assert(!gate(0,60,80,Source::Routed));
    assert(gate(0,60,100,Source::Player) && !replaced);
    assert(out.attacks[1]==LO_HOCKET);
    if (!LO_HOCKET) assert(gate(1,60,100,Source::Direct));
    tick(24);
    assert(gate(0,60,0,Source::Player));
    if (!LO_HOCKET) assert(gate(1,60,0,Source::Direct));
    assert(out.offs[1]==LO_HOCKET);
    tick(96);
#if LO_PRINT
    assert(!notes.take().pin() && notes.take().span==8*pp::Quarter);
    tick(notes.take().span);
    static Editor editor{};
    editor.init();
    auto& hist=notes.take();
    const auto* pass=hist.pin();
    assert(pass && pass->valid && pass->lanes[0].count==1 && pass->lanes[1].count==1);
    const auto& captured=pass->lanes[1].notes[0];
    assert(captured.gate.key==60 && captured.length==24);
    PrintPanel panel{};
    panel.pass=pass; panel.selected=2;
    {
        assert(printPage(page,2,panel) && page.used && page.showing(2));
        for (auto& n:page.frame.nodes) assert(n.paint==d::Paint::hidden);
    }
    panel.settings=true;
    {
        assert(printPage(page,2,panel) && page.used && page.showing(2));
        for (auto& n:page.frame.nodes) assert(n.paint==d::Paint::hidden);
    }
    static pp::SessionWriter<Editor> writer(notes.binding());
    writer.pin(editor);
    editor.permit=false;
    assert(writer.write(editor,pass,2) && editor.count==1 && !notes.binding().active());
    editor.permit=true;
    assert(!writer.write(editor,pass,2));
    assert(editor.count==2 && editor.slot==1 && notes.binding().active()==2);
    assert(writer.undo(editor) && !notes.binding().active() && editor.slot==0);
    writer.pin(editor);
    assert(!writer.write(editor,pass,2));
#else
    state.marks.set(1,1,true);
    assert(record::write(state,seed,sizeof seed,0,seeds));
    assert(source.bind({},{seed,seeds,true},true));
    assert(notes.open(source,slots));
#endif
    // Save with a missing feature. Reloading must not drop its mask or its custom pitch grid.
    u8 body[7324]{};
    u32 prefix=0,written=0,readPrefix=0;
#if LO_MORPH
    prefix=morphBody(body,sizeof body);
    u8 before[7136]{};
    std::memcpy(before,body,prefix);
#endif
    assert(record::write(notes.record(),body,sizeof body,prefix,written));
    Storage store{};
    assert(store.load(prefix?Storage::Kind::Legacy:Storage::Kind::Notes,body,written));
    u8 copy[7324]{};
    u32 copyLen=0;
    assert(!notes.save(store,copy,sizeof copy,copyLen));
    slots[1]=1;
    assert(notes.open(store,slots));
    assert(notes.save(store,copy,sizeof copy,copyLen));
    assert(written==copyLen && !std::memcmp(body,copy,written));
    assert(written==prefix+188);
    NoteRecord restored{};
    assert(record::read(body,written,restored,readPrefix) && readPrefix==prefix);
    assert(restored.routes.row[7].grid.pitch(3)==-17 && restored.marks.bits[1]==2);
#if LO_MORPH
    assert(!std::memcmp(body,before,prefix));
#endif
    assert(notes.attached());
    tick(0);
#if LO_PRINT
    assert(!writer.undo(editor)); // Receipt from previous project is stale.
#endif
    // A live attack still reaches a printed track while stopped.
    assert(notes.advance({0,0,1200,0,false}));
    assert(gate(0,59,80,Source::Direct,true));
    assert(gate(0,59,0,Source::Direct,true));
    tick(0);
    const auto initial=out.attacks[1];
    assert(gate(0,60,100,Source::Direct));
    assert(gate(0,60,0,Source::Direct));
    assert(out.attacks[1]==initial);
    assert(gate(0,61,100,Source::Direct,true));
    assert(gate(0,61,0,Source::Direct,true));
    assert(out.attacks[1]==initial+LO_HOCKET);
    slots[1]=0;
    assert(notes.select(slots));
    assert(gate(0,63,100,Source::Direct));
    assert(gate(0,63,0,Source::Direct));
    assert(out.attacks[1]==initial+2*LO_HOCKET);
    tick(2,2);
    assert(gate(0,65,100,Source::Direct));
    assert(gate(0,65,0,Source::Direct));
    assert(out.attacks[1]==initial+2*LO_HOCKET);
    tick(3);
#if LO_HOCKET
    static morphcapture::independent::Frame f{};
    auto hocket=[&](u32 track,bool shift) {
        assert(morphcapture::independent::draw(f,notes,track,shift));
        assert(hocketPage(page,track,f) && page.showing(track));
        assert(!std::memcmp(page.frame.nodes+SharedPage::first,f.nodes,sizeof f.nodes));
        assert(!std::memcmp(page.frame.texts,f.texts,sizeof f.texts));
        assert(page.used==0);
#if LO_MORPH
        for (u32 i=0;i<282;++i) assert(page.frame.nodes[i].paint==d::Paint::hidden);
#endif
    };
    hocket(0,false);
    static_assert(morphcapture::independent::Frame::node_count==89);
    assert(!std::strcmp(f.texts[0].chars,"hocket") && !std::strcmp(f.texts[1].chars,"Note"));
    assert(f.nodes[0].x==0 && f.nodes[0].y==0);
    assert(notes.edit(0,0,false,2));
    assert(notes.record().routes.row[0].enabled==note::Arp);
    notes.click(0,1);
    assert(notes.view().editor.open && notes.edit(0,0,false,7));
    assert(notes.record().routes.row[0].grid.pitch(0)==7);
    hocket(0,true);
    assert(!std::strcmp(f.texts[2].chars,"Semitones"));
    notes.leavePage();
    hocket(7,false);
    assert(!std::strcmp(f.texts[1].chars,"Spray"));
    assert(gate(0,48,96,Source::Player) && replaced);
    tick(5);
    assert(out.attacks[0]>0);
#if LO_PRINT
    // A phrase replaces its trigger. The capture must contain exactly the generated key.
    const auto& lane=notes.take().banks[notes.take().writing].lanes[0];
    unsigned phraseKeys=0,roots=0;
    for (u32 j=0;j<lane.count;++j) {
        if (lane.notes[j].gate.key==55) ++phraseKeys;
        if (lane.notes[j].gate.key==48) ++roots;
    }
    assert(phraseKeys==1 && !roots);
#endif
    assert(gate(0,48,0,Source::Player));
    tick(25);
    assert(notes.edit(0,0,false,-2));
    assert(gate(0,70,100,Source::Direct));
#endif
    assert(!store.bind({body,written,true},{seed,seeds,true},true));
    assert(!notes.attached() && !notes.save(store,copy,sizeof copy,copyLen));
    assert(!gate(0,60,100,Source::Player));
    assert(!notes.binding().current());
    for (unsigned i=0;i<8;i++) assert(out.attacks[i]==out.offs[i]);
    assert(!gate(0,60,100,Source::Player));
    slots[2]=16;
    assert(!notes.open(source,slots));
    slots[2]=0;
    assert(source.bind({},{seed,seeds,true},true));
    assert(notes.open(source,slots));
    assert(source.bind({},{seed,seeds,true},true)); // same address, new session
    assert(!notes.save(source,copy,sizeof copy,copyLen));
    assert(!notes.advance({0,0,1200,0,false}));
    notes.close();
    assert(!notes.save(store,copy,sizeof copy,copyLen));
    std::printf("notes host bytes %zu ",sizeof notes);
}
#endif
int main() {
    exercisePage();
    Panels p{};
    for (unsigned t=0;t<8;++t) for (unsigned page=1;page<=4;++page) {
        const Panel want=page==4 ? (LO_HOCKET?Panel::Hocket:Panel::Stock)
                                 : (LO_MORPH?Panel::Morph:Panel::Stock);
        assert(p.tap(t,page,false)==Panel::Stock);
        assert(p.tap(t,page,true)==want);
        assert(p.tap(t,page,true)==Panel::Stock);
        assert(p.tap(t,page,true)==want);
        p.select((t+1)%8);
        assert(p.latched==Panel::Stock);
    }
    assert(Panels::tempo(true,0)==(LO_MIC?Panel::Mic:Panel::Stock));
    assert(Panels::tempo(false,1000000)==(LO_PRINT?Panel::Print:Panel::Stock));
    assert(Panels::tempo(false,999999)==Panel::Stock);
#if LO_MIC
    static Mic mic({nullptr,[](void*,int,int){}});
    mic.menu.open(mic.music);
    mic.menu.act(field::Action::Enter,0,mic.music);
    assert(mic.music.cfg.mode==field::Hum);
    mic.route.selected=4;
    assert(mic.route.destinations()==16);
    mic.route.turn(2,1);
    assert(mic.route.destinations()==4);
    assert(micPage(page,0,false,mic.menu,mic.music,mic.route,0,true,true) && page.lines==72);
    assert(micPage(page,0,true,mic.menu,mic.music,mic.route,0,true,true) && page.lines==43);
    for (auto& n:page.frame.nodes) assert(n.paint==d::Paint::hidden);
#endif
#if LO_HOCKET || LO_PRINT
    testNotes();
#elif LO_MORPH
    u8 data[7136]{};
    assert(morphBody(data,sizeof data));
#endif
    puts("PASS");
}
