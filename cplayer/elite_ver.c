// The Elite versions the player knows (elite_ver.h, docs/DUAL.md): their addresses, from Mark Moxon's
// assembled sources (the Master's: elite-source-code-bbc-master, flicker-free branch; the disc
// version's: elite-source-code-bbc-micro-disc, flicker-free branch, its docked and flight code agreeing
// on every address here; Solid Elite's: its own assembled listing), and how each is recognised in RAM.
#include <string.h>
#include "elite_ver.h"

elite_ver_t g_ev;

static const elite_ver_t MASTER = {
    .id = EV_MASTER, .name = "BBC Master Elite (flicker-free SNG47)",
    .A_ALTIT = 0x1221, .A_ASH = 0x00D6, .A_AVL = 0x1269, .A_BOMB = 0x125E, .A_BST = 0x125D, .A_CABTMP = 0x0E74,
    .A_CASH = 0x123D, .A_COMC = 0x2C40, .A_CRGO = 0x124A, .A_DAMP = 0x2C56, .A_DELTA = 0x0075, .A_DKCMP = 0x1260,
    .A_ECM = 0x125C, .A_ECMA = 0x0046, .A_ENERGY = 0x00D7, .A_ENGY = 0x125F, .A_ESCP = 0x1262, .A_FIST = 0x1268,
    .A_FRIN = 0x0E41, .A_FSH = 0x00D5, .A_GCNT = 0x1243, .A_GHYP = 0x1261, .A_GNTMP = 0x0E79, .A_JSTX = 0x00C1,
    .A_JSTY = 0x00C2, .A_JUNK = 0x0E70, .A_K_PC = 0x0400, .A_LASCT = 0x0E78, .A_LASER = 0x1244, .A_LASX = 0x121E,
    .A_MANY = 0x0E4E, .A_MCNT = 0x0084, .A_MJ = 0x0E73, .A_MSAR = 0x0E76, .A_MSTG = 0x005B, .A_NA_PC = 0x3468,
    .A_NAME = 0x122C, .A_NOMSL = 0x1267, .A_PATG = 0x2C58, .A_QQ0 = 0x1235, .A_QQ1 = 0x1236, .A_QQ10 = 0x00E2,
    .A_QQ11 = 0x0081, .A_QQ12 = 0x0087, .A_QQ14 = 0x1241, .A_QQ20 = 0x124B, .A_QQ22 = 0x0044, .A_QQ24 = 0x1292,
    .A_QQ25 = 0x1293, .A_QQ26 = 0x127A, .A_QQ28 = 0x1294, .A_QQ29 = 0x1295, .A_QQ8 = 0x00DF, .A_QQ9 = 0x00E1,
    .A_SSPR = 0x0E50, .A_SVC = 0x127D, .A_TALLY = 0x127B, .A_TALLYL = 0x1266, .A_TP = 0x1234, .A_VIEW = 0x0E77,
    .A_de = 0x0E7D, .A_distaway = 0x1229, .A_tek = 0x1297,
    .A_JSTK = 0x2C5C, .A_JSTE = 0x2C5B, .A_JSTGY = 0x2C5A, .A_DJD = 0x2C57, .A_ECMP = 0x0E72, .A_BETA = 0x0042,
    .A_XC = 0x0010, .A_YC = 0x0012, .A_RAND = 0x0002, .A_TYPE = 0x0085,
    .ni = 37, .save_cmp = 73, .title_type = {0, 0}, .kills_by_type = 1, .joy_fire_key = 1,
};

// Eben Upton's Solid Elite (github.com/ebenupton/solid-elite-bbc-master, its final layout: the game emitted in low, hot
// and cold passes): the Master's game logic, iteration for iteration, laid out over main RAM, sideways RAM banks 4 and 7
// and HAZEL for a filled renderer. Its workspace WP is the Master's moved down (each byte keeps its place in its page); the
// configuration from COMC is UP's workspace after the low pass, NA% is in the hot pass's main RAM; zero page and K% are
// where they were.
// Solid Elite for the 6502 Second Processor (github.com/ebenupton/solid-elite-6502-second-processor): the whole game on
// the parasite, a 65C02 with a flat 64K, which is what the player is given as its RAM (&0000-&7FFF); the host only draws.
// WP, K%, UP (COMC on) and NA% are the parasite's own. The frame layer's borrowed zero page is put back by the machine
// (web/core_wasm.c and web/tube/tube.c keep the game's copy, f_zsv, in the view it gives the player), so not held here.
// Both tables, and how each game is recognised and its frame layer seen, are generated from the pinned build's symbols
// and binaries (web/tools/gen-solid.mjs): run it again whenever a game is re-pinned.
#include "elite_ver_solid.h"
#include "elite_ver_tube.h"
static const elite_ver_t SOLID = EV_SOLID_INIT;
static const elite_ver_t TUBE = EV_TUBE_INIT;

