// The temporary fixture includes RC3 controller tests with its original main renamed.
#include "controller_fixture.cpp"
#include "Storage.hpp"

namespace {
using liminal::modular::Storage;
using liminal::modular::NoteRecord;
namespace wire = liminal::modular::record;
using opxy::u8;
static Storage projectStore{};
static NoteRecord noteEdits{};
static unsigned notesReceived{};
static bool freshNotes{};

void receiveNotes(const u8* data,u32 size) {
    auto kind=freshNotes ? Storage::Kind::Notes : Storage::Kind::Legacy;
    VERIFY(projectStore.load(kind,data,size));
    noteEdits=projectStore.settings();
    ++notesReceived;
}
u32 provideNotes(u8* data) {
    u32 written{};
    VERIFY(projectStore.save(data,7324,written,&noteEdits.routes,&noteEdits.marks));
    return written;
}
void writeTestFile(const char* key,u32 expectedCount=1) {
    auto* stream=files::openFile("demo.oxy","wb");
    sdk_project_saving="demo.xy";
    VERIFY(stream && sdk_control_kept_write(stream)==expectedCount && !files::closeFile(stream));
    sdk_project_saving=nullptr;
    auto& json=files::files.at("demo.oxy");
    VERIFY(json.find(key)!=std::string::npos);
    json=R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)"
        +json+"\"end\":{}}}";
}
void checkFormats() {
    using namespace liminal::modular;
    u8 body[7324]{},copy[7324]{};
    u32 n=0;
    for (unsigned len:{0u,44u,60u,188u}) {
        s.routes={}; s.printed={};
        if (len) s.routes.row[0]={note::Note,0,{2,0},{0,0}};
        if (len>=60) s.printed.set(7,15,true);
        if (len==188) {
            s.routes.row[0].enabled=note::Arp;
            s.routes.row[0].grid.pitch(3,-27);
        }
        const u32 size=morph::control_save(s,body,sizeof body);
        auto base=wire::word(body+8);
        VERIFY(base && size==base+len);
        VERIFY(projectStore.load(Storage::Kind::Legacy,body,size));
        VERIFY(projectStore.save(copy,sizeof copy,n,nullptr,nullptr));
        VERIFY(n==size && !std::memcmp(body,copy,size));
        // A second key or incomplete read never receives write permission.
        const Storage::Input legacy{body,size,true}, none{nullptr,0,false};
        VERIFY(!projectStore.bind(legacy,{body+base,len,true},true));
        VERIFY(!projectStore.key() && !projectStore.save(copy,sizeof copy,n,nullptr,nullptr));
        VERIFY(!projectStore.bind(none,none,false));
        VERIFY(!projectStore.bind({nullptr,0,true},none,true));
        VERIFY(projectStore.bind(legacy,none,true));
        VERIFY(!std::strcmp(projectStore.key(),"morphcapture"));
        VERIFY(projectStore.save(copy,sizeof copy,n,nullptr,nullptr));
        VERIFY(!projectStore.save(copy,n-1,n,nullptr,nullptr));
        for (u32 cut=1;cut<len;++cut)
            VERIFY(!projectStore.load(Storage::Kind::Legacy,body,size-cut));
        body[size-1]^=1;
        VERIFY(!projectStore.load(Storage::Kind::Legacy,body,size));
        VERIFY(!projectStore.save(copy,sizeof copy,n,nullptr,nullptr));
        body[size-1]^=1;
        if (len==188) {
            body[base+56+10]=255;
            wire::put(body+size-4,wire::sum(body,size-4));
            VERIFY(!projectStore.load(Storage::Kind::Legacy,body,size));
        }
    }
    VERIFY(!projectStore.load(Storage::Kind::Legacy,nullptr,0));
    VERIFY(!projectStore.load(Storage::Kind::Notes,nullptr,0));
    VERIFY(!projectStore.load(Storage::Kind::New,body,188));
    VERIFY(projectStore.bind({},{},true));
    VERIFY(!std::strcmp(projectStore.key(),"liminalnotes"));
    note::Routes invalid{};
    invalid.row[0].to[0]=255;
    VERIFY(!projectStore.save(copy,sizeof copy,n,&invalid,nullptr));
    std::puts("PASS RC3 control_save -> split -> exact original bytes, all four layouts and malformed tails");
}
}

