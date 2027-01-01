"""Assemble only selected host components from the verified RC3 source checkout."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import itertools
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from artwork import artwork, display
BASE = HERE.parents[1] / 'sdk2'
SRC = BASE / 'morphcapture'
NOTES = SRC / 'platform/liminal_notes'
MIC = SRC / 'platform/liminal_triggers'
TOOLS = {'morph': 'MORPH', 'hocket': 'HOCKET', 'printplayer': 'PRINT', 'mictriggers': 'MIC'}
MIC_UNITS = ['music.cpp', 'menu.cpp', 'core/settings.cpp', 'core/mic_triggers.cpp']
LOCK = '33dd72b180bb1a674c5d543192ce65da27c9a18a3a2207de532ed7d94c2632df'


def check_sources():
    if hashlib.sha256((BASE / 'source-lock.json').read_bytes()).hexdigest() != LOCK:
        raise ValueError('This experiment requires the unchanged RC3 source lock')
    spec = importlib.util.spec_from_file_location('rc3', BASE / 'build.py')
    rc3 = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(rc3)
    rc3.verify_files(BASE)


def services(chosen):
    flags = set(chosen)
    wants = {
        'morph': ['track-control', 'morph-scenes', 'performance-sources', 'instrument-panel'],
        'hocket': ['instrument-panel', 'note-state', 'final-notes', 'hocket-phrases', 'spray-gain'],
        'printplayer': ['tempo', 'note-state', 'final-notes', 'capture', 'pattern-editor'],
        'mictriggers': ['tempo', 'mic-input', 'keyboard-delivery'],
    }
    for name in wants:
        wants[name].append('shared-display')
    return {k: [name for name in TOOLS if name in flags and k in wants[name]]
            for k in sorted({s for name in flags for s in wants[name]})}


def assemble(chosen, out):
    if not chosen or len(set(chosen)) != len(chosen) or set(chosen) - TOOLS.keys():
        raise ValueError('Choose distinct tools')
    out.mkdir(exist_ok=False)
    (out / 'Selection.hpp').write_text('#pragma once\n' + ''.join(
        f'#define LO_{tag} {int(name in chosen)}\n' for name, tag in TOOLS.items()))
    paths = {}

    def add(folder, names):
        for name in names.split():
            origin = folder / name
            if name in paths and paths[name] != origin:
                raise ValueError('Source collision ' + name)
            paths[name] = origin

    add(HERE, 'Tools.hpp check.cpp')
    add(HERE/'display', 'SharedPage.hpp Clients.hpp compile.cpp frame_test.inc')
    display(SRC,out,'morph' in chosen,'hocket' in chosen)
    if set(chosen) - {'morph'}:
        artwork(SRC,out,'hocket' in chosen)
    if 'morph' in chosen:
        add(SRC, 'Project.hpp Scenes.hpp morph_grid.hpp morph_phrases.hpp Motion.hpp '
                 'morph_automation.hpp morph_midi.hpp morph_pad.hpp')
    if {'printplayer','hocket'}.intersection(chosen):
        add(HERE, 'NoteRecord.hpp Storage.hpp')
        add(NOTES, 'NoteRoutes.hpp FreeClock.hpp')
        add(HERE, 'NoteSession.hpp routing/FinalNotes.hpp routing/PrintedPatterns.hpp '
                  'routing/Sequencer.hpp')
    if 'hocket' in chosen:
        add(HERE, 'HocketPanel.hpp')
        add(NOTES, 'HocketRoutes.hpp Phrases.hpp PostPlayer.hpp NoteRouter.hpp SpraySend.hpp SprayState.hpp')
        add(SRC, 'HocketAxis.hpp')
    if 'printplayer' in chosen:
        add(HERE, 'PrintPanel.hpp TestEditor.hpp')
        add(NOTES, 'pp_engine.hpp pp_writer.hpp FinalCapture.hpp SessionWriter.hpp note_container.hpp NoteContainer.hpp')
        add(MIC, 'Grey.hpp PrintChart.inc')
        # Strip only the native wrapper. Refuse ambiguous boundaries or missing Shift reads.
        page = (MIC / 'PrintPage.inc').read_text()
        if page.count('    g.begin();') != 1 or page.count('::opxy::platform::r31::shiftHeld()') != 1:
            raise ValueError('Unexpected Print Player panel')
        body = page[page.index('    g.begin();'):]
        if not body.endswith('}\n}\n'):
            raise ValueError('Unexpected Print Player ending')
        (out / 'PrintBody.inc').write_text(body[:-4].replace('::opxy::platform::r31::shiftHeld()', 'shiftHeld'))
    if 'mictriggers' in chosen:
        add(MIC, 'menu.hpp music.hpp MicPage.hpp Route.hpp Grey.hpp Eyes.hpp FieldRows.hpp '
                 'core/mic_triggers.hpp core/hit.hpp core/indicator.hpp core/pitch_tracker.hpp')
        add(MIC, ' '.join(MIC_UNITS))
    for name, source in paths.items():
        dest = out / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        if name in ('HocketRoutes.hpp','NoteRoutes.hpp','FinalCapture.hpp','SessionWriter.hpp'):
            # Adapt only the pinned client headers in the temporary export.
            contract = 'PrintedPatterns' if name in ('NoteRoutes.hpp','SessionWriter.hpp') else 'FinalNotes'
            old = f'<opxy/player/{contract}.hpp>'
            text = source.read_text()
            if text.count(old)!=1 or 'opxy::routing::' not in text:
                raise ValueError('Unexpected RC3 note client ' + name)
            dest.write_text(text.replace(old,f'"routing/{contract}.hpp"')
                                .replace('opxy::routing::','::liminal::routing::'))
        else:
            shutil.copyfile(source, dest)
    metadata = dict(kind='host-fixture-only', rc3_lock=LOCK, selected=list(chosen),
                    service_requirements=services(chosen), stock_player_slots=0,
                    requires_morph_aux='morph' in chosen,
                    input_sha256={f.relative_to(out).as_posix():hashlib.sha256(f.read_bytes()).hexdigest()
                                  for f in sorted(out.rglob('*')) if f.is_file()})
    (out / 'profile.json').write_text(json.dumps(metadata, indent=2)+'\n')
    return metadata


def run(chosen, work, include, sanitized):
    profile = work / '-'.join(chosen)
    meta = assemble(chosen,profile)
    files = meta['input_sha256']
    for tool, probe in zip(TOOLS, ['Project.hpp','HocketRoutes.hpp','pp_engine.hpp','music.cpp']):
        if (tool in chosen) != (probe in files):
            raise ValueError('Profile leaked source ' + probe)
    cxx = os.environ.get('CXX', 'g++')
    flags = ['-std=c++17','-DOPXY_SDK_V2=1','-Wall','-Werror','-O1','-I.', '-I'+str(include)]
    if sanitized:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        if sys.platform.startswith('linux'):
            flags.append('-no-pie')
    subprocess.run([cxx,*flags,'check.cpp',*(MIC_UNITS if 'mictriggers' in chosen else []),
                    '-o','check'], cwd=profile, check=True)
    env = dict(os.environ)
    env.setdefault('ASAN_OPTIONS', 'detect_leaks=0')
    result = subprocess.run([str(profile/'check')], cwd=profile, check=True,
                            stdout=subprocess.PIPE, text=True, env=env)
    print(f'{profile.name:40s} {result.stdout.strip()}', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument('--all',action='store_true')
    modes.add_argument('--select',nargs='+',choices=TOOLS)
    parser.add_argument('--out',type=Path,help='Export one host source set into a new directory')
    parser.add_argument('--jobs',type=int,choices=(1,2,3,4),default=1)
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    if args.out and not args.select:
        parser.error('--out requires --select')
    check_sources()
    combos = [tuple(args.select)] if args.select else list(itertools.chain.from_iterable(
        itertools.combinations(TOOLS,i) for i in range(1,len(TOOLS)+1)))
    with tempfile.TemporaryDirectory(prefix='lo-host-') as name:
        work=Path(name)
        with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
            prefix='sdk/sdk/include/'
            for member in archive.namelist():
                if member.startswith(prefix) and '..' not in Path(member).parts:
                    archive.extract(member, work)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            tasks = [pool.submit(run, chosen, work, work/prefix, args.sanitize) for chosen in combos]
            for task in tasks:
                task.result()
        if args.out:
            shutil.copytree(work/'-'.join(args.select),args.out,ignore=shutil.ignore_patterns('check'))
    print('PASS', len(combos), 'host profiles. No firmware, installation or device access.')


if __name__ == '__main__':
    main()
