// Use the staging project writer, reader and host file calls. No fake machine registration.
#define main original_fixture
#include <project_companion.cpp>
#undef main
#include "Client.hpp"
#include "NoteSession.hpp"
#include "routing/Sequencer.hpp"
#include "TestEditor.hpp"
#include "SprayState.hpp"
#include <cassert>
#include <cstring>

namespace records=project_records;
namespace lo=liminal::modular;
static lo::Client client;


// Exercise both clients without a Morph controller or an AUX machine. The editor and
// terminal are host fakes. The project callbacks, note clients and serializer are real.
static void play(bool commit) {
    namespace route=liminal::routing;
    struct Output {
        opxy::u32 on[8]{}, off[8]{};
        bool sendOn(unsigned t,unsigned key,unsigned velocity) {
            assert(t<8 && key<128 && velocity && velocity<128);
            ++on[t]; return true;
        }
        void sendOff(unsigned t,unsigned key) { assert(t<8 && key<128); ++off[t]; }
    };
    static Output out;
    static lo::Notes<Output> notes(out);
    route::Endpoint endpoint;
    route::Sequencer seq(endpoint,notes);
    opxy::u8 slots[8]{};
    slots[1]=commit?0:1;
    route::Snapshot now{1,0,1200,0,true,0};
    assert(seq.start(client.store(),slots,now));
    assert(seq.receive(now,{0,60,101,route::Source::Player})==route::Decision::Replaced);
    now.position96=1;
    assert(seq.advance(now));
    assert(out.on[0]==1 && out.on[1]==unsigned(commit));
    const auto& lane=notes.take().banks[notes.take().writing].lanes[0];
    assert(lane.count==1 && lane.notes[0].gate.key==60);
    now.position96=10;
    assert(seq.receive(now,{0,60,0,route::Source::Player})!=route::Decision::Ignored);
    assert(notes.take().span==8*pp::Quarter);
    now.position96=notes.take().span;
    assert(seq.advance(now));
    const auto* pass=notes.take().pin();
    assert(pass && pass->valid && pass->lanes[1].count==unsigned(commit));
    if (commit) {
        static Editor editor;
        editor.init();
        pp::SessionWriter<Editor> writer(notes.binding());
        writer.pin(editor);
        assert(!writer.write(editor,pass,2) && editor.slot==1);
        assert(notes.publish(client) && client.settings().marks.bits[1]==2);
    } else {
        slots[1]=0;
        assert(seq.select(slots));
        assert(seq.receive(now,{0,67,92,route::Source::Direct})==route::Decision::Replaced);
        ++now.position96;
        assert(seq.advance(now) && out.on[1]==1);
        client.copied(client.copy()+1);
        assert(!notes.publish(client) && !seq.advance(now));
        assert(out.on[0]==out.off[0] && out.on[1]==out.off[1]);
    }
}

int main(int argc,char** argv) {
    assert(argc==3);
    const std::string command=argv[1];
    saving=argv[2];
    save_result=1;
    sdk_aux={};
    sdk_control_machine_count=0;
    sdk_control_machines=nullptr;

    auto settings=lo::description<client>();
    auto bad=settings;
    bad.key="9illegal";
    assert(!records::install(bad));
    bad=settings;
    bad.previous=bad.key;
    assert(!records::install(bad));
    bad=settings;
    bad.limit=8193;
    assert(!records::install(bad));
    if (command=="collision" || command=="mixed") {
        sdk_control_machines=sdk_control_machines_rows;
        sdk_control_machine_count=2;
        if (command=="collision") settings.previous="plain";
    }
    if (command!="absent") {
        assert(records::install(settings));
        assert(!records::install(settings));
    }
    auto late=sdk_control_machines_rows[0];
    if (command=="create") sdk_project_clear(0,0,0);
    else sdk_control_kept_load(saving);
    if (command=="reject" || command=="passthrough" || command=="collision" || command=="absent") {
        assert(!records::active() && !client.store().ready());
        if (command=="reject") {
            forget_held();
            return 0;
        }
    } else {
        assert(records::active() && client.store().ready());
        assert(!std::strcmp(records::active(),client.store().key()));
        const auto token=client.store().epoch();
        auto edits=client.settings();
        if (command=="create" || command=="initialize" || command=="mixed") {
            assert(!edits.routes.extended() && edits.marks.empty());
            edits.routes.row[0]={lo::note::Arp,0,{2,0},{0,0}};
            edits.routes.row[0].grid.pitch(3,-27);
            edits.marks.set(7,15,true);
            assert(client.publish(token,&edits.routes,&edits.marks));
        } else if (command=="route") {
            assert(edits.routes.row[0].grid.pitch(3)==-27 && edits.marks.bits[7]==0x8000);
            edits.routes.row[0].grid.pitch(3,-7);
            assert(client.publish(token,&edits.routes,nullptr));
            assert(client.store().settings().routes.row[0].grid.pitch(3)==-7);
        } else if (command=="print") {
            assert(edits.routes.row[0].grid.pitch(3)==-7 && edits.marks.bits[7]==0x8000);
            edits.marks.set(1,1,true);
            assert(client.publish(token,nullptr,&edits.marks));
        } else if (command=="play" || command=="commit") {
            play(command=="commit");
        } else if (command=="verify") {
            assert(edits.routes.row[0].grid.pitch(3)==-7 && edits.marks.bits[1]==2 && edits.marks.bits[7]==0x8000);
        } else if (command=="copy") {
            copied_open("other.xy");
            assert(client.copy() && !client.publish(token,nullptr,&edits.marks));
            assert(client.settings().marks.bits[7]==0x8000);
        } else if (command=="switch") {
            sdk_control_kept_load("unavailable.xy");
            assert(!records::active() && !client.store().ready());
            assert(!client.publish(token,&edits.routes,&edits.marks));
            sdk_project_clear_random(0,0,0);
            assert(client.store().ready() && client.settings().marks.empty());
            assert(!client.publish(token,&edits.routes,&edits.marks));
            forget_held();
            return 0;
        } else if (command=="late" || command=="latealias") {
            late.name=command=="late" ? settings.key : settings.previous;
            sdk_control_machines=&late;
            sdk_control_machine_count=1;
            assert(sdk_control_starting && sdk_control_stopping);
            sdk_control_starting(late);
            assert(loaded==99);
            sdk_control_stopping(late);
            assert(!host_heap::blocks);
            sdk_control_starting(late);
            assert(loaded==99);
        } else if (command=="invalid") {
            edits.routes.row[0].to[0]=255;
            edits.marks.set(1,1,true);
            assert(!client.publish(token,&edits.routes,&edits.marks));
            assert(client.settings().marks.bits[1]==0);
            opxy::u8 small[24]={};
            opxy::u32 written=1;
            assert(!records::save(small,sizeof small,written) && !written);
        } else assert(command=="keep");
    }
    assert(sdk_project_save(nullptr,saving)==1);
    forget_held();
    assert(!host_heap::blocks && !sdk_aux.kept && !sdk_aux.restore);
    return 0;
}
