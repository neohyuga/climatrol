/* Headless check of the gamepad map. No pad is required. */
#include "bus.h"
#include "padmap.h"

#include <stdio.h>
#include <string.h>

static int fails;

static void expect(const char *name, uint8_t got, uint8_t want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got 0x%02x want 0x%02x\n", name, got, want);
    fails++;
}

static PsiiPad pad;

int main(void) {
    expect("null", psii_map_pad(NULL), 0);
    expect("rest", psii_map_pad(&pad), 0);

    pad.axis_y = -PSII_PAD_DEADZONE;
    expect("dead up", psii_map_pad(&pad), 0);
    pad.axis_y = -PSII_PAD_DEADZONE - 1;
    expect("stick up", psii_map_pad(&pad), PAD_UP);
    pad.axis_y = PSII_PAD_DEADZONE;
    expect("dead down", psii_map_pad(&pad), 0);
    pad.axis_y = PSII_PAD_DEADZONE + 1;
    expect("stick down", psii_map_pad(&pad), PAD_DOWN);
    pad.axis_y = 0;
    pad.axis_x = -PSII_PAD_DEADZONE - 1;
    expect("stick left", psii_map_pad(&pad), PAD_LEFT);
    pad.axis_x = PSII_PAD_DEADZONE + 1;
    expect("stick right", psii_map_pad(&pad), PAD_RIGHT);
    pad.axis_x = -32768;
    pad.axis_y = -32768;
    expect("corner", psii_map_pad(&pad), PAD_UP | PAD_LEFT);

    memset(&pad, 0, sizeof pad);
    pad.up = 1;
    pad.west = 1;
    expect("dpad and A", psii_map_pad(&pad), PAD_UP | PAD_A);
    pad.south = 1;
    pad.east = 1;
    pad.start = 1;
    pad.down = 1;
    pad.left = 1;
    pad.right = 1;
    expect("face buttons", psii_map_pad(&pad),
           PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_A | PAD_B | PAD_C | PAD_START);

    /* Opposite directions both register: the keyboard can disagree with the stick. */
    memset(&pad, 0, sizeof pad);
    pad.up = 1;
    pad.axis_y = PSII_PAD_DEADZONE + 1;
    expect("up and down", psii_map_pad(&pad), PAD_UP | PAD_DOWN);

    if (fails) return 1;
    fprintf(stderr, "pad map ok\n");
    return 0;
}
