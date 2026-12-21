#!/bin/sh
# Fetches the CPC 6128 emulator that web/cpc/ builds on into chips/ (not part of this repository): floooh's chips, this
# fork's own fork of it (ebenupton/chips, branch cpc-wasm: the CPC 6128 as a WebAssembly core, wasm/cpc_core.c, and the
# CPC port's two changes to the emulator) at a pinned commit. zlib license. Re-running is safe: what's there is kept
# (another CHIPS_COMMIT checks that one out).
#   CHIPS_COMMIT=<sha> scripts/fetch-chips.sh
set -e
CHIPS_COMMIT=${CHIPS_COMMIT:-3a55e1a3aae1a0b8fa26441bb125656f1367a1d4}
TOP=$(cd "$(dirname "$0")/.." && pwd); C=$TOP/chips
if [ ! -d "$C/.git" ]; then
    git init -q "$C" && git -C "$C" remote add origin https://github.com/ebenupton/chips.git
fi
if [ "$(git -C "$C" rev-parse HEAD 2>/dev/null)" != "$CHIPS_COMMIT" ]; then
    echo "fetching chips $CHIPS_COMMIT"
    git -C "$C" fetch -q --depth 1 origin "$CHIPS_COMMIT" && git -C "$C" checkout -q FETCH_HEAD
fi
echo "chips $(git -C "$C" rev-parse --short HEAD): ready"
