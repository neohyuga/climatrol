#ifndef PSII_MODERN_H
#define PSII_MODERN_H
#include "slots.h"
#include "bus.h"

/* Modern menus. The game still runs its own windows, cursor, and input; the port reads what is on screen from
 * RAM and draws over the picture (psii/modern_draw.c). Nothing is written back. With the setting off, none of
 * this runs and the picture is the game's own.
 *
 * The save slots (window $25) are one screen. The field menu, the battle command menus, and the shops are the
 * other: one list, filled from the top window that is actually being used. A script or a yes/no on top is left
 * alone, so the player can still read it. */

void psii_modern_set(int on);
int  psii_modern_on(void);

enum {
    PSII_MODERN_NONE = 0,
    PSII_MODERN_SLOTS,
    PSII_MODERN_FIELD,
    PSII_MODERN_BATTLE,
    PSII_MODERN_SHOP
};

/* 0 load (title), 1 save (in the field or a building), 2 erase (title, game-select word is 2). */
static inline int psii_modern_purpose(unsigned screen, unsigned game_select) {
    if (screen == 0x0Cu || screen == 0x10u) return 1;
    if (game_select == 2) return 2;
    return 0;
}

/* The save slot screen, as the drawer needs it. */
typedef struct {
    int active;              /* the slot window is the one being used now */
    float shown;             /* 0..1, shared with the other menus; draw while above 0 */
    int selected;            /* the game's cursor, 0..3 */
    int saving;              /* 1 when purpose is a save */
    int purpose;             /* psii_modern_purpose */
    char note[40];           /* the small line at the right of the title; empty is "Choose a slot" */
    PsiiSlotCard card[4];
} PsiiModernSlots;

#define PSII_MODERN_ROWS 12
typedef struct {
    char left[40];
    char right[16];
    int mark;                /* equipped, drawn in green */
} PsiiModernRow;

typedef struct {
    int active;
    float shown;
    int kind;                /* stays put until the fade finishes, so the last list keeps drawing */
    char title[24];
    char hint[48];
    char money[24];          /* empty when this screen has no meseta line */
    int rows;
    int selected;            /* -1 when the window has no cursor */
    int horizontal;          /* the game's cursor moves left and right (the battle command icons) */
    PsiiModernRow row[PSII_MODERN_ROWS];
} PsiiModernList;

/* Once per shown frame, after the game's frame has run. */
void psii_modern_update(void);
const PsiiModernSlots *psii_modern_slots(void);
/* The save-anywhere screen (quicksave.c) takes the slot cards over, with or without the Modern menus on. NULL clears. */
void psii_modern_overlay_slots(const PsiiModernSlots *s);
const PsiiModernList *psii_modern_list(void);
float psii_modern_shown(void);

/* A tap on a save card. The game's cursor only moves on a button edge, so this queues those edges (and then C)
 * for psii_modern_slot_pad(), one byte a frame. It does not write the cursor. Ignored unless the slots are up. */
void psii_modern_slot_tap(int card);
uint8_t psii_modern_slot_pad(void);

#define PSII_WIN_SAVE_SLOTS 0x25
static inline int psii_modern_is_slots(unsigned opened, unsigned top_id) {
    return opened > 0 && top_id == PSII_WIN_SAVE_SLOTS;
}

/* What one window is, before the stack is considered. A script on top hides the menu; a meseta line does not. */
static inline int psii_modern_blocks(unsigned id) {
    return id == 0x08 || id == 0x09 || id == 0x24 /* name entry */ || id == 0x1C || id == 0x1F || id == 0x20 || id == 0x21 || id == 0x65;
}

static inline int psii_modern_kind_of(unsigned id) {
    if (id == PSII_WIN_SAVE_SLOTS) return PSII_MODERN_SLOTS;
    if (id == 0x01 || id == 0x02 || id == 0x03 || id == 0x04 || id == 0x05 || id == 0x06 ||
        id == 0x0A || id == 0x10 || id == 0x11 || id == 0x12 || id == 0x13 ||
        id == 0x19 || id == 0x1A || id == 0x1B || id == 0x1D || id == 0x1E ||
        id == 0x39 || id == 0x3A)
        return PSII_MODERN_FIELD;
    if (id == 0x60 || id == 0x61 || id == 0x63 || id == 0x64 || id == 0x66 || id == 0x67 ||
        id == 0x68 || id == 0x69)
        return PSII_MODERN_BATTLE;
    /* Shops and the clinic (0x22 0x23 0x27 0x28 0x5B) keep the game's own windows. */
    return PSII_MODERN_NONE;
}

