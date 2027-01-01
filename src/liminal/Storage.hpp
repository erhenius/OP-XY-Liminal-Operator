#pragma once
#include "NoteRecord.hpp"
namespace liminal::modular {
inline bool validRoute(const note::Row& r) {
    note::Row check{};
    return r.enabled<=note::Arp && r.grid.valid() && check.unpack(r.pack()) &&
           check.fork==r.fork && check.to[0]==r.to[0] && check.to[1]==r.to[1] &&
           check.delay[0]==r.delay[0] && check.delay[1]==r.delay[1];
}
// One preallocated store on the serialized project owner. No I/O or live note state.
// Only accept the blob after the SDK validates the project and reports a complete read.
// A failed or truncated SDK read is NOT a new project.
class Storage {
    u8 prefix_[record::maxMorph]{};
    u32 count_{};
    bool writable_{};
    opxy::u32 epoch_{};
    NoteRecord settings_{};
public:
    opxy::u32 epoch() const { return epoch_; }
    void invalidateTickets() { ++epoch_; }
    void detach() { invalidateTickets(); writable_=false; count_=0; settings_={}; }
    bool ready() const { return writable_; }
    const NoteRecord& settings() const { return settings_; }

    enum class Kind { New, Notes, Legacy };
    struct Input {
        const u8* data;
        u32 length;
        bool present;
    };
    // Only call after a successful project read. Do not equate any failed data read with a new file.
    [[nodiscard]] bool bind(Input legacy,Input notes,bool confirmed) {
        if (!confirmed || (legacy.present && notes.present) ||
            (!legacy.present && legacy.length) || (!notes.present && notes.length)) {
            detach();
            return false;
        }
        if (legacy.present) return load(Kind::Legacy,legacy.data,legacy.length);
        if (notes.present) return load(Kind::Notes,notes.data,notes.length);
        return load(Kind::New,nullptr,0);
    }
    const char* key() const {
        return !writable_ ? nullptr : count_ ? "morphcapture" : "liminalnotes";
    }
    [[nodiscard]] bool load(Kind expected,const u8* b,u32 size) {
        detach();
        if (expected==Kind::New) {
            if (size || b) return false;
            writable_=true;
            return true;
        }
        if (!b || !size) return false;
        NoteRecord next{};
        u32 n=0;
        if (!record::read(b,size,next,n) || ((expected==Kind::Legacy)!=(n!=0))) return false;
        if (n) __builtin_memcpy(prefix_,b,n);
        count_=n;
        settings_=next;
        writable_=true;
        return true;
    }
    // Publish a complete validated snapshot on the project worker. Reopening a client
    // in the same project must see changes made since the last disk save.
    [[nodiscard]] bool publish(u32 generation,const note::Routes* routes,const routing::PrintedPatterns* marks) {
        if (!writable_ || generation!=epoch_) return false;
        if (routes) {
            for (const auto& row:routes->row) if (!validRoute(row)) return false;
            settings_.routes=*routes;
        }
        if (marks) settings_.marks=*marks;
        return true;
    }
    // Only the installed owners may publish changes. Preserve state of absent clients.
    [[nodiscard]] bool save(u8* out,u32 capacity,u32& written,
                            const note::Routes* routes,const routing::PrintedPatterns* marks) const {
        if (!writable_ || !out || capacity<count_) return false;
        NoteRecord next=settings_;
        if (routes) next.routes=*routes;
        if (marks) next.marks=*marks;
        for (const auto& r:next.routes.row) if (!validRoute(r)) return false;
        // The output belongs to the caller. Publish it only on success.
        if (count_) __builtin_memcpy(out,prefix_,count_);
        return record::write(next,out,capacity,count_,written);
    }
};
} // namespace liminal::modular
