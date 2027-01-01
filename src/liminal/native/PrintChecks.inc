#if LO_PRINT
void printChecks(mod::SharedPage& shared, mod::FocusReader context) {
    namespace pf=print_fixture;
    pf::editing=true;
    Editor source{};
    source.init();
    auto& original=source.records[0];
    original.b[0]=16;
    original.b[0x14]=9;
    original.b[0x30]=1;
    original.b[0x34]=5;
    for (unsigned t=0;t<8;++t) {
        patternCounts[t]=t==1?2:1;
        pf::records[t][0]=original;
    }
    seed();
    focus={1,1,false}; selected=1;
    assert(!mod::registered.present(&shared,context));
    auto undo=[](){shift=1; press(7); shift=0;};
    auto take=[](){
        ticks96=0; playing=1; advance(0); pass(61); playing=0; wake();
        hold(); assert(ui::visible()==Page::Print && io::session()->take().take());
    };
    auto before=[](){
        assert(!pf::notifications && !pf::commits && !memory[0x99] && patternCounts[1]==2);
        assert(io::session()->record().marks.bits[1]==2 && !io::session()->binding().active());
    };
    take();
    pf::parked=2; press(9); before(); // BAR claimed T2 after pin
    pf::parked=1; pf::transpose=true; press(9); before();
    pf::transpose=false; pf::records[1][0].b[40]++; press(9); before();
    pf::records[1][0]=original;
    pf::recordBusy=1; press(9); before(); pf::recordBusy=0;
    press(9); // parked T1 must not block T2
    assert(ui::visible()==Page::None && pf::commits==1 && pf::notifications==1);
    assert(patternCounts[1]==3 && memory[0x99]==2 && io::session()->binding().active()==2);
    assert(io::session()->record().marks.bits[1]==6);
    assert(!std::memcmp(&original,&pf::records[1][0],sizeof original));
    auto& copy=pf::records[1][2];
    assert(copy.b[0]==32 && copy.b[0x14]==1 && !copy.b[0x30] && copy.b[0x34]==5);
    pp::notes::Container notes{};
    std::memcpy(&notes,copy.b+pp::NotesOffset,sizeof notes);
    assert(notes.count==1 && notes.slots[0].note.pitch==61);
    // A Mic takeover revokes our surface. Rebinding in the same project must
    // preserve undo, including all the original conflict checks.
    assert(!mod::registered.present(nullptr,context));
    assert(!mod::registered.present(&shared,context));
    hold(); pf::parked=2; undo();
    pf::parked=0; memory[0x99+33]=2; undo(); // another scene references the copy
    memory[0x99+33]=0; copy.b[40]++; undo(); copy.b[40]--;
    assert(pf::commits==1 && patternCounts[1]==3 && io::session()->binding().active()==2);
    undo();
    assert(ui::visible()==Page::None && pf::commits==2 && pf::notifications==2);
    assert(patternCounts[1]==2 && !memory[0x99] && !io::session()->binding().active());
    assert(io::session()->record().marks.bits[1]==2);
    hold(); memory[12]=2; memory[15]=1; wake(); press(9);
    assert(pf::commits==2 && !memory[0x99] && patternCounts[1]==2); hold();
    memory[12]=0; memory[15]=0; wake();
    // A generation change between pin and write invalidates the entire receipt.
    take(); ++generation; press(9); wake();
    assert(!io::session() && pf::commits==2 && patternCounts[1]==2 && !memory[0x99]);
    seed();
    take(); press(9);
    assert(pf::commits==3 && projectSave());
    auto reload=[](){projectReload(); wake(); assert(io::session());};
    reload();
    assert(io::session()->record().marks.bits[1]==6 && io::session()->binding().active()==2);
    hold(); undo(); assert(pf::commits==3 && patternCounts[1]==3); hold();
    // P6 sequence wraps from 255 to zero. A torn save must leave the previous slot valid.
    pf::pref(0,255,4,1); pf::pref(1,0,5,0); reload();
    auto settings=[](unsigned quarters,bool enabled){
        const auto& h=io::session()->take();
        assert(h.span==quarters*pp::Quarter && h.enabled==enabled);
    };
    settings(12,false);
    hold(); press(7); pf::shortWrite=true; press(6); pf::shortWrite=false;
    settings(12,false); reload(); settings(12,false);
    hold(); press(7); pf::badReadback=true; press(6); pf::badReadback=false;
    settings(12,false); reload(); settings(12,false);
    hold(); press(7); press(6); settings(12,true);
    assert(pf::files[0][2]==1 && pf::files[0][3]==5 && pf::files[0][4]==1);
    reload(); settings(12,true);
    pf::files[0][5]^=1; reload(); settings(12,false);
    pf::files[1][5]^=1; reload(); settings(8,true);
    // A linked T2 has physical slot 1 selected despite its raw row 0. No intervening
    // wake should be needed to protect it when writing and undoing T1.
    seed();
    memory[12]=2; memory[15]=1;
    selected=0; focus={0,1,false};
    ticks96=0; playing=1; advance(0);
    assert(attack(0,66)==77); ticks96=12; assert(lift(0,66)==77);
    ticks96=io::session()->take().span; wake(); playing=0; wake();
    hold(); press(9);
    assert(memory[0x98]==1 && io::session()->binding().active()==3);
    hold(); undo();
    assert(!memory[0x98] && io::session()->binding().active()==2);
    memory[12]=0; memory[15]=0;
    ui::disconnect();
    pf::editing=false;
    std::puts("PASS platform print, protected undo, BAR ownership and P6 recovery");
}
#endif
#if LO_PRINT
void auditionChecks(mod::SharedPage& shared, mod::FocusReader context) {
    namespace pf=print_fixture;
    pf::editing=true;
    seed();
    focus={1,1,false}; selected=1;
    assert(!mod::registered.present(&shared,context));
    ticks96=0; playing=1; advance(0); pass(61);
    hold();
    assert(ui::visible()==Page::Print);
    const auto* frozen=io::session()->take().take();
    assert(frozen && lane(1).count==0);
    sent=0;
    press(8);
    assert(sent==1 && logbook[0].t==io::on && logbook[0].n==8);
    const u8 gate[]={1,61,95,0xbe,0xad,0xde,31,9};
    assert(!std::memcmp(logbook[0].b,gate,8));
    ticks96+=12; wake();
    assert(sent==2 && logbook[1].t==io::off && logbook[1].b[2]==78);
    assert(lane(1).count==0 && frozen==io::session()->take().take());
    playing=0; wake();

    // Twelve ticks at 96 PPQN. The audio cache stays at 120 BPM throughout.
    auto stoppedGate=[](u32 tempo,u32 micros) {
        projectRate=tempo;
        sent=0;
        press(8,0);
        assert(sent==1 && logbook[0].t==io::on);
        clock_time+=micros-1; wake();
        assert(sent==1);
        ++clock_time; wake();
        assert(sent==2 && logbook[1].t==io::off);
        press(8,0);
    };
    stoppedGate(600,125000);
    stoppedGate(1800,41667);
    stoppedGate(0,62500);
    // Stopped audio ticks advance even when the GUI timebase is slow.
    sent=0;
    press(8,0);
    ticks96+=11; clock_time+=10000; wake();
    assert(sent==1 && logbook[0].t==io::on);
    ++ticks96; clock_time+=5000; wake();
    assert(sent==2 && logbook[1].t==io::off);
    press(8,0);
    // Do not steal a held key, even with no running capture.
    sent=0;
    assert(attack(1,61)==77);
    press(8); press(8);
    assert(sent==1 && lift(1,61)==77 && sent==2);
    // Retire just the preview pitch before its replacement.
    sent=0; press(8); assert(sent==1);
    assert(attack(1,61)==77 && sent==3);
    assert(logbook[1].t==io::off && logbook[2].t==io::on);
    press(8); assert(sent==3);
    assert(lift(1,61)==77 && sent==4);
#if LO_HOCKET
    // A copy from T1 has the same priority as a physical key on T2.
    sent=0;
    assert(attack(0,61)==77 && count(io::on,1,61)==1);
    press(8); press(8);
    assert(count(io::on,1,61)==1 && !count(io::off,1,61));
    assert(lift(0,61)==77 && count(io::off,1,61)==1);
    sent=0; press(8);
    assert(attack(0,61)==77 && count(io::on,1,61)==2);
    press(8); assert(count(io::off,1,61)==1);
    assert(lift(0,61)==77 && count(io::off,1,61)==2);
#endif
    sent=0; press(8);
    memory[0xa9]=2; advance(0);
    assert(sent==2 && logbook[1].t==io::off);
    press(8); assert(sent==2);
    memory[0xa9]=0; wake();
    press(8); sdk_extensions_stop(0x860c6adc);
    assert(sent==4 && logbook[3].t==io::off);
    press(8); assert(clearTrack(1)==77);
    assert(count(io::off,1,61)==3 && count(io::clear,1,0)==1);
    press(8); assert(!mod::registered.present(nullptr,context));
    assert(count(io::off,1,61)==4);
    assert(!mod::registered.present(&shared,context));
    hold(); press(8); project_records::leave();
    assert(count(io::on,1,61)==5 && count(io::off,1,61)==5);
    assert(count(io::clear,1,0)==1 && !io::session());
    ui::disconnect();
    pf::editing=false;
    std::puts("PASS isolated preview, real gate priority, no recapture, mute, stop, clear and handoff");
}
#endif
