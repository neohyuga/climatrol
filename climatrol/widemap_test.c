#include "widemap.h"
#include <stdio.h>
#include <string.h>

#include <stdint.h>
uint8_t m68k_ram[0x10000];   /* the hook reads the game's RAM; the test calls the pure function */
static int fails;
static int E(const unsigned char *r, int pl, int x, int y) { int cam = r[0xF71A] << 8 | r[0xF71B]; return clim_widemap_entry_for(r, pl, x, y, (x + cam) & 511, y & 255); }
static void expect(const char *n, int got, int want) {
    if (got != want) { printf("FAIL %s: got %d want %d\n", n, got, want); fails++; }
}
static void w16(unsigned char *r, unsigned a, unsigned v) { r[a] = v >> 8; r[a + 1] = v; }

int main(void) {
    static unsigned char ram[0x10000];
    w16(ram, 0xF712, 0);                 /* wraps */
    w16(ram, 0xF720, 256); w16(ram, 0xF722, 512);
    ram[0xF714] = 0; ram[0xF715] = 0xFF; ram[0xF716] = 0x68; ram[0xF717] = 0x00;
    w16(ram, 0xF718, 0); w16(ram, 0xF71A, 100);
    /* chunk 5 at map column 3 (world x 96..127), row 0 */
    ram[0xA800 + 3] = 5;
    /* its tile row 1, column 2 */
    w16(ram, 0x6800 + 5 * 32 + 1 * 8 + 2 * 2, 0x1234);
    /* screen x=330 -> world 430... use x so world x = 100+x; want 96+16..=112 -> x=12? choose x=-4 -> world 96 col 0 */
    w16(ram, 0x6800 + 5 * 32 + 0, 0x00AA);
    expect("wrap, tile (0,0)", E(ram, 0, -4, 0), 0x00AA);
    expect("tile (row1,col2)", E(ram, 0, 12, 8), 0x1234);
    expect("wraps left", E(ram, 0, -200, 0), ram[0xA800 + 13] ? 0 : (int)(ram[0x6800] << 8 | ram[0x6801]));
    w16(ram, 0xF712, 1);                 /* clamps */
    expect("clamp: off the left", E(ram, 0, -200, 0), -2);
    expect("clamp: off the right", E(ram, 0, 420, 0), -2);
    expect("clamp: inside", E(ram, 0, -4, 0), 0x00AA);
    w16(ram, 0xF712, 0x8000);
    expect("fixed foreground", E(ram, 0, -4, 0), -1);
    /* the dungeons: the foreground fixed, the floor still read from its map */
    ram[0x9000 + 3] = 5;                  /* the same chunk in plane B's layout */
    w16(ram, 0xF712, 0x8001);
    expect("floor under a fixed foreground", E(ram, 1, -4, 0), 0x00AA);
    w16(ram, 0xF712, 0x4001);
    expect("fixed background", E(ram, 1, -4, 0), -1);
    /* the VDP a step behind the camera: same tile as the plane drew, not the camera's */
    w16(ram, 0xF712, 0); w16(ram, 0xF71A, 101);                  /* the camera moved one pixel on */
    expect("scroll one behind", clim_widemap_entry_for(ram, 0, -4, 0, (-4 + 100) & 511, 0), 0x00AA);
    if (!fails) printf("widemap_test: ok\n");
    return fails != 0;
}