// (the disc version keeps its workspace in zero page, page 3 and K% at &0900; it loads its docked code
// (T.CODE) and flight code (D.CODE) over each other at &11E3, and none of these addresses is in them)
static const elite_ver_t DISC = {
    .id = EV_BBC_DISC, .name = "BBC Micro disc Elite (flicker-free)",
    .A_ALTIT = 0x0FD1, .A_ASH = 0x03A6, .A_AVL = 0x038D, .A_BOMB = 0x0382, .A_BST = 0x0381, .A_CABTMP = 0x0342,
    .A_CASH = 0x0361, .A_COMC = 0x03C3, .A_CRGO = 0x036E, .A_DAMP = 0x03C5, .A_DELTA = 0x007D, .A_DKCMP = 0x0384,
    .A_ECM = 0x0380, .A_ECMA = 0x0030, .A_ENERGY = 0x03A7, .A_ENGY = 0x0383, .A_ESCP = 0x0386, .A_FIST = 0x038C,
    .A_FRIN = 0x0311, .A_FSH = 0x03A5, .A_GCNT = 0x0367, .A_GHYP = 0x0385, .A_GNTMP = 0x0347, .A_JSTX = 0x034C,
    .A_JSTY = 0x034D, .A_JUNK = 0x033E, .A_K_PC = 0x0900, .A_LASCT = 0x0346, .A_LASER = 0x0368, .A_LASX = 0x0FCE,
    .A_MANY = 0x031E, .A_MCNT = 0x008A, .A_MJ = 0x0341, .A_MSAR = 0x0344, .A_MSTG = 0x0045, .A_NA_PC = 0x1181,
    .A_NAME = 0x0350, .A_NOMSL = 0x038B, .A_PATG = 0x03C7, .A_QQ0 = 0x0359, .A_QQ1 = 0x035A, .A_QQ10 = 0x03C0,
    .A_QQ11 = 0x0087, .A_QQ12 = 0x008E, .A_QQ14 = 0x0365, .A_QQ20 = 0x036F, .A_QQ22 = 0x002E, .A_QQ24 = 0x03AA,
    .A_QQ25 = 0x03AB, .A_QQ26 = 0x039E, .A_QQ28 = 0x03AC, .A_QQ29 = 0x0004, .A_QQ8 = 0x03BD, .A_QQ9 = 0x03BF,
    .A_SSPR = 0x0320, .A_SVC = 0x03A1, .A_TALLY = 0x039F, .A_TALLYL = 0, .A_TP = 0x0358, .A_VIEW = 0x0345,
    .A_de = 0x034B, .A_distaway = 0, .A_tek = 0x03AE,
    .A_JSTK = 0x03CB, .A_JSTE = 0x03CA, .A_JSTGY = 0x03C9, .A_DJD = 0x03C6, .A_ECMP = 0x0340, .A_BETA = 0x002A,
    .A_XC = 0x002C, .A_YC = 0x002D, .A_RAND = 0x0000, .A_TYPE = 0x008C,
    .ni = 37, .save_cmp = 73, .title_type = {11, 19}, .kills_by_type = 0, .joy_fire_key = 0,
};

// Solid Elite for the Acorn Electron (github.com/ebenupton/solid-elite-acorn-electron): BBC Micro disc Elite ported to
// an Electron with a Plus 3 and 64K of sideways RAM. Its table is generated from the build's symbols
// (web/electron/gen-ev.mjs), as the port keeps moving its state, some of it into sideways RAM: those variables the
// machine copies into the view it gives the player (web/electron/core_elk.c), at the addresses the table has.
#include "elite_ver_elk.h"
static const elite_ver_t ELK = EV_ELK_INIT;

