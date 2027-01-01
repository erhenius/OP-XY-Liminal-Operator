#include "SharedPage.hpp"
// One surface per resident session. Invoked at frame boundaries, even when the
// controller has no visible panel yet. Preserve paired key releases on loss.
namespace liminal::port {
namespace {
using modular::Panel;
using modular::SharedPage;
struct DisplayPort {
    SharedPage* page;
    u32 ticket;
    bool (*focus)(u32&,u32&);
    static bool current(void* ptr,ui::Focus& f) {
        f.system=false;
        return static_cast<DisplayPort*>(ptr)->focus(f.track,f.module);
    }
    static bool start(void* ptr,ui::Page kind) {
        auto& self=*static_cast<DisplayPort*>(ptr);
        if (!bank || kind==ui::Page::None) return false;
        self.ticket=self.page->begin(kind==ui::Page::Hocket?Panel::Hocket:Panel::Print,bank->gui.track);
        return self.ticket!=0;
    }
    static bool finish(void* ptr,const ui::Node* nodes,u32 n,const ui::Text (&texts)[48]) {
        auto& self=*static_cast<DisplayPort*>(ptr);
        return self.page->present(self.ticket,nodes,n,texts);
    }
    static void drop(void* ptr) {
        auto& self=*static_cast<DisplayPort*>(ptr);
        self.page->release(self.ticket);
    }
#if LO_PRINT
    static void box(void* ptr,int x,int y,int w,int h,unsigned level) {
        auto& self=*static_cast<DisplayPort*>(ptr);
        SharedPage::fill(self.page,x,y,w,h,level);
    }
#endif
};
DisplayPort display;
}
bool foreground(SharedPage* page,bool (*focus)(u32&,u32&)) {
    if (!bank || bank->gui.busy) return false;
    auto& g=bank->gui;
    const bool ours=g.mounted && g.out.ctx==&display;
    u32 t{},m{};
    if (!page || !focus || !focus(t,m) || !session()) {
        if (ours) ui::disconnect();
        return false;
    }
    if (g.mounted && !ours) return false;
    if (ours && (page!=display.page || focus!=display.focus ||
        ((g.pending || g.tapping || g.page!=ui::Page::None) && g.track!=t))) ui::disconnect();
    if (!g.mounted) {
        display={page,0,focus};
        ui::Surface out{};
        out.ctx=&display;
        out.focus=DisplayPort::current;
        out.begin=DisplayPort::start;
        out.present=DisplayPort::finish;
        out.dismiss=DisplayPort::drop;
#if LO_PRINT
        out.fill=DisplayPort::box;
        out.editor={nullptr,printing::scene,printing::view,printing::identity,
                    printing::shared,printing::sync,printing::commit};
        out.listen={nullptr,[](void*,u32 t,pp::Gate gate) {
            printing::start(t,gate.key,gate.packed,gate.manual,gate.fifth);
        },printing::release};
        out.preferences=printing::persist;
#endif
        if (!ui::connect(out)) return false;
    }
    return g.page!=ui::Page::None && page->showing(t) && display.ticket==page->serial;
}
}
