"""One private GUI page using the existing SDK 2 compositor and registry."""
import difflib
from hashlib import sha256
from pathlib import Path

HERE=Path(__file__).resolve().parent
ORDER='sdk/platform/opxy-1.2.1/display/ScreenOrder.hpp'
DIGEST='a554c408d893d99c748967e9549817e351b71e825075497a37af2780e96b999d'


def order_patch(sdk,root,once):
    data=(sdk/ORDER).read_bytes()
    if sha256(data).hexdigest()!=DIGEST:
        raise ValueError('SDK screen traversal changed')
    source=data.decode()
    code=once(source,'namespace opxy { namespace platform {',
              'namespace opxy { namespace platform {\nu32 liminalPage(u32 selected);')
    code=once(code,'            from = selected < Slots && valid &&', '''            const bool dynamic = selected >= kFirstModPage;
            const bool registered = dynamic && owned(selected) == 1;
            const u32 request = liminalPage(dynamic && !registered ? 0 : selected);
            const bool panel = request > 1 && request < Slots - 1 && selected && (selected < Slots - 1 || registered) && request != selected;
            if (panel) substitute = request;
            from = ((valid && selected < Slots - 1) || panel) &&''')
    code=once(code,'if (owned(selected) == 1)', 'if (dynamic ? registered : owned(selected) == 1)')
    code=once(code,'if (valid && !from)', 'if (valid && (!from || panel))')
    code=once(code,'                } else {\n                    const u32 own',
              '                } else if (!from) {\n                    const u32 own')
    code=once(code,'if (to && next == to) ++next;', '''if (to && next == to) {
            ++next;
            if (promoted && next == promoted) ++next;
        }''')
    patch=difflib.unified_diff(source.splitlines(True),code.splitlines(True),
                               fromfile='a/'+ORDER,tofile='b/'+ORDER,n=0)
    (root/'display.diff').write_text(''.join(patch))
    return dict(file='display.diff',baseline={ORDER:DIGEST})


def platform(root):
    from tooling.loadable.loader_source import reserved_numbers
    skip=set(reserved_numbers()['page'])|{228}
    slots=','.join(str(x) for x in range(254,81,-1) if x not in skip)
    # SDK platform units do not import private machine include paths.
    header=(root/'SharedPage.hpp').read_text().replace('#include "Selection.hpp"',
            (root/'Selection.hpp').read_text()).replace('#pragma once','')
    code=(HERE/'Platform.inc').read_text().replace('@IDS@',(root/'DisplayIds.inc').read_text())
    return '\n#include "../display/ScreenOrder.hpp"\n'+header+'\n'+code.replace('@SLOTS@',slots)