/* A window that only displays (party stats, a meseta line). Skipped when a choice is open under or over it. */
static inline int psii_modern_sheet(unsigned id) {
    if (id == 0x07 || id == 0x0F || (id >= 0x0B && id <= 0x0E) ||
        (id >= 0x14 && id <= 0x18) || id == 0x5A)
        return PSII_MODERN_FIELD;
    return PSII_MODERN_NONE;
}

/* Shop, buy/sell, clinic and its party choice: the game's own windows look better, so nothing is drawn. */
static inline int psii_modern_is_store(unsigned id) {
    return id == 0x22 || id == 0x23 || id == 0x27 || id == 0x28 || id == 0x5B;
}

/* ids[] is the cache from the bottom. The top entry blocks the whole menu when it is a script or a yes/no.
 * Otherwise the topmost choice wins, and a sheet is used only when nothing else is open. */
static inline int psii_modern_pick(unsigned opened, const unsigned *ids, unsigned *chosen) {
    if (!opened || !ids) return PSII_MODERN_NONE;
    if (opened > 16) opened = 16;
    if (psii_modern_blocks(ids[opened - 1])) return PSII_MODERN_NONE;
    for (unsigned i = 0; i < opened; i++)
        if (psii_modern_is_store(ids[i])) return PSII_MODERN_NONE;
    /* The slot cards are only drawn while their window is the top one: the name entry opens over it. */
    if (ids[opened - 1] != PSII_WIN_SAVE_SLOTS) {
        int below = 0;
        for (unsigned i = 0; i + 1 < opened; i++) if (ids[i] == PSII_WIN_SAVE_SLOTS) below = 1;
        if (below) return PSII_MODERN_NONE;
    }
    for (int i = (int)opened - 1; i >= 0; i--) {
        int k = psii_modern_kind_of(ids[i]);
        if (!k) continue;
        if (chosen) *chosen = ids[i];
        return k;
    }
    for (int i = (int)opened - 1; i >= 0; i--) {
        int k = psii_modern_sheet(ids[i]);
        if (!k) continue;
        if (chosen) *chosen = ids[i];
        return k;
    }
    return PSII_MODERN_NONE;
}

/* 0 is the five-entry menu (the top window is $01). Otherwise the word at $DE80, 0 ITEM .. 4 EQP, as 1..5. */
static inline int psii_modern_field_page(unsigned top, unsigned choice) {
    if (top == 0x01) return 0;
    if (choice > 4) choice = 0;
    return (int)choice + 1;
}

/* Card rectangles in the same pixels psii_modern_draw uses. gh is the picture height. */
#define PSII_SLOT_CARD_W 292.f
#define PSII_SLOT_CARD_H 44.f
#define PSII_SLOT_GAP    5.f
#define PSII_SLOT_HEAD   26.f

typedef struct { float x, y, w, h; } PsiiModernBox;

static inline void psii_modern_slot_boxes(float gx, float gy, float gw, float gh, PsiiModernBox out[4]) {
    float k = gh > 0.f ? gh / 224.f : 0.f;
    float w = PSII_SLOT_CARD_W * k;
    float h = PSII_SLOT_CARD_H * k;
    float gap = PSII_SLOT_GAP * k;
    float total = PSII_SLOT_HEAD * k + 4.f * h + 3.f * gap;
    float x = gx + (gw - w) / 2.f;
    float y = gy + (gh - total) / 2.f + PSII_SLOT_HEAD * k;
    for (int i = 0; i < 4; i++) {
        out[i].x = x;
        out[i].y = y;
        out[i].w = w;
        out[i].h = h;
        y += h + gap;
    }
}

static inline int psii_modern_slot_hit(float gx, float gy, float gw, float gh, float px, float py) {
    PsiiModernBox b[4];
    psii_modern_slot_boxes(gx, gy, gw, gh, b);
    for (int i = 0; i < 4; i++) {
        if (px >= b[i].x && py >= b[i].y && px < b[i].x + b[i].w && py < b[i].y + b[i].h)
            return i;
    }
    return -1;
}

/* Press, release, press, release, then C and a release. The shorter way around the four cards; down wins a tie. */
static inline int psii_modern_slot_queue(int selected, int card, uint8_t *q, int max) {
    if (!q || max < 2 || card < 0 || card > 3) return 0;
    if (selected < 0) selected = 0;
    if (selected > 3) selected = 3;
    int n = 0;
    if (card != selected) {
        int down = (card - selected + 4) & 3;
        int up = (selected - card + 4) & 3;
        int steps = down <= up ? down : up;
        uint8_t bit = (uint8_t)(down <= up ? PAD_DOWN : PAD_UP);
        for (int i = 0; i < steps; i++) {
            if (n + 2 > max) return 0;
            q[n++] = bit;
            q[n++] = 0;
        }
    }
    if (n + 2 > max) return 0;
    q[n++] = (uint8_t)PAD_C;
    q[n++] = 0;
    return n;
}

#endif
