#!/usr/bin/env bash
set -euo pipefail

case "$1" in
compile)
sdk="$PWD/r31-sdk"
work="$RUNNER_TEMP/gnu"
mkdir -p "$work/out"
git init -q "$work/fork"
git -C "$work/fork" fetch -q --depth=1 --no-tags https://github.com/deanm1278/blackfin-plus-gnu.git "$GNU_REV"
git -C "$work/fork" switch -q --detach FETCH_HEAD
test "$(git -C "$work/fork" rev-parse HEAD)" = "$GNU_REV"
docker build -t xy2-gnu - < "$sdk/tools/gcc/linux.Dockerfile"
root=/opt/opxy-toolchain
docker run --rm --network none -u "$(id -u):$(id -g)" -e HOME=/tmp \
  -v "$sdk:$root/open-xy:ro" -v "$work/fork:$root/fork" -v "$work/out:$root/out" \
  xy2-gnu "$root/open-xy/tools/gcc/build-linux.sh" "$root/fork" "$root/out/blackfin" \
  > "$work/compile.log" 2>&1 || { tail -100 "$work/compile.log"; exit 1; }
python -IB - <<'PY'
import json, os, shutil
from pathlib import Path
pins = json.loads(Path('r31-sdk/profiles/toolchains.json').read_text())['hosts']['linux-x86_64']
src = Path(os.environ['RUNNER_TEMP'])/'gnu/out/blackfin'
dest = Path('r31-sdk/local/toolchain')
dest.mkdir(parents=True)
for f in [*pins['compiler'], *('bin/bfin-elf-' + k for k in pins['tools'])]:
    (dest/f).parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(src/f,dest/f)
PY
;;
verify)
python -IB - <<'PY'
import json, sys
from pathlib import Path
sdk = Path('r31-sdk').resolve()
sys.path.insert(0,str(sdk))
from tooling import toolchain,pipeline
if pipeline.host_platform() != 'linux-x86_64':
    raise SystemExit('Wrong compiler platform')
root = sdk / 'local/toolchain'
pins = pipeline.toolchains()['hosts']['linux-x86_64']
expected = set(pins['compiler']) | {'bin/bfin-elf-' + k for k in pins['tools']}
actual = {p.relative_to(root).as_posix() for p in root.rglob('*') if not p.is_dir()}
if expected != actual or root.is_symlink() or any(p.is_symlink() for p in root.rglob('*')):
    raise SystemExit('Wrong compiler file set')
toolchain.verify(root)
print('Pinned Blackfin files verified',len(actual))
PY
r31-sdk/local/toolchain/bin/bfin-elf-g++ --version
;;
*) exit 2 ;;
esac
