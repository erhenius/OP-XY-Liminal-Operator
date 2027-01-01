"""Extract RC3's 48 caption slots and the 89 Hocket leaves into an independent panel."""
import re
import xml.etree.ElementTree as ET


def artwork(src, out, with_hocket):
    xml = ET.parse(src/'panel.svg.fragment')
    root = ET.Element('g',id='liminal_panel')
    nodes, texts = set(), set()
    for element in xml.iter():
        found = re.fullmatch(r'morphcapture_(node|text)_(\d+)',element.get('id',''))
        if not found:
            continue
        category,index = found[1],int(found[2])
        if category == 'node':
            if not with_hocket or index < 282:
                continue
            index -= 282
            nodes.add(index)
        else:
            texts.add(index)
        element.set('id',f'liminal_{category}_{index}')
        root.append(element)
    if texts!=set(range(48)) or nodes!=(set(range(89)) if with_hocket else set()):
        raise ValueError('Unexpected RC3 drawing layout')
    ET.ElementTree(root).write(out/'panel.svg.fragment',encoding='utf-8')
    if not with_hocket:
        return
    literals=(src/'NoteArtwork.hpp').read_text()

    def reindex(match):
        index=int(match[2])-282
        if index not in nodes:
            raise ValueError('Missing artwork node')
        return match[1]+str(index)+','

    adjusted,count=re.subn(r'(constexpr Leaf \w+\{)(\d+),',reindex,literals)
    if count!=len(nodes):
        raise ValueError('Missing artwork leaf declarations')
    (out/'NoteArtwork.hpp').write_text(adjusted)
    view=(src/'HocketView.hpp').read_text()
    # The independent panel has no Morph cover to hide.
    if view.count('    d::hide(f,ui::cover);')!=1:
        raise ValueError('Unexpected cover')
    (out/'HocketView.hpp').write_text(view.replace('    d::hide(f,ui::cover);',''))


def display(src, out, morph, hocket):
    """Emit a single SDK-sized canvas in original paint order, with dense binding IDs."""
    svg=ET.Element('svg',xmlns='http://www.w3.org/2000/svg',width='480',height='220',viewBox='0 0 480 220')
    found=set()
    for el in ET.parse(src/'panel.svg.fragment').iter():
        mat=re.fullmatch(r'morphcapture_(node|text|palette)_(\d+)',el.get('id',''))
        if not mat:
            continue
        kind,number=mat[1],int(mat[2])
        if kind=='node':
            if not morph and not hocket:
                if number!=4:
                    continue
                number=0  # one permanently hidden path for the SDK node array
            elif number<282 and not morph or number>=282 and not hocket:
                continue
            elif not morph:
                number-=282
        name=f'liminal_{kind}_{number}'
        if name in found:
            raise ValueError('Duplicate display leaf '+name)
        found.add(name)
        el.set('id',name)
        svg.append(el)
    ids=[f'liminal_{kind}_{n}' for kind,k in [('node',max(1,282*morph+89*hocket)),('text',48),('palette',8)]
         for n in range(k)]
    if found!=set(ids):
        raise ValueError('Shared display binding does not match the panel')
    ET.ElementTree(svg).write(out/'liminal.svg',encoding='utf-8')
    (out/'DisplayIds.inc').write_text(''.join(f'    "{name}",\n' for name in ids))
    if morph:
        # The verified RC3 sweep body, without its former M4 or AUX dependencies.
        code=(src/'display.cpp').read_text()
        body=code[code.index('inline void node('):code.index('#include "HocketView.hpp"')]
        body+=code[code.index('inline void init_frame('):code.index('inline void blink(')]
        ids=(src/'ui_ids.hpp').read_text().replace('nodes=371u','nodes=282u')
        (out/'MorphSweep.hpp').write_text('#pragma once\n#include <opxy/ui/Drawing.hpp>\n'+ids+
            '\nnamespace morphcapture::display_page {\nnamespace d=opxy::draw; using opxy::u32; using opxy::i32;\n'
            'using Frame=d::ExtendedFrame<4,64,ui::nodes,48,8,false>;\n'+body+'}\n')
