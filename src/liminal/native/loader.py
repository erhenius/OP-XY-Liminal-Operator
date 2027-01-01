"""Private SDK 2 source plan for one resident provider and zero or one routing clients."""
from contextlib import contextmanager
from dataclasses import dataclass
import json
from pathlib import Path
import zipfile

import bindings
from stage import prepare


@dataclass(frozen=True)
class Plan:
    sources: object
    profile: dict
    collection: object
    services: frozenset
    units: tuple
    callers: tuple
    chosen: tuple
    definitions: object
    input_pair: tuple=()
    morph: bool=False
    performance_pair: tuple=()

    def require_final_delivery(self):
        """Refuse an unwired profile, even if the C++ units link. Necessary, never sufficient for release."""
        bindings.require_callers(self.callers)


def companions(work,morph=False):
    """Use only the four non-controller machines in the authenticated RC3 source kit."""
    from profiles import BASE,check_sources
    check_sources()
    layout=json.loads((BASE/'layout.json').read_bytes())['machines']
    layout.pop('morphcapture')
    bindings.require(set(layout)=={'fm2op','macroosc','ringmod','timestretch'},'Wrong companion set')
    folder=work/'core/machines'
    with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
        for info in archive.infolist():
            rel=Path(info.filename)
            if info.is_dir() or not info.filename.startswith('core/machines/'):
                continue
            bindings.require('..' not in rel.parts and rel.parts[2] in layout,'Unexpected companion source')
            file=work/rel
            file.parent.mkdir(parents=True,exist_ok=True)
            with file.open('xb') as f:
                f.write(archive.read(info))
    if morph:
        import morph_adapter
        morph_adapter.export(folder/'morphcapture')
        layout['morphcapture']={'engine':68,'page':228}
    return [{'path':folder/name} for name in layout],layout


@contextmanager
def loader(sdk,work,chosen,*,with_core=False,audio_source=None,morph=False):
    """Keep local SDK inputs and the verified source plan in the same lifetime."""
    from tooling import local_platform,native
    from tooling.native.units import base_plan,is_loader_base
    from tooling.native.services import check_companion_room
    from tooling.native.settings import linked_extensions
    from tooling import full_memory
    from bindings import require

    chosen=tuple(chosen)
    staged=prepare(sdk,work,chosen,audio_source=audio_source,morph=morph)
    entries=[{'extension':str(work/'owner')}]
    extra,layout=companions(work,morph) if with_core else ([],{})
    entries+=extra
    with local_platform.session(entries,True) as active:
        profile,machines,definitions=native.configuration(entries,layout or None,loader_base=True,memory='full')
        require(full_memory.SERVICE in profile and is_loader_base(machines),'Expected full loader base')
        require({m.id:m.identity for m in machines}==layout and len(machines)==len(layout) and
                not machines.loaded_extensions and
                [e.id for e in linked_extensions(machines)]==['lo_notes'] and
                len(machines.extensions)==1 and machines.extensions[0].sdk[0]==2,
                'Only the private SDK 2 base may own the delivery service')
        services=frozenset(native.active_services(profile,native.service_users(machines)))
        require({'extensions','control'}<=services,'Missing base dependencies')
        require([m.id for m in machines if m.manifest_kind in ('controller','player')]==(['morphcapture'] if morph else []),
                'Unexpected AUX or player claim')
        check_companion_room(machines,services)
        units=base_plan(machines,profile)
        steps=[step for _,_,step in units]
        required=('extension_stock','track_control_project','extension:lo_notes','extension_collection',
                  bindings.STEP,'prototype_project_records_0','prototype_lo_final_notes_0')
        expected=required if set(chosen)&{'hocket','printplayer'} else required[:(-1 if morph else -2)]
        if 'mictriggers' in chosen:
            from mic_adapter import N_UNITS
            expected+=tuple('prototype_lo_mic_'+str(i) for i in range(N_UNITS))
        require(all(steps.count(k)==1 for k in expected) and
                set(active.units)==set(expected[4:]),'Wrong number of resident units')
        require(all(owner is None for _path,owner,step in units if step in active.units),
                'A machine cannot own a resident unit')
        callers=bindings.selected(profile,services)
        require({'sdk_extensions_controller_update','sdk_extensions_stop',
                 'sdk_extensions_recorder_tick','sdk_extensions_live_note_on'}<={x[0] for x in callers},
                'Missing SDK clock or live input')
        active.verify()
        require(staged.patched==active.patched and
                [item.evidence() for item in staged.items]==[item.evidence() for item in active.items],
                'SDK planner and source inputs disagree')
        if chosen or morph:
            require(steps.count('track_control')==1,'Missing controller input')
            require(steps.count('screen_order')==1,'Missing compositor')
            expected+=('track_control','screen_order')
        if morph:
            require(steps.count('project_companion')==1,'Missing project destination')
            expected+=('project_companion',)
        if 'mictriggers' in chosen:
            require({'telemetry','audio_tick'}<=services,'Missing required mic transport')
            for step in ('telemetry_native','telemetry_protocol'):
                require(steps.count(step)==1,'Required SDK transport missing '+step)
                expected+=(step,)
        yield Plan(active,profile,machines,services,tuple(expected),callers,chosen,definitions,morph=morph)
        active.verify()
        staged.verify()
