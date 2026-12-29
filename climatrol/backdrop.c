/*
 * The battle screen is the floor grid on plane B (its own tiles, $780 up, low priority, palette line 0),
 * enemies and status boxes on plane A, menus on either, the party in sprites, and nothing above the horizon.
 * A pixel where nothing but the grid or the empty backdrop would show takes the picture's instead.
 *
 * The game fades and flashes with the palette, so the picture follows two colours: the backdrop (normally a
 * very dark blue; it goes to white as a battle opens and red when someone is hit) is added to it, and the
 * grid's colour 11 (a mid blue, to black as the screen fades out) dims it.
 */
#include "backdrop.h"
#include "m68k.h"

#include <stddef.h>

#define RAM16(a) ((unsigned)(m68k_ram[a] << 8 | m68k_ram[(a) + 1]))

enum {
    GAME_SCREEN = 0xF600, SCREEN_BATTLE = 0x14,
    LEVEL = 0xC640,
    JET_SCOOTER = 0xC652,                         /* non-zero while the party rides it */
    FORMATION = 0xCB00, MOTHER_BRAIN = 0x103,     /* that fight has a picture of the game's own */
    FLOOR_TILE = 0x780,
    GRID_COLOR = 11, GRID_BLUE = 4, BACKDROP_BLUE = 1,
};

/* The maps (LevelID_*) that have battles, in runs. Towns have none and keep the grid if a scene starts one. */
static const struct { uint8_t first, last, picture; } places[] = {
    {0x00, 0x00, CLIM_BACKDROP_MOTAVIA},
    {0x01, 0x02, CLIM_BACKDROP_SKURE},
    {0x03, 0x03, CLIM_BACKDROP_DEZOLIS},
    {0x0D, 0x0F, CLIM_BACKDROP_TUBE},
    {0x12, 0x12, CLIM_BACKDROP_UZO},
    {0x13, 0x13, CLIM_BACKDROP_UNDERWATER},
    {0x14, 0x16, CLIM_BACKDROP_CREVICE},
    {0x17, 0x1D, CLIM_BACKDROP_TOWER},            /* Shure, then Nido */
    {0x1E, 0x23, CLIM_BACKDROP_RORON},
    {0x24, 0x27, CLIM_BACKDROP_DAM_YELLOW},
    {0x28, 0x2A, CLIM_BACKDROP_DAM_RED},
    {0x2B, 0x2F, CLIM_BACKDROP_DAM_BLUE},
    {0x30, 0x31, CLIM_BACKDROP_DAM_GREEN},
    {0x32, 0x35, CLIM_BACKDROP_BIOLAB},
    {0x36, 0x3D, CLIM_BACKDROP_CLIMATROL},
    {0x3E, 0x3F, CLIM_BACKDROP_CONTROL},
    {0x40, 0x40, CLIM_BACKDROP_TUBE},
    {0x41, 0x42, CLIM_BACKDROP_GAIRA},
    {0x43, 0x47, CLIM_BACKDROP_NAVAL},
    {0x48, 0x4B, CLIM_BACKDROP_MENOBE},
    {0x4C, 0x52, CLIM_BACKDROP_IKUTO},
    {0x53, 0x5D, CLIM_BACKDROP_GUARON},
};

static const ClimBackdrop *art;
static uint32_t shade[256];

static int floor_entry(unsigned entry) {
    return !(entry & 0xE000) && (entry & 0x7FF) >= FLOOR_TILE;
}

static uint16_t plane_b_entry(int x, int y) {
    int px, py;
    vdp_plane_xy(1, x, y, &px, &py);
    return vdp_plane_entry(1, px, py);
}

/* The floor is up: a few of the cells along a line of it that no window reaches are its own. */
static int floor_shown(void) {
    for (int x = 4; x < 320; x += 40)
        if (floor_entry(plane_b_entry(x, 140)) || floor_entry(plane_b_entry(x, 212))) return 1;
    return 0;
}

void clim_backdrop_frame(void) {
    art = NULL;
    if (m68k_ram[GAME_SCREEN] != SCREEN_BATTLE || vdp_width() != 320) return;
    unsigned level = RAM16(LEVEL);
    if (RAM16(FORMATION) == MOTHER_BRAIN) return;
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++)
        if (level >= places[i].first && level <= places[i].last) art = &clim_backdrops[places[i].picture];
    /* The Jet Scooter is ridden on Motavia's world map only; its battles are out on the water. */
    if (level == 0 && RAM16(JET_SCOOTER)) art = &clim_backdrops[CLIM_BACKDROP_WATER];
    if (art && !floor_shown()) art = NULL;
}

static void make_shade(void) {
    unsigned grid = vdp.cram[GRID_COLOR], back = vdp.cram[vdp.reg[7] & 0x3F];
    int dim = GRID_BLUE;
    if (!(grid & 0x0EE) && (int)(grid >> 9 & 7) < GRID_BLUE) dim = (int)(grid >> 9 & 7);
    int add[3] = {(int)(back >> 1 & 7), (int)(back >> 5 & 7), (int)(back >> 9 & 7) - BACKDROP_BLUE};
    for (int i = 0; i < art->colors; i++) {
        uint32_t c = art->pal[i];
        uint32_t out = 0xFF000000u;
        for (int k = 0; k < 3; k++) {                 /* red, green, blue */
            int v = (int)(c >> (16 - 8 * k) & 255) * dim / GRID_BLUE + (add[k] > 0 ? add[k] * 255 / 7 : 0);
            if (v > 255) v = 255;
            out |= (uint32_t)v << (16 - 8 * k);
        }
        shade[i] = out;
    }
}

void clim_backdrop_line(const VdpLine *l, int y, uint32_t *row, int out_w, int xoff) {
    if (!art || y >= CLIM_BACKDROP_H || out_w > CLIM_BACKDROP_W) return;
    make_shade();                    /* per line: cheap for the few colours, and right if the palette moves */
    const uint8_t *src = art->px + y * CLIM_BACKDROP_W + (CLIM_BACKDROP_W - out_w) / 2;
    int floor_b = 0, cell_b = -1;
    for (int x = 0; x < out_w; x++) {
        int gx = x - xoff;
        if (gx >= 0 && gx < 320) {
            if (l->sprite[gx]) continue;
            if (l->win_in[gx] && l->window[gx]) continue;
            if (!l->win_in[gx] && l->plane_a[gx] && !floor_entry(l->plane_a_tile[gx])) continue;
            if (l->plane_b[gx]) {
                int px, py;
                vdp_plane_xy(1, gx, y, &px, &py);
                if (px >> 3 != cell_b) {
                    cell_b = px >> 3;
                    floor_b = floor_entry(vdp_plane_entry(1, px, py));
                }
                if (!floor_b) continue;
            }
        }
        row[x] = shade[src[x]];
    }
}
