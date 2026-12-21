// Solid Elite for the Amstrad CPC 6128 on the page: a CPC 6128 (floooh's chips, wasm/cpc_core.c in this fork's chips,
// scripts/fetch-chips.sh) with the player beside it, one WebAssembly file, web/cpc/cpc.wasm (build.sh). It exports what
// web/core.js asks of core.wasm (core_start, core_frame, core_rgba, the wasm_* of web/player_wasm.c), and boots with
// core_cpc_boot.
//
// The player plays the game as the port's own harness has it play (emu/cpce.c built as cpca, in the game's repository), so
// that a career here is cpca's, byte for byte (compare.mjs):
//   - its view: low RAM (to &1F1E, the BBC's own there), UP and NA% from fixed RAM where the view has them (elite_ver_cpc.h,
//     generated from the build: web/cpc/gen-ev.mjs), taken each 20 ms of the machine's time, at the tick it falls on;
//   - its keys: at the port's key reads (the hooks: RDK fills the BBC's key logger, DKS5 answers one key) the keys the
//     player holds are what the game reads, queued as cpca queues them (KEYQ_DELAY frames on; a tap's frames count only
//     while the game reads the keyboard); its stick: the JOPOS bytes at the port's joystick reads (JOY0, JOY1);
//   - two more hooks as cpca has them (NOISE: the sound priorities SOPR cleared; LL5: &79 cleared).
// The disc: the game's own (solid-elite-cpc.dsk) is booted as cpca's BOOT=1 boots it: from power on, run"elite typed, the
// hooks and the player's frames on once the loader enters the game. A build's RAM image (BANK0.BIN to BANK7.BIN, gen-ev.mjs
// --disc) is loaded as cpca loads the build, and the game started at its entry with the hooks on.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdarg.h>
#include "chips/chips_common.h"
#include "chips/z80.h"
#include "chips/ay38910.h"
#include "chips/i8255.h"
#include "chips/mc6845.h"
#include "chips/am40010.h"
#include "chips/upd765.h"
#include "chips/kbd.h"
#include "chips/clk.h"
#include "chips/mem.h"
#include "chips/fdd.h"
#include "chips/fdd_cpc.h"
#include "systems/cpc.h"
#include "wasm/cpc_core.h"
#include "player.h"
#include "keyq.h"
#include "elite_ver.h"
#include "elite_ver_cpc.h"

#if defined(__wasm__)
#define EXPORT(name) __attribute__((export_name(name)))
#define IMPORT(name) __attribute__((import_module("env"), import_name(name)))
#else
#define EXPORT(name)
#define IMPORT(name)
#endif
IMPORT("log") void js_log(int level, const char *line, int len);
IMPORT("note") void js_note(const char *json, int len);
// (compare.mjs, native_run: the harness's own record, as cpca writes it: 0 a line of events.txt, 1 a main loop's
// snapshot (snaps.bin), 2 a line of screens.txt; only once core_trace(1))
IMPORT("trace") void js_trace(int kind, const void *data, int len);

static cpc_t *C;
static int s_trace, s_image, s_hooks;
#define RAM0 (C->ram[0])

// ---- fixed RAM, as the harness reads it: &0000-&3FFF bank 0, &8000-&BFFF bank 2
static uint8_t zrd(uint16_t a) { return a < 0x4000 ? C->ram[0][a] : a >= 0x8000 && a < 0xC000 ? C->ram[2][a - 0x8000] : 0; }
static void zwr(uint16_t a, uint8_t v) { if (a < 0x4000) C->ram[0][a] = v; else if (a >= 0x8000 && a < 0xC000) C->ram[2][a - 0x8000] = v; }
// the link segment whose code is at a in the configuration in force (a stock 6128: segments 0-2 are banks 4-6 at &4000 in
// C4-C6, segment 3 bank 7 at &C000 in C1 and C3), or -1
static int segat(uint16_t a) {
    int k = C->ga.ram_config & 7;
    if (a >= 0x4000 && a < 0x8000 && k >= 4 && k <= 6) return k - 4;
    if (a >= 0xC000 && (k == 1 || k == 3)) return 3;
    return -1;
}

static void trace_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void trace_line(const char *fmt, ...) {
    if (!s_trace) return;
    char b[600]; va_list ap; va_start(ap, fmt); int n = vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    js_trace(0, b, n < (int) sizeof b ? n : (int) sizeof b - 1);
}

