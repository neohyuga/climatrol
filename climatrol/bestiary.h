/* Bestiary counts: which enemies each save slot has met and how many it has defeated. The 8 KB save is
 * full, so they live in <save>.kills beside it. The game reports to them through word registers at
 * CLIM_BESTIARY_BASE (PSII_Disasm/ext/bestiary.asm). */
#ifndef CLIM_BESTIARY_H
#define CLIM_BESTIARY_H

#include <stdint.h>

#define CLIM_BESTIARY_BASE  0xA15000u
#define CLIM_BESTIARY_END   0xA15016u
#define CLIM_BESTIARY_IDS   129
#define CLIM_BESTIARY_MAX   9999

/* Start over for a save file: its counts are read if the file exists. A null path keeps them in memory only. */
void clim_bestiary_bind(const char *sram_path);

void clim_bestiary_write(uint32_t address, uint16_t value);
uint16_t clim_bestiary_read(uint32_t address);

/* The enemy whose picture the Bestiary asks for, 0 for none (picture.c draws it). */
int clim_bestiary_picture(void);

/* The presses of left (-1) and right (+1) on the picture since the last call, which choose its animation. */
int clim_bestiary_take_step(void);

#endif
