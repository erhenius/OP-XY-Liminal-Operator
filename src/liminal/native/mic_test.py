"""Run the selected module's real detector and controller on a simulated link."""
import json
from pathlib import Path
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent

def exercise(sdk,work,chosen):
    root=work/'owner/platform/mic'
    protocol=sdk/'sdk/platform/opxy-1.2.1/telemetry'
    units=json.loads((root/'platform-extension.json').read_text())['units']
    dest=work/'mic-check'
    flags=['-std=c++17','-DOPXY_SDK_V2=1','-Wall','-Werror','-O1','-fsanitize=address,undefined',
           '-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    if sys.platform.startswith('linux'):
        flags.append('-no-pie')
    sp.run(['g++',*flags,'-I'+str(root),'-I'+str(sdk/'sdk/include'),'-I'+str(protocol),
            HERE/'mic_check.cpp',protocol/'Protocol.cpp',*(root/u['source'] for u in units),
            '-o',dest],check=True)
    sp.run([dest],check=True)
    # The PCM fixture uses a keyboard spy. Also execute the real gate tracker
    # with a simulated terminal both with and without Hocket.
    if 'printplayer' not in chosen:
        gates=work/'gate-check'
        sp.run(['g++',*flags,'-I'+str(sdk/'sdk/include'),
                '-DLO_HOCKET='+str(int('hocket' in chosen)),HERE/'mic_delivery_check.cpp',
                '-o',gates],check=True)
        sp.run([gates],check=True)
