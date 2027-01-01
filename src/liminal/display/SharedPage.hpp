// GUI thread only. No drawing or callbacks in audio or sequencer dispatch.
#pragma once
#include "Selection.hpp"
#include <opxy/ui/Drawing.hpp>
namespace liminal::modular {
using opxy::u32;
using opxy::u8;
namespace d=opxy::draw;
enum class Panel { Stock, Morph, Hocket, Print, Mic };

struct SharedPage {
    static constexpr u32 first=LO_MORPH*282, count=first+LO_HOCKET*89;
    using Frame=d::ExtendedFrame<LO_MORPH*4,LO_MORPH?64:1,count?count:1,48,8,false>;
    // Two segments for each wrapped note plus the grid, labels and marker.
    static constexpr u32 capacity=LO_PRINT ? 2*8*120+128 : LO_MIC ? 128 : 0;
    struct Box { opxy::u16 x,w; u8 y,h,shade; };
    Box boxes[capacity?capacity:1];
#if LO_MIC
    // Static eye artwork only. Keep owned pixels, never a borrowed scan line.
    static constexpr u32 rows=72, width=118;
    struct Row { opxy::u16 x; u8 y,n,pixels[width]; } eye[rows];
    u32 lines;
#endif
    Frame frame;
    u32 track,serial,used;
    Panel owner;
    bool valid,writing;
    static constexpr bool installed(Panel p) {
        return (p==Panel::Morph && LO_MORPH) || (p==Panel::Hocket && LO_HOCKET) ||
               (p==Panel::Print && LO_PRINT) || (p==Panel::Mic && LO_MIC);
    }
    void close() {
        valid=writing=false;
        owner=Panel::Stock;
        used=0;
#if LO_MIC
        lines=0;
#endif
    }
    // A ticket expires on replacement, dismissal or a project/track change.
    u32 begin(Panel p,u32 t) {
        if (writing || !installed(p) || t>=8) return 0;
        if (!valid || owner!=p || track!=t) {
            for (u32 i=0;i<Frame::node_count;++i) {
                d::hide(frame,i);
                frame.nodes[i].paint=d::Paint::hidden;
            }
#if LO_MORPH
            for (auto& path:frame.paths) { path={}; path.key=1; }
#endif
        }
        close();
        writing=true;
        owner=p;
        track=t;
        if (!++serial) ++serial;
        return serial;
    }
    static void fill(void* ptr,int x,int y,int w,int h,unsigned shade) {
        auto& self=*static_cast<SharedPage*>(ptr);
        if (!self.writing) return;
        if (w<=0 || h<=0 || x>=480 || y>=220 || x<=-w || y<=-h) return;
        if (shade>255 || self.used>=capacity ||
            (self.owner!=Panel::Print && self.owner!=Panel::Mic)) { self.close(); return; }
        if (x<0) { w+=x; x=0; }
        if (y<0) { h+=y; y=0; }
        if (w>480-x) w=480-x;
        if (h>220-y) h=220-y;
        self.boxes[self.used++]={opxy::u16(x),opxy::u16(w),u8(y),u8(h),u8(shade)};
    }
#if LO_MIC
    static void span(void* ptr,int x,int y,const u8* pixels,int n) {
        auto& self=*static_cast<SharedPage*>(ptr);
        if (!self.writing) return;
        if (self.owner!=Panel::Mic || !pixels || self.lines>=rows || n<1 || n>int(width) ||
            x<0 || x>480-n || y<0 || y>=220) { self.close(); return; }
        auto& r=self.eye[self.lines++];
        r.x=opxy::u16(x); r.y=u8(y); r.n=u8(n);
        for (int i=0;i<n;++i) r.pixels[i]=pixels[i];
    }
#endif
    bool present(u32 ticket,const d::Node* nodes,u32 n,const d::Text (&texts)[48],
                 const Frame::path_type* paths=nullptr) {
        if (!writing || ticket!=serial) return false;
        const u32 expected=owner==Panel::Morph?282u:owner==Panel::Hocket?89u:0u;
        if (n!=expected || bool(n)!=bool(nodes) || (owner==Panel::Morph)!=bool(paths)) {
            close(); return false;
        }
#if LO_MORPH
        if (paths) for (u32 i=0;i<4;++i) frame.paths[i]=paths[i];
#endif
        const u32 offset=owner==Panel::Hocket?first:0;
        if (offset+n>count) { close(); return false; }
        for (u32 i=0;i<n;++i) frame.nodes[offset+i]=nodes[i];
        if (&frame.texts!=&texts) for (u32 i=0;i<48;++i) frame.texts[i]=texts[i];
        if (!d::valid(frame)) { close(); return false; }
        writing=false;
        valid=true;
        return true;
    }
    bool showing(u32 t) const { return valid && t==track; }
    void release(u32 ticket) { if (serial==ticket) close(); }
};
// Synchronous GUI callbacks, fixed for the lifetime of the resident profile.
// A null surface revokes focus. A losing client can release only its own ticket.
using FocusReader=bool (*)(u32&,u32&);
using FrameOwner=bool (*)(SharedPage*,FocusReader);
using TurnOwner=bool (*)(u32,u32,const opxy::i32*,bool);
struct Presenters {
    FrameOwner mic,morph,notes;
    TurnOwner turn;

    bool installNotes(FrameOwner draw,TurnOwner move) {
        if (!(LO_HOCKET || LO_PRINT) || !draw || !move ||
            (notes && (notes!=draw || turn!=move))) return false;
        notes=draw;
        turn=move;
        return true;
    }

    bool install(Panel tool,FrameOwner client) {
        if (!client || !SharedPage::installed(tool)) return false;
        auto* slot=tool==Panel::Mic?&mic:tool==Panel::Morph?&morph:nullptr;
        if (!slot || (*slot && *slot!=client)) return false;
        *slot=client;
        return true;
    }
    bool present(SharedPage* page,FocusReader focus) const {
        // Explicit mic menu first, then the active note panel, then Morph HUD.
        const FrameOwner clients[]={mic,notes,morph};
        bool taken=false;
        for (u32 i=0;i<3;++i) {
            if (!clients[i]) continue;
            auto* surface=taken?nullptr:page;
            const bool wants=clients[i](surface,focus);
            if (!surface) continue;
            const auto owner=surface->owner;
            const bool right=i==0 ? owner==Panel::Mic : i==1 ?
                (owner==Panel::Hocket || owner==Panel::Print) : owner==Panel::Morph;
            taken=wants && right && surface->valid && !surface->writing;
            if (surface->writing || (wants && !taken)) surface->close();
        }
        if (page && !taken) page->close();
        return taken && page && page->valid;
    }
};
#if LO_MORPH || LO_MIC
bool installPage(Panel,FrameOwner);
#endif
#if LO_HOCKET || LO_PRINT
bool installNotePages(FrameOwner,TurnOwner);
#endif
} // namespace liminal::modular
