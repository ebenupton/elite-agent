# Solid Elite for the Amstrad CPC 6128

`?game=cpc` ("Amstrad CPC" in the selector) flies Eben Upton's [Solid Elite for the Amstrad CPC
6128](https://github.com/ebenupton/solid-elite-cpc) (Solid Elite for the BBC Master, its 6502 code compiled to the Z80 and
rewritten by hand where it's hot, on a stock CPC 6128) on an emulated CPC 6128, with the same player as the other games.
Curious mode is the page's default here too.

## The machine: floooh's chips, as a WebAssembly core

The CPC is [floooh's chips](https://github.com/floooh/chips) CPC 6128 (`systems/cpc.h`, zlib), the emulator the game is
developed and checked on (its `emu/`). No JavaScript or WebAssembly CPC emulator could be stepped frame by frame with the
player in the loop and fly the port's own career byte for byte, so this fork's own fork of chips,
[ebenupton/chips, branch `cpc-wasm`](https://github.com/ebenupton/chips/tree/cpc-wasm), has:

- the port's two changes to the emulator (the 512K expansion's RAM pages, which a stock 6128 build never sets, and `&FF` on
  the data bus during an interrupt acknowledge, the IM 2 vector's low byte as the CPC's floating bus gives it);
- a JavaScript build target: `wasm/cpc_core.c`, a small C API for the CPC 6128 (the ROMs, a `.dsk`, a frame at a time in
  1 ms slices, keys by code or matrix position, the joystick, RAM out, the display as RGBA in the CPC's colours, sound),
  built with the WASI SDK's clang (`wasm/build.sh`), `wasm/cpc.js` for JavaScript and a Node smoke test.

`scripts/fetch-chips.sh` fetches it at a pinned commit into `chips/` (as `scripts/fetch-emulator.sh` fetches
rp2350-bbc-micro). The page's machine for the CPC is its own WebAssembly file, [cpc.wasm](cpc.wasm) ([build.sh](build.sh):
chips' `wasm/cpc_core.c`, [core_cpc.c](core_cpc.c) and `cplayer/`), which the page loads in place of `core.wasm` for
`?game=cpc`, with the same JavaScript (`web/core.js`, `core_cpc_boot`). `core.wasm` is untouched: the other games run
what they ran. cpc.wasm is zlib (chips) and MIT (elite-agent): no GPL code in it.

## The player on the CPC ([core_cpc.c](core_cpc.c), [gen-ev.mjs](gen-ev.mjs))

The player plays the game as the port's own agent harness has it play: `cpca`, the game's `emu/cpce.c` with the player
linked in (its `emu/buildagent.sh`), which its regression driver flies whole careers on. So a career here is cpca's:

- **Its view.** The port keeps the BBC's low RAM (to `&1F1E`) where the BBC has it, byte for byte; the rest of the game
  state the player reads is in the build's regions. The player is given cpca's view: low RAM, UP at `&2E00` and NA% at
  `&359A`, taken every 20 ms of the machine's time, at the tick it falls on (80,000 ticks a frame).
- **Its addresses** ([../../cplayer/elite_ver_cpc.h](../../cplayer/elite_ver_cpc.h), `EV_CPC`) are generated from the
  game's build: [gen-ev.mjs](gen-ev.mjs) reads its `build/out` (the regions, the hooks, the load map) and the symbols of the
  Solid Elite for the BBC Master build it's compiled from, looks every address the player reads up by name and puts it
  where the view has it. The rest of the table (NI%, the save check, the title, the A key's fire, kills scored by type) is
  the Master's: the CPC's game is Solid Elite's, so `ev_solid()` is true for it. The CPC's frame layer keeps its own
  scratch out of the game's zero page, so the player reads the view's zero page as the game's (`elite_zp_frame`).
- **Its keys and stick** go in where the port reads them, at the build's hooks (`hooks.txt`): at RDK the BBC's key
  logger (KL, the KY flags) is filled with the keys the player holds, at DKS5 the one key asked for is answered, at JOY0
  and JOY1 the stick's two bytes go to JOPOS. The keys are queued as cpca queues them (holds and taps two frames on, taps
  one at a time, a tap's frames counted only while the game reads the keyboard). Two more of cpca's hooks are kept:
  NOISE (the sound priorities cleared) and LL5 (`&79` cleared), as the port's harness has them.
- **Its keys from the page** don't reach the CPC's keyboard (the player's go through the hooks). The keypad's f0-f9 are
  where chips' key codes `0xF1`-`0xFA` say since the fork's fix (chips had f4-f9 and f0 with column and line swapped; the
  game's cpce works round it with codes `0xE0`-`0xE9`).
- **The picture** is chips' display, 768 x 272, each line doubled; the page shows its Elite screen (512 x 496). **The
  sound** is the AY-3-8912 at 31,250 Hz, a frame at a time; untested by ear.

## Checked against cpca

[compare.mjs](compare.mjs) flies the same career on cpc.wasm (in Node) and on cpca, natively (built by
[build-cpca.sh](build-cpca.sh) from the game's `emu/` with this repository's player, and `PILOTS=1` as the page flies), and
compares cpca's whole record of it: every key and joystick read the game made and what it read (`events.txt`, with the
player's notes), the game state at every main loop iteration (`snaps.bin`: the regions the port is gated on against the
BBC), both screen buffers' hashes at every iteration (`screens.txt`), and the journal. `NATIVE=1` checks
`build/native_run`, core_cpc.c built natively, too.

Over 10 game minutes from power on (BITKICK, skew 13, the pinned disc booted as cpca's `BOOT=1` boots it, the player's table
from the same build), cpc.wasm in Node and cpca make the same records, byte for byte. At a03822e, the commit pinned now, in
Curious mode (8,254 main loop iterations, 40,019 key reads: the trade at Lave, the jump to Leesti, a fight with a Krait and
a Fer-de-lance, the docking and the trade there) and in Fair mode (7,760 iterations, 55,860 key reads: the trades at Lave,
Leesti and Diso, three jumps, two fights): `events.txt`, `snaps.bin` (22.0 MB and 20.7 MB) and `screens.txt` identical,
and the same journals (Curious `1c6946cd...`, Fair `9af5b71b...`, pinned). At 73ea7e4, the first pin, `build/native_run` made the same records too, and a build's RAM
image (below) started as cpca starts it without `BOOT` gave the same: identical records over 10 minutes in both modes.
The page in headless Chromium (`web/tools/visit.mjs`) makes the pinned Curious journal.

cpca has to be built without fused multiply-adds (`-ffp-contract=off`, as build-cpca.sh does): WebAssembly has none, and
arm64's clang fuses the player's floating point by default, so a cpca built by the game's own `emu/buildagent.sh` parts from
cpc.wasm in the first fight (a stick value one step apart, at iteration 4,279 of the Curious career), the machine's
emulation still the same. The emulation itself (chips, integer throughout) is the same natively and in WebAssembly.

    WASI_SDK=<wasi-sdk> NATIVE=1 web/cpc/build.sh        # cpc.wasm and build/native_run
    web/cpc/build-cpca.sh <the game's repository>         # build/cpca
    ROMS=<dir> NATIVE=1 node web/cpc/compare.mjs 10 <the game's build/out> <its disc> curious

## The disc

The page fetches `solid-elite-cpc.dsk` from the root of the game's repository at the commit in [../pins.json](../pins.json)
(`games.cpc`; `?disc=<url>` points it at another copy). It boots as the game's harness boots it (cpca's `BOOT=1`): the CPC
from power on with the disc in drive A, `run"elite` typed from 3 s (a key every 100 ms, each held 50 ms), and the game's
loader (its `src/loader.asm`) reads the 128K starting image through the firmware and enters the game, about 44.6 s in.
Until the loader fetches its first opcode at the game's entry in RAM configuration C0 nothing else happens: no hooks, no
player. From then on the hooks are on, and the player's frames run from where they fall: the ones due since power on (from
tick 80,000 x skew) one a tick, as cpca catches them up, then every 80,000 ticks. A career on the page from power on is so
cpca's `BOOT=1` career, byte for byte.

(A build's RAM image, `node web/cpc/gen-ev.mjs <build/out> --disc file.dsk`, `BANK0.BIN` to `BANK7.BIN` on an AMSDOS data
disc made with the game's `tools/mkdsk.py`, is loaded instead as cpca loads the build without `BOOT`: ROMs off, RAM
configuration C0, the Z80 at the entry, the hooks on from the first tick. That checks a build before its disc is made.)

**Re-pinning** the CPC, at a new commit of the game:

1. `games.cpc.commit` (and `disc`, if it isn't `solid-elite-cpc.dsk`) in `pins.json`.
2. Build that commit from a clean clone, as the game's README says, so that its `build/out` is the disc's, and generate the
   table: `node web/cpc/gen-ev.mjs <clone>/build/out` (it needs the Solid Elite for the BBC Master build the port is
   compiled from, `--bbc`, for the symbols: `$ELITE_SHARED/solid-elite-bbc-master/3-assembled-output` by default).
3. `WASI_SDK=<wasi-sdk> web/cpc/build.sh`, and `shasum -a 256 cpc.wasm > cpc.wasm.sha256` (in `web/cpc/`).
4. `GAMES=cpc node tests/games.mjs --update`: the disc's hash and the 10-minute journals into `pins.json`.
5. `web/build_site.sh`, and `QUERY=?game=cpc node web/tools/visit.mjs`: the page's journal must be the pinned one.
6. `BOOT=1 ROMS=<dir> NATIVE=1 node web/cpc/compare.mjs 10 <clone>/build/out <clone>/solid-elite-cpc.dsk` (Curious and
   Fair): cpc.wasm against cpca, built from the clone (`web/cpc/build-cpca.sh <clone>`).

## ROMs

The CPC 6128's ROMs are Amstrad's, which Amstrad allows to be distributed for use with emulators, keeping its copyright.
The page fetches the OS and BASIC 1.1 (one 32 KB image) and AMSDOS from [Caprice32](https://github.com/ColinPitrat/caprice32)'s
repository at a pinned commit (`roms.cpc` in [../pins.json](../pins.json); `?cpcroms=<base url>` gives others): the same
images as the ones the game is developed on. For the headless runs, `ROMS=<dir>` with `os6128.rom`, `basic6128.rom` and
`amsdos.rom` (`tests/games.mjs` splits the 32 KB image into the first two).

## Running

    scripts/fetch-chips.sh                                          # chips/
    WASI_SDK=<wasi-sdk> web/cpc/build.sh                            # web/cpc/cpc.wasm
    CPC=1 ROMS=<dir> DISC=<disc> MODE=curious NAME=BITKICK node web/run_core.mjs 10
    GAMES=cpc node tests/games.mjs                                  # the pinned 10-minute careers, in Node
    web/build_site.sh && QUERY='?game=cpc' node web/tools/visit.mjs

Not yet: the commander saved and loaded (the page keeps no save for the CPC: its commander files are AMSDOS's, and the
page's disc tools write DFS discs).
