#include "Records.hpp"
#include <opxy/hardware/Facts.hpp>

namespace project_records {
namespace {
Owner owner{};
const char* selected{};

bool valid(const char* id) {
    if (!id || !*id) return false;
    for (unsigned i=0; id[i]; ++i) {
        const char c=id[i];
        if (i>=15 || !((c>='a' && c<='z') || (i && (c=='_' || (c>='0' && c<='9'))))) return false;
    }
    return true;
}
bool equal(const char* a, const char* b) {
    while (*a && *a==*b) ++a, ++b;
    return *a==*b;
}
}

bool install(Owner candidate) {
    if (owner.key || !valid(candidate.key) || !candidate.limit ||
        candidate.limit>opxy::hardware::kTrackSavedBytes ||
        !candidate.leave || !candidate.enter || !candidate.save || !candidate.copied) return false;
    if (candidate.previous && (!valid(candidate.previous) || equal(candidate.key,candidate.previous))) return false;
    owner=candidate;
    return true;
}
void leave() {
    selected=nullptr;
    if (owner.key) owner.leave();
}
const char* key(bool previous) { return previous ? owner.previous : owner.key; }
u32 capacity() { return owner.limit; }
bool enter(const u8* data, u32 bytes, bool previous, u32 copy) {
    if (selected || !key(previous) || bytes>owner.limit || (bytes!=0)!=(data!=nullptr) ||
        (previous && !bytes) || !owner.enter(data,bytes,previous,copy)) return false;
    selected=key(previous);
    return true;
}
void copied(u32 copy) { if (selected) owner.copied(copy); }
const char* active() { return selected; }
bool save(u8* data, u32 room, u32& bytes) {
    bytes=0;
    if (!selected || !data || room<owner.limit) return false;
    u32 written=0;
    if (!owner.save(data,owner.limit,written) || written>owner.limit) return false;
    bytes=written;
    return true;
}
}
