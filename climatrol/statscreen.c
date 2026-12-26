#include "statscreen.h"

#include "bus.h"
#include "desc.h"
#include "stats.h"

#include <stdio.h>
#include <string.h>

enum { CLOSED, OPENING, UP, CLOSING };
enum { BOX_W = 28, BOX_H = 20, TEXT_END = 0xC4, BUTTONS = PAD_B | PAD_C };

static int state;

void clim_statscreen_open(void) { state = OPENING; }
int clim_statscreen_holding(void) { return state != CLOSED; }
void clim_statscreen_reset(void) { state = CLOSED; }

void clim_statscreen_step(uint8_t pad) {
    /* the press that chose the menu entry is let go first, and the one that closes is not passed on */
    if (state == OPENING && !(pad & BUTTONS)) state = UP;
    else if (state == UP && (pad & BUTTONS)) state = CLOSING;
    else if (state == CLOSING && !(pad & BUTTONS)) state = CLOSED;
}

void clim_statscreen_time(uint64_t ms, char *out, size_t n) {
    uint64_t minutes = ms / 60000;
    snprintf(out, n, "%lluh %02um", (unsigned long long)(minutes / 60), (unsigned)(minutes % 60));
}

/* ASCII in the game's script encoding, ended. */
static void text(uint32_t *px, int stride, int x, int y, const char *s) {
    char buf[40];
    size_t i = 0;
    for (; *s && i + 1 < sizeof buf; s++) {
        unsigned c = (unsigned char)*s;
        buf[i++] = (char)(c >= 32 && c < 127 ? clim_ascii_glyph[c - 32] : 0);
    }
    buf[i] = (char)TEXT_END;
    clim_desc_text(px, stride, x, y, buf);
}

void clim_statscreen_draw(uint32_t *px, int stride, int w, int h) {
    if (w < BOX_W * 8 || h < BOX_H * 8) return;
    int left = (w - BOX_W * 8) / 2, top = (h - BOX_H * 8) / 2;
    clim_desc_box(px, stride, left, top, BOX_W, BOX_H);
    const ClimStats *s = clim_stats_now();
    char time[24];
    clim_statscreen_time(s->ms, time, sizeof time);
    text(px, stride, left + 16, top + 12, "Statistics");

    static const char *name[] = {"Time played", "Battles entered", "Battles won", "Retreated",
                                 "Lost, game over", "Steps", "MST gathered"};
    const uint64_t value[] = {0, s->entered, s->won, s->retreated, s->lost, s->steps, s->mst};
    for (int i = 0; i < 7; i++) {
        char number[24];
        if (i) snprintf(number, sizeof number, "%llu", (unsigned long long)value[i]);
        else snprintf(number, sizeof number, "%s", time);
        int y = top + 36 + i * 16;
        text(px, stride, left + 16, y, name[i]);
        text(px, stride, left + 136, y, number);
    }
}
