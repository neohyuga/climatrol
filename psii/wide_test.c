/* Which screens are allowed to draw plane margins. No window and no ROM. */
#include "wide.h"

#include <stdio.h>

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

int main(void) {
    expect("off", psii_wide_planes_for(PSII_WIDE_OFF, 320, 0x0C, 0, 0, 0, 0, 0), 0);
    expect("field", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 0), 1);
    expect("building stays a centred 320", psii_wide_planes_for(PSII_WIDE_21_9, 320, 0x10, 0, 0, 0, 0, 0), 0);
    expect("title", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x04, 0, 0, 0, 0, 0), 0);
    expect("ending", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x08, 0, 0, 0, 0, 0), 0);
    expect("battle", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x14, 0, 0, 0, 0, 0), 0);
    expect("intro", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x18, 0, 0, 0, 0, 0), 0);
    expect("sega", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x00, 0, 0, 0, 0, 0), 0);
    expect("paused", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x0C, 1, 0, 0, 0, 0), 0);
    expect("window", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x0C, 0, 8, 0, 0, 0), 0);
    expect("active", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x0C, 0, 0, 1, 0, 0), 0);
    expect("demo", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x10, 0, 0, 0, 1, 0), 0);
    expect("windows up", psii_wide_planes_for(PSII_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 1), 0);
    expect("h32", psii_wide_planes_for(PSII_WIDE_16_9, 256, 0x0C, 0, 0, 0, 0, 0), 0);
    if (fails) return 1;
    fprintf(stderr, "wide choice ok\n");
    return 0;
}
