/* The battle-reward cheat, with the RAM set by hand.
 * A played battle is not required: psii_cheat_apply is the frame hook.
 */
#include "cheats.h"
#include "m68k.h"

#include <stdio.h>
#include <string.h>

uint8_t m68k_ram[0x10000];
const uint8_t *m68k_rom;
uint32_t m68k_rom_size;
uint32_t m68k_rom_fast;

uint8_t bus_rd8(uint32_t a) { (void)a; return 0; }
uint16_t bus_rd16(uint32_t a) { (void)a; return 0; }
void bus_wr8(uint32_t a, uint8_t v) { (void)a; (void)v; }
void bus_wr16(uint32_t a, uint16_t v) { (void)a; (void)v; }

static int fails;

static void expect(const char *name, unsigned got, unsigned want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %u want %u\n", name, got, want);
    fails++;
}

/* One living member, so the divu cap is 65535. */
static void party_one(void) {
    wr16(0xFFFFC600, 0);
    wr16(0xFFFFC608, 0);
    wr16(0xFFFFC002, 20);
}

static void window(unsigned timer, uint32_t exp, uint32_t mst, uint32_t money) {
    memset(m68k_ram, 0xA5, sizeof m68k_ram);
    m68k_ram[0xF600] = 0x14;
    m68k_ram[0xCC00] = 1;
    wr16(0xFFFFDE58, 6);
    wr16(0xFFFFCC94, timer);
    wr32(0xFFFFCB30, exp);
    wr32(0xFFFFCB34, mst);
    wr32(0xFFFFC620, money);
    party_one();
    psii_cheat_reset();
}

static int same_except_rewards(const uint8_t *snap) {
    for (unsigned i = 0; i < sizeof m68k_ram; i++) {
        if (i >= 0xCB30 && i < 0xCB38) continue; /* the two totals */
        if (m68k_ram[i] != snap[i]) return 0;
    }
    return 1;
}

int main(void) {
    uint8_t snap[sizeof m68k_ram];
    if (psii_cheat_set_exp(7) || psii_cheat_set_exp(0) || psii_cheat_set_mst(5)) {
        fprintf(stderr, "FAIL accepted a bad multiplier\n");
        return 1;
    }
    expect("default exp", (unsigned)psii_cheat_exp(), 1);
    expect("default mst", (unsigned)psii_cheat_mst(), 1);

    window(0, 100, 40, 1000);
    memcpy(snap, m68k_ram, sizeof snap);
    psii_cheat_set_exp(1);
    psii_cheat_set_mst(1);
    psii_cheat_apply();
    if (memcmp(m68k_ram, snap, sizeof snap) != 0) {
        fprintf(stderr, "FAIL 1x wrote RAM\n");
        fails++;
    }
    psii_cheat_apply();
    if (memcmp(m68k_ram, snap, sizeof snap) != 0) {
        fprintf(stderr, "FAIL second 1x wrote RAM\n");
        fails++;
    }

    window(0, 100, 40, 1000);
    memcpy(snap, m68k_ram, sizeof snap);
    psii_cheat_set_exp(4);
    psii_cheat_set_mst(4);
    psii_cheat_apply();
    expect("4x exp", rd32(0xFFFFCB30), 400);
    expect("4x meseta", rd32(0xFFFFCB34), 160);
    expect("4x money", rd32(0xFFFFC620), 1000);
    if (!same_except_rewards(snap)) {
        fprintf(stderr, "FAIL 4x wrote outside the totals\n");
        fails++;
    }
    psii_cheat_apply();
    expect("once exp", rd32(0xFFFFCB30), 400);
    expect("once meseta", rd32(0xFFFFCB34), 160);

    wr16(0xFFFFDE58, 7);
    psii_cheat_apply();
    wr16(0xFFFFDE58, 6);
    psii_cheat_apply();
    expect("next battle exp", rd32(0xFFFFCB30), 1600);
    expect("next battle meseta", rd32(0xFFFFCB34), 640);

    window(2, 100, 40, 1000);
    psii_cheat_set_exp(4);
    psii_cheat_set_mst(4);
    psii_cheat_apply();
    expect("timer 2 exp", rd32(0xFFFFCB30), 100);
    wr16(0xFFFFCC94, 1);
    psii_cheat_apply();
    expect("timer 1 exp", rd32(0xFFFFCB30), 400);
    expect("timer 1 meseta", rd32(0xFFFFCB34), 160);

    window(0, 100, 40, 1000);
    m68k_ram[0xF600] = 0;
    psii_cheat_apply();
    expect("not battle", rd32(0xFFFFCB30), 100);

    window(0, 100, 40, 1000);
    m68k_ram[0xCC00] = 2;
    psii_cheat_apply();
    expect("flee", rd32(0xFFFFCB30), 100);

    window(0, 100, 40, 1000);
    wr16(0xFFFFDE58, 5);
    wr16(0xFFFFCB00, 0x100);
    psii_cheat_apply();
    expect("neifirst loss exp", rd32(0xFFFFCB30), 100);
    expect("neifirst loss meseta", rd32(0xFFFFCB34), 40);

    window(0, 3000000, 20, 10);
    wr16(0xFFFFC002, 0);
    psii_cheat_set_exp(8);
    psii_cheat_set_mst(1);
    psii_cheat_apply();
    expect("exp cap", rd32(0xFFFFCB30), 0x98967F);
    expect("mst 1x beside cap", rd32(0xFFFFCB34), 20);

    window(0, 3000000, 40, 10);
    wr16(0xFFFFC600, 3);
    wr16(0xFFFFC608, 0);
    wr16(0xFFFFC60A, 1);
    wr16(0xFFFFC60C, 2);
    wr16(0xFFFFC60E, 3);
    wr16(0xFFFFC002, 1);
    wr16(0xFFFFC042, 1);
    wr16(0xFFFFC082, 1);
    wr16(0xFFFFC0C2, 1);
    psii_cheat_set_exp(8);
    psii_cheat_set_mst(1);
    psii_cheat_apply();
    expect("four alive divu", rd32(0xFFFFCB30), 4u * 0x10000u - 1u);

    window(0, 20000, 40, 1000);
    psii_cheat_set_exp(8);
    psii_cheat_set_mst(1);
    psii_cheat_apply();
    expect("divu cap", rd32(0xFFFFCB30), 0xFFFFu);

    window(0, 20, 20, 99999990u);
    psii_cheat_set_exp(1);
    psii_cheat_set_mst(4);
    psii_cheat_apply();
    expect("meseta room", rd32(0xFFFFCB34), 9);
    expect("money held", rd32(0xFFFFC620), 99999990u);

    window(0, 20, 20, 99999999u);
    psii_cheat_set_mst(8);
    psii_cheat_apply();
    expect("meseta at cap", rd32(0xFFFFCB34), 0);
    expect("money at cap", rd32(0xFFFFC620), 99999999u);

    window(0, 20, 0x40000000u, 0);
    psii_cheat_set_mst(8);
    psii_cheat_apply();
    expect("meseta no wrap", rd32(0xFFFFCB34), 99999999u);
    expect("money still 0", rd32(0xFFFFC620), 0);

    window(0, 100, 40, 500);
    psii_cheat_set_exp(2);
    psii_cheat_set_mst(3);
    psii_cheat_apply();
    expect("2x exp", rd32(0xFFFFCB30), 200);
    expect("3x meseta", rd32(0xFFFFCB34), 120);

    if (fails) return 1;
    printf("reward 1x: exp 100 meseta 40\n");
    printf("reward 4x: exp 400 meseta 160\n");
    printf("cheat ok\n");
    return 0;
}
