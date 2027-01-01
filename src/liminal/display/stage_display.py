"""One private GUI page using the existing SDK 2 compositor and registry."""
import difflib
from hashlib import sha256
from pathlib import Path

HERE=Path(__file__).resolve().parent
ORDER='sdk/platform/opxy-1.2.1/display/ScreenOrder.hpp'
DIGEST='f06a76c295632b27bf8bb7ddcebfe9fa91e0e61b453cbe685c36d263e80a50bd'


def order_patch(sdk,root,once):
    data=(sdk/ORDER).read_bytes()
    if sha256(data).hexdigest()!=DIGEST:
        raise ValueError('SDK screen traversal changed')
    source=data.decode()
    code=once(source,'namespace opxy { namespace platform {',
              'namespace opxy { namespace platform {\nu32 liminalPage(u32 selected);')
    code=once(code,'            from = valid &&', '''            const u32 request = liminalPage(selected);
            const bool panel = request > 1 && request < Slots && selected && selected < Slots && request != selected;
            if (panel) substitute = request;
            from = (valid || panel) &&''')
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
    slots=','.join(str(x) for x in range(255,81,-1) if x not in skip)
    # SDK platform units do not import private machine include paths.
    header=(root/'SharedPage.hpp').read_text().replace('#include "Selection.hpp"',
            (root/'Selection.hpp').read_text()).replace('#pragma once','')
    code=(HERE/'Platform.inc').read_text().replace('@IDS@',(root/'DisplayIds.inc').read_text())
    return '\n#include "../display/ScreenOrder.hpp"\n'+header+'\n'+code.replace('@SLOTS@',slots)
