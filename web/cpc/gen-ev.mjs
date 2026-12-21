#!/usr/bin/env node
// gen-ev.mjs OUT [--disc file.dsk] [--ref dir] [--bbc dir]: the player's table for Solid Elite for the Amstrad CPC 6128
// (github.com/ebenupton/solid-elite-cpc), from its build, written to cplayer/elite_ver_cpc.h; and, with --disc, a disc of
// the build's RAM image (tools/mkdsk.py), to check a build before its own disc is made (README.md).
//   OUT   the build's output (build/out of a built clone: hooks.txt, regions.txt, loadmap.txt, elite.sym and the binaries)
//   --ref the reference run's start state (ref/gate: init.main and init.shadow, the BBC Master's RAM at the game's entry,
//         which the build's image starts from; default $ELITE_SHARED/ref/gate)
//   --bbc Solid Elite for the BBC Master's build that the port is compiled from (3-assembled-output: symbols.txt; default
//         $ELITE_SHARED/solid-elite-bbc-master/3-assembled-output)
//
// The port is Solid Elite's 6502 code compiled to the Z80 with its game state where the BBC has it: low RAM (to &1F1E) is
// the BBC's, byte for byte, and the rest of the state the player reads is in the build's regions (regions.txt: name, BBC
// address, length, Z80 address). The player is given the view the port's own harness gives it (emu/cpce.c, cpca): low RAM,
// then UP at &2E00 and NA% at &359A (where an earlier Solid Elite had them); every address in the table is looked up by
// name in the BBC build's symbols and put where that view has it.
//
// The harness's hooks (hooks.txt: a Z80 address and its link segment, -1 for fixed RAM) are where the port reads the
// keyboard (RDK: the key logger filled, DKS5: one key), the joystick (JOY0, JOY1: JOPOS), and its main loop (MLOOP); web/cpc/
// core_cpc.c answers them for the player, as cpca does. Recognition: an FNV-1a hash of 256 bytes of the port's code in low
// RAM as loaded (fix2.bin, at &0200).
import { readFileSync, writeFileSync, existsSync, mkdtempSync, rmSync } from "node:fs";
import { createHash } from "node:crypto";
import { execFileSync } from "node:child_process";
import { tmpdir } from "node:os";

const here = new URL(".", import.meta.url).pathname;
const args = process.argv.slice(2), opt = (k, d) => { const i = args.indexOf(k); return i >= 0 ? args.splice(i, 2)[1] : d; };
const SHARED = (process.env.ELITE_SHARED || "/Users/ebenupton/elite_cpc_up/").replace(/\/?$/, "/");
const disc = opt("--disc"), REF = opt("--ref", SHARED + "ref/gate").replace(/\/?$/, "/"), BBC = opt("--bbc", SHARED + "solid-elite-bbc-master/3-assembled-output").replace(/\/?$/, "/");
const OUT = (args[0] || "").replace(/\/?$/, "/");
if (!args[0] || !existsSync(OUT + "hooks.txt")) { console.error("usage: gen-ev.mjs <the build's build/out> [--disc file.dsk] [--ref dir] [--bbc dir]"); process.exit(1); }
const hex = (v, n = 4) => "0x" + v.toString(16).toUpperCase().padStart(n, "0");
const fail = (m) => { console.error(`gen-ev.mjs: ${m}`); process.exit(1); };
const repo = OUT.replace(/build\/out\/$/, "");
let commit = "";
try { commit = execFileSync("git", ["-C", repo, "rev-parse", "--short=7", "HEAD"], { stdio: ["ignore", "pipe", "ignore"] }).toString().trim(); } catch {}

