// compare.mjs: a career on cpc.wasm against the same career on cpca, the game's own agent harness, natively
// (build-cpca.sh), byte for byte: every key and joystick read the game made and every main loop's game state and screen
// buffers (cpca's events.txt, snaps.bin, screens.txt; the player's notes are in events.txt too), and the journal.
//   node web/cpc/compare.mjs MINUTES GAME_BUILD_OUT DISC [MODE]     (ROMS=dir: os6128.rom basic6128.rom amsdos.rom)
// GAME_BUILD_OUT: the game's build/out that the disc (gen-ev.mjs --disc) was made from; MODE curious (default) or fair.
// Also NATIVE=1: build/native_run (core_cpc.c built natively) the same way. GAME_BUILD_OUT - (a disc that boots, which cpca
// can't start from): cpc.wasm against build/native_run alone. OUT=dir keeps the records there (default a
// temporary folder, removed after).
import { execFile } from "node:child_process";
import { promisify } from "node:util";
import { mkdtempSync, readFileSync, rmSync, mkdirSync } from "node:fs";
import { tmpdir } from "node:os";
import { createHash } from "node:crypto";

const here = new URL(".", import.meta.url).pathname;
const [minutes, out, disc, mode = "curious"] = process.argv.slice(2);
if (!disc) { console.error("usage: compare.mjs MINUTES GAME_BUILD_OUT DISC [curious|fair]"); process.exit(1); }
const ROMS = process.env.ROMS, T = process.env.OUT || mkdtempSync(`${tmpdir()}/cpc-compare-`);
const CPCA = out !== "-", REF = CPCA ? "cpca" : "native";
const dirs = { ...(CPCA ? { cpca: `${T}/cpca` } : {}), wasm: `${T}/wasm`, ...(process.env.NATIVE || !CPCA ? { native: `${T}/native` } : {}) };
for (const d of Object.values(dirs)) mkdirSync(d, { recursive: true });
const env = { ...process.env, NAME: "BITKICK", SKEW: "13", MODE: mode };
const t0 = Date.now();
const run = (cmd, args, e) => promisify(execFile)(cmd, args, { env: { ...env, ...e }, maxBuffer: 1 << 28 }).then((r) => r.stdout);
const jobs = [];
if (CPCA) jobs.push(
    // (cpca: its options as env; MAXS, the machine's seconds, ends it where the wasm's frames do: 50 a second)
    run(`${here}build/cpca`, [out.replace(/\/?$/, "/")], { AGENT: "100000000", AOUT: dirs.cpca, MAXS: String(minutes * 60), DISK: disc, PILOTS: "1", ALOG: "0",
        ...(mode === "fair" ? { FAIR: "1" } : { CURIOUS: "1" }) }));
jobs.push(
    run("node", [`${here}../run_core.mjs`, String(minutes)], { CPC: "1", ROMS, DISC: disc, TRACE: dirs.wasm }).then((s) => { dirs.wasmJournal = s.match(/journal sha256 (\w+)/)[1]; }));
if (dirs.native) jobs.push(run(`${here}build/native_run`, [ROMS, disc, String(minutes * 3000), dirs.native]).then((s) => { dirs.nativeJournal = s.match(/journal sha256 (\w+)/)[1]; }));
await Promise.all(jobs);
const sha = (f) => createHash("sha256").update(readFileSync(f)).digest("hex");
let bad = 0;
for (const f of ["events.txt", "snaps.bin", "screens.txt"]) {
    const ref = sha(`${dirs[REF]}/${f}`), n = readFileSync(`${dirs[REF]}/${f}`).length;
    for (const k of Object.keys(dirs).filter((k) => k !== REF && !k.endsWith("Journal"))) {
        const h = sha(`${dirs[k]}/${f}`), same = h === ref; if (!same) bad++;
        console.log(`${f.padEnd(12)} ${k.padEnd(6)} ${same ? "identical to" : "DIFFERS from"} ${REF}'s (${n} bytes, sha256 ${ref.slice(0, 16)}...)`);
    }
}
const ev = readFileSync(`${dirs[REF]}/events.txt`, "utf8"), M = (ev.match(/^M /gm) || []).length, K = (ev.match(/^K/gm) || []).length;
console.log(`${minutes} game minutes (${mode}): ${M} main loop iterations, ${K} key reads, ${(ev.match(/^# /gm) || []).length} player notes; wasm journal ${dirs.wasmJournal}${dirs.nativeJournal ? `, native ${dirs.nativeJournal}` : ""}; ${((Date.now() - t0) / 1000).toFixed(0)} s`);
if (!process.env.OUT) rmSync(T, { recursive: true });
console.log(bad ? `${bad} differ` : "all identical");
process.exit(bad ? 1 : 0);
