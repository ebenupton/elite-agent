#!/bin/bash
# web/cpc/build.sh: Solid Elite for the Amstrad CPC 6128's machine and the player, web/cpc/cpc.wasm: floooh's chips CPC 6128
# (this fork's chips, wasm/cpc_core.c: scripts/fetch-chips.sh), core_cpc.c and cplayer/. NATIVE=1 also builds
# build/native_run (the same, natively: compare.mjs). Needs the WASI SDK (github.com/WebAssembly/wasi-sdk/releases):
# WASI_SDK=<its directory>.
set -e
cd "$(dirname "$0")"
CHIPS=${CHIPS:-../../chips}
[ -f "$CHIPS/wasm/cpc_core.c" ] || { echo "no chips at $CHIPS: run scripts/fetch-chips.sh"; exit 1; }
WASI_SDK=${WASI_SDK:-$(ls -d ../../../tools/wasi-sdk-* 2>/dev/null | tail -1)}
[ -x "$WASI_SDK/bin/clang" ] || { echo "set WASI_SDK to the WASI SDK's directory"; exit 1; }
FILES=(); for f in keyq agent cfly combat docked drv elite_ver fair flight galaxy pilot ships show wsp_pilot wsp_dock; do FILES+=(../../cplayer/$f.c); done
"$WASI_SDK/bin/clang" --target=wasm32-wasip1 --sysroot="$WASI_SDK/share/wasi-sysroot" \
  -O2 -fwrapv -mexec-model=reactor -I../../cplayer -I"$CHIPS" -DNDEBUG -DPLAYER_CURIOUS=0 -Wno-everything \
  -Wl,--gc-sections -Wl,-z,stack-size=1048576 \
  -o cpc.wasm core_cpc.c "$CHIPS/wasm/cpc_core.c" "${FILES[@]}" -lm
ls -l cpc.wasm
if [ "${NATIVE:-0}" = 1 ]; then
    mkdir -p build
    ${CC:-clang} -O2 -fwrapv -ffp-contract=off -I../../cplayer -I"$CHIPS" -DNDEBUG -DPLAYER_CURIOUS=0 -Wno-everything \
      -o build/native_run native_run.c core_cpc.c "$CHIPS/wasm/cpc_core.c" "${FILES[@]}" -lm
    ls -l build/native_run
fi
