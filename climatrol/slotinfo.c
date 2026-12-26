/*
 * The slot window shows a file's name and one level. This adds a window for the slot under its cursor. The
 * place, the party and the levels are read from the save itself (SaveData's layout: the 512 bytes of character records,
 * 256 more, then the party block from $C600); the date is slots.c's.
 */
#include "slotinfo.h"

#include "bus.h"
#include "desc.h"
#include "m68k.h"
#include "places.h"
#include "slots.h"
#include "stats.h"
#include "statscreen.h"

#include <stdio.h>
#include <time.h>

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    OBJECTS = 0xE000, WINDOWS = 0xDF00, WINDOW_COUNT = 0xDE04,
    GAME_SCREEN = 0xF600, SCREEN_BATTLE = 0x14,
    SLOT_W = 10, SLOT_H = 9,                 /* the slot window's record: width + 1, height - 1 */
    CURSOR_X = 240, CURSOR_Y = 152, CURSOR_STEP = 16,
    SLOT_BYTES = 1024, N_SLOTS = 4,
    CHAR_BYTES = 0x40, CHAR_LEVEL = 0x0A,    /* in the character records */
    PARTY = 768,                             /* where $C600 is kept */
    P_COUNT = 0x00, P_IDS = 0x08, P_NAMES = 0x60, P_FILE_NAME = 0x80, P_NAME_EXT = 0x86,
    P_LEVEL = 0x40,                          /* level_index, $C640 */
    BOX_COL = 2, BOX_ROW = 9, BOX_W = 26, BOX_H = 12,   /* cells: left of the slot window, above its message */
    TEXT_END = 0xC4,
};

/* The slot under the slot window's cursor, or -1 if that window is not the one being used. */
static int slot_at_cursor(void) {
    unsigned n = RAM16(WINDOW_COUNT) & 15;
    if (!n || m68k_ram[GAME_SCREEN] == SCREEN_BATTLE) return -1;
    unsigned obj = OBJECTS + (n - 1) * 0x40, win = WINDOWS + (n - 1) * 16;
    uint32_t art = (uint32_t)RAM16(win + 6) << 16 | RAM16(win + 8);
    if (art != clim_slot_window_art || RAM16(win + 10) != SLOT_W || RAM16(win + 12) != SLOT_H || !RAM16(obj))
        return -1;
    int x = (int)RAM16(obj + 0xA) - 128, y = (int)RAM16(obj + 0xE) - 128 - CURSOR_Y;
    if (x != CURSOR_X || y < 0 || y % CURSOR_STEP || y / CURSOR_STEP >= N_SLOTS) return -1;
    return y / CURSOR_STEP;
}

/* ASCII in the game's script encoding, ended. */
static const char *script(const char *s, char *out, size_t n) {
    size_t i = 0;
    for (; *s && i + 1 < n; s++) {
        unsigned c = (unsigned char)*s;
        out[i++] = (char)(c >= 32 && c < 127 ? clim_ascii_glyph[c - 32] : 0);
    }
    out[i] = (char)TEXT_END;
    return out;
}

static void text(uint32_t *px, int stride, int x, int y, const char *s) {
    char buf[48];
    clim_desc_text(px, stride, x, y, script(s, buf, sizeof buf));
}

/* A character's name as the player gave it: four bytes and, if it is longer, two more. */
static void name_of(const uint8_t *party, unsigned id, char out[7]) {
    int n = 0;
    for (int i = 0; i < 6; i++) {
        uint8_t c = i < 4 ? party[P_NAMES + id * 4 + (unsigned)i] : party[P_NAME_EXT + id * 2 + (unsigned)i - 4];
        if (c == TEXT_END || (i >= 4 && !c)) break;
        out[n++] = (char)c;
    }
    out[n] = (char)TEXT_END;
}

static void date_of(int64_t when, char *out, size_t n) {
    static const char *month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    time_t t = (time_t)when;
    struct tm *tm = when > 0 ? localtime(&t) : NULL;
    if (!tm) snprintf(out, n, "Date not recorded");
    else snprintf(out, n, "%d %s %d  %02d:%02d", tm->tm_mday, month[tm->tm_mon % 12], tm->tm_year + 1900,
                  tm->tm_hour, tm->tm_min);
}

void clim_slotinfo_draw(uint32_t *px, int stride, int w, int h) {
    int slot = slot_at_cursor();
    if (slot < 0 || w != 320 || h < (BOX_ROW + BOX_H) * 8) return;
    const uint8_t *save = bus_sram + slot * SLOT_BYTES;
    const uint8_t *party = save + PARTY;

    clim_desc_box(px, stride, BOX_COL * 8, BOX_ROW * 8, BOX_W, BOX_H);
    int left = BOX_COL * 8 + 8, top = BOX_ROW * 8;
    char line[48];
    if (!party[P_FILE_NAME]) {                       /* the slot window's own test */
        snprintf(line, sizeof line, "File %d", slot + 1);
        text(px, stride, left, top + 10, line);
        text(px, stride, left, top + 30, "Nothing saved here.");
        return;
    }
    snprintf(line, sizeof line, "File %d", slot + 1);
    text(px, stride, left, top + 10, line);
    date_of(clim_slots_time(slot), line, sizeof line);
    text(px, stride, left + 56, top + 10, line);

    unsigned level = (unsigned)(party[P_LEVEL] << 8 | party[P_LEVEL + 1]);
    if (clim_place_name(level)) text(px, stride, left, top + 26, clim_place_name(level));

    int members = (party[P_COUNT] << 8 | party[P_COUNT + 1]) + 1;
    if (members > 4) members = 4;
    for (int m = 0; m < members; m++) {
        unsigned id = party[P_IDS + m * 2 + 1] & 7;
        int x = left + (m & 1) * 96, y = top + 46 + (m / 2) * 16;
        char name[7];
        name_of(party, id, name);
        clim_desc_text(px, stride, x, y, name);
        const uint8_t *level = save + id * CHAR_BYTES + CHAR_LEVEL;
        snprintf(line, sizeof line, "LV %d", level[0] << 8 | level[1]);
        text(px, stride, x + 48, y, line);
    }
    char played[24];
    clim_statscreen_time(clim_stats_slot(slot)->ms, played, sizeof played);
    snprintf(line, sizeof line, "Played %s", played);
    text(px, stride, left, top + 78, line);
}
