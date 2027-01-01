"""RC3 service declarations. Reviewed against the locked RC3 source by test.py.
Only the private planner calls these, after verifying the base and the selection.
"""
from tooling.formats import require

LIMINAL_SERVICE = 'liminal_final_notes'
LIMINAL_SITES = (
    ('liminal_final_attack',  0x8d4dc4de, 0x11373a),
    ('liminal_final_release', 0x8d4dc526, 0x113782),
    ('liminal_final_clear',   0x8d4dc5b2, 0x11380e),
)


SPRAY_SERVICE = 'liminal_spray_voice'


def spray_profile(profile, item):
    """Reuse the original Hocket audio registrations. Keep the existing renderer
    slot unique and independent from the deprecated idle send optimization."""
    import json
    from tooling.formats import sha
    raw = (item.root/'SpraySites.json').read_bytes()
    require(sha(raw)=='980f7f9488d400a7215d26388150697668a51e335f5d9375076c6803039e1603',
            'Review Hocket audio source declarations')
    info = json.loads(raw)
    rows = list(profile['patches'])
    services = dict(profile['services'])
    require(SPRAY_SERVICE not in services and not any(
        p.get('symbol','').startswith('sdk_hprobe_') for p in rows), 'Duplicate Spray provider')
    renderer = [p for p in rows if p.get('symbol')=='sdk_idle_render']
    require(len(renderer)==1, 'Expected one SDK voice renderer')
    old = renderer[0]
    require(old.get('service')=='idle' and old.get('call') is True and not old.get('symbols') and
            [old['address'],old['file_offset'],old['before'],'sdk_hprobe_render']==info[-1],
            'Review the voice renderer against the Hocket source')
    # This profile exists only during an authenticated liminal_notes session.
    # Hocket delegates to idle when it is linked. Never enable idle as a dependency.
    services[SPRAY_SERVICE]=['extension']
    rows[rows.index(old)]=dict(old, service=SPRAY_SERVICE, symbol=info[-1][-1])
    for address,offset,before,symbol in info[:-1]:
        rows.append(dict(kind='hook',address=address,file_offset=offset,before=before,
                         length=len(bytes.fromhex(before)),call=True,service=SPRAY_SERVICE,symbol=symbol))
    return {**profile, 'patches':rows, 'services':services}


def declarations(profile, item):
    names = {name for name, _, _ in LIMINAL_SITES}
    require(LIMINAL_SERVICE not in profile['services'] and not any(
        p.get('symbol') in names or names.intersection(p.get('symbols', {}).values())
        for p in profile['patches']), 'Duplicate final note service or symbol')
    # The pinned 1.46 senders each use one absolute CALL.A. All eight bytes
    # participate in normal SDK preimage validation and reconstruction.
    extra = [dict(kind='hook', address=hex(address), file_offset=hex(offset),
                  length=8, before='00dea011c00e0000', symbol=symbol,
                  service=LIMINAL_SERVICE, call=True)
             for symbol, address, offset in LIMINAL_SITES]
    result = {**profile, 'patches': [*profile['patches'], *extra],
              'services': {**profile['services'], LIMINAL_SERVICE: ['extension']}}
    return spray_profile(result, item) if item else result