// ---- the player and its view
static player_io_t aio;
static uint8_t aview[0x8000];
static uint8_t akey[256];
static int aval[4] = {0x8000, 0x8000, 0x8000, 0x8000};
static uint64_t anext, s_tk;
static int s_agent;
static const struct { uint16_t z, len, v; } VIEW[] = EV_CPC_VIEW;
static void make_view(void) {
    memcpy(aview, RAM0, 0x1F1E);
    for (size_t w = 1; w < sizeof VIEW / sizeof VIEW[0]; w++) for (int i = 0; i < VIEW[w].len; i++) aview[VIEW[w].v + i] = zrd(VIEW[w].z + i);
}

// the keys, as cpca queues them (emu/cpce.c): holds and taps land KEYQ_DELAY frames on, in order, taps one at a time, a tap's
// frames (down, then up) counted only when the game read the keyboard during them (or after 100 frames without a read)
#define CQN 64
#define CQM (CQN - 1)
static struct { uint32_t due; uint8_t kind, n, down, up, m, c[16]; } cq[CQN];
static struct { uint8_t code, down, up, m, code2; } ctap[CQN];
static uint8_t cqh, cqt, cth, ctt, chold[16], cnhold, cdown[16];
static int cphase = -1, cleft;
static long ardk, ardk_seen;
static int anopoll;
static uint32_t aqf;
static void a_key(int code, int down) { akey[code & 255] = (uint8_t) down; }
static void cq_reset(void) { cqh = cqt = cth = ctt = cnhold = 0; cphase = -1; memset(cdown, 0, sizeof cdown); }
static void cq_push(uint32_t frame, int kind, const uint8_t *c, int n, int down, int up) {
    uint32_t due = frame + KEYQ_DELAY;
    if (cqh != cqt && (int32_t) (cq[(cqt - 1) & CQM].due - due) > 0) due = cq[(cqt - 1) & CQM].due;
    if (((cqt + 1) & CQM) == cqh) return;
    cq[cqt].due = due; cq[cqt].kind = (uint8_t) kind; cq[cqt].n = (uint8_t) (n > 16 ? 16 : n); cq[cqt].down = (uint8_t) down; cq[cqt].up = (uint8_t) up; cq[cqt].m = 0;
    memcpy(cq[cqt].c, c, cq[cqt].n); cqt = (cqt + 1) & CQM;
}
static int cq_step(uint32_t frame, int counts) {
    int done = 0;
    while (cqh != cqt && (int32_t) (cq[cqh].due - frame) <= 0) {
        if (cq[cqh].kind == 0) { cnhold = cq[cqh].n; memcpy(chold, cq[cqh].c, cnhold); }
        else if (((ctt + 1) & CQM) != cth) { ctap[ctt].code = cq[cqh].c[0]; ctap[ctt].down = cq[cqh].down; ctap[ctt].up = cq[cqh].up; ctap[ctt].m = cq[cqh].m; ctap[ctt].code2 = cq[cqh].n > 1 ? cq[cqh].c[1] : 0xFF; ctt = (ctt + 1) & CQM; }
        cqh = (cqh + 1) & CQM;
    }
    uint8_t want[16] = {0};
    if (!(cth != ctt && ctap[cth].m)) for (int i = 0; i < cnhold; i++) want[(chold[i] & 127) >> 3] |= (uint8_t) (1u << (chold[i] & 7));
    if (cth != ctt) {
        if (cphase < 0) { cphase = 0; cleft = ctap[cth].down; counts = 0; }      // (the frame before it went down doesn't count)
        if (counts && --cleft <= 0) {
            if (cphase == 0) { cphase = 1; cleft = ctap[cth].up < 1 ? 1 : ctap[cth].up; }
            else { if (!ctap[cth].m) done++; cth = (cth + 1) & CQM; cphase = -1; }
        }
        if (cphase == 0) { want[(ctap[cth].code & 127) >> 3] |= (uint8_t) (1u << (ctap[cth].code & 7)); if (ctap[cth].code2 != 0xFF) want[(ctap[cth].code2 & 127) >> 3] |= (uint8_t) (1u << (ctap[cth].code2 & 7)); }
        else if (cphase < 0 && cth != ctt) { cphase = 0; cleft = ctap[cth].down; want[(ctap[cth].code & 127) >> 3] |= (uint8_t) (1u << (ctap[cth].code & 7)); if (ctap[cth].code2 != 0xFF) want[(ctap[cth].code2 & 127) >> 3] |= (uint8_t) (1u << (ctap[cth].code2 & 7)); }
    }
    for (int c = 0; c < 128; c++) { int w = (want[c >> 3] >> (c & 7)) & 1; if (w != ((cdown[c >> 3] >> (c & 7)) & 1)) { a_key(c, w); cdown[c >> 3] ^= (uint8_t) (1u << (c & 7)); } }
    return done;
}
static void a_hold(void *c, const uint8_t *k, int n) { (void) c; cq_push(aqf, 0, k, n, 0, 0); }
static void a_tap(void *c, uint8_t k, int d, int u) { (void) c; cq_push(aqf, 1, &k, 1, d, u); }
static void a_an(void *c, int ch, uint16_t v) { (void) c; if (ch < 4) aval[ch] = v; }
static void a_log(void *c, int l, const char *s) { (void) c; js_log(l, s, (int) strlen(s)); }
static void a_note(void *c, const char *s) { (void) c; trace_line("# %s\n", s); js_note(s, (int) strlen(s)); }

