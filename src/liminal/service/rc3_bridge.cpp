// Generate each previous layout with RC3. Validate the returned bytes with the same controller.
#include "controller_fixture.cpp"
#include <fstream>
#include <string>
int main(int argc,char** argv) {
    VERIFY(argc==2);
    init_morph();
    sweep();
    const auto original=project;
    VERIFY(std::memcmp(project.scene[0],project.scene[1],sizeof project.scene[0]));
    for (unsigned len:{0u,44u,60u,188u}) {
        s.routes={};
        s.printed={};
        if (len) s.routes.row[0]={nh::Note,0,{2,0},{0,0}};
        if (len>=60) s.printed.set(7,15,true);
        if (len==188) {
            s.routes.row[0].enabled=nh::Arp;
            s.routes.row[0].grid.pitch(3,-27);
        }
        write_companion();
        const auto path="rc3-"+std::to_string(len)+".oxy";
        if (std::string(argv[1])=="produce") {
            std::ofstream out(path,std::ios::binary);
            out << files::files.at("demo.oxy");
            out.close();
            VERIFY(out.good());
        } else {
            std::ifstream in(path,std::ios::binary);
            VERIFY(in.good());
            files::files["demo.oxy"]=std::string(std::istreambuf_iterator<char>(in),{});
            files::files["demo.xy"]=std::string(5000,0);
            for(unsigned i=0;i<5000;++i) files::files["demo.xy"][i]=char(i*7%256);
            s.routes={};
            s.printed={};
            sdk_control_kept_load("demo.xy");
            advance(5);
            VERIFY(project.ready && !s.mode);
            VERIFY(!std::memcmp(project.scene,original.scene,sizeof project.scene));
            VERIFY(!std::memcmp(project.base,original.base,sizeof project.base));
            if (len==188) {
                VERIFY(s.routes.row[0].grid.pitch(3)==-7 && s.printed.bits[1]==2);
            }
            VERIFY(s.printed.bits[7]==(len>=60 ? 0x8000 : 0));
        }
    }
}
