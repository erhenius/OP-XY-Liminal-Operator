#pragma once
#include "Selection.hpp"
#if LO_HOCKET
#include "NoteSession.hpp"
#include <opxy/ui/Drawing.hpp>
#include "NoteArtwork.hpp"

// Use only the reindexed Hocket artwork and original captions. No AUX scene, renderer or project is required.
namespace morphcapture::independent {
namespace hud {
struct Snapshot {
    note::Row hocket;
    note::Editor editor;
    opxy::u32 cursor;
    note::Status routeStatus;
    bool noteProvider;
    opxy::u32 track,shifted;
};
}
namespace d=opxy::draw;
using opxy::u32;
using opxy::i32;
using Frame=d::ExtendedFrame<0,1,89,48,8,false>;
inline void node(Frame& f,u32 n,i32 x,i32 y) {
    d::place(f,n,x*1024,y*1024,1024,0,d::Paint::keep);
}
inline void txt(Frame& f,u32 n,i32 x,i32 y,const char* s,i32 scale=1024) {
    d::text(f,n,x*1024,y*1024,scale,s);
}
#include "HocketView.hpp"

template<class Output>
bool draw(Frame& frame,const liminal::modular::Notes<Output>& notes,u32 track,bool shifted) {
    if (track>=8 || !notes.attached() || !notes.view().target || notes.view().paused) return false;
    hud::Snapshot s{};
    s.track=track;
    s.shifted=shifted;
    s.hocket=notes.record().routes.row[track];
    s.noteProvider=true;
    s.editor=notes.view().editor;
    if (notes.view().cursor) s.cursor=notes.view().cursor[track];
    if (notes.view().feedback) s.routeStatus=notes.view().feedback[track];
    for (u32 n=0;n<Frame::node_count;++n) d::hide(frame,n);
    for (u32 n=0;n<Frame::text_count;++n) txt(frame,n,640,320,"");
    hocket_view::draw_page(frame,s);
    return true;
}
} // namespace morphcapture::independent
#endif
