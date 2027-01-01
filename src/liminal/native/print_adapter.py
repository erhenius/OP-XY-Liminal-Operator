"""Use the locked RC3 transaction code without importing the bundled GUI or tempo owner."""
from pathlib import Path
from profiles import NOTES,MIC

HERE=Path(__file__).resolve().parent


def segment(text,begin,end):
    start=text.index(begin)
    return text[start:text.index(end,start)]


def types():
    return segment((NOTES/'pp_writer.hpp').read_text(),'constexpr unsigned RecordBytes','inline bool scale(')


def guard(text):
    return '#ifndef LO_PRINT_EDITOR_TYPES\n#define LO_PRINT_EDITOR_TYPES\n'+text+'#endif\n'


def platform(once,board):
    """Emit the platform side only in a Print plan. The public delivery ABI stays fixed."""
    rc=(NOTES/'TempoOwner.inc').read_text()
    editor=segment(rc,'void copy(','using Queue=')
    editor=once(editor,'        U base=s.project','        if(unavailable(s,t))return false;\n        U base=s.project')
    editor=once(editor,'if(t>=8 || !count','if(!count')
    editor=once(editor,' ||\n           liminal_panel_busy(at<void>(s.project),t)','')
    settings=rc[rc.index('const char* prefpath'):]
    settings=settings[:settings.index('\n}',settings.index('bool save('))+2]
    settings=once(settings,'history.init(setting,listen);','')
    template=(HERE/'PrintPlatform.inc').read_text()
    lines=(MIC/'controller.diff').read_text().splitlines()
    symbols=[]
    for name in ('projectPtr','loading','generation','editBusyA','editBusyB','playing',
                 'patternAddr','currentSlot','rateIndex','tickNumerator','tickDenominator',
                 'pitchKey','beginEdit','editor','notifyPattern','refreshTrack','commitEdit',
                 'fileOpen','fileWrite','fileRead','fileClose'):
        decl,=[line[1:] for line in lines if line.startswith('+OPXY_STOCK_AT('+name+',')]
        symbols.append(decl)
    for name,value in {
        'SYMBOLS':'\n'.join(symbols),
        'DECLARATIONS':once((HERE/'PrintPort.hpp').read_text(),'#pragma once',''),
        'TYPES':guard('namespace pp {\nusing U=opxy::u32;\n'+types()+'}\n'),
        'EDITOR':editor,'PREFERENCES':settings
    }.items():
        template=once(template,'@'+name+'@',value)
    board=once(board,'u32 forward(const Packet& p)', 'static u32 sendFinal(const Packet& p)')
    return board+'\n'+template+'\n'+(HERE/'Preview.inc').read_text()


def checked_writer(once,root):
    # The host fixture includes both sides of the editor boundary in one TU.
    writer=root/'pp_writer.hpp'
    text=once(writer.read_text(),types(),guard(types()))
    loop='            for(unsigned i=0;i<pass->lanes[t].count;++i) {'
    writer.write_text(once(text,loop,
        '            if(pass->lanes[t].count>Capacity)return "Pass exceeds pattern format";\n'+loop))
    # SessionWriter uses the scene for publication. Routing needs effective slots,
    # including linked overrides on tracks outside the write/undo selection.
    binding=root/'SessionWriter.hpp'
    src=binding.read_text()
    insert='''    void selectSlots(Marks& marks,const Scene& s) {
        unsigned char slots[Tracks]{};
        for (U t=0;t<Tracks;++t)
            slots[t]=(s.links[0]&(1u<<t)) ? s.links[t+2] : s.rows[t];
        binding_.select(marks,slots);
    }
'''
    src=once(src,'    bool bind(const Scene& scene)',insert+'    bool bind(const Scene& scene)')
    for scene in ('current','this->undo_before'):
        src=once(src,'binding_.select(marks,'+scene+'.rows);','selectSlots(marks,'+scene+');')
    binding.write_text(src)
