// Freestanding translation unit. Build selected clients only, without an
// instrument, player, microphone provider, final note service or project.
#include "Clients.hpp"
using namespace liminal::modular;
#if LO_MORPH
bool showMorph(SharedPage& page,MorphFrame& frame,int travel,bool hud) {
    morphcapture::display_page::init_frame(frame);
    morphcapture::display_page::sweep(frame,travel,true,hud);
    return morphPage(page,0,frame);
}
#endif
#if LO_HOCKET
bool showHocket(SharedPage& page,morphcapture::independent::Frame& frame,
                const morphcapture::independent::hud::Snapshot& source) {
    for (u32 n=0;n<frame.node_count;++n) d::hide(frame,n);
    for (u32 t=0;t<48;++t) d::text(frame,t,640*1024,320*1024,1024,"");
    morphcapture::independent::hocket_view::draw_page(frame,source);
    return hocketPage(page,source.track,frame);
}
#endif
#if LO_PRINT
bool showPrint(SharedPage& page,const PrintPanel& panel) {
    return printPage(page,panel.origin,panel);
}
#endif
#if LO_MIC
bool showMic(SharedPage& page,bool routing,const field::Menu& menu,const field::Music& music,
             const liminal::performance::Route& route,u32 ms) {
    return micPage(page,0,routing,menu,music,route,ms,true,true);
}
#endif

#if LO_MORPH || LO_MIC
// Verify registration across translation units, with the selected frame layout.
bool connectDisplay(Panel tool,FrameOwner client) {
    return installPage(tool,client);
}
#endif
