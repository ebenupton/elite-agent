// native_run: web/cpc/cpc.wasm's machine and player built natively (web/cpc/build.sh NATIVE=1), run as run_core.mjs runs
// the wasm: a career from power-on (or the image's start) for FRAMES frames.
//   native_run ROMDIR DISC FRAMES [OUTDIR]     (ROMDIR: os6128.rom basic6128.rom amsdos.rom)
// SKEW=13 MODE=curious|fair|optimal NAME=BITKICK. With OUTDIR, the harness's record there as cpca writes it (events.txt,
// snaps.bin, screens.txt) and the journal (journal.jsonl). Prints the journal's sha256 (as run_core.mjs: each note as
// {"frame": n, "e": json} and a newline).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <CommonCrypto/CommonDigest.h>

int core_cpc_boot(const uint8_t **roms, const uint8_t *image, uint32_t size);
int core_start(int skew, int mode);
void core_frame(int draw);
void core_trace(int on);
uint32_t wasm_frame_no(void);
char *wasm_name(void);

static FILE *fev, *fsn, *fsc, *fj;
static CC_SHA256_CTX hc;
void js_log(int level, const char *line, int len) { if (level == 0) printf("%7.1f %.*s\n", wasm_frame_no() / 3000.0, len, line); }
void js_note(const char *json, int len) {
    char b[4200]; int n = snprintf(b, sizeof b, "{\"frame\": %u, \"e\": %.*s}\n", wasm_frame_no(), len, json);
    if (n >= (int) sizeof b) n = sizeof b - 1;
    CC_SHA256_Update(&hc, b, (CC_LONG) n);
    if (fj) fwrite(b, 1, n, fj);
}
void js_trace(int kind, const void *d, int len) { FILE *f = kind == 0 ? fev : kind == 1 ? fsn : fsc; if (f) fwrite(d, 1, len, f); }

static uint8_t *slurp(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb"); if (!f) { fprintf(stderr, "no %s\n", p); exit(1); }
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(l); if (fread(b, 1, l, f) != (size_t) l) exit(1); fclose(f); *n = l; return b;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "native_run ROMDIR DISC FRAMES [OUTDIR]\n"); return 1; }
    char p[1024]; size_t n; const uint8_t *roms[3]; const char *names[3] = {"os6128", "basic6128", "amsdos"};
    for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s/%s.rom", argv[1], names[i]); roms[i] = slurp(p, &n); }
    uint8_t *disc = slurp(argv[2], &n);
    long frames = atol(argv[3]);
    if (argc > 4) {
        snprintf(p, sizeof p, "%s/events.txt", argv[4]); fev = fopen(p, "w");
        snprintf(p, sizeof p, "%s/snaps.bin", argv[4]); fsn = fopen(p, "wb");
        snprintf(p, sizeof p, "%s/screens.txt", argv[4]); fsc = fopen(p, "w");
        snprintf(p, sizeof p, "%s/journal.jsonl", argv[4]); fj = fopen(p, "w");
    }
    CC_SHA256_Init(&hc);
    if (!core_cpc_boot(roms, disc, (uint32_t) n)) { fprintf(stderr, "not a disc\n"); return 1; }
    core_trace(argc > 4);
    const char *m = getenv("MODE") ? getenv("MODE") : "curious";
    int mode = !strcmp(m, "optimal") ? 0 : !strcmp(m, "fair") ? 1 : 2;
    if (getenv("NAME")) { char *g = wasm_name(); memset(g, 0, 8); for (int i = 0; i < 7 && getenv("NAME")[i]; i++) g[i] = (char) toupper(getenv("NAME")[i]); }
    if (!core_start(getenv("SKEW") ? atoi(getenv("SKEW")) : 13, mode)) { fprintf(stderr, "no Elite the player knows\n"); return 1; }
    for (long f = 0; f < frames; f++) core_frame(0);
    unsigned char d[32]; CC_SHA256_Final(d, &hc);
    printf("%ld frames, journal sha256 ", frames); for (int i = 0; i < 32; i++) printf("%02x", d[i]); printf("\n");
    if (fev) { fclose(fev); fclose(fsn); fclose(fsc); fclose(fj); }
    return 0;
}
