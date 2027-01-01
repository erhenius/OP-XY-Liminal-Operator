#pragma once
#include "platform/records/Records.hpp"
#include "Storage.hpp"

namespace liminal::modular {
// One serialized owner. Host edits model the project snapshot, not callbacks from the audio thread.
class Client {
    Storage store_{};
    u32 copy_{};
public:
    void leave() {
        store_.detach();
        copy_=0;
    }
    bool enter(const u8* data, u32 count, bool old, u32 copy) {
        const Storage::Input in{data,count,data!=nullptr}, none{};
        if (!store_.bind(old?in:none,old?none:in,true)) return false;
        copy_=copy;
        return true;
    }
    void copied(u32 copy) {
        // A copy inherits the content but never rights to an earlier take.
        copy_=copy;
        store_.invalidateTickets();
    }
    const Storage& store() const { return store_; }
    u32 copy() const { return copy_; }
    const NoteRecord& settings() const { return store_.settings(); }
    bool publish(u32 epoch, const note::Routes* routes, const routing::PrintedPatterns* marks) {
        return store_.publish(epoch,routes,marks);
    }
    bool save(u8* data, u32 room, u32& count) const {
        return store_.save(data,room,count,nullptr,nullptr);
    }
};

// The host supplies a single static instance. Target startup is deliberately outside this test.
template<Client& instance>
project_records::Owner description() {
    return {"liminalnotes","morphcapture",record::maxMorph+record::maxTail,
        [](){ instance.leave(); },
        [](const u8* p,u32 n,bool old,u32 copy){ return instance.enter(p,n,old,copy); },
        [](u8* p,u32 cap,u32& n){ return instance.save(p,cap,n); },
        [](u32 copy){ instance.copied(copy); }};
}
}
