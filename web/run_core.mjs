// core.wasm headless: a career, to Elite or for MINUTES of game time.
//   ROMS=dir DISC=file.ssd [TUBEROM=6502Tube.rom] [SKEW=13] [MODE=fair] [DRAW=0] [SHOT=frame:file.rgba] node web/run_core.mjs MINUTES [journal.jsonl]
//   ELK=1 ROMS=dir DISC=solid-elite-acorn-electron.ssd ...: an Acorn Electron (ROMS: os.rom, basic.rom, DFS-1770-2.20.rom)
//   MB=1 ROMS=dir DISC=solid-elite-bbc-micro.ssd ...: a BBC Model B (ROMS: os12.rom, basic2.rom, dfs226.rom)
//   CPC=1 ROMS=dir DISC=solid-elite-cpc.dsk ...: an Amstrad CPC 6128, on web/cpc/cpc.wasm (ROMS: os6128.rom, basic6128.rom,
//   amsdos.rom); TRACE=dir: the CPC harness's record there (events.txt, snaps.bin, screens.txt: web/cpc/compare.mjs)
// DRAW=n draws every nth frame through the renderer (a test that drawing changes nothing). Prints the journal's hash.
import { createHash } from "node:crypto";
import { createWriteStream, openSync, readFileSync, writeFileSync, writeSync } from "node:fs";
import { Core } from "./core.js";

const here = new URL(".", import.meta.url).pathname;
const minutes = +(process.argv[2] || 10), jpath = process.argv[3];
const ROMS = process.env.ROMS, DRAW = +(process.env.DRAW || 0);
const ELK = !!process.env.ELK, MB = !!process.env.MB, CPC = !!process.env.CPC;
const names = ELK ? ["os", "basic", "DFS-1770-2.20"] : MB ? ["os12", "basic2", "dfs226"] : CPC ? ["os6128", "basic6128", "amsdos"] : ["mos", "dfs", "viewsht", "edit", "basic4", "adfs", "view", "terminal"];
const roms = names.map((n) => readFileSync(`${ROMS}/${n}.rom`));
const hash = createHash("sha256"), journal = jpath ? createWriteStream(jpath) : null;
let elite = 0, deaths = 0;
const stamp = () => (core.frameNo / 3000).toFixed(1).padStart(7);
const TRACE = process.env.TRACE && ["events.txt", "snaps.bin", "screens.txt"].map((n) => openSync(`${process.env.TRACE}/${n}`, "w"));
const core = await Core.create(readFileSync(process.env.WASM || here + (CPC ? "cpc/cpc.wasm" : "core.wasm")), roms, readFileSync(process.env.DISC), {
    cpc: CPC,                                                                   // (an Amstrad CPC 6128: Solid Elite for the CPC)
    trace: TRACE ? (k, b) => writeSync(TRACE[k], b) : null,
    tubeRom: process.env.TUBEROM ? readFileSync(process.env.TUBEROM) : null,     // (a 6502 Second Processor: Solid Elite's Tube disc)
    electron: ELK,                                                              // (an Acorn Electron: Solid Elite for the Electron)
    modelb: MB,                                                                 // (a BBC Model B: Solid Elite for the BBC Micro)
    log: (lv, line) => { if (lv === 0) { console.log(stamp(), line); if (/died|escape pod/.test(line)) deaths++; } },
    note: (json) => {
        const l = `{"frame": ${core.frameNo}, "e": ${json}}\n`;
        hash.update(l); if (journal) journal.write(l);
        try { const e = JSON.parse(json); if (e.event === "rank" && e.rank === "Elite") elite = core.frameNo; } catch {}
    },
});
if (process.env.NAME) core.name = process.env.NAME;
const MODE = { optimal: 0, fair: 1, curious: 2 }[process.env.MODE || "fair"] ?? +(process.env.MODE || 1);     // (MODE=optimal|fair|curious)
if (!core.start(+(process.env.SKEW ?? 13), MODE)) { console.error("no Elite the player knows"); process.exit(1); }
const [shotAt, shotFile] = (process.env.SHOT || "0:").split(":");
const end = minutes * 3000, t0 = Date.now();
let f = 0;
for (; f < end && !elite; f++) {
    const draw = (DRAW && f % DRAW === 0) || (+shotAt && (f === +shotAt - 1 || f === +shotAt));
    core.frame(draw);
    if (+shotAt && f === +shotAt) { const a = core.rgba(); writeFileSync(shotFile, Buffer.from(a.buffer, a.byteOffset, a.byteLength)); }
    if (f % 30000 === 29999) console.log(stamp(), `[${((f / 50) / ((Date.now() - t0) / 1000)).toFixed(1)}x real time]`);
}
journal && journal.end();
const secs = (Date.now() - t0) / 1000;
console.log(elite ? `ELITE after ${(elite / 180000).toFixed(2)} game hours` : `not Elite after ${(f / 180000).toFixed(2)} game hours`);
console.log(`deaths ${deaths}, ${f} frames in ${secs.toFixed(1)} s (${(f / 50 / secs).toFixed(1)}x real time), journal sha256 ${hash.digest("hex")}`);
