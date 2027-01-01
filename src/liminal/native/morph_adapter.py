"""Select the RC3 controller without its old note, editor, input or mic providers."""
from hashlib import sha256
import difflib
import json
from pathlib import Path
import shutil
import xml.etree.ElementTree as ET

from profiles import BASE,SRC,check_sources
from bindings import require

HERE=Path(__file__).resolve().parent
EXT='bf972c97e5061e0a699a7dcf7d35304f985f7d9ad97b7347eb001476259d3bd8'
TRACK='78850a340949ec08e91a67c958023f12d20fdc9ba577c3d37353c8f6e0ae18d9'
ORDER='b6fb6667a5fc19bb90f09c42d6d6f3d804a836d0e33df140265ab2db7cac7e3a'
PROJECT='f5b6bd334290d608adb76ba780156176e4bd962c63ba8ad6f231f95b481fc0d6'


def between(s,left,right,replacement=''):
    start=s.index(left)
    return s[:start]+replacement+s[s.index(right,start+len(left)):]


def controller(s):
    # The project worker has already verified the container and owns its suffix.
    s=between(s,'// HKN1 keeps','static void publish(const ControlState&',"""
u32 control_save(const ControlState& s, opxy::u8* data, u32 capacity)
{
    if (restoreStep==InvalidRecord) return 0;
    return persistence.save(s.project,data,capacity);
}
void control_load(ControlState& s, const opxy::u8* data, u32 bytes)
{
    control_reset(s);
    restoreStep=bytes ? InvalidRecord : NoRecord;
    if (!data || bytes<12 || bytes>storage::kDefaultSavedBytes+188) return;
    const u32 n=storage::get32(data+8);
    if (n>=12 && n<=bytes && n<=storage::kDefaultSavedBytes &&
        persistence.load(s.project,data,n)) restoreStep=Decoded;
}
""")
    s=between(s,'    // A real M4 page','    // Stock is already')
    s=between(s,'    if (screen.hocket && e.key','    return bool(e.encoder);')
    s=between(s,'        value.module = screen.hocket','        value.bank_focus','        value.module = screen.module;\n')
    s=between(s,'            if (down && !e.shift && e.key == hw::Key::M4)','        editedMorph = true;',
              '            continue;\n        }\n        const u32 k = static_cast<u32>(e.encoder.value());\n')
    s=between(s,'    screen.hocket = page == 3;','    screen.originPending','    screen.module = page;\n')
    s=s.replace('if (page > 3) return;', 'if (page >= 3) return;')
    s=s.replace('    screen.physical = physical;', '''    if (physical >= 3 && !frame.heldTracks) {
        dismiss();
        return false;
    }
    screen.physical = physical;''')
    s=s.replace('screen.hocket = ','').replace('retaining, hocket, prime','retaining, prime')
    s=s.replace('screen.hocket || ','').replace(' && !screen.hocket','').replace('if (!screen.hocket) {','{')
    s=s.replace('        false;\n        screen.valid = false;', '        screen.valid = false;')
    s=''.join(line for line in s.splitlines(True) if not any(w in line for w in (
       '#include "NoteRoutes.hpp"', 'note::', 'opxy::routing::PrintedPatterns', 's.routes =', 's.printed =',
       '// Hocket is independent')))
    require('hocket' not in s and 's.routes' not in s and 's.printed' not in s and 'page >= 3' in s,
            'Bundled note controller still present')
    return s


def export(root):
    check_sources()
    root.mkdir()
    for src in SRC.iterdir():
        if not src.is_file() or src.name.startswith(('Note','Hocket','Spray','PostPlayer','Phrases')):
            continue
        if src.name=='panel.svg.fragment':
            # Do not flatten nested transforms or reorder any of the original artwork.
            xml=ET.parse(src)
            removed=set()
            for group in list(xml.iter()):
                for el in list(group):
                    name=el.get('id','')
                    if name.startswith('morphcapture_text_') and int(name.split('_')[-1])>=32:
                        group.remove(el)
                    if name.startswith('morphcapture_node_') and int(name.split('_')[-1])>=282:
                        removed.add(name)
                        group.remove(el)
            require(removed=={'morphcapture_node_'+str(i) for i in range(282,371)},'M4 artwork changed')
            xml.write(root/src.name,encoding='utf-8')
            continue
        s=src.read_text()
        if src.name=='machine.json':
            spec=json.loads(s)
            del spec['platformExtensions']
            s=json.dumps(spec,indent=2)+'\n'
        if src.name=='definition.json':
            spec=json.loads(s)
            spec['resources']['display'].update(nodes=282,texts=32)
            spec['resources']['trackControl']['stateBytes']=7600
            s=json.dumps(spec,indent=2)+'\n'
        if src.name=='ui_ids.hpp':
            s=s.replace('nodes=371u','nodes=282u')
        if src.name=='morph_hud_snapshot.hpp':
            s=between(s.replace('#include "NoteRoutes.hpp"\n',''),'    note::Row hocket;', 'filterOff;', '    bool ')
        if src.name=='control.cpp':
            s=controller(s)
        if src.name=='display.h':
            s=s.replace('ui::nodes,48,8','ui::nodes,32,8').replace('#include "NoteArtwork.hpp"\n','')
        if src.name=='display.cpp':
            s=s.replace('#include "HocketView.hpp"\n','').replace(' if(s.module==3){hocket_view::draw_page(f,s);return;}','')
        (root/src.name).write_text(s)


