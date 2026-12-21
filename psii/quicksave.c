#include "quicksave.h"

#include "bus.h"
#include "m68k.h"
#include "modern.h"
#include "slots.h"

#include <stdio.h>
#include <string.h>

#define GAME_MODE   0xF600u   /* Game_mode_index; $0C is the map */
#define MODE_MAP    0x0Cu
#define WIN_OPENED  0xDE04u
#define WIN_QUEUE   0xDE10u
#define INTERACT    0xDE70u
#define CUTSCENE    0xF750u
#define SCRIPT_FLAG 0xCD10u
#define OPENING     0xFFF0u
#define MAP_INDEX   0xC640u
#define MAP_Y       0xC642u
#define MAP_X       0xC644u
#define RET_Y       0xC648u   /* the three pairs the scene exits read */
#define RET_X       0xC64Au
#define RET_MAP     0xC64Cu
#define RET_MAP_Y   0xC64Eu
#define RET_MAP_X   0xC650u
#define CHAR_X      0xE40Au   /* Characters_RAM + x_pos, y_pos (a longword each, the whole part is the high word) */
#define CHAR_Y      0xE40Eu
#define SAVE_FN     0xD610u

static int active, sel, suppress, banner_n;
static uint8_t prev_pad;
static char banner[48];
static PsiiModernSlots view;

static unsigned word(unsigned a) { return (unsigned)m68k_ram[a] << 8 | m68k_ram[a + 1]; }
static void put(unsigned a, unsigned v) { m68k_ram[a] = (uint8_t)(v >> 8); m68k_ram[a + 1] = (uint8_t)v; }

int psii_quicksave_allowed(void) {
    return m68k_ram[GAME_MODE] == MODE_MAP && word(WIN_OPENED) == 0 && word(WIN_QUEUE) == 0 &&
           word(INTERACT) == 0 && word(CUTSCENE) == 0 && word(SCRIPT_FLAG) == 0 && word(OPENING) == 0;
}

static void say(const char *s) {
    snprintf(banner, sizeof banner, "%s", s);
    banner_n = 150;
}

const char *psii_quicksave_banner(void) { return banner_n > 0 && !active ? banner : NULL; }
int psii_quicksave_active(void) { return active; }

static void publish(void) {
    memset(&view, 0, sizeof view);
    if (!active) {
        psii_modern_overlay_slots(NULL);
        return;
    }
    psii_slots_cards(bus_sram, view.card);
    view.active = 1;
    view.shown = 1.f;
    view.selected = sel;
    view.saving = 1;
    view.purpose = 1;
    snprintf(view.note, sizeof view.note, "Up/Down, C saves, B cancels");
    psii_modern_overlay_slots(&view);
}

void psii_quicksave_open(void) {
    if (active) return;
    if (!psii_quicksave_allowed()) {
        say("You can't save here.");
        return;
    }
    active = 1;
    sel = 0;
    prev_pad = bus_pad[0];
    suppress = 1;
    publish();
}

static void close_it(void) {
    active = 0;
    suppress = 1;
    publish();
}

static void do_save(int slot) {
    m68k_fn fn = m68k_lookup(SAVE_FN);
    if (!fn) {
        say("Could not save.");
        return;
    }
    /* SaveData uses d0-d3, d5, a0 and a1, and the game is stopped in the middle of its own code. */
    M68KState keep = m68k;
    unsigned my = word(MAP_Y), mx = word(MAP_X), mi = word(MAP_INDEX);
    unsigned old[5] = {word(RET_Y), word(RET_X), word(RET_MAP), word(RET_MAP_Y), word(RET_MAP_X)};
    unsigned y = word(CHAR_Y) & 0xFFF0u, x = word(CHAR_X) & 0xFFF0u;
    put(MAP_Y, y);
    put(MAP_X, x);
    put(RET_Y, y);
    put(RET_X, x);
    put(RET_MAP, mi);
    put(RET_MAP_Y, y);
    put(RET_MAP_X, x);
    D(5) = (uint32_t)slot;
    fn();
    m68k = keep;
    put(MAP_Y, my);
    put(MAP_X, mx);
    put(RET_Y, old[0]);
    put(RET_X, old[1]);
    put(RET_MAP, old[2]);
    put(RET_MAP_Y, old[3]);
    put(RET_MAP_X, old[4]);
    char msg[48];
    snprintf(msg, sizeof msg, "Saved in slot %d.", slot + 1);
    say(msg);
}

void psii_quicksave_frame(void) {
    if (banner_n > 0) banner_n--;
    uint8_t pad = bus_pad[0];
    if (suppress) {
        if (!pad && !active) suppress = 0;
        if (!active) { bus_pad[0] = 0; prev_pad = pad; return; }
    }
    if (!active) return;
    if (!psii_quicksave_allowed()) { close_it(); return; }
    uint8_t edge = (uint8_t)(pad & ~prev_pad);
    prev_pad = pad;
    bus_pad[0] = 0;
    if (edge & PAD_UP) sel = (sel + 3) & 3;
    if (edge & PAD_DOWN) sel = (sel + 1) & 3;
    if (edge & (PAD_C | PAD_START)) {
        do_save(sel);
        close_it();
        return;
    }
    if (edge & PAD_B) close_it();
    publish();
}
