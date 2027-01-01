// Serialized controller owner only. Process the decoded binary body, never a project file.
#pragma once
#include "NoteRoutes.hpp"
namespace liminal::modular {
using opxy::u8;
using opxy::u32;
namespace note = morphcapture::note;
namespace routing = ::liminal::routing;

struct NoteRecord {
    // Keep the wire state of absent features. A print-only save must retain the user's Arp grid.
    note::Routes routes{};
    routing::PrintedPatterns marks{};
};

namespace record {
constexpr u32 maxMorph = 7136, maxTail = 188;
inline u32 word(const u8* b) {
    return u32(b[0]) | u32(b[1]) << 8 | u32(b[2]) << 16 | u32(b[3]) << 24;
}
inline void put(u8* b, u32 x) {
    for (unsigned j=0;j<4;++j) b[j]=u8(x>>(8*j));
}
inline u32 sum(const u8* b,u32 n) {
    u32 h=2166136261u;
    for (u32 j=0;j<n;++j) h=(h^b[j])*16777619u;
    return h;
}
// Check framing, version and checksum. Only the original Morph decoder can accept its contents.
inline bool envelope(const u8* b,u32 n) {
    if (!n) return true;
    if (!b || n<12 || n>maxMorph || word(b)!=0x3233524du || word(b+8)!=n) return false;
    const auto v=word(b+4);
    return v && v<=11 && n==(v<=7?5684u:v==8?5688u:v==9?5696u:v==10?6496u:maxMorph) &&
        sum(b,n-4)==word(b+n-4);
}
// An absent record is distinct from a broken one. Caller leaves the binding detached on error.
inline bool read(const u8* b,u32 size,NoteRecord& destination,u32& prefix) {
    if (size && (!b || size<12 || size>maxMorph+maxTail)) return false;
    const u32 n=size && word(b)==0x3233524du ? word(b+8) : 0;
    if (n>size || !envelope(b,n)) return false;
    const u32 len=size-n;
    NoteRecord temp{};
    if (len) {
        const u32 tag=len==44?0x314e4b48u:len==60?0x324e4b48u:len==maxTail?0x334e4b48u:0;
        if (!tag || word(b+n)!=tag || word(b+n+4)!=8 || sum(b,size-4)!=word(b+size-4)) return false;
        for (u32 t=0;t<8;++t) {
            auto& row=temp.routes.row[t];
            if (!row.unpack(word(b+n+8+4*t))) return false;
            if (len==maxTail && !row.restore(b+n+56+16*t)) return false;
            if (len>=60) temp.marks.bits[t]=opxy::u16(b[n+40+2*t] | (u32(b[n+41+2*t])<<8));
        }
    }
    destination=temp;
    prefix=n;
    return true;
}
// Append after an existing verified Morph prefix, or emit a separate notes body (prefix 0).
// The separate body is for the host fixture only, pending a registered storage owner.
inline bool write(const NoteRecord& src,u8* b,u32 capacity,u32 prefix,u32& written) {
    if (!b || prefix>capacity || !envelope(b,prefix)) return false;
    const u32 len=src.routes.extended()?maxTail:!src.marks.empty()?60u:!src.routes.empty()?44u:0u;
    if (len>capacity-prefix) return false;
    if (len) {
        u8* out=b+prefix;
        put(out,len==44?0x314e4b48u:len==60?0x324e4b48u:0x334e4b48u);
        put(out+4,8);
        for (u32 t=0;t<8;++t) {
            put(out+8+t*4,src.routes.row[t].pack());
            if (len>=60) {
                out[40+2*t]=u8(src.marks.bits[t]);
                out[41+2*t]=u8(src.marks.bits[t]>>8);
            }
            if (len==maxTail) src.routes.row[t].store(out+56+16*t);
        }
        put(out+len-4,sum(b,prefix+len-4));
    }
    written=prefix+len;
    return true;
}
} // namespace record
} // namespace liminal::modular
