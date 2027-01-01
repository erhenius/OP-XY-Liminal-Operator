// Included after the SDK's own traversal fixture. The original cases run first.
static opxy::u32 requested, requests, shown, published, player;
opxy::u32 opxy::platform::liminalPage(opxy::u32) { ++requests; return requested; }
int main() {
    require(upstream()==0);
    using opxy::u32;
    sdk_screen_show=[](u32 slot){ ++published; shown=slot; };
    sdk_screen_substitute=[](u32 sel){ ++substitutions; return sel==46?player:0u; };
    ready=1;
    sample_page=2;
    sample_screen_page=212;
    player=159;
    for (u32 slot:{82u,147u,253u,254u}) for (u32 selected=1;selected<kPainted;++selected) {
        if (selected==slot) continue;
        owned_page=selected>81?selected:0;
        for (u32 claim:{slot,0u}) {
            refreshes=requests=published=substitutions=0;
            requested=claim;
            opxy::platform::ScreenCursor c{};
            u32 seen[kSlots]{},total=0;
            const u32 replacement=claim?slot:selected==46?player:0;
            do {
                u32 actual=c.slot/4;
                require(actual<kSlots && ++seen[actual]==1);
                require(actual==((c.page==selected && replacement)?replacement:c.page));
                if (total==1 && owned_page) require(c.page==selected);
                ++total;
                c.slot+=4;
            } while (sdk_screen_next(&c,selected));
            require(!seen[kPainted] && total==kPainted-bool(replacement) && seen[selected]==!replacement);
            require(refreshes==1 && requests==1 && published==1 && substitutions==1);
            require(shown==(replacement?replacement:selected==2?sample_screen_page:selected));
            require(sdk_screen_sample_page()==(selected==2 && !claim?sample_screen_page:0));
            if (claim) require(sdk_screen_activation(slot,0) && !sdk_screen_activation(selected,0));
            else require(!sdk_screen_activation(slot,0) || (selected==2 && slot==sample_screen_page));
        }
    }
    // The logical source can exceed 65535. Only the loader may use the last slot.
    owned_page=kMod;
    for (u32 front:{0u,254u,82u,0u}) {
        requested=front;
        u32 order[kSlots+1]{}, count=0, seen[kSlots]{};
        opxy::platform::ScreenCursor c{};
        do {
            const u32 slot=c.slot/4;
            require(slot<kSlots && ++seen[slot]==1 && count<kSlots);
            order[count++]=c.page;
            if (c.page==kMod) require(slot==(front?front:kPainted));
            c.slot+=4;
        } while (sdk_screen_next(&c,kMod));
        require(order[1]==kMod && count==kSlots-bool(front));
        require(seen[kPainted]==!front && shown==(front?front:kMod));
    }
    requested=0;
    std::puts("PASS loaded machine to panel and back without reusing the loader slot");
#ifdef OPXY_INSTRUMENT_SCREEN
    // Morph, Hocket above Morph, Morph again, then hand back to stock.
    owned_page=228;
    sdk_instrument_screen=[](u32,opxy::platform::InstrumentOffer& offer){
        offer.page=228;
        offer.track=opxy::hardware::InstrumentTrack::fromNumber(3);
    };
    for (u32 front:{228u,254u,228u,0u}) {
        if (!front) sdk_instrument_screen=nullptr;
        requested=front==254?254u:0u;
        opxy::platform::ScreenCursor c{};
        do { c.slot+=4; } while (sdk_screen_next(&c,42));
        require(liminal::visibleControllerTrack(228)==(front==228?3u:0u));
        require(!liminal::visibleControllerTrack(254));
    }
    std::puts("PASS foreground track identity and Morph to shared page to Morph to stock");
#endif
    std::puts("PASS shared page and handback over stock, player, sample and own pages");
}
