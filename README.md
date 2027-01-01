# Liminal Operator for OP-XY

**RC4b · Open-XY 0.9.3 · SDK 2 · OP-XY OS 1.2.1**

Build all four tools together, or choose just the ones you play. Only Morph needs AUX 4. Hocket works alongside the track player. The builder includes the shared services once.

[Source releases](https://github.com/erhenius/OP-XY-Liminal-Operator/releases) · [Controls and source map](TOOLS.md) · [Test record](VALIDATION.md)

| Tool | From an instrument track |
|---|---|
| [Morph](https://github.com/erhenius/OP-XY-MORPH) | Assign Morph on AUX 4. Tap the active track on M1–M3 for the HUD. |
| [Hocket](https://github.com/erhenius/OP-XY-HOCKET) | From M4, tap the active instrument track. Keep the track player available. |
| [Print Player](https://github.com/erhenius/OP-XY-Print-Player) | Hold Tempo to open the editor. Audition with M3. |
| [Mic Triggers](https://github.com/erhenius/OP-XY-Mic-Trigger) | Press Shift + Tempo. Use M2 for routing. |

## Build locally

Use the **Liminal-Operator-RC4b.zip** asset on the release page for a complete source kit. Extract it and open a terminal in the folder containing `build.py`. The GitHub-generated archives and a direct clone fetch two pinned source trees on first use. Both paths use the same release inputs. The kit contains source, licenses and the Git snapshot of Open-XY. It contains no firmware.

Install Python 3.12 and Git. Run this check with the instrument disconnected.

```sh
python3.12 -IB build.py --check
```

Use your own **original** [OP-XY OS 1.2.1](https://github.com/etcetc000/open-xy/blob/c7c1f64c4cfa2803d5a7877c591c8a400192d60b/docs/build.md). Save it outside all Git checkouts. An `os.ldr` on an instrument running custom firmware may be a modified image. Choose a new output folder under an existing directory outside all checkouts.

### All four tools

```sh
python3.12 -IB build.py --stock-os "$HOME/stock-1.2.1/os.ldr" --out "$HOME/Liminal-RC4b"
```

On Windows x64, extract to a short path and use PowerShell.

```powershell
py -3.12 -IB build.py --stock-os "$HOME\stock-1.2.1\os.ldr" --out "$HOME\Liminal-RC4b"
```

Apple silicon and Windows x64 use the SDK's verified compiler download. Supply `--archive PATH` for an existing compiler ZIP. On Linux x86-64 install Docker to build the pinned compiler or pass `--compiler PATH` to an already verified SDK toolchain root containing `bin/`. The Linux reference is the tested build host. A differing full build stops before export on every host.

### Custom selection

```sh
python3.12 -IB build.py --tools hocket printplayer --stock-os "$HOME/stock-1.2.1/os.ldr" --out "$HOME/Hocket-Print"
```

Choose one or more of `morph`, `hocket`, `printplayer`, `mictriggers`. Use `--check --tools hocket printplayer` to inspect a selection without an OS. These choices take effect at build time. The resulting firmware also supports compatible Open-XY machine files through loader 1.8. The four tools themselves require their resident services. Adding a tool to this base requires a new build.

## Before installation

This is an experimental custom OS. The builder has no device access. Keep your original firmware, current working OS, display files, content, projects and project companions backed up together. Check the [validation record](VALIDATION.md) and your machine assignments before transferring anything.

- Extract the local build ZIP and check `SHA256SUMS` and `RECORDS/receipt.json`. The four companion machines are FM2OP, Macroosc, Ringmod and Timestretch.
- For a full RC4 or RC4a installation with matching artwork, only `UPGRADE/os.ldr` changes. From the tested RC3 base, copy the two individual display SVGs under `UPGRADE/content/display/` first, then the OS to `/os.ldr`. Keep your compatible dynamic machine files.
- `REFERENCE/` contains the seven companion files for comparison. Check their hashes against your current files. A clean install or a different layout needs its own content and assignment review. Stop on a mismatch. Never replace a folder or overwrite a project.
- Verify transferred files before following the [Open-XY installation guide](https://github.com/etcetc000/open-xy/tree/c7c1f64c4cfa2803d5a7877c591c8a400192d60b/docs). File transfer alone does not install firmware. No bootloader update is part of this release.

Test first in a copy of a project. Keep locally generated OS images and build ZIPs private.

## Source and licenses

The release fixes Open-XY at [c7c1f64c](https://github.com/etcetc000/open-xy/commit/c7c1f64c4cfa2803d5a7877c591c8a400192d60b) and imports original controller sources from [Morph cb3e950e](https://github.com/erhenius/OP-XY-MORPH/tree/cb3e950ef1498e872d292e530a617bfb2504b39b/sdk2). `sdk2/rc3-sources.zip` is an authenticated source dependency. Run the top-level `build.py` for RC4b. The older SDK and controller in the dependency supply selected source files and reference checks.

See [LICENSE](LICENSE) and the component notices included in the release kit. The SDK's [local platform extension rules](https://github.com/etcetc000/open-xy/blob/c7c1f64c4cfa2803d5a7877c591c8a400192d60b/docs/extensions.md#local-platform-extensions) apply. This is a source release independent of the official catalog.