// ---- the hooks (cpca's agent mode)
static uint8_t IKNS[64];
static uint8_t hookfix[65536];
static uint8_t hookseg[4][65536];
enum { H_NONE, H_RDK, H_DKS5, H_NOISE, H_LL5, H_MLOOP, H_JOY0, H_JOY1 };
static int iter;
static void fillkl(const int *keys, int n) {
    for (int i = 1; i <= 17; i++) RAM0[EV_CPC_JSTY + i] = 0;
    int k2[32], m = 0;
    for (int i = 0; i < n; i++) { int k = keys[i]; if (k < 16 || k >= 128) continue; int d = 0; for (int j = 0; j < m; j++) if (k2[j] == k) d = 1; if (!d && m < 32) k2[m++] = k; }
    for (int i = 0; i < m; i++) for (int j = i + 1; j < m; j++) if (k2[j] < k2[i]) { int t = k2[i]; k2[i] = k2[j]; k2[j] = t; }
    int x = 0;
    for (int i = 0; i < m; i++) {
        int k = k2[i]; RAM0[EV_CPC_KL] = (uint8_t) k;
        for (;;) { int ik = IKNS[x & 63]; if (k < ik) break; if (k == ik) { RAM0[EV_CPC_KY17 + x]--; x++; break; } x++; }
    }
    RAM0[EV_CPC_KY19] &= RAM0[EV_CPC_KY6] ^ 0xFF;
    C->cpu.c = RAM0[EV_CPC_KL];
}
// (SHA-1, for the harness's screens.txt only)
static void sha1(const uint8_t *d, size_t n, uint8_t out[20]) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    uint64_t bits = (uint64_t) n * 8; size_t total = ((n + 8) / 64 + 1) * 64;
    for (size_t off = 0; off < total; off += 64) {
        uint8_t b[64]; uint32_t w[80];
        for (int i = 0; i < 64; i++) { size_t p = off + i; b[i] = p < n ? d[p] : p == n ? 0x80 : p >= total - 8 ? (uint8_t) (bits >> (8 * (total - 1 - p))) : 0; }
        for (int i = 0; i < 16; i++) w[i] = (uint32_t) b[4 * i] << 24 | b[4 * i + 1] << 16 | b[4 * i + 2] << 8 | b[4 * i + 3];
        for (int i = 16; i < 80; i++) { uint32_t t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; w[i] = t << 1 | t >> 31; }
        uint32_t a = h[0], bb = h[1], c = h[2], dd = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) f = (bb & c) | (~bb & dd), k = 0x5A827999; else if (i < 40) f = bb ^ c ^ dd, k = 0x6ED9EBA1;
            else if (i < 60) f = (bb & c) | (bb & dd) | (c & dd), k = 0x8F1BBCDC; else f = bb ^ c ^ dd, k = 0xCA62C1D6;
            uint32_t t = (a << 5 | a >> 27) + f + e + k + w[i]; e = dd; dd = c; c = bb << 30 | bb >> 2; bb = a; a = t;
        }
        h[0] += a; h[1] += bb; h[2] += c; h[3] += dd; h[4] += e;
    }
    for (int i = 0; i < 20; i++) out[i] = (uint8_t) (h[i / 4] >> (24 - 8 * (i % 4)));
}
static const struct { uint16_t b, len, z; } REGIONS[] = EV_CPC_REGIONS;
static void mloop(void) {
    trace_line("M %d\n", iter);
    if (s_trace) {
        static uint8_t snap[0x2000]; int o = 0;
        for (size_t r = 0; r < sizeof REGIONS / sizeof REGIONS[0]; r++) for (int i = 0; i < REGIONS[r].len && o < (int) sizeof snap; i++) {
            uint8_t v = zrd(REGIONS[r].z + i); uint16_t ba = REGIONS[r].b + i;
            if (ba == 0x36 || ba == 0x37) { unsigned p16 = zrd(0x36) | zrd(0x37) << 8; if (p16 >= EV_CPC_XX21 && p16 < EV_CPC_XX21 + 0x1800) { p16 = p16 - EV_CPC_XX21 + 0x8000; v = ba == 0x36 ? p16 & 255 : p16 >> 8; } }
            snap[o++] = v;
        }
        js_trace(1, snap, o);
        static uint8_t t1[0x4000], t3[0x4000]; uint8_t dg[20]; char o0[17], o1[17];
        for (int y = 0; y < 248; y++) for (int c = 0; c < 64; c++) { t1[(y >> 3) * 512 + c * 8 + (y & 7)] = C->ram[1][(y & 7) * 0x800 + (y >> 3) * 64 + c]; t3[(y >> 3) * 512 + c * 8 + (y & 7)] = C->ram[3][(y & 7) * 0x800 + (y >> 3) * 64 + c]; }
        sha1(t1, 0x3000, dg); for (int i = 0; i < 8; i++) sprintf(o0 + 2 * i, "%02x", dg[i]);
        sha1(t3, 0x3E00, dg); for (int i = 0; i < 8; i++) sprintf(o1 + 2 * i, "%02x", dg[i]);
        if (zrd(EV_CPC_GSTASH) & 0x80) strcpy(o0, "stashed");
        char ln[64]; int n = snprintf(ln, sizeof ln, "%d %s %s\n", iter, o0, o1); js_trace(2, ln, n);
    }
    iter++;
}
static void hook(int id) {
    z80_t *z = &C->cpu;
    switch (id) {
    case H_RDK: {
        int ks[64], n = 0;
        for (int i = 0; i < 128; i++) if (akey[i] && n < 60) ks[n++] = i;
        ardk++;
        if (s_trace) { char b[400]; int p = snprintf(b, sizeof b, "K"); for (int i = 0; i < n; i++) p += snprintf(b + p, sizeof b - p, " %x", ks[i]); b[p++] = '\n'; js_trace(0, b, p); }
        fillkl(ks, n);
        break; }
    case H_DKS5: { int k = z->a, d = akey[k & 127]; trace_line("D %x %d\n", k, d ? 1 : 0); z->c = (uint8_t) (d ? (k | 0x80) : k); break; }
    case H_NOISE: for (int i = 0; i < 3; i++) zwr(EV_CPC_SOPR + i, 0); break;
    case H_LL5: zwr(121, 0); break;
    case H_JOY0: case H_JOY1: { int ch = id == H_JOY1, v = (aval[ch] >> 8) & 255; trace_line("J %d %x\n", ch, v); RAM0[EV_CPC_JOPOS + ch] = (uint8_t) v; break; }
    case H_MLOOP: mloop(); break;
    }
}
static void hooks_init(void) {
    memset(hookfix, 0, sizeof hookfix); memset(hookseg, 0, sizeof hookseg);
#define HK(n, id) { int a = EV_CPC_##n, s = EV_CPC_##n##_SEG; if (s >= 0 && s < 4) hookseg[s][a] = id; else hookfix[a] = id; }
    HK(RDK, H_RDK) HK(DKS5, H_DKS5) HK(NOISE, H_NOISE) HK(LL5, H_LL5) HK(MLOOP, H_MLOOP) HK(JOY0, H_JOY0) HK(JOY1, H_JOY1)
#undef HK
    for (int i = 0; i < 64; i++) IKNS[i] = zrd(EV_CPC_IKNS + i);
}

