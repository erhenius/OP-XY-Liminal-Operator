// Compile only in the host fixture, with the selected standalone record owner.
#include "Records.cpp"
extern "C" bool recordProbe(unsigned stage)
{
    if (stage==4) return !project_records::active() && !client.store().ready();
    if (!project_records::active() || !client.store().ready()) return false;
    auto data=client.settings();
    auto& row=data.routes.row[0];
    if (stage==0 || stage==2) {
        row.enabled=morphcapture::note::Arp;
        row.to[0]=stage==0?4:6;
        row.grid.pitch(2,17);
        data.marks.set(1,13,stage==0);
        return client.publish(client.store().epoch(),&data.routes,&data.marks);
    }
    return row.enabled==morphcapture::note::Arp && row.to[0]==(stage==1?4:6)
        && row.grid.pitch(2)==17 && data.marks.bits[1]==(stage==1?8192:0);
}
extern "C" unsigned exportNotes(unsigned char* b) {
    unsigned n=0;
    return project_records::save(b,8192,n) ? n : 0;
}
