#include "clouds.h"
#include "m68k.h"
#include "wide.h"
#include "widemap.h"

#define W16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    GAME_SCREEN = 0xF600, LEVEL = 0xC640,
    MAP_FLAGS = 0xF712, CAM_Y = 0xF718, CAM_X = 0xF71A, MAX_Y = 0xF720, MAX_X = 0xF722,
};

static uint8_t art[CLIM_CLOUD_SIZE * CLIM_CLOUD_SIZE];
static uint32_t color;
static unsigned strength;
static int made, shown, at_x, at_y;
static int last_x, last_y;
static long sky_x, sky_y;          /* how far the camera has gone, over the map's wrap */
static unsigned long wind;

static int step(int now, int before, int max) {
    int d = now - before;
    if (!W16(MAP_FLAGS) && max > 0) {               /* the world map wraps */
        if (d > max / 2) d -= max;
        else if (d < -max / 2) d += max;
    }
    return d;
}

void clim_clouds_frame(void) {
    int same = 0, seen = 0;
    if (vdp_width() == 320 && clim_clouds_place(W16(LEVEL))) clim_wide_compare_map(&same, &seen);
    /* The same rule as the widescreen sides: with the map on the screen, through the fade out, and not on a
     * picture that is not the map (a shop, a battle). */
    shown = clim_wide_shows_for(m68k_ram[GAME_SCREEN], shown, same, seen);
    if (!shown) return;
    if (!made) { clim_clouds_make(art); made = 1; }
    int x = (int)W16(CAM_X), y = (int)W16(CAM_Y);
    sky_x += step(x, last_x, (int)W16(MAX_X));
    sky_y += step(y, last_y, (int)W16(MAX_Y));
    last_x = x;
    last_y = y;
    wind++;
    /* a quarter faster than the ground, so they are above it, and a slow wind */
    at_x = (int)((sky_x * 5 / 4 + (long)(wind / 4)) & (CLIM_CLOUD_SIZE - 1));
    at_y = (int)((sky_y * 5 / 4 + (long)(wind / 10)) & (CLIM_CLOUD_SIZE - 1));
    color = clim_clouds_lit(vdp.cram);
    strength = clim_clouds_strength(color);
}

void clim_clouds_line(const VdpLine *l, int y, uint32_t *row, int x0, int n) {
    if (!shown) return;
    const uint8_t *src = art + ((y + at_y) & (CLIM_CLOUD_SIZE - 1)) * CLIM_CLOUD_SIZE;
    int cell = -1, window = 0;
    for (int i = 0; i < n; i++) {
        int x = x0 + i;
        unsigned a = src[(x + at_x) & (CLIM_CLOUD_SIZE - 1)];
        if (!a) continue;
        if (l->win_in[i] && l->window[i]) continue;
        /* The game draws its windows into plane A, over the map: where the plane holds something the map
         * does not, leave it clear. The margins are read from the map and have no windows. */
        int px, py;
        vdp_plane_xy(0, x, y, &px, &py);
        if (px >> 3 != cell) {
            cell = px >> 3;
            int map = clim_widemap_entry(0, x, y, px, py);
            window = map == -2 || (x >= 0 && x < 320 && map >= 0 && map != vdp_plane_entry(0, px, py));
        }
        if (window) continue;
        row[i] = clim_clouds_blend(row[i], a * strength >> 8, color);
    }
}
