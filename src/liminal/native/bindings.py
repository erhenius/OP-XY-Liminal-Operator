"""Audit the private resident SDK units and the separate platform caller contract."""
import ast
import hashlib
import subprocess as sp
import zipfile

NAMES=tuple('liminal_final_'+e for e in ('attack','release','clear'))
SERVICE='liminal_final_notes'
STEP='prototype_lo_delivery_0'


def require(ok,reason):
    if not ok:
        raise ValueError(reason)


def reviewed_contract(sdk):
    # Read source metadata only. RC3's installer and five-resident policy stay sealed.
    from profiles import BASE,check_sources
    check_sources()
    from tooling import pipeline
    with zipfile.ZipFile(BASE/'rc3-sources.zip') as archive:
        def literal(module,field):
            nodes=ast.parse(archive.read('sdk/tooling/native/'+module+'.py')).body
            values=[ast.literal_eval(node.value) for node in nodes if isinstance(node,ast.Assign)
                    and any(isinstance(t,ast.Name) and t.id==field for t in node.targets)]
            require(len(values)==1,'Expected one RC3 declaration for '+field)
            return values[0]
        require(literal('liminal_loader','PROFILE')=='9988615227bf3b6e10d58a0b2b03478018e70e97679d0088999e4ea9b602a794',
                'Unexpected RC3 source profile')
        # 0.9.7 replaces sdk_loader_page with the dynamic shape loader. Neither
        # its shapes nor the reserved last page belong to a resident panel.
        require(pipeline.reviewed_profile_sha256()=='efc8bafab7a4a9e17b017ef27b42b2a5f4e34512b99a78ae48e2495dc82be74c',
                'Unexpected 0.9.7 target profile')
        for field,name in [('MAP','opxy-1.2.1-full-memory.json'),('TOOLS','toolchains.json')]:
            digest=hashlib.sha256((sdk/'profiles'/name).read_bytes()).hexdigest()
            require(literal('liminal_loader',field)==digest,'Review '+field+' for this base')
        require(literal('settings','LIMINAL_SERVICE')==SERVICE and
                tuple(row[0] for row in literal('settings','LIMINAL_SITES'))==NAMES,
                'Resident ABI differs from RC3')


def selected(profile,services):
    from tooling.firmware import hook_symbol,patch_active
    return tuple((hook_symbol(p,services),p.get('service'),p.get('call'))
                 for p in profile['patches'] if p['kind']=='hook' and patch_active(p,services,False))


def require_callers(entries):
    # A necessary condition only. An intact device build also requires the SDK's own review.
    for name in NAMES:
        matches=[row for row in entries if row[0]==name]
        require(matches==[(name,SERVICE,True)],'Missing or conflicting resident caller for '+name)


def symbols(obj,*options):
    listing=sp.check_output(['nm',*options,obj],text=True)
    return [line.split()[-1] for line in listing.splitlines() if line.strip()]


def audit(work,objects,chosen):
    provider=work/(STEP+'.o')
    adapter=work/'extension_stock.o'
    require(objects.count(provider)==1 and objects.count(adapter)==1,'Wrong base provider count')
    definitions={path:symbols(path,'--defined-only','-g') for path in objects}
    for name in NAMES:
        require([p for p,syms in definitions.items() if name in syms]==[provider],
                'Wrong owner of '+name)
    imports=set(sp.check_output(['nm','--undefined-only','--demangle','--format=posix',provider],
                                text=True).splitlines())
    imports={line.rsplit(' U',1)[0] for line in imports}
    require(imports=={'liminal::port::queue()','liminal::port::forward(liminal::port::Packet const&)' },
            'Unexpected resident dependency '+str(imports))
    require(not set(NAMES).difference(symbols(adapter,'-u')),'Platform registry incomplete')
    # Link the actual units from the SDK planner, independent of the test fixture.
    linked=work/'resident-linked.o'
    sp.run(['ld','-r',*objects,'-o',linked],check=True)
    missing=[s for s in symbols(linked,'-u') if 'liminal' in s]
    require(not missing,
            'Unresolved service in SDK object link '+str(missing))
    require(not set(NAMES).difference(symbols(linked,'-g','--defined-only')),'Delivery entries lost')
    for obj in objects:
        require('.init_array' not in sp.check_output(['readelf','-SW',obj],text=True),
                'Unexpected static initialization '+obj.name)
    require(('sdk_voice_ticks' in symbols(linked,'-u')) or 'hocket' not in chosen,
            'Hocket lost its timing source')
    return hashlib.sha256(provider.read_bytes()).hexdigest()
