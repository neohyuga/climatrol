#include "musicscreen.h"

#include "bus.h"
#include "desc.h"
#include "mods.h"
#include "music.h"
#include "vdp.h"

#include <stdio.h>
#include <string.h>

enum { CLOSED, OPENING, UP, CLOSING };
enum { PACKS = 32, SHOWN = 8, BOX_W = 28, TEXT_END = 0xC4, BUTTONS = PAD_A | PAD_B | PAD_C };

static int state, count, at, top_row, current, chosen;
static uint8_t before;
static char pack[PACKS][CLIM_MOD_NAME];
static char choice[CLIM_MOD_NAME];

/* Row 0 is Off; row i is pack[i - 1]. -1: a folder that is none of these (a test's --music). */
static int in_use(void) {
    if (clim_music_is_folder(NULL)) return 0;
    for (int i = 0; i < count; i++) {
        char dir[4096];
        if (clim_mods_music_path(pack[i], dir, sizeof dir) && clim_music_is_folder(dir)) return i + 1;
    }
    return -1;
}

static void scroll(void) {
    if (at < top_row) top_row = at;
    if (at >= top_row + SHOWN) top_row = at - SHOWN + 1;
}

void clim_musicscreen_open(void) {
    count = clim_mods_list(pack, PACKS);
    current = in_use();
    at = current > 0 ? current : 0;
    top_row = 0;
    scroll();
    before = 0xFF;
    state = OPENING;
}

int clim_musicscreen_holding(void) { return state != CLOSED; }

void clim_musicscreen_reset(void) {
    state = CLOSED;
    chosen = 0;
}

static void choose(void) {
    char dir[4096];
    if (!at) clim_music_set_folder(NULL);
    else if (clim_mods_music_path(pack[at - 1], dir, sizeof dir)) clim_music_set_folder(dir);
    else return;
    current = at;
    snprintf(choice, sizeof choice, "%s", at ? pack[at - 1] : "");
    chosen = 1;
}

int clim_musicscreen_take(char *name, size_t n) {
    if (!chosen) return 0;
    chosen = 0;
    snprintf(name, n, "%s", choice);
    return 1;
}

void clim_musicscreen_step(uint8_t pad) {
    uint8_t pressed = (uint8_t)(pad & ~before);
    before = pad;
    /* the press that chose the menu entry is let go first, and the one that closes is not passed on */
    if (state == OPENING && !(pad & BUTTONS)) state = UP;
    else if (state == UP) {
        if (pressed & PAD_B) state = CLOSING;
        else if (!count) {
            if (pressed & (PAD_A | PAD_C)) state = CLOSING;
        } else if (pressed & (PAD_A | PAD_C)) choose();
        else if (pressed & (PAD_UP | PAD_DOWN)) {
            at = (at + (pressed & PAD_UP ? count : 1)) % (count + 1);
            scroll();
        }
    } else if (state == CLOSING && !(pad & BUTTONS)) state = CLOSED;
}

/* ASCII in the game's script encoding, ended, cut to `width` pixels. */
static void text(uint32_t *px, int stride, int x, int y, int width, const char *s) {
    char buf[CLIM_MOD_NAME + 24];
    size_t i = 0;
    for (; *s && i + 1 < sizeof buf; s++) {
        unsigned c = (unsigned char)*s;
        buf[i++] = (char)(c >= 32 && c < 127 ? clim_ascii_glyph[c - 32] : 0);
        buf[i] = (char)TEXT_END;
        if (clim_desc_text_width(buf) > width) {
            i--;
            break;
        }
    }
    buf[i] = (char)TEXT_END;
    clim_desc_text(px, stride, x, y, buf);
}

/* A pointer at the row under the cursor, and a dot at the pack in use. */
static void pointer(uint32_t *px, int stride, int x, int y) {
    for (int j = 0; j < 7; j++)
        for (int i = 0; i <= (j < 4 ? j : 6 - j); i++) px[(y + j) * stride + x + i] = vdp_color(1);
}

static void dot(uint32_t *px, int stride, int x, int y) {
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) px[(y + j) * stride + x + i] = vdp_color(1);
}

void clim_musicscreen_draw(uint32_t *px, int stride, int w, int h) {
    int rows = count ? (count + 1 < SHOWN ? count + 1 : SHOWN) : 2;
    int box_h = 6 + 2 * rows;
    if (w < BOX_W * 8 || h < box_h * 8) return;
    int left = (w - BOX_W * 8) / 2, top = (h - box_h * 8) / 2;
    clim_desc_box(px, stride, left, top, BOX_W, box_h);
    int x = left + 32, width = BOX_W * 8 - 44;
    text(px, stride, left + 16, top + 12, width, "Music");
    if (!count) {
        text(px, stride, left + 16, top + 36, BOX_W * 8 - 32, "No music packs installed.");
        return;
    }
    for (int i = 0; i < rows; i++) {
        int row = top_row + i, y = top + 36 + i * 16;
        text(px, stride, x, y, width, row ? pack[row - 1] : "Off");
        if (row == at) pointer(px, stride, left + 14, y);
        if (row == current) dot(px, stride, left + 23, y + 2);
    }
    /* more above or below */
    if (top_row) text(px, stride, left + BOX_W * 8 - 40, top + 20, 32, "...");
    if (top_row + rows < count + 1) text(px, stride, left + BOX_W * 8 - 40, top + box_h * 8 - 14, 32, "...");
}
