#ifndef CLIM_BUS_H
#define CLIM_BUS_H

#include <stddef.h>
#include <stdint.h>

#define BUS_SRAM_SIZE 0x2000            /* 8 KB: the odd bytes of $200001-$203FFF */

/* pad bits (1 = pressed) */
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_LEFT = 4, PAD_RIGHT = 8,
       PAD_A = 16, PAD_B = 32, PAD_C = 64, PAD_START = 128 };

extern uint8_t bus_pad[2];
extern uint8_t bus_sram[BUS_SRAM_SIZE];
extern int bus_sram_dirty;

void bus_init(const uint8_t *rom, uint32_t size);

/* Battery save: the 8 KB of odd bytes (the game's 8 slots of $400 bytes), the
 * port's own file and what an emulator's .sram holds. A 16 KB file is the
 * every-byte image (BizHawk): its odd bytes are the save. */
int bus_sram_import(const uint8_t *data, size_t n);     /* 0 if the size is none of those */
size_t bus_sram_export(uint8_t *out);                   /* BUS_SRAM_SIZE bytes */

#endif