// ---- every tick: the player's frame when it's due, then the hook at an opcode fetch (cpca's dbg())
static uint64_t lastpins;
// (a disc that boots, as cpca's BOOT=1 boots it: from power on, BOOTKEYS typed a key every 100 ms from 3 s, each held
// 50 ms; nothing else until the loader enters the game, an opcode fetch at ENTRY in RAM configuration C0. Then the hooks
// on, and the player's frames from there: the ones due since power on (from tick 80,000 x skew), one a tick, then every
// 80,000 ticks, as cpca's catch up)
static int s_booting;
static const char *s_bootkeys = "run\"elite\r";
static uint64_t s_entered;
static void bootstep(uint64_t pins) {
    if (s_tk >= 12000000ull && (s_tk - 12000000ull) % 200000ull == 0) {
        uint64_t i = (s_tk - 12000000ull) / 200000ull;
        if (i / 2 < strlen(s_bootkeys)) cpc_core_key((unsigned char) s_bootkeys[i / 2], !(i & 1));
    }
    const uint64_t want = Z80_M1 | Z80_MREQ | Z80_RD;
    if ((pins & want) == want && Z80_GET_ADDR(pins) == EV_CPC_ENTRY && C->ga.ram_config == 0) {
        s_booting = 0; s_entered = s_tk;
        hooks_init(); s_hooks = 1;
    }
}
static void tick(void *ud, uint64_t pins) {
    (void) ud;
    s_tk++;
    if (s_booting) { bootstep(pins); return; }
    if (s_agent && s_tk >= anext) {
        anext += 80000;
        make_view();
        aio.ram = aview; player_frame();
        { int polled = ardk != ardk_seen; ardk_seen = ardk; anopoll = polled ? 0 : anopoll + 1;
          aio.taps_done += (uint32_t) cq_step(aqf, polled || anopoll >= 100); }
        aqf++; aio.frame++;
    }
    const uint64_t want = Z80_M1 | Z80_MREQ | Z80_RD;
    if (s_hooks && (pins & want) == want && (lastpins & want) != want) {
        uint16_t pc = Z80_GET_ADDR(pins);
        int sg = segat(pc), id = sg >= 0 ? hookseg[sg][pc] : hookfix[pc];
        if (id) hook(id);
    }
    lastpins = pins;
}

