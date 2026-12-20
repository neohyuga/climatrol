#include "modern.h"
#include "bus.h"
#include "m68k.h"

#include <string.h>

#define OPENED_ADDR  0xDE04u   /* Windows_opened_num */
#define CURSOR_ADDR  0xDE50u   /* the red cursor's position (byte), then the last one (byte) */
#define CACHE_ADDR   0xDF00u   /* Window_draw_cache: 16 bytes a window, the window id in the last word */
#define SCREEN_ADDR  0xF600u   /* game_screen */

static int on;
static PsiiModernSlots slots;

void psii_modern_set(int v) {
    on = v ? 1 : 0;
    memset(&slots, 0, sizeof slots);
}

int psii_modern_on(void) { return on; }

static unsigned word_at(unsigned addr) {
    return (unsigned)m68k_ram[addr] << 8 | m68k_ram[addr + 1];
}

void psii_modern_update(void) {
    if (!on) return;
    unsigned opened = word_at(OPENED_ADDR) & 0xF;
    unsigned top = opened ? word_at(CACHE_ADDR + (opened - 1) * 16 + 14) : 0;
    int now = psii_modern_is_slots(opened, top);
    slots.active = now;
    if (now) {
        psii_slots_cards(bus_sram, slots.card);
        slots.selected = m68k_ram[CURSOR_ADDR] & 3;
        unsigned screen = m68k_ram[SCREEN_ADDR];
        slots.saving = screen == 0x0C || screen == 0x10;
        slots.shown += 0.25f;
        if (slots.shown > 1.f) slots.shown = 1.f;
    } else {
        slots.shown -= 0.25f;
        if (slots.shown < 0.f) slots.shown = 0.f;
    }
}

const PsiiModernSlots *psii_modern_slots(void) { return &slots; }
