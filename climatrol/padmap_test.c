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

static ClimPad pad;

int main(void) {
    expect("null", clim_map_pad(NULL), 0);
    expect("rest", clim_map_pad(&pad), 0);

    pad.axis_y = -CLIM_PAD_DEADZONE;
    expect("dead up", clim_map_pad(&pad), 0);
    pad.axis_y = -CLIM_PAD_DEADZONE - 1;
    expect("stick up", clim_map_pad(&pad), PAD_UP);
    pad.axis_y = CLIM_PAD_DEADZONE;
    expect("dead down", clim_map_pad(&pad), 0);
    pad.axis_y = CLIM_PAD_DEADZONE + 1;
    expect("stick down", clim_map_pad(&pad), PAD_DOWN);
    pad.axis_y = 0;
    pad.axis_x = -CLIM_PAD_DEADZONE - 1;
    expect("stick left", clim_map_pad(&pad), PAD_LEFT);
    pad.axis_x = CLIM_PAD_DEADZONE + 1;
    expect("stick right", clim_map_pad(&pad), PAD_RIGHT);
    pad.axis_x = -32768;
    pad.axis_y = -32768;
    expect("corner", clim_map_pad(&pad), PAD_UP | PAD_LEFT);

    memset(&pad, 0, sizeof pad);
    pad.up = 1;
    pad.west = 1;
    expect("dpad and A", clim_map_pad(&pad), PAD_UP | PAD_A);
    pad.south = 1;
    pad.east = 1;
    pad.start = 1;
    pad.down = 1;
    pad.left = 1;
    pad.right = 1;
    expect("face buttons", clim_map_pad(&pad),
           PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_A | PAD_B | PAD_C | PAD_START);

    /* Opposite directions both register: the keyboard can disagree with the stick. */
    memset(&pad, 0, sizeof pad);
    pad.up = 1;
    pad.axis_y = CLIM_PAD_DEADZONE + 1;
    expect("up and down", clim_map_pad(&pad), PAD_UP | PAD_DOWN);

    /* Swapped: each face button acts as its opposite number. */
    memset(&pad, 0, sizeof pad);
    pad.east = 1;
    clim_pad_swap(&pad);
    expect("swap east to B", clim_map_pad(&pad), PAD_B);
    memset(&pad, 0, sizeof pad);
    pad.south = 1;
    clim_pad_swap(&pad);
    expect("swap south to C", clim_map_pad(&pad), PAD_C);
    memset(&pad, 0, sizeof pad);
    pad.north = 1;
    clim_pad_swap(&pad);
    expect("swap north to A", clim_map_pad(&pad), PAD_A);
    memset(&pad, 0, sizeof pad);
    pad.west = 1;
    clim_pad_swap(&pad);
    expect("swap west to nothing", clim_map_pad(&pad), 0);

    if (fails) return 1;
    fprintf(stderr, "pad map ok\n");
    return 0;
}