// Solid Elite for the BBC Micro (github.com/ebenupton/solid-elite-bbc-micro): BBC Micro disc Elite on a Model B with
// 64K of sideways RAM, the Electron port's parent, laid out the same way; its table generated the same way
// (web/electron/gen-ev.mjs), its view made by web/modelb/modelb.c.
#include "elite_ver_mb.h"
static const elite_ver_t MB = EV_MB_INIT;
// Solid Elite for the Amstrad CPC 6128 (web/cpc): its addresses in the view web/cpc/core_cpc.c gives, generated from its
// build (web/cpc/gen-ev.mjs)
#include "elite_ver_cpc.h"
static const elite_ver_t CPC = EV_CPC_INIT;

// Recognising them: FNV-1a hashes of 256-byte stretches of code (and the disc version's text tokens)
// that nothing writes to, from Moxon's assembled binaries, checked on the machines
static uint32_t fnv(const uint8_t *p, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static int is_master(const uint8_t *ram)
{
    // BCODE (loaded at &1300) at &4000 and &5000
    return fnv(ram + 0x4000, 256) == 0x1A133E45u && fnv(ram + 0x5000, 256) == 0x9C47B9DDu;
}
static int is_solid(const uint8_t *ram)
{
    // BCODE's first page (its glue area: the stubs that page the banks) and the main loop's M%, in the hot pass's main
    // RAM (SNG47's &4000 is Solid Elite's screen)
    return fnv(ram + EV_SOLID_SIG1_AT, 256) == EV_SOLID_SIG1 && fnv(ram + EV_SOLID_SIG2_AT, 256) == EV_SOLID_SIG2;
}
static int is_tube(const uint8_t *ram)
{
    // the parasite's resident code (PCODE, loaded over the Tube): TT100 and MLOOP, the main loop's two parts
    return fnv(ram + EV_TUBE_SIG1_AT, 256) == EV_TUBE_SIG1 && fnv(ram + EV_TUBE_SIG2_AT, 256) == EV_TUBE_SIG2;
}
static int is_disc(const uint8_t *ram)
{
    // WORDS (the text tokens, at &0400), and whichever of the docked code (T.CODE at &11E3: &3000)
    // or the flight code (D.CODE at &11E3: &2000) is loaded
    return fnv(ram + 0x0400, 256) == 0x15E4FC6Du &&
           (fnv(ram + 0x3000, 256) == 0xFC80B4CAu || fnv(ram + 0x2000, 256) == 0x3000A91Cu);
}

static int is_elk(const uint8_t *ram)
{
    // the first 32 bytes of the docked or the flight program's main loop (TT100) in its home bank, as the view has them
    return fnv(ram + EV_ELK_SIG_D_AT, 32) == EV_ELK_SIG_D || fnv(ram + EV_ELK_SIG_F_AT, 32) == EV_ELK_SIG_F;
}

static int is_mb(const uint8_t *ram)
{
    // (as the Electron's: either program's TT100 in its home bank, in the view)
    return fnv(ram + EV_MB_SIG_D_AT, 32) == EV_MB_SIG_D || fnv(ram + EV_MB_SIG_F_AT, 32) == EV_MB_SIG_F;
}

static int is_cpc(const uint8_t *ram)
{
    // the port's code in low RAM, which the view has as the machine does
    return fnv(ram + EV_CPC_SIG_AT, 256) == EV_CPC_SIG;
}

int elite_detect(int model, const uint8_t *ram)
{
    if (g_ev.id != EV_NONE) return g_ev.id;
    if (!ram) return EV_NONE;
    if ((model == EV_MODEL_MASTER_128 || model == EV_MODEL_UNKNOWN) && is_master(ram)) g_ev = MASTER;
    else if ((model == EV_MODEL_MASTER_128 || model == EV_MODEL_UNKNOWN) && is_solid(ram)) g_ev = SOLID;
    else if ((model == EV_MODEL_MASTER_128 || model == EV_MODEL_UNKNOWN) && is_tube(ram)) g_ev = TUBE;
    else if ((model == EV_MODEL_MASTER_128 || model == EV_MODEL_UNKNOWN) && is_cpc(ram)) g_ev = CPC;
    else if (model == EV_MODEL_BBC_B && is_mb(ram)) g_ev = MB;
    else if ((model == EV_MODEL_BBC_B || model == EV_MODEL_UNKNOWN) && is_disc(ram)) g_ev = DISC;
    else if (model == EV_MODEL_ELECTRON && is_elk(ram)) g_ev = ELK;
    return g_ev.id;
}

int g_zp_held;
uint8_t g_zp_keep[50];
int g_view_latch = -1;
const uint8_t *g_ev_swram[4];
void elite_forget(void) { memset(&g_ev, 0, sizeof g_ev); g_zp_held = 0; g_view_latch = -1; }

void elite_zp_frame(const uint8_t *ram)
{
    static uint8_t view, since;
    if (g_ev.id != EV_SOLID && g_ev.id != EV_TUBE && g_ev.id != EV_CPC) { g_zp_held = 0; g_view_latch = -1; return; }
    // (the briefings, BRIEF, PAUSE and PAS1, draw their Constrictor as one of the renderer's frames, with QQ11 0
    // while it's recorded and drawn and the view put back after (its LL9B): caught then, the player saw no
    // briefing and waited for the status screen. So a 0 within 75 frames of a 13 or a 1, with the briefing's
    // Constrictor in slot 0 (FRIN 31), reads as that view. (The view is put back once a game loop: seen in about
    // one frame in ten. Without the Constrictor it caught other screens, and a reload looped 1,190 times)
    int q = ram[g_ev.A_QQ11];
    if ((q == 13 || q == 1) && ram[g_ev.A_FRIN] == 31) view = q, since = 0;
    else if (q == 0 && view && ram[g_ev.A_FRIN] == 31 && ++since <= 75) ;
    else view = 0;
    g_view_latch = q == 0 && view ? view : -1;
    if (g_ev.id == EV_TUBE) { g_zp_held = 0; return; }     // (the machine gives the game's zero page: TUBE above)
    // (the CPC's frame layer keeps its own scratch out of the game's zero page, &E4-&FC, but for nine words it keeps on the
    // Z80 stack (&06, &0F, &12, &14, &1E, &20, &22, &24, &26: none the player reads but XC and YC); its &F4 is dead, so no
    // bank tells: the view's zero page is taken as the game's)
    if (g_ev.id == EV_CPC) { g_zp_held = 0; return; }
    // (&F4 always matches ROMSEL: the frame layer is bank 6, the rasteriser bank 5 or &85 (ANDY over 5); the game is
    // bank 4, or 7 for its cold pass (the docked screens, the launch, hyperspace, the title). Bank 7 is also the beach
    // ball's meridian window, which the frame pages in to draw the planet (&10-&27 borrowed, and the frame's &D2-&E1)
    // and the game to set it up (&10-&28): only in a space view, where the cold pass is set-up code that changes none
    // of these the player waits on, so held there too. Bank 4 with GPRJ set is the frame running game code (T_GAME:
    // the ships' projection, the clouds). Bank 6 also prints text, with zero page intact: a frame's staleness.
    // The build's banks: EV_SOLID_HELD, elite_ver_solid.h)
    int bank = ram[0xF4];
    g_zp_held = EV_SOLID_HELD(bank, q) || (EV_SOLID_GPRJ && bank == EV_SOLID_BANK_GAME && ram[EV_SOLID_GPRJ]);
    if (!g_zp_held) { memcpy(g_zp_keep, ram + 0x06, 34), memcpy(g_zp_keep + 34, ram + 0xD2, 16); return; }
    // (F_FRAME, the frame layer's once-an-iteration render, keeps Elite's zero page as it starts, &06-&27 then
    // &D2-&E1: in f_zsv, in its bank (in older builds, pushed on the stack under its return addresses); seen by those
    // return addresses, at EV_SOLID_RET_AT. There the copy is Elite's, whatever the frame has done to the zero page
    // since. Without it, a quiet space view (the regeneration between witchspace fights: the game waits out each frame
    // in F_FRAME) froze our energy and shields for minutes, and the chain of mis-jumps broke after one wave every time)
    static const uint8_t ret[4] = EV_SOLID_RET;
    if (memcmp(ram + EV_SOLID_RET_AT, ret, 4)) return;
    const uint8_t *zsv = EV_SOLID_ZSV && g_ev_swram[EV_SOLID_ZSV_BANK - 4] ? g_ev_swram[EV_SOLID_ZSV_BANK - 4] + (EV_SOLID_ZSV - 0x8000) : NULL;
    if (EV_SOLID_ZSV ? !zsv : bank != 6) return;
    for (int i = 0; i < 50; i++)
        if (EV_SOLID_ZSV_KEPT >> i & 1) g_zp_keep[i] = zsv ? zsv[i] : ram[EV_SOLID_RET_AT - 1 - i];
}
void elite_assume_master(void) { g_ev = MASTER; }
