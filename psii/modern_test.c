/* Which window is the save slots, from plain numbers. The drawing is checked by eye with psii_headless_modern. */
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
    if (fails) return 1;
    fprintf(stderr, "modern ok\n");
    return 0;
}
