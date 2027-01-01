// One instance per live note session. History belongs to the existing final gate tap.
#pragma once
#include "PrintPanel.hpp"
#include "Surface.hpp"
#include "PrintPort.hpp"
namespace liminal::ui {
struct Print {
    pp::SessionWriter<Editor> writer;
    pp::Audition<Listen> audition{};
    pp::Pass rotated{};
    modular::PrintPanel page{};
    u32 base{},elapsed{},last{},fraction{},previousTick{},quietUs{};
    bool estimated{};
    u32 target{};
    bool following{},dirty{},lastShift{};
    explicit Print(port::Session& notes):writer(notes.binding()) {}
    void stop(Surface& out) {
        if (audition.playing) dirty=true;
        audition.stop(out.listen);
        page.preview={};
    }
    void close(Surface& out,pp::History& h) {
        stop(out);
        h.pinned=-1;
        target=0;
        dirty=true;
        page={};
    }
    void pin(Surface& out,pp::History& h,unsigned t,bool system) {
        target=0;
        dirty=true;
        page={};
        page.origin=t;
        page.settings=system;
        page.listen=h.enabled;
        for (u32 i=0;i<sizeof pp::sizes;++i)
            if (h.span==pp::Quarter*pp::sizes[i]) page.setting=i;
        page.selected=1u<<t;
        if (!system && h.pin()) writer.pin(out.editor);
    }
    void configure(Surface& out,pp::History& h,u32 setting,bool listen) {
        if (setting==page.setting && listen==page.listen) return;
        if (!out.preferences || !out.preferences(out.ctx,setting,listen)) {
            page.status="Save failed";
            return;
        }
        page.setting=setting;
        page.listen=listen;
        page.status=nullptr;
        page.pass=nullptr;
        target=page.shift_ticks=0;
        h.init(setting,listen);
    }
    u32 mask() const { return pp::mask(page.scope,page.origin,page.selected); }
    void refresh(const pp::History& h) {
        page.pass=h.take() && page.shift_ticks ? &rotated : h.take();
        page.preview={audition.playing,audition.phase};
    }
    void advance(Surface& out,const port::Reading& r,u32 now) {
        if (!audition.playing) return;
        if (!page.pass || following!=r.playing || (audition.tracks&r.muted)) { stop(out); return; }
        if (r.playing) elapsed=r.position-base;
        else {
            const u32 delta=now-last;
            // The free-running 96 PPQN clock remains authoritative after Stop.
            // Only synthesize ticks when the clock is actually stationary.
            const u32 step=r.position-previousTick;
            previousTick=r.position;
            if (delta>1000000 || step>480) { stop(out); return; }
            if (step && !estimated) {
                elapsed+=step;
                quietUs=0;
            } else {
                quietUs+=delta;
                if (estimated || quietUs>=40000) {
                    const u32 project=printing::projectTempo();
                    const u32 tempo=project?project:r.tempo;
                    if (tempo<200 || tempo>3000) { stop(out); return; }
                    const u32 ticks=quietUs*tempo+fraction;
                    elapsed+=ticks/6250000;
                    fraction=ticks%6250000;
                    quietUs=0;
                    // Rebase on the first returning sample without counting it twice.
                    estimated=!step;
                }
            }
        }
        last=now;
        audition.update(out.listen,*page.pass,elapsed);
    }
    void preview(Surface& out,const port::Reading& r,u32 now) {
        if (audition.playing) { stop(out); return; }
        if (!page.pass || !mask()) { page.status="No pass or tracks"; return; }
        if (mask()&r.muted) { page.status="Track muted"; return; }
        if (!out.listen.ready()) { page.status="Preview unavailable"; return; }
        for (u32 t=0;t<8;++t) if ((mask()&(1u<<t)) &&
                (page.pass->lanes[t].lost || page.pass->lanes[t].count>pp::Capacity)) {
            page.status="Pass overflow";
            return;
        }
        following=r.playing;
        elapsed=following?r.position%page.pass->length:0;
        base=r.position-elapsed;
        previousTick=r.position;
        fraction=quietUs=0;
        estimated=false;
        last=now;
        audition.start(out.listen,mask());
        advance(out,r,now);
    }
    // Combine detents from one GUI interval. The pinned pass stays immutable.
    // Always settle the preview before an action can print or audition it.
    void settle(Surface& out,pp::History& h) {
        const u32 value=target;
        if (!h.take() || value==page.shift_ticks) return;
        const bool resume=audition.playing;
        stop(out); // release before overwriting any active Note pointer
        if (value) pp::rotate_pass(*h.take(),value,rotated);
        page.shift_ticks=value;
        refresh(h);
        if (resume) {
            audition.start(out.listen,mask());
            audition.update(out.listen,*page.pass,elapsed);
        }
    }
    static u32 step(u32 current,int delta,u32 limit) {
        return delta < -int(current) ? 0 : delta>int(limit-current) ? limit : u32(int(current)+delta);
    }
    void turn(Surface& out,pp::History& h,u32 k,int delta) {
        if (!delta) return;
        dirty=true;
        page.status=nullptr;
        if (page.settings) {
            if (k==0) configure(out,h,page.setting,delta>0);
            if (k==1) configure(out,h,step(page.setting,delta,12),page.listen);
        } else if (k==0) {
            stop(out);
            page.scope=step(page.scope,delta,2);
        } else if (k==1 && h.take()) {
            target=pp::grid_offset(*h.take(),mask(),target,delta);
        }
    }
    // Return true only to dismiss. Keep a failed transaction open with a reason.
    bool action(Surface& out,pp::History& h,u32 key,bool shift,bool system,
                const port::Reading& r,u32 now) {
        dirty=true;
        page.status=nullptr;
        if (page.settings) {
            if (key==6) configure(out,h,page.setting,!page.listen);
            if (key==7 || key==8) turn(out,h,1,key==7?-1:1);
            if (key==9) { page.settings=false; return system; }
            return false;
        }
        if (key==11) target=0;
        settle(out,h);
        refresh(h);
        if (key>=14 && key<=21) {
            if (page.scope==2) { stop(out); page.selected^=1u<<(key-14); }
        } else if (key==8) preview(out,r,now);
        else if (key==6) { stop(out); page.scope=(page.scope+1)%3; }
        else if (key==7 || key==9) {
            stop(out);
            if (key==7 && !shift) { page.settings=true; return false; }
            if (!out.editor.ready()) { page.status="Editor unavailable"; return false; }
            if (key==7) {
                if (!writer.undo(out.editor)) { page.status="Undo unavailable"; return false; }
            } else {
                if (!page.pass) return false; // The chart already explains the missing pass.
                page.status=writer.write(out.editor,page.pass,mask());
                if (page.status) return false;
            }
            if (!port::publish()) { page.status="Project changed"; return false; }
            return true;
        }
        return false;
    }
    bool draw(Surface& out,pp::History& h,Text (&texts)[48],bool shift) {
        settle(out,h);
        refresh(h);
        lastShift=shift;
        dirty=false;
        auto snapshot=page;
        snapshot.selected=mask();
        snapshot.shiftHeld=shift;
        field::Grey canvas{texts,out.ctx,out.fill,nullptr};
        return snapshot.draw(canvas);
    }
};
}
