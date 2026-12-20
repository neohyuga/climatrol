#include "wide.h"
#include "m68k.h"
#include "vdp.h"

#include <stdio.h>
#include <stdlib.h>

/* game_screen is a byte. The other four are big-endian words. */
#define SCREEN_ADDR  0xF600u
#define PAUSED_ADDR  0xF63Au
#define WINDOW_ADDR  0xDE10u
#define ACTIVE_ADDR  0xCD10u
#define DEMO_ADDR    0xF750u

static int mode;
static int log_on = -1;

void psii_wide_set(int m) {
    if (m != PSII_WIDE_16_9 && m != PSII_WIDE_21_9) m = PSII_WIDE_OFF;
    mode = m;
}

int psii_wide_get(void) { return mode; }

static unsigned word_at(unsigned addr) {
    return (unsigned)m68k_ram[addr] << 8 | m68k_ram[addr + 1];
}

int psii_wide_use_planes(void) {
    return psii_wide_planes_for(mode, vdp_width(), m68k_ram[SCREEN_ADDR],
                                word_at(PAUSED_ADDR), word_at(WINDOW_ADDR),
                                word_at(ACTIVE_ADDR), word_at(DEMO_ADDR));
}

int psii_wide_output_width(void) {
    if (mode != PSII_WIDE_16_9 && mode != PSII_WIDE_21_9) return 0;
    if (vdp_width() != 320) return 0;
    return mode == PSII_WIDE_21_9 ? 532 : 400;
}

void psii_wide_note(unsigned long long frame) {
    if (log_on < 0) {
        const char *e = getenv("PSII_WIDE_LOG");
        log_on = e && e[0] == '1';
    }
    if (!log_on || frame % 120) return;
    fprintf(stderr, "wide: frame %llu screen %u paused %u window %u active %u demo %u planes %d out %d\n",
            frame, (unsigned)m68k_ram[SCREEN_ADDR], word_at(PAUSED_ADDR), word_at(WINDOW_ADDR),
            word_at(ACTIVE_ADDR), word_at(DEMO_ADDR), psii_wide_use_planes(), psii_wide_output_width());
}