// the build's RAM image, as cpca loads it: all RAM zero; low RAM to &1F1E and bank 1 (the screen at &4000) from init.main,
// bank 3 (the other screen) from init.shadow, both screens put in the CPC's layout; then each file of the load map at its
// bank and offset
const ram = Array.from({ length: 8 }, () => new Uint8Array(0x4000));
const main = readFileSync(REF + "init.main"), shadow = readFileSync(REF + "init.shadow");
ram[0].set(main.subarray(0, 0x1F1E));
ram[1].set(main.subarray(0x4000, 0x8000));
ram[3].set(shadow.subarray(0x1000, 0x5000));
for (const b of [1, 3]) {
    const t = ram[b].slice(); ram[b].fill(0);
    for (let y = 0; y < 248; y++) for (let c = 0; c < 64; c++) ram[b][(y & 7) * 0x800 + (y >> 3) * 64 + c] = t[(y >> 3) * 512 + c * 8 + (y & 7)];
}
for (const l of readFileSync(OUT + "loadmap.txt", "utf8").trim().split("\n")) {
    const [f, blk, off] = l.trim().split(/\s+/); const d = readFileSync(OUT + f);
    if (+blk > 7) fail(`${f} loads into RAM block ${blk}: not a stock 6128 build`);
    if (+off + d.length > 0x4000) fail(`${f} overflows its bank`);
    ram[+blk].set(d, +off);
}
if (!existsSync(OUT + "stock.txt")) fail("not a stock 6128 build (no stock.txt)");

// the hooks
const H = {};
for (const l of readFileSync(OUT + "hooks.txt", "utf8").trim().split("\n")) { const [n, a, p] = l.trim().split(/\s+/); H[n] = { a: parseInt(a, 16), p: +p }; }
for (const n of ["RDK", "DKS5", "JOY0", "JOY1", "MLOOP", "NOISE", "LL5", "SOPR", "IKNS", "ENTRY", "XX21", "GSTASH"]) if (!H[n]) fail(`no ${n} in hooks.txt`);
const zrd = (a) => a < 0x4000 ? ram[0][a] : a >= 0x8000 && a < 0xC000 ? ram[2][a - 0x8000] : fail(`&${a.toString(16)}: not fixed RAM`);

// the regions (the game state the reference run compares): name, BBC address, length, Z80 address
const regions = readFileSync(OUT + "regions.txt", "utf8").trim().split("\n").map((l) => { const [n, b, len, z] = l.trim().split(/\s+/); return { n, b: parseInt(b, 16), len: parseInt(len, 16), z: parseInt(z, 16) }; });
const reg = (n) => regions.find((r) => r.n === n) || fail(`no region ${n}`);
const LOW = 0x1F1E, VIEW = [{ z: 0, len: LOW, v: 0 }, { z: reg("UP").z, len: reg("UP").len, v: 0x2E00 }, { z: reg("NA%").z, len: reg("NA%").len, v: 0x359A }];

// the BBC build's symbols, and the player's addresses in the view
const symText = readFileSync(BBC + "symbols.txt", "utf8"), S = {};
for (const m of symText.matchAll(/'([^']+)':(\d+)L?/g)) if (!(m[1] in S)) S[m[1]] = +m[2];
const sym = (n) => S[n] ?? fail(`no symbol ${n} in ${BBC}symbols.txt`);
const viewOf = (b, what) => {
    const r = regions.find((r) => b >= r.b && b < r.b + r.len);
    const z = r ? r.z + b - r.b : b;      // (outside the regions: low RAM, which the port keeps where the BBC has it)
    for (const w of VIEW) if (z >= w.z && z < w.z + w.len) return w.v + z - w.z;
    fail(`${what} (BBC &${b.toString(16)}${r ? `, ${r.n} at Z80 &${z.toString(16)}` : ""}): not in the player's view`);
};
const h = readFileSync(`${here}../../cplayer/elite_ver.h`, "utf8"), i0 = h.indexOf("uint16_t A_");
const fields = [...h.slice(i0, h.indexOf(";", i0)).matchAll(/A_\w+/g)].map((m) => m[0]);
const NAME = { A_K_PC: "K%", A_NA_PC: "NA%" };
const addr = Object.fromEntries(fields.map((f) => [f, viewOf(sym(NAME[f] || f.slice(2)), f)]));
// (the harness's own: the key logger and the stick's readings, which the hooks fill, are BBC zero page and low RAM)
const K = { KL: sym("KL"), KY17: sym("KY17"), KY19: sym("KY19"), KY6: sym("KY6"), JSTY: sym("JSTY"), JOPOS: sym("JOPOS") };
for (const [n, a] of Object.entries(K)) if (a >= LOW) fail(`${n}: not in low RAM`);

