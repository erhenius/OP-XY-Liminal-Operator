// Included once by Native.cpp. Only GUI dispatch calls into the surface.
// A disconnected compositor cannot claim a single key. A failed presentation
// revokes the page. A consumed down always owns its matching up.
#include "Surface.hpp"
#if LO_HOCKET
#include "HocketPanel.hpp"
#endif
#if LO_PRINT
#include "Print.hpp"
#endif
namespace liminal::ui {
struct Gui {
    Surface out{};
    Page page{};
    u32 track{},owned{},since{},click{};
    bool pending{},system{},tapping{},busy{},mounted{};
#if LO_HOCKET
    // Stock briefly owns the display between instrument down and up on M4.
    // Keep only the gesture across that disconnect, never a surface pointer.
    u32 playerKey{},playerSince{},playerUp{};
    bool returning{};
    morphcapture::independent::Frame frame{};
#else
    Text texts[48]{};
#endif
#if LO_PRINT
    u32 tempoDown[4]{};
    Print printing;
    explicit Gui(port::Session& s):printing(s) {}
#else
    explicit Gui(port::Session&) {}
#endif
    void close(port::Session& s) {
        const auto old=page;
        page=Page::None;
        tapping=pending=false;
        click=0;
#if LO_HOCKET
        s.leavePage();
#endif
#if LO_PRINT
        printing.close(out,s.take());
#endif
        if (old!=Page::None) out.dismiss(out.ctx);
    }
    void retire(port::Session& s) {
        close(s);
#if LO_HOCKET
        playerKey=0;
        returning=false;
#endif
#if LO_PRINT
        printing.writer.reset();
#endif
    }
    bool context(Focus& f) {
        if (!mounted || !out.focus(out.ctx,f)) return false;
        if (f.system) { f.track=0; return LO_PRINT; }
        return f.track<8 && f.module && f.module<=4;
    }
    bool same(const Focus& f) const { return track==f.track && system==f.system; }
    bool paint(port::Session& s,bool shift) {
        bool ok=false;
        if (page==Page::None) return false;
        if (out.begin(out.ctx,page)) {
#if LO_HOCKET
            if (page==Page::Hocket)
                ok=morphcapture::independent::draw(frame,s,track,shift) &&
                   out.present(out.ctx,frame.nodes,frame.node_count,frame.texts);
#if LO_PRINT
            auto& captions=frame.texts;
#endif
#else
            auto& captions=texts;
#endif
#if LO_PRINT
            if (page==Page::Print)
                ok=printing.draw(out,s.take(),captions,shift) &&
                   out.present(out.ctx,nullptr,0,captions);
#endif
        }
        if (!ok) close(s);
        return ok;
    }
#if LO_PRINT
    void hold(port::Session& s,u32 now,bool shift) {
        if (!pending || now-since<1000000) return;
        pending=false;
        if (page==Page::Print) { close(s); return; }
        page=Page::Print;
        paint(s,shift);
    }
#endif
    void refresh(port::Session& s,const port::Reading& r,u32 now,bool shift) {
        if (!mounted || (!tapping && !pending && page==Page::None)) return;
        Focus f{};
        if (!context(f) || !same(f)) { close(s); return; }
        if (tapping && (shift || now-since>=150000)) tapping=false;
        if (shift) click=0;
#if LO_PRINT
        const bool opening=pending && now-since>=1000000;
        hold(s,now,shift);
        if (opening) return;
        if (page==Page::Print) {
            printing.advance(out,r,now);
            // The compositor retains the last valid chart. No idle rescans.
            if (!printing.dirty && !printing.audition.playing && shift==printing.lastShift) return;
        }
#endif
        if (!tapping && page!=Page::None) paint(s,shift);
    }
    bool turn(port::Session& s,u32 t,u32 k,int delta,bool shift) {
        Focus f{};
        click=0;
        if (tapping) { tapping=false; return false; }
        if (page==Page::None || k>=4 || (!system && t!=track)) return false;
        if (!context(f) || !same(f)) { close(s); return false; }
        if (!delta) return true;
#if LO_HOCKET
        if (page==Page::Hocket) {
            if (!s.edit(track,k,shift,delta) || !port::publish()) close(s);
            return true;
        }
#endif
#if LO_PRINT
        printing.turn(out,s.take(),k,delta);
#endif
        return true;
    }
    bool key(port::Session& s,const port::Reading& r,const u32* e,bool plain,bool shift,
             u32 now,void (*replay)(const u32*),u32 hudTrack) {
        const auto k=e[0];
        const bool down=e[1]!=0;
        const u32 bit=k<=21?1u<<k:0;
        Focus f{};
        if (!context(f)) { close(s); return !down && k==1; }
        if (!same(f)) {
            close(s);
            if (!down) return k==1;
        }
        if (shift || down) click=0;
#if LO_PRINT
        if (pending && k!=1 && down && !(k>=26 && k<=49)) {
            pending=false;
            owned&=~2u;
            if (page!=Page::Print) s.take().pinned=-1;
            replay(tempoDown);
        }
        if (k==1) {
            if (down) {
                if (shift || !replay) return false; // Shift+Tempo stays available to Mic.
                if (page==Page::Hocket) close(s);
                if (page==Page::None) {
                    track=f.track;
                    system=f.system;
                    printing.pin(out,s.take(),track,system);
                }
                tapping=false;
                since=now;
                pending=true;
                __builtin_memcpy(tempoDown,e,sizeof tempoDown);
                return true;
            }
            hold(s,now,shift);
            if (!pending) return true;
            pending=false;
            if (page!=Page::Print) s.take().pinned=-1;
            replay(tempoDown);
            return false; // stock gets the original up immediately after its replayed down
        }
        if (page==Page::Print && bit && k>=6) {
            if (down && printing.action(out,s.take(),k,shift,system,r,now)) close(s);
            return true;
        }
#endif
#if LO_HOCKET
        if (tapping && k!=track+14 && down) tapping=false;
        // A stock M4 press still belongs to stock. Only a visible controller
        // on this instrument may hand off directly to the note panel.
        if (k==9 && down && plain && !shift && page==Page::None && !f.system &&
            hudTrack==f.track+1 && !(owned&0x3c00u)) {
            track=f.track;
            system=false;
            page=Page::Hocket;
            return paint(s,false);
        }
        if (k>=14 && k<=21) {
            if (down) {
                if (k!=f.track+14) { close(s); return false; }
                tapping=plain && !f.system && (f.module==4 || page==Page::Hocket);
                track=f.track;
                system=false;
                since=now;
            } else if (tapping) {
                tapping=false;
                if (k==track+14 && plain && now-since<150000) {
                    if (page==Page::Hocket) close(s);
                    else { page=Page::Hocket; paint(s,shift); }
                }
            }
            return false; // stock retains both edges and the hold menu
        }
        if (page==Page::Hocket && !tapping) {
            if (k>=6 && k<=9) {
                if (k==9 && !shift) { if (down) close(s); return true; }
                if (down) close(s);
                return false;
            }
            if (k>=10 && k<=13) {
                if (down) click=plain && !(owned&0x3c00u)?bit:0;
                else {
                    if (click==bit && !shift) {
                        s.click(track,k-10);
                        if (!port::publish()) close(s);
                    }
                    click=0;
                }
                return true;
            }
        }
#endif
        return false;
    }
};
}