def patch(root,name,filename,source,updated,expected):
    require(sha256(source.encode()).hexdigest()==expected,'Unexpected Morph baseline '+filename)
    diff=difflib.unified_diff(source.splitlines(True),updated.splitlines(True),
                              fromfile='a/'+filename,tofile='b/'+filename,n=0)
    (root/name).write_text(''.join(diff))
    return dict(file=name,baseline={filename:expected})


def order_patch(sdk,root,once):
    from display.stage_display import ORDER as file
    source=(sdk/file).read_text()
    updated=once(source,'namespace opxy { namespace platform {',
              'namespace opxy { namespace platform {\nu32 liminalPage(u32 selected);')
    updated=once(updated,'            const bool replaceable =', '''            const u32 request = liminalPage(dynamic && !registered ? 0 : selected);
            if (request>1 && request<Slots-1 && selected && (selected<Slots-1 || registered) && selected!=request) {
                substitute=request;
                instrument=true;
            }
            const bool replaceable =''')
    return patch(root,'display.diff',file,source,updated,ORDER)


def project_patch(sdk,root,once):
    """Reuse the checked section reader, with one writer for the combined payload.

    Only the resident controller decodes scenes. The record owner keeps settings
    when optional clients are absent and can save the original prefix before
    an AUX assignment has been delivered.
    """
    from stage import PROJECT as file
    source=(sdk/file).read_text()
    diff=(root/'records.diff').read_text()
    inserts=['\n'.join(line[1:] for line in h.splitlines() if line.startswith('+'))+'\n'
             for h in diff.split('\n@@ ')[1:]]
    require(len(inserts)==17,'Recheck SDK project reader')
    decl=inserts[0].replace('bool save(opxy::u8*, opxy::u32, opxy::u32&);',
        'bool save(opxy::u8*, opxy::u32, opxy::u32&);\nbool retain(const opxy::u8*,opxy::u32);\nconst char* output_key();')
    updated=once(source,'extern "C" const char* sdk_project_saving;','extern "C" const char* sdk_project_saving;\n'+decl)
    updated=once(updated,'bool kept_section(const Reader& r, const char* path, u32& at, u32& to) {\n',inserts[1])
    updated=once(updated,'    if (!r.member(root, root_end, "sections", a, b) || !r.member(a, b, "open-xy.control", c, d)) return false;\n',inserts[2])
    helpers=inserts[6]
    helpers=once(helpers,'        if (name && (same(name, key) || (old && same(name, old)))) return false;',
        '''        const auto& row=sdk_control_machines[i];
        if (name && same(name,key)) return false;
        if (name && old && same(name,old) &&
            (!opxy::platform::residentPrefix(row) || !row.unique || !row.aux)) return false;''')
    helpers+='''
bool morph_record(const char* name) {
    return name && (same(name,"morphcapture") || same(name,"liminalnotes"));
}
'''
    updated=once(updated,'bool keeps(const opxy::platform::ControlMachine& m) {',
        'bool morph_record(const char*);\nbool keeps(const opxy::platform::ControlMachine& m) {\n'
        '    if (morph_record(m.name) && !project_records::active()) return false;')
    updated=once(updated,'void load_kept(const char* path) {',''.join([helpers,'void load_kept(const char* path) {\n',inserts[7]]))
    updated=once(updated,'    bool found = false;\n    if (kept_files::companion_path(path))',
                 inserts[8]+'    if (kept_files::companion_path(path))')
    updated=once(updated,'        found = r.length && kept_section(r, path, at, to);\n',inserts[9])
    updated=once(updated,'    u32 machines_at, machines_to, aux_at, aux_to;\n',inserts[10])
    updated=once(updated,'    if (found) readStage = 5;',inserts[11]+'    if (found) readStage = 5;')
    updated=once(updated,'        if (!m.load) continue;','''        if (!m.load) continue;
        if (morph_record(m.name) && found && !project_records::active()) {
            if (m.ready()==1) { opxy::platform::control_loaded(m); m.load(kept,0); }
            continue;
        }''')
    updated=once(updated,'            if (!running(project_text + m.key + 1, m.key_end - m.key - 2)) {\n',inserts[12])
    updated=once(updated,'    const u32 key = name_key(path, next_stamp());\n',
                 '    const u32 key = name_key(path, next_stamp());\n'+inserts[13])
    updated=once(updated,'void forget_kept() {\n','void forget_kept() {\n'+inserts[14])
    updated=once(updated,'bool keeps(const opxy::platform::ControlMachine& m) {\n    if (morph_record(m.name) && !project_records::active()) return false; return',
        'bool keeps(const opxy::platform::ControlMachine& m) {\n    if (morph_record(m.name) && !project_records::active()) return false;\n    return')
    # Held and ready rows must never each supply a version of the same key.
    updated=once(updated,'    if (!keeps(m)) return;', '    if (!keeps(m) || morph_record(m.name)) return;')
    updated=once(updated,'    if (!m.load) return;','    if (!m.load || morph_record(m.name)) return;')
    # Snapshot before copied_open reloads the controller. A delayed or missing
    # controller supplies no prefix, so retain the last verified one in Storage.
    updated=once(updated,'    Stream out(static_cast<kept_files::File*>(file));','''    Stream out(static_cast<kept_files::File*>(file));
    if (project_records::active()) {
        for (u32 j=0;j<sdk_control_machine_count;++j) {
            const auto& c=sdk_control_machines[j];
            if (!keeps(c) || !opxy::platform::residentPrefix(c) || !same(c.name,"morphcapture")) continue;
            const u32 n=c.save(kept);
            if (n && !project_records::retain(kept,n)) return 0;
        }
    }
    const char* record=project_records::output_key();''')
    updated=once(updated,'            if (keeps(c) && (!last || before(last, c.name))',
                 '            if (!morph_record(c.name) && keeps(c) && (!last || before(last, c.name))')
    updated=once(updated,'        if (!id) break;\n        last = id;', '''        if (record && (!last || before(last,record)) && (!id || before(record,id))) id=record;
        if (!id) break;
        last = id;''')
    updated=once(updated,'''        const u32 count = h ? 0 : m->save(kept);
        if (!h && (!count || count > m->saved_bytes)) continue;''','''        u32 count=0;
        if (record && same(id,record)) {
            h=nullptr;
            if (!project_records::save(kept,sizeof kept,count)) return 0;
            if (!count) continue;
        } else if (!h) {
            count=m->save(kept);
            if (!count || count>m->saved_bytes) continue;
        }''')
    return patch(root,'records.diff',file,source,updated,PROJECT)


