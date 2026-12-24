#include "widemap.h"
#include "m68k.h"

#define FLAGS_ADDR   0xF712u   /* 0: the map wraps. Non-zero: the camera clamps. Bit 15: plane A is a fixed
                                * 512x256 picture (the dungeons' pipes). Bit 14: plane B is. */
#define CHUNKPTR     0xF714u   /* long: address of the chunk table */
#define CAM_Y_FG     0xF718u
#define CAM_X_FG     0xF71Au
#define CAM_Y_BG     0xF71Cu
#define CAM_X_BG     0xF71Eu
#define MAX_Y        0xF720u
#define MAX_X        0xF722u
#define LAYOUT_BG    0x9000u
#define LAYOUT_FG    0xA800u

static unsigned w16(const uint8_t *r, unsigned a) { return (unsigned)r[a] << 8 | r[a + 1]; }

int clim_widemap_entry_for(const uint8_t *ram, int plane, int x, int y, int px, int py) {
    unsigned flags = w16(ram, FLAGS_ADDR);
    /* A fixed plane is whole in the VDP. The other one still scrolls over its map (loc_8E00). */
    if (plane == 0 && (flags & 0x8000u)) return -1;
    if (plane == 1 && (flags & 0x4000u)) return -1;

    unsigned max_x = w16(ram, MAX_X), max_y = w16(ram, MAX_Y);
    if (max_x < 32 || max_y < 32 || (max_x & 31) || (max_y & 31)) return -1;

    int cam_x = (int)w16(ram, plane ? CAM_X_BG : CAM_X_FG);
    int cam_y = (int)w16(ram, plane ? CAM_Y_BG : CAM_Y_FG);
    /* The picture is drawn with the scroll the VDP was given, which can be a step behind the camera in RAM
     * (the game moves the camera, then the next VBlank copies it). Take the low bits of the position from the
     * plane coordinates the picture used, and the camera only to choose which 512 x 256 repeat they are in. */
    int ex = cam_x + x, ey = cam_y + y;
    int wx = (ex & ~511) | (px & 511), wy = (ey & ~255) | (py & 255);
    if (wx - ex > 256) wx -= 512; else if (wx - ex < -256) wx += 512;
    if (wy - ey > 128) wy -= 256; else if (wy - ey < -128) wy += 256;

    if (flags == 0) {                               /* wraps (the world maps) */
        wx %= (int)max_x; if (wx < 0) wx += (int)max_x;
        wy %= (int)max_y; if (wy < 0) wy += (int)max_y;
    } else {
        if (wx < 0 || wx >= (int)max_x) return -2;  /* past the edge: backdrop */
        if (wy < 0 || wy >= (int)max_y) return -1;
    }

    unsigned layout = plane ? LAYOUT_BG : LAYOUT_FG;
    unsigned cols = max_x >> 5;
    unsigned id = ram[layout + (unsigned)(wy >> 5) * cols + (unsigned)(wx >> 5)];
    unsigned chunk = (((unsigned)ram[CHUNKPTR + 2] << 8 | ram[CHUNKPTR + 3]) + id * 32u) & 0xFFFFu;
    unsigned at = chunk + (unsigned)((wy >> 3) & 3) * 8u + (unsigned)((wx >> 3) & 3) * 2u;
    if (at > 0xFFFEu) return -1;
    return (int)w16(ram, at);
}

int clim_widemap_entry(int plane, int x, int y, int px, int py) {
    return clim_widemap_entry_for(m68k_ram, plane, x, y, px, py);
}