// ---- the disc: an AMSDOS data disc's files (the image's BANKn.BIN), from a CPCEMU .dsk (standard or extended)
static const uint8_t *s_dsk; static uint32_t s_dsk_n;
static const uint8_t *dsk_sector(int track, int id) {
    const uint8_t *d = s_dsk;
    if (s_dsk_n < 256) return 0;
    int ext = !memcmp(d, "EXTENDED", 8), ntr = d[0x30], sides = d[0x31];
    uint32_t off = 256;
    for (int t = 0; t < ntr * sides; t++) {
        uint32_t tsize = ext ? d[0x34 + t] * 256u : (uint32_t) (d[0x32] | d[0x33] << 8);
        if (!tsize) continue;
        if (off + 256 > s_dsk_n) return 0;
        const uint8_t *ti = d + off;
        if (t == track * sides && !memcmp(ti, "Track-Info", 10)) {
            int ns = ti[0x15]; uint32_t so = off + 256;
            for (int s = 0; s < ns; s++) {
                const uint8_t *si = ti + 0x18 + 8 * s;
                uint32_t sz = ext ? (uint32_t) (si[6] | si[7] << 8) : 128u << ti[0x14];
                if (si[2] == id && si[3] == 2 && so + 512 <= s_dsk_n) return d + so;
                so += sz;
            }
            return 0;
        }
        off += tsize;
    }
    return 0;
}
// AMSDOS's data format: 9 sectors a track (&C1-&C9), 1 KB blocks from track 0, the directory in blocks 0 and 1
static const uint8_t *dsk_block_sector(int block, int half) { int ls = block * 2 + half; return dsk_sector(ls / 9, 0xC1 + ls % 9); }
// a file's contents (after its 128-byte AMSDOS header) into out (up to max); its header's entry in *exec; -1 if absent
static int dsk_file(const char *name, const char *ext, uint8_t *out, int max, int *exec) {
    static uint8_t buf[0x10000 + 1024];
    char want[12]; int got = 0, found = 0;
    snprintf(want, sizeof want, "%-8.8s%-3.3s", name, ext);
    for (int i = 0; i < 11; i++) want[i] = (char) toupper((unsigned char) want[i]);
    for (int e = 0; e < 64; e++) {
        const uint8_t *sec = dsk_block_sector(e / 32, (e % 32) / 16);
        if (!sec) return -1;
        const uint8_t *de = sec + (e % 16) * 32;
        if (de[0] != 0) continue;
        int ok = 1;
        for (int i = 0; i < 11; i++) if ((de[1 + i] & 0x7F) != (uint8_t) want[i]) ok = 0;
        if (!ok) continue;
        found = 1;
        for (int b = 0; b < 16 && de[16 + b]; b++) for (int h = 0; h < 2; h++) {
            const uint8_t *s = dsk_block_sector(de[16 + b], h);
            int at = de[12] * 16384 + (b * 2 + h) * 512;
            if (!s || at + 512 > (int) sizeof buf) return -1;
            memcpy(buf + at, s, 512);
            if (at + 512 > got) got = at + 512;
        }
    }
    if (!found || got < 128) return -1;
    int len = buf[64] | buf[65] << 8 | buf[66] << 16;      // (the header's 24-bit length)
    if (exec) *exec = buf[26] | buf[27] << 8;
    if (len > got - 128) len = got - 128;
    if (len > max) len = max;
    memcpy(out, buf + 128, (size_t) len);
    return len;
}

