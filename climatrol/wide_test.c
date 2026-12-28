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
    expect("a text box keeps the map", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 1, 0, 0), 1);
    expect("demo", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x10, 0, 0, 0, 1, 0), 0);
    expect("windows up keeps the map", clim_wide_planes_for(CLIM_WIDE_16_9, 320, 0x0C, 0, 0, 0, 0, 1), 1);
    expect("h32", clim_wide_planes_for(CLIM_WIDE_16_9, 256, 0x0C, 0, 0, 0, 0, 0), 0);
    expect("map drawn on the field", clim_wide_shows_for(0x0C, 0, 100, 100), 1);
    expect("stays through the fade out of a door", clim_wide_shows_for(0x10, 1, 100, 100), 1);
    expect("a building does not turn them on", clim_wide_shows_for(0x10, 0, 100, 100), 0);
    expect("field number, picture not drawn yet", clim_wide_shows_for(0x0C, 0, 0, 100), 0);
    expect("nothing to compare", clim_wide_shows_for(0x0C, 1, 0, 0), 0);
    expect("a few changed tiles", clim_wide_shows_for(0x0C, 1, 92, 100), 1);
    expect("another picture", clim_wide_shows_for(0x0C, 1, 50, 100), 0);
    expect("quiet", clim_wide_quiet_for(CLIM_WIDE_16_9, 320, 0, 0, 0), 1);
    expect("quiet with a text box", clim_wide_quiet_for(CLIM_WIDE_16_9, 320, 0, 1, 0), 1);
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
