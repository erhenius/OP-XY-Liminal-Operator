# 0.9.7 development checks

| Item | Result |
|---|---|
| SDK source | [e0a8538f386a5bcb6ecff92a0722e5bdf773e329](https://github.com/etcetc000/open-xy/commit/e0a8538f386a5bcb6ecff92a0722e5bdf773e329) |
| Controller reference | [Morph cb3e950e](https://github.com/erhenius/OP-XY-MORPH/tree/cb3e950ef1498e872d292e530a617bfb2504b39b/sdk2) |
| Full build | Two independent Blackfin builds on Linux produced 3,424,600 bytes each |
| OS SHA-256 | `3d9d6aca7972a776dcdc318a63337b87b1769adfe20cc8138749d360e8efa566` |
| Loader | ABI 1.8, 288 exports. Slot 255 belongs to the loader |
| Host coverage | Shared base alone and all 15 nonempty tool combinations |
| Hardware | Pending. The [RC4b test record](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/VALIDATION.md) applies to 0.9.3 only |

The compositor fixture selects a loaded page above 65535, substitutes two different resident pages in turn and returns to the loaded page. The controller fixture checks registered and absent machines. The suite also covers active-track taps, note ownership and release, tempo audition, microphone input, persistence and printed patterns.

## Before promotion

1. Test a loaded instrument and a stock sampler. Switch M1–M3 HUD pages, keep an inactive filter off and return to the original page. Check rapid sweeps while playing.
2. On M4, tap the active instrument. Turn the knobs and test sequenced Hocket, track-player input and Spray on the destination.
3. Audition Print Player at two tempos while stopped and during playback. Print and undo in a project copy.
4. Open Shift + Tempo without AUX 5 monitoring. Check Hum Hold, pitch changes, clap release, M2 follow and fixed destinations.
5. Save and reopen a project copy. Confirm distinct Morph A, B and S and correct protection on printed patterns. Recheck after power cycling.

A separate profiling run is required for catalog CPU evidence on the final controller revision.
