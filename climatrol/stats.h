/* Play statistics: hours played, battles, steps and meseta won, for each save slot. Like the Bestiary's counts
 * they live beside the 8 KB save, in <save>.stats. The game reports to them through word registers
 * (PSII_Disasm/ext/fieldstats.asm), and the slot events are the Bestiary's (bus.c). Losses are the exception to
 * "a count is what the save had": a game over comes after the last save, so it is written to the slot at once
 * and loading does not take it back. */
#ifndef CLIM_STATS_H
#define CLIM_STATS_H

#include <stdint.h>

#define CLIM_STATS_BASE     0xA15022u
#define CLIM_STATS_EVENT    (CLIM_STATS_BASE + 0)   /* a CLIM_STATS_* event */
#define CLIM_STATS_STEP     (CLIM_STATS_BASE + 2)   /* the party started a move of one tile */
#define CLIM_STATS_MST_HI   (CLIM_STATS_BASE + 4)   /* a long: the meseta a battle paid */
#define CLIM_STATS_MST_LO   (CLIM_STATS_BASE + 6)
#define CLIM_STATS_SCREEN   (CLIM_STATS_BASE + 8)   /* show the screen */
#define CLIM_STATS_END      (CLIM_STATS_BASE + 10)

enum { CLIM_STATS_ENTERED = 1, CLIM_STATS_WON, CLIM_STATS_RETREATED, CLIM_STATS_LOST };

typedef struct {
    uint64_t ms;                        /* time played */
    uint64_t mst;
    uint32_t entered, won, retreated, lost, steps;
} ClimStats;

/* Start over for a save file: its counts are read if the file exists. A null path keeps them in memory only. */
void clim_stats_bind(const char *sram_path);

/* A write to CLIM_STATS_EVENT .. CLIM_STATS_MST_LO. */
void clim_stats_write(uint32_t address, uint16_t value);

/* The save's events: slot 0-3 saved, loaded or erased, and a new game. */
void clim_stats_save(int slot);
void clim_stats_load(int slot);
void clim_stats_erase(int slot);
void clim_stats_new(void);

/* Called every frame with a monotonic clock in milliseconds: the time since the last call was played, unless
 * it is too long to be a frame (the machine slept, the app was held) or clim_stats_break came between. */
void clim_stats_tick(uint64_t now_ms);
void clim_stats_break(void);

const ClimStats *clim_stats_now(void);             /* the game being played */
const ClimStats *clim_stats_slot(int slot);        /* what slot 0-3 holds */

#endif
