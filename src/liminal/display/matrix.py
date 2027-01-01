"""Compile each optional client against the pinned SDK without linking any firmware."""
from hashlib import sha256
from itertools import combinations
from pathlib import Path
import subprocess as sp
from xml.etree import ElementTree as ET

from profiles import TOOLS,assemble


def check_asset(path):
    from tooling.svg_safety import validate_nodes,validate_xml,ARTWORK_LIMIT
    data=path.read_bytes()
    if len(data)>ARTWORK_LIMIT:
        raise ValueError('Shared display exceeds SDK artwork budget')
    validate_xml(data)
    svg=ET.fromstring(data)
    if svg.get('viewBox')!='0 0 480 220':
        raise ValueError('Wrong display bounds')
    for el in svg:
        el.tag=el.tag.removeprefix('{http://www.w3.org/2000/svg}')
    validate_nodes(list(svg))
    return sha256(data).hexdigest()


def compile_unit(compiler,source,obj,includes,defines):
    from tooling import native
    if compiler:
        native.compile_cxx(compiler/'bin/bfin-elf-g++',compiler/'bin/bfin-elf-as',
                           source,obj,includes,defines)
    else:
        sp.run(['g++',*[f for f in native.CXX_FLAGS if not f.startswith('-mcpu=')],
                *defines,*['-I'+s for s in includes],'-c',source,'-o',obj],check=True)
    sections=sp.check_output(['readelf','-SW',obj],text=True)
    if '.init_array' in sections or '.ctors' in sections:
        raise ValueError('Dynamic initialization in '+str(source))
    return sp.check_output(['readelf','-Ws',obj],text=True)


def check_platform(folder,chosen,compiler,defines):
    from tooling import local_platform,native
    from stage import add_display,TRACK,ORDER
    sdk=local_platform.ROOT
    add_display(sdk,folder,folder,chosen)
    item=local_platform.parse(folder/'platform/display')
    stage=local_platform.Stage(folder/'screen',{},[item],None)
    if item.record['requires'] or item.redirects or stage.units or set(stage.patched)!={TRACK,ORDER}:
        raise ValueError('Unexpected dependencies in the shared screen')
    _,source,paths,flags=stage.compile_input(('cxx',TRACK,native.includes(),defines))
    obj=folder/'platform.o'
    symbols=compile_unit(compiler,Path(source),obj,paths,flags)
    stage.verify()
    notes=bool({'hocket','printplayer'}.intersection(chosen))
    external=bool({'morph','mictriggers'}.intersection(chosen))
    for fn,expected in [('liminalPage',True),('installPage',external),
                        ('installNotePages',notes)]:
        if (fn in symbols)!=expected:
            raise ValueError(f'Unexpected {fn} dependency in {chosen}')
    if '7liminal4port' in symbols:
        raise ValueError('Display imported the note service')
    merged=folder/'combined.o'
    linker=compiler/'bin/bfin-elf-ld' if compiler else 'ld'
    sp.run([linker,'-r',obj,folder/'client.o','-o',merged],check=True)
    names=sp.check_output(['readelf','-Ws',merged],text=True).splitlines()
    if any('UND' in line and any(n in line for n in ('installPage','liminalPage','installNotePages'))
           for line in names):
        raise ValueError('Unresolved display registration in '+str(chosen))
    return sha256(obj.read_bytes()).hexdigest()


def matrix(work,compiler=None):
    from tooling import native
    rows={}
    for count in range(1,len(TOOLS)+1):
        for chosen in combinations(TOOLS,count):
            key='-'.join(chosen)
            folder=work/key
            assemble(chosen,folder)
            art=check_asset(folder/'liminal.svg')
            obj=folder/'client.o'
            defines=['-DOPXY_SDK_V2=1']
            names=compile_unit(compiler,folder/'compile.cpp',obj,[*native.includes(),str(folder)],defines)
            for name,fn in zip(TOOLS,('showMorph','showHocket','showPrint','showMic')):
                if (fn in names)!=(name in chosen):
                    raise ValueError('Client selection mismatch for '+key)
            rows[key]=dict(art=art,object=sha256(obj.read_bytes()).hexdigest(),
                           platform=check_platform(folder,chosen,compiler,defines))
    print('PASS',len(rows),'independent display selections', 'Blackfin' if compiler else 'host',flush=True)
    return rows
