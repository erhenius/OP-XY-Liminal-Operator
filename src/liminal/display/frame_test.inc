static SharedPage page{};
// Use real frames for the foreground and adversarial callbacks for stale ownership.
static void exercisePresenters() {
    Presenters bus{};
    static u32 dismissed{},last{};
    auto context=[](u32& t,u32& m){t=2; m=1; return true;};
    auto relinquish=[](SharedPage* surface,FocusReader){
        if (!surface) { ++dismissed; page.release(last); }
        return false;
    };
    auto unfinished=[](SharedPage* surface,FocusReader){
        if (surface) surface->begin(LO_MIC?Panel::Mic:Panel::Morph,2);
        return true;
    };
    assert(!bus.install(Panel::Stock,relinquish));
    assert(!bus.install(Panel::Print,relinquish));
    assert(!bus.install(Panel::Hocket,relinquish));
    assert(!bus.install(Panel::Mic,nullptr));
    assert(!bus.install(Panel::Morph,nullptr));
    for (auto k:{Panel::Mic,Panel::Morph}) {
        assert(bus.install(k,relinquish)==SharedPage::installed(k));
        assert(bus.install(k,relinquish)==SharedPage::installed(k));
        assert(!bus.install(k,unfinished));
    }
    auto move=[](u32,u32,const opxy::i32*,bool){return true;};
    assert(!bus.installNotes(unfinished,nullptr) && !bus.installNotes(nullptr,move));
    assert(bus.installNotes(unfinished,move)==bool(LO_HOCKET || LO_PRINT));
    assert(!bus.installNotes(relinquish,move));
    assert(!bus.present(&page,context) && !page.valid && !page.writing);
    bus={};
    for (auto k:{Panel::Mic,Panel::Morph}) bus.install(k,relinquish);
    assert(bus.installNotes(relinquish,move)==bool(LO_HOCKET || LO_PRINT));
    assert(!bus.present(nullptr,context) && dismissed==bool(LO_HOCKET || LO_PRINT)+LO_MIC+LO_MORPH);
    assert(!bus.present(&page,context));
#if LO_MIC || LO_MORPH
    Presenters selected{};
    static bool wantMic=false,wantMorph=false;
    (void)wantMic; (void)wantMorph;
#if LO_MORPH
    static MorphFrame source{};
    morphcapture::display_page::init_frame(source);
    morphcapture::display_page::sweep(source,20,true,true);
    auto hud=[](SharedPage* p,FocusReader focus){
        if (!p) { page.release(last); wantMorph=false; return false; }
        u32 t{},m{};
        if (!wantMorph || !focus(t,m) || m>3 || !morphPage(*p,t,source)) return false;
        last=p->serial;
        return true;
    };
    assert(selected.install(Panel::Morph,hud));
    wantMorph=true;
    assert(selected.present(&page,context) && page.owner==Panel::Morph && page.showing(2));
#endif
#if LO_MIC
    static Mic input({nullptr,[](void*,int,int){}});
    input.menu.open(input.music);
    auto microphone=[](SharedPage* p,FocusReader focus){
        if (!p) { wantMic=false; return false; }
        u32 t{},m{};
        return wantMic && focus(t,m) && micPage(*p,t,false,input.menu,input.music,input.route,0,true,true);
    };
    assert(selected.install(Panel::Mic,microphone));
    wantMic=true;
    const auto before=dismissed;
    selected.installNotes(relinquish,move);
    assert(selected.present(&page,context) && page.owner==Panel::Mic && page.showing(2));
    assert(dismissed==before+bool(LO_HOCKET || LO_PRINT) && !wantMorph && page.lines==72);
#endif
    assert(!selected.present(nullptr,context));
    assert(!selected.present(&page,context) && !page.valid && !page.writing);
#endif
}
static void exercisePage() {
    exercisePresenters();
    for (Panel p:{Panel::Stock,Panel::Morph,Panel::Hocket,Panel::Print,Panel::Mic}) {
        if (!SharedPage::installed(p)) { assert(!page.begin(p,0)); continue; }
        assert(!page.begin(p,8));
        const auto first=page.begin(p,0);
        assert(first && !page.begin(p,0) && !page.valid);
        page.close();
        const auto second=page.begin(p,1);
        assert(second && first!=second);
        page.release(first);
        assert(page.writing && !page.present(first,nullptr,0,page.frame.texts));
        assert(!page.present(second,nullptr,1,page.frame.texts) && !page.writing);
    }
#if LO_PRINT || LO_MIC
    const auto kind=LO_PRINT?Panel::Print:Panel::Mic;
    assert(page.begin(kind,0));
    SharedPage::fill(&page,-5,219,8,3,200);
    assert(page.used==1 && page.boxes[0].w==3 && page.boxes[0].h==1);
    for (u32 i=0;i<SharedPage::capacity;++i) SharedPage::fill(&page,1,1,10,10,5);
    assert(!page.writing && !page.valid);
#endif
#if LO_MORPH
    namespace m=morphcapture::display_page;
    static m::Frame sweep{};
    for (int i=-64;i<=64;++i) {
        m::init_frame(sweep);
        m::sweep(sweep,i,true,(i&1)!=0,i/2,true);
        assert(morphPage(page,4,sweep));
        assert(page.showing(4) && !page.showing(3));
        assert(!std::memcmp(page.frame.nodes,sweep.nodes,sizeof sweep.nodes));
        assert(!std::memcmp(page.frame.paths,sweep.paths,sizeof sweep.paths));
    }
#endif
}
