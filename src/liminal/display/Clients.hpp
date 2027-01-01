#pragma once
#include "SharedPage.hpp"
#if LO_MORPH
#include "MorphSweep.hpp"
#endif
#if LO_MIC
#include "MicPage.hpp"
#endif
#if LO_PRINT
#include "PrintPanel.hpp"
#endif
#if LO_HOCKET
#include "HocketPanel.hpp"
#endif

namespace liminal::modular {
#if LO_MORPH
// Accept a complete controller frame or the original AUX/HUD sweep below.
using MorphFrame=morphcapture::display_page::Frame;
inline bool morphPage(SharedPage& page,u32 track,const MorphFrame& f) {
    const auto ticket=page.begin(Panel::Morph,track);
    return ticket && page.present(ticket,f.nodes,282,f.texts,f.paths);
}
#endif
#if LO_HOCKET
inline bool hocketPage(SharedPage& page,u32 track,const morphcapture::independent::Frame& f) {
    const auto ticket=page.begin(Panel::Hocket,track);
    return ticket && page.present(ticket,f.nodes,89,f.texts);
}
#endif
#if LO_PRINT
inline bool printPage(SharedPage& page,u32 track,const PrintPanel& menu) {
    const auto ticket=page.begin(Panel::Print,track);
    if (!ticket) return false;
    field::Grey g{page.frame.texts,&page,SharedPage::fill,nullptr};
    if (menu.draw(g) && page.present(ticket,nullptr,0,g.texts)) return true;
    page.release(ticket);
    return false;
}
#endif
#if LO_MIC
inline bool micPage(SharedPage& page,u32 track,bool routing,const field::Menu& menu,
                    const field::Music& music,const performance::Route& route,u32 ms,bool keys,bool saved) {
    const auto ticket=page.begin(Panel::Mic,track);
    if (!ticket) return false;
    field::Grey g{page.frame.texts,&page,SharedPage::fill,SharedPage::span};
    g.begin();
    if (routing) route.paint(g);
    else performance::micPage(g,menu,music,route,ms,keys,saved);
    if (g.valid && page.present(ticket,nullptr,0,g.texts)) return true;
    page.release(ticket);
    return false;
}
#endif
}
