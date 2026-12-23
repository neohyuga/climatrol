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
    expect("off", clim_wide_planes_for(CLIM_WIDE_OFF, 320, 0x0C, 0, 0, 0, 0, 0), 0);
    expect("field", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 0), 1);
    expect("building stays a centred 320", clim_wide_planes_for(CLIM_WIDE_21_9, 320, 0x10, 0, 0, 0, 0, 0), 0);
    expect("title", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x04, 0, 0, 0, 0, 0), 0);
    expect("ending", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x08, 0, 0, 0, 0, 0), 0);
    expect("battle", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x14, 0, 0, 0, 0, 0), 0);
    expect("intro", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x18, 0, 0, 0, 0, 0), 0);
    expect("sega", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x00, 0, 0, 0, 0, 0), 0);
    expect("paused", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 1, 0, 0, 0, 0), 0);
    expect("window queued keeps the map", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 8, 0, 0, 0), 1);
    expect("active", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 1, 0, 0), 0);
    expect("demo", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x10, 0, 0, 0, 1, 0), 0);
    expect("windows up keeps the map", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 1), 1);
    expect("h32", clim_wide_planes_for(CLIM_WIDE_16_9, 256, 0x0C, 0, 0, 0, 0, 0), 0);
    expect("dim when queued", clim_wide_dim_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 8, 0, 0, 0), 1);
    expect("dim when open", clim_wide_dim_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 1), 1);
    expect("no dim when clear", clim_wide_dim_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 0), 0);
    expect("no dim when paused", clim_wide_dim_for(CLIM_WIDE_16_9, 320, 0x0C, 1, 0, 0, 0, 1), 0);
    expect("no dim in a building", clim_wide_dim_for(CLIM_WIDE_16_9, 320, 0x10, 0, 0, 0, 0, 1), 0);
    expect("48px left of the camera", clim_cull_screen_x(1000 - 48, 1000, 0, 0), 0x80 - 48);
    {
        int xoff = (400 - 320) / 2;
        int lo = 0x80 - xoff - 32;
        expect("kept in the 16:9 margin", (0x80 - 48) > lo, 1);
    }
    expect("wraps to 48px left", clim_cull_screen_x(2100, 100, 2048, 1), 0x80 - 48);
    expect("same pair without wrapping", clim_cull_screen_x(2100, 100, 2048, 0), 2100 - 100 + 0x80);
    if (fails) return 1;
    fprintf(stderr, "wide choice ok\n");
    return 0;
}
