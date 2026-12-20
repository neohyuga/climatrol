/* Multiply a won battle's EXP and meseta once, before the game pays them.
 *
 * BattleScreenLoop waits for vblank and then calls BattleScreen_CheckRoutine.
 * The frame hook runs at the end of that wait, so the next check sees the
 * new totals. The fighting routine's sixth step (event 6, loc_F270) pays EXP
 * when the timer at $FFFFCC94 is 0, or when decrementing it lands on 0
 * (the timer was 1). The next step (event 7, loc_F308) adds the meseta.
 * Both totals are scaled on the frame before event 6 pays, so the game's own
 * split, victory text, level-up, and per-character EXP cap stay in charge.
 *
 * Neifirst's special loss is event 5 (loc_F24E). Fleeing sets the routine
 * index to 2. Neither is this window, so neither is scaled.
 */
#include "cheats.h"
#include "m68k.h"

#include <stdio.h>

#define SCREEN_BATTLE 0x14u
#define ADDR_SCREEN   0xFFFFF600u
#define ADDR_INDEX    0xFFFFCC00u
#define ADDR_EVENT    0xFFFFDE58u
#define ADDR_TIMER    0xFFFFCC94u
#define ADDR_EXP      0xFFFFCB30u
#define ADDR_MST      0xFFFFCB34u
#define ADDR_MONEY    0xFFFFC620u
#define ADDR_PARTY_N  0xFFFFC600u
#define ADDR_PARTY_ID 0xFFFFC608u
#define ADDR_CHARS    0xFFFFC000u

#define EXP_CAP   0x98967Fu   /* 9,999,999, the character cap at loc_F27E */
#define MST_CAP   99999999u   /* AddToMoneyOwned's cap; the battle path skips it */

static int exp_mult = 1;
static int mst_mult = 1;
static int awarded;

static int mult_ok(int n) {
    return n == 1 || n == 2 || n == 3 || n == 4 || n == 8;
}

int psii_cheat_set_exp(int mult) {
    if (!mult_ok(mult)) return 0;
    exp_mult = mult;
    return 1;
}

int psii_cheat_set_mst(int mult) {
    if (!mult_ok(mult)) return 0;
    mst_mult = mult;
    return 1;
}

int psii_cheat_exp(void) { return exp_mult; }
int psii_cheat_mst(void) { return mst_mult; }

void psii_cheat_reset(void) { awarded = 0; }

/* How many party members loc_F27E will divide by. The word is a dbf count,
 * so the loop runs one more time than the stored number. */
static int living(void) {
    unsigned n = rd16(ADDR_PARTY_N);
    if (n > 7) n = 7;
    int live = 0;
    for (unsigned i = 0; i <= n; i++) {
        unsigned id = rd16(ADDR_PARTY_ID + i * 2);
        uint32_t off = ADDR_CHARS + id * 0x40u + 2;
        if (off < ADDR_CHARS) continue;
        if (rd16(off)) live++;
    }
    return live;
}

/* loc_F27E divides the pool with divu.w. A quotient above 65535 is not paid
 * out, so a scaled pool also stays inside that divide. */
static uint32_t scale_exp(uint32_t base, int mult) {
    uint64_t v = (uint64_t)base * (unsigned)mult;
    if (v > EXP_CAP) v = EXP_CAP;
    int live = living();
    if (live > 0) {
        uint64_t room = (uint64_t)live * 0x10000u - 1u;
        if (v > room) v = room;
    }
    return (uint32_t)v;
}

/* The game will add this with add.l and no cap. Keep money + gain <= MST_CAP
 * and never propose a gain that would wrap a 32-bit add. */
static uint32_t scale_mst(uint32_t base, int mult, uint32_t money) {
    if (money >= MST_CAP) return 0;
    uint64_t v = (uint64_t)base * (unsigned)mult;
    uint32_t room = MST_CAP - money;
    if (v > room) v = room;
    return (uint32_t)v;
}

static int award_window(void) {
    return rd8(ADDR_SCREEN) == SCREEN_BATTLE &&
           rd8(ADDR_INDEX) == 1 &&
           rd16(ADDR_EVENT) == 6;
}

void psii_cheat_apply(void) {
    if (!award_window()) {
        awarded = 0;
        return;
    }
    if (rd16(ADDR_TIMER) > 1 || awarded) return;
    awarded = 1;

    uint32_t exp = rd32(ADDR_EXP);
    uint32_t mst = rd32(ADDR_MST);
    fprintf(stderr, "battle reward base: exp %u meseta %u\n", exp, mst);

    if (exp_mult != 1) {
        uint32_t scaled = scale_exp(exp, exp_mult);
        if (scaled != exp) wr32(ADDR_EXP, scaled);
    }
    if (mst_mult != 1) {
        uint32_t scaled = scale_mst(mst, mst_mult, rd32(ADDR_MONEY));
        if (scaled != mst) wr32(ADDR_MST, scaled);
    }
}