// recognition, in the view
const fnv = (b) => { let x = 2166136261; for (const v of b) x = Math.imul(x ^ v, 16777619) >>> 0; return x; };
const SIG_AT = 0x200, sig = fnv(ram[0].subarray(SIG_AT, SIG_AT + 256));
const symHash = createHash("sha256").update(readFileSync(OUT + "elite.sym")).digest("hex").slice(0, 16);
const hk = (n) => `#define EV_CPC_${n.replace("%", "")} ${hex(H[n].a)}${H[n].p >= 0 ? `\n#define EV_CPC_${n}_SEG ${H[n].p}` : ""}`;

const txt = `// Generated by web/cpc/gen-ev.mjs from Solid Elite for the Amstrad CPC 6128's build
// (${commit ? `commit ${commit}, ` : ""}elite.sym sha256 ${symHash}...): do not edit; run it again when the game is re-pinned:
//   node web/cpc/gen-ev.mjs <its build/out> (web/cpc/README.md)
#pragma once
#define EV_CPC_INIT { .id = EV_CPC, .name = "Solid Elite for the Amstrad CPC 6128 (Eben Upton's Z80 port of Solid Elite)", \\
    ${fields.map((f) => `.${f} = ${hex(addr[f])}`).join(", ")}, \\
    .ni = 37, .save_cmp = 73, .title_type = {0, 0}, .kills_by_type = 1, .joy_fire_key = 1 }
// recognised by an FNV-1a hash of 256 bytes of the port's code in low RAM, as loaded
#define EV_CPC_SIG_AT ${hex(SIG_AT)}
#define EV_CPC_SIG ${hex(sig, 8)}u
// the player's view: { Z80 address (fixed RAM), length, address in the view } (low RAM; UP; NA%)
#define EV_CPC_VIEW { ${VIEW.map((w) => `{ ${hex(w.z)}, ${hex(w.len)}, ${hex(w.v)} }`).join(", ")} }
// the harness's hooks: where the port's code reads the keys, the stick and runs its main loop (a Z80 address, and its link
// segment: 0-2 banks 4-6 at &4000, 3 bank 7 at &C000; none: fixed RAM)
${["RDK", "DKS5", "JOY0", "JOY1", "MLOOP", "NOISE", "LL5"].map(hk).join("\n")}
#define EV_CPC_ENTRY ${hex(H.ENTRY.a)}
#define EV_CPC_SOPR ${hex(H.SOPR.a)}
#define EV_CPC_IKNS ${hex(H.IKNS.a)}
#define EV_CPC_XX21 ${hex(H.XX21.a)}
#define EV_CPC_GSTASH ${hex(H.GSTASH.a)}
// the BBC's key logger and stick readings, which the hooks fill (BBC symbols, in low RAM as on the BBC)
${Object.entries(K).map(([n, a]) => `#define EV_CPC_${n} ${hex(a)}`).join("\n")}
// the game state compared at each main loop (regions.txt: { BBC address, length, Z80 address }), for the harness's snapshots
#define EV_CPC_REGIONS { ${regions.map((r) => `{ ${hex(r.b)}, ${hex(r.len)}, ${hex(r.z)} }`).join(", ")} }
`;
writeFileSync(`${here}../../cplayer/elite_ver_cpc.h`, txt);
console.log(`cplayer/elite_ver_cpc.h: ${fields.length} addresses${commit ? ` (${commit})` : ""}, build ${symHash}; signature at &${SIG_AT.toString(16)}`);

// the disc: the 8 banks as BANK0.BIN-BANK7.BIN, BANK0's entry the game's (web/cpc/core_cpc.c loads them as cpca does)
if (disc) {
    const t = mkdtempSync(`${tmpdir()}/cpc-image-`), specs = [];
    for (let b = 0; b < 8; b++) { writeFileSync(`${t}/b${b}`, ram[b]); specs.push(`BANK${b}.BIN:${t}/b${b}:0:${b === 0 ? H.ENTRY.a.toString(16) : "0"}`); }
    execFileSync("python3", [`${repo}tools/mkdsk.py`, disc, ...specs], { stdio: "inherit" });
    rmSync(t, { recursive: true });
    console.log(`${disc}: the build's RAM image (BANK0-7), sha256 ${createHash("sha256").update(readFileSync(disc)).digest("hex")}`);
}