def add_records(sdk,owner,once,notes):
    records=owner/'platform/records'
    if not notes:
        shutil.copytree(HERE.parent/'service/platform/records',records)
        # Serialization only. No Hocket, Print or routing clients are instantiated.
        from profiles import NOTES
        for name in ('Storage.hpp','NoteRecord.hpp','routing/PrintedPatterns.hpp'):
            path=records/name
            path.parent.mkdir(exist_ok=True)
            shutil.copyfile(HERE.parent/name,path)
        header=(NOTES/'NoteRoutes.hpp').read_text().replace('<opxy/player/PrintedPatterns.hpp>',
                '"routing/PrintedPatterns.hpp"').replace('opxy::routing::','::liminal::routing::')
        (records/'NoteRoutes.hpp').write_text(header)
        h=(HERE.parent/'service/Client.hpp').read_text().replace('"platform/records/Records.hpp"','"Records.hpp"')
        (records/'Client.hpp').write_text(h)
    doc=records/'platform-extension.json'
    data=json.loads(doc.read_bytes())
    data['patches']=[project_patch(sdk,records,once)]
    doc.write_text(json.dumps(data,indent=2)+'\n')
    # The shared service can only append verified notes to a complete snapshot.
    path=(owner/'platform/notes/Native.cpp') if notes else (records/'Records.cpp')
    text=path.read_text()
    if not notes:
        text='#include "Client.hpp"\nnamespace { liminal::modular::Client client; }\n'+text
        text=once(text,'void leave() {','void leave() {\n    if (!key(false)) install(liminal::modular::description<client>());')
    folder=path.parent
    store=folder/'Storage.hpp'
    store.write_text(once(store.read_text(),'    const char* key() const {','''    bool retain(const u8* b,u32 count) {
        if (!writable_ || !count || !record::envelope(b,count)) return false;
        __builtin_memcpy(prefix_,b,count);
        count_=count;
        return true;
    }
    const char* key() const {'''))
    h=folder/'Client.hpp'
    h.write_text(once(h.read_text(),'    const Storage& store() const { return store_; }',
        '''    const Storage& store() const { return store_; }
    bool retain(const u8* b,u32 count) { return store_.retain(b,count); }'''))
    scope='liminal::port::' if notes else ''
    text+='''
namespace project_records {
bool retain(const opxy::u8* data,opxy::u32 count) {
    return active() && SCOPEclient.retain(data,count);
}
const char* output_key() {
    return active() ? SCOPEclient.store().key() : nullptr;
}
}
'''.replace('SCOPE',scope)
    path.write_text(text)
