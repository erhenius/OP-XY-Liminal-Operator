# RC4b validation

| Component | Fixed reference |
|---|---|
| Open-XY | 0.9.3 beta · SDK 2 · [c7c1f64c4cfa2803d5a7877c591c8a400192d60b](https://github.com/etcetc000/open-xy/commit/c7c1f64c4cfa2803d5a7877c591c8a400192d60b) |
| Controller inputs | [Morph cb3e950ef1498e872d292e530a617bfb2504b39b](https://github.com/erhenius/OP-XY-MORPH/tree/cb3e950ef1498e872d292e530a617bfb2504b39b/sdk2) |
| Stock OP-XY 1.2.1 | 2,373,336 bytes · `60358afdaa9b58ed40411602f6d5d4e1e3e02553ff2da7e25038e71dd002b52f` |
| Full RC4b OS | 3,397,196 bytes · `577ab104cb6ecda16323ffe43c814d95fc2e2a277764fd4c67c19ad82e6ca50e` |
| Loader | ABI 1.8 · 288 exports · full memory |
| Blackfin module | 1,023,828 bytes · BSS 887,864 bytes |
| Resident assignments | Morph 68 / 228 on AUX 4, FM2OP 34 / 82, Macroosc 26 / 83, Ringmod 1 / 21, Timestretch 35 / 7 |

**Hardware.** The owner reported a pass on the full RC4b configuration on an OP-XY after testing Mic Triggers, Print Player, Hocket and Morph. This was an upgrade. Separate tool subsets, fresh installations, other machine layouts and later SDK revisions have separate validation requirements.

**Reference build.** Two independent Linux Blackfin compilations produced the same OS. Every full build must reproduce the OS hash above. A custom build compares two compilations and records its own hash. The receipt identifies whether it matches the hardware image.

**Host.** All 16 combinations linked against a single resident delivery provider. Tests cover callback ownership, the M4 short tap and stock hold, mic routing, release handling, printed pattern protection, project recall and display handback.

**Emulator.** On the timed board, the microphone service acknowledged 2,200 blocks. The Print cursor moved at 107.9 pixels/s stopped and 108.3 pixels/s playing at 120 BPM. K2 responded in 70 and 65 guest ms. The active instrument button on M4 opened Hocket. These observations measure the simulated controls and display. They are separate from physical audio results.

**Catalog.** This image has profiling off. It supplies no catalog CPU figures. The standard SDK needs to adopt the relevant services before published catalog builds can use these tools.
