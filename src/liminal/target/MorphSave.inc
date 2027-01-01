// Simulate note owners through their real project API. No note engine is linked.
extern "C" bool recordProbe(unsigned stage);
extern "C" unsigned exportNotes(unsigned char*);
std::string notesOnly() {
    unsigned char b[8192]{};
    const auto n=exportNotes(b);
    VERIFY(n==188);
    const char* alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    for (unsigned i=0;i<n;i+=3) {
        const unsigned p=(unsigned(b[i])<<16)|(unsigned(b[i+1])<<8)|b[i+2];
        for (unsigned j=0;j<4;++j)
            result+=j>n-i?'=':alphabet[(p>>(18-6*j))&63];
    }
    return result;
}
void migration()
{
    init_morph();
    sweep();
    advance(24);
    const auto original=project;
    // A project made without the controller must keep its note data as it
    // acquires scenes. Use an actual note-only serialization from the owner.
    VERIFY(recordProbe(0));
    files::files["notes.xy"]="123456789";
    files::files["notes.oxy"]=R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{"open-xy.control":{"machines":{"liminalnotes":")"+
          notesOnly()+R"("},"version":1}}})";
    sdk_control_kept_load("notes.xy");
    advance(24);
    VERIFY(recordProbe(1));
    write_companion();
    sdk_control_kept_load("demo.xy");
    advance(24);
    VERIFY(project.ready && recordProbe(1));
    project.scene[0][0][0]=original.scene[0][0][0];
    project.scene[1][0][0]=original.scene[1][0][0];
    const auto combined=project;
    write_companion();
    const auto saved=files::files.at("demo.oxy");
    VERIFY(saved.find("\"liminalnotes\"")==std::string::npos);
    sdk_control_kept_load("demo.xy");
    VERIFY(project.pending && recordProbe(1));
    // Save As before an instrument is ready. Both names must still work.
    files::files["copy.xy"]="123456789";
    auto* stream=files::openFile("copy.oxy","wb");
    sdk_project_saving="copy.xy";
    VERIFY(stream && sdk_control_kept_write(stream)==1 && !files::closeFile(stream));
    sdk_project_saving=nullptr;
    auto& json=files::files["copy.oxy"];
    VERIFY(json.find("\"morphcapture\"")!=std::string::npos);
    VERIFY(json.find("\"liminalnotes\"")==std::string::npos);
    json=R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)"+
         json+"\"end\":{}}}";
    sdk_control_kept_load("copy.xy");
    advance(24);
    VERIFY(project.ready && recordProbe(1));
    VERIFY(!std::memcmp(combined.scene,project.scene,sizeof project.scene));
    VERIFY(recordProbe(2));
    write_companion();
    sdk_control_kept_load("demo.xy");
    advance(24);
    VERIFY(project.ready && recordProbe(3));
    VERIFY(!std::memcmp(combined.scene,project.scene,sizeof project.scene));
    sdk_control_kept_load("copy.xy");
    advance(24);
    VERIFY(project.ready && recordProbe(1));
    // Ambiguous input must not publish the previous project again.
    const auto pos=json.find("\"morphcapture\"");
    json.insert(pos,"\"liminalnotes\":\"AAAA\",");
    sdk_control_kept_load("copy.xy");
    VERIFY(recordProbe(4));
    files::files["demo.oxy"]=saved;
    sdk_control_kept_load("demo.xy");
    advance(24);
    VERIFY(project.ready && recordProbe(1));
    VERIFY(!std::memcmp(combined.scene,project.scene,sizeof project.scene));
    std::puts("PASS combined Morph scenes, Hocket Arp, printed slots, pending Save As, isolation, conflicting keys");
}