int main() {
    init_morph();
    sweep();
    checkFormats();
    s.printed={};
    s.routes={};
    s.routes.row[0]={nh::Arp,0,{2,0},{0,0}};
    s.routes.row[0].grid.pitch(3,-27);
    s.printed.set(7,15,true);
    const auto original=project;
    VERIFY(std::memcmp(project.scene[0],project.scene[1],sizeof project.scene[0]));
    write_companion();

    // Replace the host test registration only. No engine, screen, AUX or controller callback.
    // Never install a second row with the same key. Legacy key reuse here is a migration test.
    auto& row=files::rows[2];
    const auto previous=row;
    const auto aux=aux_engines[11];
    aux_engines[11]=0;
    row={};
    row.name="morphcapture";
    row.ready=[](){ return 1; };
    row.saved_bytes=7324;
    row.save=provideNotes;
    row.load=receiveNotes;
    sdk_control_kept_load("demo.xy");
    VERIFY(notesReceived==1 && noteEdits.routes.row[0].grid.pitch(3)==-27 && noteEdits.marks.bits[7]==0x8000);
    noteEdits.routes.row[0].grid.pitch(3,-7);
    noteEdits.marks.set(1,1,true);
    writeTestFile("morphcapture");
    // Write only a proposed independent key. No claim that this key is registered on hardware.
    const auto toRC3=files::files.at("demo.oxy");
    freshNotes=true;
    row.name="liminalnotes";
    VERIFY(projectStore.load(Storage::Kind::New,nullptr,0));
    writeTestFile("liminalnotes");
    VERIFY(files::files.at("demo.oxy").find("morphcapture")==std::string::npos);
    noteEdits={};
    sdk_control_kept_load("demo.xy");
    VERIFY(notesReceived==2 && noteEdits.routes.row[0].grid.pitch(3)==-7 && noteEdits.marks.bits[1]==2);
    VERIFY(!aux_engines[11] && !row.aux && !row.id && !row.control && !row.page);
    std::puts("PASS simulated non-AUX registration, actual SDK companion round trip, separate notes key");

    // With no notes consumer installed, the real SDK must retain the foreign section.
    // This also checks the loader's non-AUX ready-late path using its actual callbacks.
    const auto asNotes=row;
    row={};
    sdk_control_kept_load("demo.xy");
    writeTestFile("liminalnotes");
    row=asNotes;
    row.ready=[](){ return 0; };
    sdk_control_kept_load("demo.xy");
    VERIFY(notesReceived==2);
    VERIFY(sdk_control_starting);
    sdk_control_starting(row);
    row=asNotes;
    VERIFY(notesReceived==3 && noteEdits.routes.row[0].grid.pitch(3)==-7 && noteEdits.marks.bits[1]==2);
    std::puts("PASS absent client save, reinstallation and late readiness");

    // Negative control. Deliberately assemble two owners outside Storage::bind.
    // The test must detect the stale marks RC3 sees under that policy.
    // The pair is constructed by SDK callbacks using only in-memory fixture files.
    const auto otherBefore=files::rows[3];
    // Load the prior project before attaching a new notes client. The SDK
    // must keep its absent Morph entry without any active AUX assignment.
    files::files["demo.oxy"]=toRC3;
    row={};
    sdk_control_kept_load("demo.xy");
    files::rows[3]=asNotes;
    VERIFY(projectStore.load(Storage::Kind::New,nullptr,0));
    writeTestFile("liminalnotes",2);
    VERIFY(files::files.at("demo.oxy").find("morphcapture")!=std::string::npos);
    sdk_control_kept_load("demo.xy");
    VERIFY(notesReceived==4);
    noteEdits.marks.set(5,6,true);
    writeTestFile("liminalnotes",2);
    VERIFY(files::files.at("demo.oxy").find("morphcapture")!=std::string::npos);
    row=previous;
    aux_engines[11]=aux;
    sdk_control_kept_load("demo.xy");
    advance(5);
    VERIFY(notesReceived==5 && (noteEdits.marks.bits[5]&64) && project.ready);
    VERIFY(!std::memcmp(project.scene,original.scene,sizeof project.scene));
    VERIFY(!std::memcmp(project.base,original.base,sizeof project.base));
    VERIFY(!(s.printed.bits[5]&64));
    std::puts("PASS reproduced stale RC3 protection under two keys. Production candidate rejects both.");
    files::rows[3]=otherBefore;
    files::files["demo.oxy"]=toRC3;
    row=previous;
    aux_engines[11]=aux;
    sdk_control_kept_load("demo.xy");
    advance(5);
    VERIFY(project.ready && !s.mode);
    VERIFY(!std::memcmp(project.scene,original.scene,sizeof project.scene));
    VERIFY(!std::memcmp(project.base,original.base,sizeof project.base));
    VERIFY(s.routes.row[0].grid.pitch(3)==-7 && s.printed.bits[1]==2 && s.printed.bits[7]==0x8000);
    std::puts("PASS RC3 -> simulated non-AUX owner -> RC3, original A/B/S and edited routes and masks");
}
