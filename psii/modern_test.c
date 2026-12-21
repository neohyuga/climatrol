/* Which window is drawn, from plain numbers. The pictures are checked with psii_headless_modern. */
#include "modern.h"

#include <stdio.h>

static int fails;
static void expect(const char *n, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", n, got, want);
    fails++;
}

int main(void) {
    expect("no window", psii_modern_is_slots(0, PSII_WIN_SAVE_SLOTS), 0);
    expect("slots on top", psii_modern_is_slots(3, PSII_WIN_SAVE_SLOTS), 1);
    expect("another window", psii_modern_is_slots(2, 0x1), 0);
    expect("empty id", psii_modern_is_slots(1, 0), 0);

    unsigned chosen = 99;
    unsigned shop[] = {0x28, 0x23};
    expect("shop is the game's own", psii_modern_pick(2, shop, &chosen), PSII_MODERN_NONE);
    unsigned clinic[] = {0x27, 0x5B};
    expect("clinic is the game's own", psii_modern_pick(2, clinic, &chosen), PSII_MODERN_NONE);
    unsigned saving[] = {0x25};
    expect("slots on top", psii_modern_pick(1, saving, &chosen), PSII_MODERN_SLOTS);
    unsigned naming[] = {0x25, 0x24};
    expect("name entry over the slots", psii_modern_pick(2, naming, &chosen), PSII_MODERN_NONE);
    unsigned script[] = {0x01, 0x08};
    expect("script on top", psii_modern_pick(2, script, &chosen), PSII_MODERN_NONE);
    unsigned battle[] = {0x5C, 0x5D, 0x63};
    expect("battle command", psii_modern_pick(3, battle, &chosen), PSII_MODERN_BATTLE);
    expect("command id", (int)chosen, 0x63);
    unsigned sheet[] = {0x14, 0x15, 0x16};
    expect("strength sheet", psii_modern_pick(3, sheet, &chosen), PSII_MODERN_FIELD);
    expect("top sheet", (int)chosen, 0x16);
    unsigned none[] = {0x24};
    expect("name entry stays the game's", psii_modern_pick(1, none, &chosen), PSII_MODERN_NONE);
    expect("nothing open", psii_modern_pick(0, shop, &chosen), PSII_MODERN_NONE);

    expect("main page", psii_modern_field_page(1, 3), 0);
    expect("item page", psii_modern_field_page(3, 0), 1);
    expect("equip page", psii_modern_field_page(0x19, 4), 5);

    expect("save in the field", psii_modern_purpose(0x0C, 2), 1);
    expect("save in a building", psii_modern_purpose(0x10, 0), 1);
    expect("erase on the title", psii_modern_purpose(0x04, 2), 2);
    expect("load on the title", psii_modern_purpose(0x04, 1), 0);

    PsiiModernBox box[4];
    psii_modern_slot_boxes(0.f, 0.f, 320.f, 224.f, box);
    expect("cards fit", box[3].y + box[3].h <= 224.f, 1);
    expect("cards have height", box[0].h > 40.f && box[0].h < 48.f, 1);
    expect("hit the third card", psii_modern_slot_hit(0.f, 0.f, 320.f, 224.f, box[2].x + 1.f, box[2].y + 1.f), 2);
    expect("miss the cards", psii_modern_slot_hit(0.f, 0.f, 320.f, 224.f, 0.f, 0.f), -1);

    uint8_t q[16];
    int n = psii_modern_slot_queue(0, 3, q, 16);
    expect("up is shorter", n, 4);
    expect("up edge", q[0], PAD_UP);
    expect("up release", q[1], 0);
    expect("then C", q[2], PAD_C);
    n = psii_modern_slot_queue(0, 2, q, 16);
    expect("down wins a tie", n, 6);
    expect("down edge", q[0], PAD_DOWN);
    expect("second down", q[2], PAD_DOWN);
    expect("down then C", q[4], PAD_C);
    n = psii_modern_slot_queue(1, 1, q, 16);
    expect("already there", n, 2);
    expect("just C", q[0], PAD_C);

    if (fails) return 1;
    fprintf(stderr, "modern ok\n");
    return 0;
}
