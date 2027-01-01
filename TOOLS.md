# 0.9.7 development controls and source map

[Build the tools](README.md) · [Illustrated R31 reference](https://github.com/erhenius/OP-XY-MORPH/blob/cb3e950ef1498e872d292e530a617bfb2504b39b/docs/QUICK_REFERENCE.md)

The illustrated reference shows the original controls. Its installation instructions describe the earlier combined controller. The table below describes the build-time selection introduced with RC4b.

| Tool | How to use it | Implementation |
|---|---|---|
| Morph | Assign AUX 4. Set A and B, use K4 to sweep and return to S. The active-track tap follows M1, M2 or M3. Long holds keep stock behavior. | [Controller extraction](src/liminal/native/morph_adapter.py) and [input and project changes](src/liminal/target/morph_sdk.py) |
| Hocket | Tap the selected instrument on M4. K1 selects Off, Note, Arp or Spray. The track player feeds the phrase when present. Try a short phrase with Spray and listen to both destinations fade. | [Panel](src/liminal/HocketPanel.hpp), [delivery](src/liminal/native/Native.cpp), [Spray](src/liminal/native/voice.cpp) |
| Print Player | Hold Tempo. Check the take, shift with K2 and audition while stopped or playing. Print into a copy of a pattern. Printed notes stay protected from a second routing pass. | [Editor](src/liminal/native/Print.hpp), [platform](src/liminal/native/PrintPlatform.inc) and [pattern protection](src/liminal/routing/PrintedPatterns.hpp) |
| Mic Triggers | Shift + Tempo. Start with Hum, or select Hit. With Hold, sing C then E and stop singing. E should remain until clap or Stop. M2 follows the active track when empty, otherwise it uses the selected tracks. AUX 5 monitoring can stay off. | [Input](src/liminal/native/Mic.cpp), [routing](src/liminal/native/MicRoutes.inc) and [adapter](src/liminal/native/mic_adapter.py) |

## What the builder installs

One internal SDK extension, `lo_notes`, owns the shared services. [The planner](src/liminal/native/stage.py) constructs it from the selected tools. It has no separate menu or track assignment. Morph is an AUX controller. Hocket, Print Player and Mic Triggers are selectable clients of that extension.

- [Final delivery](src/liminal/resident/Delivery.cpp) handles attacks, releases and track clears. [The sequencer](src/liminal/routing/Sequencer.hpp) coordinates note timing.
- [Project records](src/liminal/service/platform/records/Records.cpp) coordinate Morph and note-tool state. Mic Triggers alone does not require these records.
- [Shared display](src/liminal/display/SharedPage.hpp) owns the extra panels. The Morph controller keeps its 282-node display. Only Hocket brings in the Spray voice callbacks.
- [Target checks](src/liminal/target/test.py) exercise the base alone and all 15 nonempty tool selections. The public CLI accepts the nonempty selections.

## For developers

Use a clean checkout of the exact Open-XY revision listed in [the validation record](VALIDATION.md). Run `python3.12 -IB build.py --check` first so the source dependency is present. With a Linux C++17 host toolchain, run `python3.12 -IB src/liminal/target/test.py --sdk /path/to/clean/open-xy`. Never add an OS, backup, project, compiled image or personal layout to a repository.
