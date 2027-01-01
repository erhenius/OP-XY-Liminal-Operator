# Liminal Operator · Open-XY 0.9.7 migration

**Development branch.** For the OP-XY hardware-tested release use [RC4b on 0.9.3](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/tag/rc4b). This branch pins [0.9.7 at e0a8538f](https://github.com/etcetc000/open-xy/commit/e0a8538f386a5bcb6ecff92a0722e5bdf773e329). No moving branch is used as a build input.

Morph, Hocket, Mic Triggers and Print Player are build-time choices. Only Morph occupies AUX 4. The builder assembles the shared services once. [Controls and source](TOOLS.md) · [Test record](VALIDATION.md) · [Catalog preparation](CATALOG.md)

## Local checks

With Python 3.12 and Git, run the top-level launcher. The first check fetches the pinned SDK and controller sources. Keep the instrument disconnected.

```sh
python3.12 -IB build.py --check
python3.12 -IB build.py --check --tools hocket printplayer
```

For a local Blackfin rebuild use your own original OP-XY OS 1.2.1 outside any repository, a new output directory and the SDK compiler. The launcher compares two builds. The full configuration must also match the Linux reference digest. A successful build establishes reproducibility. Hardware tests are still required.

```sh
python3.12 -IB build.py --stock-os "$HOME/stock-1.2.1/os.ldr" --out "$HOME/Liminal-097-test"
```

The launcher has no device access. Keep the output private. The source-only workflow builds a separate development kit. In the kit, the SDK and controller sources are already present. No firmware, projects or backups belong in this repository.

## Changes since RC4b

- Reserve physical slot 255 for the loader. Use the SDK ownership check before offering a controller on a loaded page. A logical page ID may exceed 65535.
- Keep the 0.9.7 control scheduling and readiness cache. Keep the stock player route, authenticated device input checks and protected pattern writes.
- Apply the [reviewed controller diff](src/liminal/target/controller-097.patch) in an isolated checkout. It is built against the pinned SDK and includes upstream code under the [Open-XY license](OPEN-XY-LICENSE). Local platform extensions remain outside the upstream catalog.

See [LICENSE](LICENSE) and the component notices included in the source kit.