// ---- the page's calls (web/core.js)
static int16_t s_audio[640];
static uint32_t *s_rgba;
EXPORT("core_alloc") void *core_alloc(uint32_t n) { return calloc(1, n); }
// roms: 3 pointers to 16 KB each: the 6128's OS, BASIC 1.1 and AMSDOS; image: a .dsk (kept). Returns 1
EXPORT("core_cpc_boot") int core_cpc_boot(const uint8_t **roms, const uint8_t *image, uint32_t size) {
    cpc_core_init(roms[0], roms[1], roms[2], 31250);
    C = cpc_core_sys();
    cpc_core_on_tick(tick, 0);
    s_dsk = image; s_dsk_n = size;
    static uint8_t bank[0x4000];
    int entry = -1;
    s_image = 1;
    for (int b = 0; b < 8 && s_image; b++) {
        char nm[8]; snprintf(nm, sizeof nm, "BANK%d", b);
        int ex = 0;
        if (dsk_file(nm, "BIN", bank, 0x4000, &ex) != 0x4000) s_image = 0;
        else { memcpy(C->ram[b], bank, 0x4000); if (b == 0) entry = ex; }
    }
    if (!cpc_core_insert_disc(image, size)) return 0;
    if (s_image) {
        // (as cpca starts the build: ROMs off, RAM configuration C0, the Z80 at the entry)
        C->ga.regs.config = AM40010_CONFIG_LROMEN | AM40010_CONFIG_HROMEN | 1;
        C->ga.ram_config = 0;
        C->ga.bankswitch_cb(C->ga.ram_config, C->ga.regs.config, C->ga.rom_select, C->ga.user_data);
        C->pins = z80_prefetch(&C->cpu, (uint16_t) entry);
        hooks_init(); s_hooks = 1;
    } else s_booting = 1;      // (from power on: core_start, then the frames)
    s_tk = 0;
    return 1;
}
EXPORT("core_trace") void core_trace(int on) { s_trace = on; }

