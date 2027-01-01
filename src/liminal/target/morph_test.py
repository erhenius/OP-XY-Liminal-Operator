"""Run the original controller checks against the selected SDK 2 machine and project worker."""
from pathlib import Path
import os,sys,subprocess as sp
from unittest.mock import patch
from profiles import BASE
from morph_adapter import between
from bindings import require

HERE=Path(__file__).resolve().parent


def fixture():
    # Keep the original sweep, latch, automation, sampler, reconciliation and
    # BYPASS assertions. M4 events belong to the separate Hocket fixture now.
    text=(BASE/'tests/controller_test.cpp').read_text()
    text=between(text,'#include "HocketRoutes.hpp"','#include <opxy/player/Player.hpp>')
    text=text.replace('+\n           unsigned(covers(morph::note_art::back.id))','')
    text=text.replace('(morph::screen.hocket ? 3u : morph::screen.module)','morph::screen.module')
    text=text.replace(' && !morph::screen.hocket','')
    text=text.replace('        VERIFY(morph::screen.hocket==(m==3));','')
    text=text.replace('        VERIFY(draw_hud() && morph::screen.latch && morph::screen.focus==t && morph::screen.frame.module==m);',
                      '''        if (m==3) { VERIFY(!morph::screen.latch && !draw_hud()); continue; }
        VERIFY(draw_hud() && morph::screen.latch && morph::screen.focus==t && morph::screen.frame.module==m);''')
    old='''        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==3);
        VERIFY(edge(9,true) && edge(9,false));'''
    require(text.count(old)==2,'Recheck M4 handoff fixture')
    text=text.replace(old,'        VERIFY(!edge(9,true) && !edge(9,false));')
    text=text.replace('Hocket return','M4 handoff').replace('Hocket roundtrip','M4 handoff')
    text=text.replace('#include "hocket_hud.inc"','')
    text=between(text,'    // Keep an actual delayed Hocket pair','    const auto forwarded = stockCCs;')
    text=between(text,'    VERIFY(published.enabled);','    std::puts("PASS Instant','    std::puts("PASS CC15 and pad takeover and stock forwarding");\n')
    text=between(text,'void roundtrip()', '} // namespace\nint main')
    text=text.replace('    hocket_hud();','')
    text=between(text,'    roundtrip();','    std::puts("PASS Morph SDK')
    text=text.replace('    sdk_control_kept_load("new.xy");\n    morphcapture_display_reset','''    files::files["new.xy"]="123456789";
    files::files["new.oxy"]=R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{}})";
    sdk_control_kept_load("new.xy");
    files::files.erase("new.xy");
    files::files.erase("new.oxy");
    morphcapture_display_reset''')
    text=text.replace('} // namespace\nint main',(HERE/'MorphSave.inc').read_text()+'} // namespace\nint main')
    return text.replace('    if (argc==2 && !std::strcmp(argv[1],"late"))',
        '    if (argc==2 && !std::strcmp(argv[1],"migration")) { migration(); return 0; }\n'
        '    if (argc==2 && !std::strcmp(argv[1],"late"))')


def run(sdk,work,plan):
    from tooling import platform_files,boundary
    from tooling.adapters import generate_control,generate_display,generate_screen_order
    from platform_fixture import copy_unit
    from test_extension_runtime import map_stock
    folder=work/'core/machines/morphcapture/fixture'
    folder.mkdir()
    m=next(m for m in plan.collection if m.id=='morphcapture')
    map_stock(folder)
    for name in ('TrackControl.cpp','InstrumentPanel.hpp','GuardedEdits.inc','PerformanceSources.inc',
                 'PresetStorage.inc','TrackControlProject.cpp','ProjectFiles.hpp','ProjectCompanion.hpp'):
        copy_unit(folder,name)
    with patch.object(platform_files,'PLATFORM',plan.sources.root/'sdk/platform/opxy-1.2.1'):
        copy_unit(folder,'TrackControlProject.cpp')
    generate_control(folder,m)
    generate_display(folder,machine=m)
    generate_screen_order(folder)
    flags=['g++','-std=c++17','-Wall','-Werror','-O1','-DOPXY_SDK_V2=1',
           '-I'+str(m.root),'-I'+str(sdk/'sdk/include')]
    for name in ('control_binding.cpp','display_binding.cpp'):
        obj=folder/name
        check=sp.run([*flags,'-H','-nostdinc++','-ffreestanding','-fno-exceptions','-fno-rtti',
                      '-fsyntax-only',obj],capture_output=True,text=True)
        if check.returncode: raise RuntimeError(check.stderr[-1800:])
        boundary.check_edges(check.stderr,obj,m.root,strict=True)
    for path in m.root.glob('*'):
        if path.suffix in ('.h','.hpp','.cpp','.inc'):
            boundary.warn_qualified(path.read_text(),path.name,strict=True)
    flags+=['-DOPXY_'+k+'=1' for k in ('INSTRUMENT_SCREEN','INSTRUMENT_INPUT','INSTRUMENT_MAPPING',
            'GUARDED_EDITS','PERFORMANCE_SOURCES','PERFORMANCE_MIDI','PERFORMANCE_PAD','PRESET_STORAGE')]
    flags+=['-DOPXY_RESIDENT_PRESETS(X)=X(morphcapture,5)','-fsanitize=address,undefined',
            '-fno-omit-frame-pointer','-fno-sanitize-recover=all','-no-pie']
    target=folder/'controller'
    src=folder/'controller_test.cpp'
    src.write_text(fixture())
    records=work/'owner/platform/records'
    sp.run([*flags,'-I'+str(folder),'-I'+str(sdk/'tests/fixtures'),*platform_files.FLAGS,
            src,folder/'display_binding.cpp',folder/'TrackControlProject.cpp',folder/'screen_order.cpp',
            '-I'+str(records),HERE/'MorphProbe.cpp','-o',target],check=True)
    runs=[(s,) for s in ('migration','late','sweep','2','3','30')]
    runs+=[('return',x) for x in ('live','sweep','edit','capture','return','clean','mute','deferred','timed','timedmute')]
    for args in [*runs,()]:
        sp.run([target,*args],cwd=folder,check=True,timeout=60)
    print('PASS independent Morph controller',len(runs)+1,'scenarios',flush=True)
