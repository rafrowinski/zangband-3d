#!/usr/bin/env bash
# Builds Zangband 2.7.5 as a headless WebAssembly world library (zb.wasm)
# and the game assets (lib.b64.txt, tiles*.png, graf.json) into ../game.
#
# Requirements (Linux / WSL): gcc, make, clang-18 + wasm-ld, python3 + Pillow,
# node >= 18, pip package "ziglang" (provides the wasi-libc headers and the linker).
#   sudo apt install build-essential clang-18 lld-18
#   pip install ziglang pillow
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$HERE/build"
GAME="$HERE/../game"
mkdir -p "$WORK" && cd "$WORK"

# 1. Zangband source (Ubuntu multiverse mirror of the original tarball)
if [ ! -d zangband ]; then
  curl -fL -o z.tgz http://archive.ubuntu.com/ubuntu/pool/multiverse/z/zangband/zangband_2.7.5pre1.orig.tar.gz
  tar xzf z.tgz
fi
cd zangband/src
sed -i 's/^static void player_wipe(void)/void player_wipe(void)/' birth.c
# keep Zangband's wilderness height map (it is normally thrown away in create_terrain)
python3 - <<'PY'
s = open('wild1.c').read()
if 'zb_hgt' not in s:
    s = s.replace('#include "angband.h"', '#include "angband.h"\nextern byte zb_hgt[WILD_SIZE][WILD_SIZE];', 1)
    s = s.replace('\t\t\thgt = w_ptr->trans.hgt_map;', '\t\t\thgt = w_ptr->trans.hgt_map;\n\t\t\tzb_hgt[j][i] = hgt;', 1)
    open('wild1.c', 'w').write(s)
PY
cp "$HERE/zbw.c" "$HERE/zbstore.c" . && mkdir -p wshim && cp "$HERE"/wshim/* wshim/

# 2. Native build first: generates the tolua bindings (l-*.c) and gives us the object list
make -f makefile.std gcu CFLAGS="-O1 -w -fcommon -DUSE_GCU -DL64 -std=gnu89" -j8 > build.log 2>&1
SRCS=$(grep -o "l-monst.o.*lua/tolua_gp.o" build.log | tail -1 | tr ' ' '\n' \
       | grep -v "^main\|^maid-x11\|^zborg\|^zbmagic\|^store.o" | sed 's/\.o$/.c/')

# 3. WebAssembly: preprocess with zig (wasi-libc headers), compile with clang-18, link with zig
#    (zig's own clang crashes on a few of these files, hence the split)
ZIG="python3 -m ziglang"
mkdir -p wi wobj
for s in $SRCS zbw.c zbstore.c wshim/shim.c; do   # zbstore.c #includes store.c
  b=$(echo "$s" | tr '/' '_' | sed 's/\.c$//')
  $ZIG cc -target wasm32-wasi -w -std=gnu89 -Iwshim -D_WASI_EMULATED_SIGNAL -D_WASI_EMULATED_PROCESS_CLOCKS -E "$s" -o "wi/$b.i"
  clang-18 --target=wasm32-wasi -O2 -w -Wno-implicit-function-declaration -Wno-int-conversion \
    -Wno-incompatible-function-pointer-types -c "wi/$b.i" -o "wobj/$b.o"
done
$ZIG cc -target wasm32-wasi -O2 -mexec-model=reactor wobj/*.o \
  -lwasi-emulated-signal -lwasi-emulated-process-clocks -Wl,--export-dynamic -o "$GAME/zb.wasm"
echo "zb.wasm -> $GAME"

# 4. Assets
cd "$WORK"
node "$HERE/tools/make-raw.mjs" "$WORK/zangband/lib" "$GAME/zb.wasm" "$GAME/zbw.js"
python3 "$HERE/tools/make-assets.py" "$WORK/zangband/lib" "$GAME"
echo "done"