extern int g_fair, g_curious, g_pilots;
static void player_start(int skew, int mode) {
    g_fair = mode == 1 ? 3 : 0;
    g_curious = mode == 2;
    g_pilots = 1;       // (every mode flies its own AI pilot models)
    cq_reset();
    memset(&aio, 0, sizeof aio);
    memcpy(aview, RAM0, 0x1F1E);
    aio.ram = aview; aio.hold = a_hold; aio.tap = a_tap; aio.analogue = a_an; aio.log = a_log; aio.note = a_note;
    aio.machine = EV_MODEL_MASTER_128;      // (cpca's: the CPC's game is the Master's Solid Elite)
    player_init(&aio);
    anext = s_tk + (uint64_t) skew * 80000;
    s_agent = 1;
}
// the player, skew frames from the machine's start (an image's entry, or power on for a disc that boots: core_start then
// returns 1 before the game is in, and the player waits for it as cpca's does). Returns 0 if the image isn't an Elite the
// player knows
EXPORT("core_start") int core_start(int skew, int mode) {
    player_start(skew, mode);
    return s_booting ? 1 : elite_detect(EV_MODEL_MASTER_128, aview);
}
// (the tick the game was entered at, from power on; 0 while booting or for an image)
EXPORT("core_cpc_entered") double core_cpc_entered(void) { return (double) s_entered; }
// one frame: 20 ms of the machine's time (the player's frame falls inside it, at its own tick)
EXPORT("core_frame") void core_frame(int draw) { (void) draw; cpc_core_frame(); }
// (the player presses keys through the hooks: a key from the page goes to the player's own key state, as the player's do)
EXPORT("core_key") void core_key(int code, int down) { a_key(code, down); }
EXPORT("core_analogue") void core_analogue(int channel, int value) { if (channel >= 0 && channel < 4) aval[channel] = value; }
// the picture: the CPC's display (768 x 272), each line twice, for a 768 x 544 canvas
EXPORT("core_width") int core_width(void) { return cpc_core_display_width(); }
EXPORT("core_height") int core_height(void) { return cpc_core_display_height() * 2; }
EXPORT("core_rgba") uint32_t *core_rgba(void) {
    int w = cpc_core_display_width(), h = cpc_core_display_height();
    if (!s_rgba) s_rgba = malloc((size_t) w * h * 2 * 4);
    const uint32_t *src = cpc_core_rgba();
    for (int y = 0; y < h; y++) { memcpy(s_rgba + (2 * y) * w, src + y * w, (size_t) w * 4); memcpy(s_rgba + (2 * y + 1) * w, src + y * w, (size_t) w * 4); }
    return s_rgba;
}
// a frame of the sound chip at 31,250 Hz: 625 samples (the chip's own come in blocks of 128: the rest kept for the next)
EXPORT("core_audio") int16_t *core_audio(void) {
    static float keep[2048]; static int nk;
    const float *a = cpc_core_audio(); int n = cpc_core_audio_take();
    if (nk + n > 2048) nk = 0;
    memcpy(keep + nk, a, (size_t) n * sizeof(float)); nk += n;
    for (int i = 0; i < 625; i++) { float v = i < nk ? keep[i] : 0; if (v > 1) v = 1; if (v < -1) v = -1; s_audio[i] = (int16_t) (v * 16000); }
    int used = nk < 625 ? nk : 625; memmove(keep, keep + used, (size_t) (nk - used) * sizeof(float)); nk -= used;
    return s_audio;
}
// the machine's RAM bank n (0-7), and its view for the player
EXPORT("core_cpc_ram") uint8_t *core_cpc_ram(int bank) { return cpc_core_ram(bank); }

// ---- what web/player_wasm.c exports for core.wasm, for this player
EXPORT("wasm_ram") uint8_t *wasm_ram(void) { return aview; }
EXPORT("wasm_name") char *wasm_name(void) { extern char g_name[8]; return g_name; }
EXPORT("wasm_load") char *wasm_load(void) { extern char g_load_name[8]; return g_load_name; }
EXPORT("wasm_action") int wasm_action(void) { extern int g_phase; extern int pilot_dock_final(void); return pilot_dock_final() ? 2 : g_phase == 1 ? 1 : 0; }
extern float g_wsp_last_f[], g_dock_last_f[]; extern uint32_t g_wsp_last_frame, g_dock_last_frame; extern int g_wsp_last_net;
EXPORT("wasm_fight_senses") float *wasm_fight_senses(void) { return g_wsp_last_f; }
EXPORT("wasm_fight_when") uint32_t wasm_fight_when(void) { return g_wsp_last_frame; }
EXPORT("wasm_fight_net") int wasm_fight_net(void) { return g_wsp_last_net; }
EXPORT("wasm_dock_senses") float *wasm_dock_senses(void) { return g_dock_last_f; }
EXPORT("wasm_dock_when") uint32_t wasm_dock_when(void) { return g_dock_last_frame; }
#include "state.h"
EXPORT("wasm_tally") double wasm_tally(void) { return tally(); }
EXPORT("wasm_cash") int32_t wasm_cash(void) { return cash(); }
EXPORT("wasm_frame_no") uint32_t wasm_frame_no(void) { return aio.frame; }
EXPORT("wasm_tp") uint32_t wasm_tp(void) { return A_TP; }
