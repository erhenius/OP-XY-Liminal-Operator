// Host fixture for the generated display and the SDK retained renderer.
// All platform reads and writes go to in-process test doubles.
// Cases 0..6: first slot occupied, no slot free, absent asset, missing caption,
// partial constructor, lost slot, changed artwork. No device or firmware input.
#include <cassert>
#include <cstring>
#include <cstdio>
namespace view=liminal::panel;
namespace gui=liminal::modular;
namespace plat=opxy::platform;
namespace screen=opxy::screen;
namespace {
int scenario{},attempts{},loads{},paints{},dismissals{},updates{},words{},traces{};
u32 empty{},enabled=1,selected=2,module=0,flight{},last{},current{};
static screen::PathNode paths[380]{};
static screen::PathCommand commands[4][65]{};
static screen::Leaf captions[48]{};
static screen::Document doc{},other{};
bool isReady=true;
template<class T> u32 addr(T* ptr){assert(plat::Address(ptr)<(1ULL<<32));return u32(plat::Address(ptr));}
void create(screen::Base* o,u32 page,const char* asset) { o->page=page;o->asset=asset;o->loader=&doc; }
void load(screen::Base* o) { ++loads; if(scenario!=2)o->svg=&doc; }
void locate(const void*) {}
void rerender(screen::Base*) {++paints;}
void clearNode(screen::PathNode*) {}
void setMatrix(screen::Leaf*,const opxy::i32*) {}
void setText(void*,const char*) { ++words; }
void drawLine(opxy::i32* a,opxy::i32* b,const u32* ink) {
    assert(a[0]==12*1024 && b[0]==21*1024 && *ink==0xff464646u);
    assert(a[1]==(9+traces)*1024 && b[1]==a[1]);
    ++traces;
}
void* lookup(void*,const char* id,u32) {
    unsigned i=0;
    if (std::sscanf(id,"liminal_text_%u",&i)==1) {
        if (scenario==3 && !i) return nullptr;
        captions[i].vtable=screen::kTextLeaf;
        return &captions[i];
    }
    if (std::sscanf(id,"liminal_palette_%u",&i)==1) i+=371;
    else if (std::sscanf(id,"liminal_node_%u",&i)!=1) return nullptr;
    auto& p=paths[i];
    p.leaf.vtable=screen::kPathLeaf;
    if(i<4) {
        for(int j=0;j<65;++j)commands[i][j].type=!j?1:j==64?5:2;
        auto at=addr(&commands[i][0]);
        p.commands={at,at+65*32,at+65*32};
    }
    return &p;
}
bool request(gui::SharedPage* p,gui::FocusReader focus) {
    if(!p) {++dismissals;view::canvas.release(last);return false;}
    u32 track{},m{};
    assert(focus(track,m));
    constexpr auto who=LO_HOCKET?gui::Panel::Hocket:LO_PRINT?gui::Panel::Print:
                      LO_MIC?gui::Panel::Mic:gui::Panel::Morph;
    last=p->begin(who,track);
    assert(last);
    ++updates;
    if (who==gui::Panel::Print || who==gui::Panel::Mic) gui::SharedPage::fill(p,12,9,10,2,70);
    for(auto& text:p->frame.texts)text={};
    for(u32 k=0;k<48;++k) gui::d::text(p->frame,k,0,0,1024,"ok");
    for(u32 i=0;i<gui::SharedPage::Frame::node_count;++i)gui::d::hide(p->frame,i);
    if (who==gui::Panel::Morph)
        return p->present(last,p->frame.nodes,282,p->frame.texts,p->frame.paths);
    return p->present(last,LO_HOCKET?p->frame.nodes+gui::SharedPage::first:nullptr,
                      LO_HOCKET?89:0,p->frame.texts);
}
}
plat::Address opxy::platform::host_stock_address(plat::Address a) {
    if(a==kProjectLoading) return Address(&flight);
    if(a==kScreen) return Address(&empty);
    if(a==view::kInputEnabled) return Address(&enabled);
    if(a==kInstrumentPageWord) return Address(&module);
    if(a==kSelectedTrack) return Address(&selected);
    switch(a){
        case 0x8d520844: return Address(create);
        case 0x8d520ce0: return Address(load);
        case 0x8d521028: return Address(locate);
        case 0x8d520308: return Address(lookup);
        case 0x8d51fe1c: return Address(rerender);
        case 0x8d5fa9c4: return Address(clearNode);
        case 0x8d5f06a6: return Address(setMatrix);
        case 0x8d6011f0: return Address(setText);
        case 0x8d51f97e: return Address(drawLine);
    }
    std::fprintf(stderr,"unmapped fixture call %lx\n",static_cast<unsigned long>(a));__builtin_trap();
}
int sdk_register_screen(const plat::Record* r,const plat::Screen* screen){
    const u32 page=plat::Address(r->page);
    assert(page!=228 && page>=82 && page<=254);
    ++attempts;
    if(scenario==1 || attempts==1)return 0;
    if(scenario==4){view::object.base.loader=&doc;return 0;}
    assert(screen->construct(screen->state,page)==screen->state);
    current=page;
    return 1;
}
int sdk_screen_ready(const plat::Record* r,const plat::Screen* s){
    return isReady && current==plat::Address(r->page) && s->state==reinterpret_cast<char*>(&view::object);
}
int main(int argc,char** argv){
    assert(argc==2);scenario=*argv[1]-'0';
#if LO_HOCKET || LO_PRINT
    assert(gui::installNotePages(request,[](u32,u32,const opxy::i32*,bool){return true;}));
#else
    assert(gui::installPage(LO_MIC?gui::Panel::Mic:gui::Panel::Morph,request));
#endif
    enabled=0;
    assert(!plat::liminalPage(42) && !attempts);
    enabled=1;
    auto slot=plat::liminalPage(42);
    if (scenario>=1 && scenario<=4){
        assert(!slot && !updates);
        int tried=attempts;
        assert(!plat::liminalPage(42) && attempts==tried);
        assert(scenario!=1 || attempts>20);
        assert(scenario!=4 || attempts==2);
        return 0;
    }
    assert(slot && slot==current && loads==1 && attempts==2 && updates==1);
    view::methods.frame(&view::object,0);
    view::methods.frame(&view::object,0);
    assert(paints==1 && words==48);
    assert(traces==(!LO_HOCKET && (LO_MIC || LO_PRINT) ? 2 : 0));
    assert(plat::liminalPage(plat::kFirstModPage+700)==slot && loads==1);
    if (scenario==5) isReady=false;
    else if(scenario==6) view::object.base.svg=&other;
    else flight=1;
    assert(!plat::liminalPage(42) && !view::canvas.valid && dismissals==2);
    view::methods.frame(&view::object,0);
    assert(paints==1);
}
