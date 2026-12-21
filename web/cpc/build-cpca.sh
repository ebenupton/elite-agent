#!/bin/sh
# web/cpc/build-cpca.sh GAME_REPO: cpca, Solid Elite for the CPC's own agent harness (the game's emu/cpce.c, as its
# emu/buildagent.sh builds it: its emu/agent.patch applied to a copy of the player), with this repository's player, into
# build/cpca: what compare.mjs checks cpc.wasm against. cpca_pilots.c adds PILOTS=1 (every mode's own AI pilot models, as
# the page flies them; cpca's a_env has no option for it).
set -e
cd "$(dirname "$0")"
G=${1:?usage: build-cpca.sh GAME_REPO}
mkdir -p build
T=$(mktemp -d "${TMPDIR:-/tmp}/cplayer.XXXXXX")
cp ../../cplayer/*.c ../../cplayer/*.h "$T/"
patch -s -d "$T" -p1 < "$G/emu/agent.patch"
F=""; for s in keyq agent cfly combat docked drv elite_ver fair flight galaxy pilot ships show wsp_pilot wsp_dock; do F="$F $T/$s.c"; done
clang -O2 -w -DAGENT -fwrapv -ffp-contract=off -I"$G/emu" -I"$T" -o build/cpca "$G/emu/cpce.c" cpca_pilots.c $F -lm
rm -rf "$T"
ls -l build/cpca
