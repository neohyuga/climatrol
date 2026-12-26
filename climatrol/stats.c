/* See stats.h. File: "CLIMSTA1", then for each of the four slots, big-endian: time in ms (8 bytes), meseta (8),
 * battles entered, won, retreated from and lost, and steps (4 each). */
#include "stats.h"
#include "userdir.h"

#include <stdio.h>
#include <string.h>

#define N_SLOTS 4
#define SLOT_BYTES (2 * 8 + 5 * 4)
#define FILE_BYTES (8 + N_SLOTS * SLOT_BYTES)
#define LONGEST_FRAME_MS 500

static ClimStats live, slots[N_SLOTS];
static int current = -1;                /* the slot the game was last loaded from or saved to */
static uint64_t last_tick;
static uint16_t mst_high;
static char path[4200];

static void put(uint8_t **p, uint64_t v, int bytes) {
    while (bytes--) *(*p)++ = (uint8_t)(v >> (bytes * 8));
}

static uint64_t get(const uint8_t **p, int bytes) {
    uint64_t v = 0;
    while (bytes--) v = v << 8 | *(*p)++;
    return v;
}

static void write_file(void) {
    if (!path[0]) return;
    uint8_t out[FILE_BYTES], *p = out + 8;
    memcpy(out, "CLIMSTA1", 8);
    for (int s = 0; s < N_SLOTS; s++) {
        put(&p, slots[s].ms, 8);
        put(&p, slots[s].mst, 8);
        put(&p, slots[s].entered, 4);
        put(&p, slots[s].won, 4);
        put(&p, slots[s].retreated, 4);
        put(&p, slots[s].lost, 4);
        put(&p, slots[s].steps, 4);
    }
    if (!clim_write_atomic(path, out, sizeof out)) fprintf(stderr, "stats: could not write %s\n", path);
}

static void read_file(void) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    uint8_t in[FILE_BYTES + 1];
    size_t n = fread(in, 1, sizeof in, f);
    fclose(f);
    if (n != FILE_BYTES || memcmp(in, "CLIMSTA1", 8)) {
        fprintf(stderr, "stats: %s is not a statistics file, ignored\n", path);
        return;
    }
    const uint8_t *p = in + 8;
    for (int s = 0; s < N_SLOTS; s++) {
        slots[s].ms = get(&p, 8);
        slots[s].mst = get(&p, 8);
        slots[s].entered = (uint32_t)get(&p, 4);
        slots[s].won = (uint32_t)get(&p, 4);
        slots[s].retreated = (uint32_t)get(&p, 4);
        slots[s].lost = (uint32_t)get(&p, 4);
        slots[s].steps = (uint32_t)get(&p, 4);
    }
}

void clim_stats_bind(const char *sram_path) {
    memset(&live, 0, sizeof live);
    memset(slots, 0, sizeof slots);
    current = -1;
    last_tick = 0;
    mst_high = 0;
    path[0] = 0;
    if (!sram_path || !sram_path[0]) return;
    if ((size_t)snprintf(path, sizeof path, "%s.stats", sram_path) >= sizeof path) {
        path[0] = 0;
        return;
    }
    read_file();
}

void clim_stats_write(uint32_t address, uint16_t value) {
    switch (address) {
    case CLIM_STATS_EVENT:
        if (value == CLIM_STATS_ENTERED) live.entered++;
        else if (value == CLIM_STATS_WON) live.won++;
        else if (value == CLIM_STATS_RETREATED) live.retreated++;
        else if (value == CLIM_STATS_LOST) {
            live.lost++;
            if (current >= 0) {                 /* only the loss: the rest is as saved */
                slots[current].lost = live.lost;
                write_file();
            }
        }
        break;
    case CLIM_STATS_STEP: live.steps++; break;
    case CLIM_STATS_MST_HI: mst_high = value; break;
    case CLIM_STATS_MST_LO: live.mst += (uint32_t)mst_high << 16 | value; break;
    }
}

void clim_stats_save(int slot) {
    if (slot < 0 || slot >= N_SLOTS) return;
    slots[slot] = live;
    current = slot;
    write_file();
}

void clim_stats_load(int slot) {
    if (slot < 0 || slot >= N_SLOTS) return;
    live = slots[slot];
    current = slot;
}

void clim_stats_erase(int slot) {
    if (slot < 0 || slot >= N_SLOTS) return;
    memset(&slots[slot], 0, sizeof slots[slot]);
    if (current == slot) current = -1;
    write_file();
}

void clim_stats_new(void) {
    memset(&live, 0, sizeof live);
    current = -1;
}

void clim_stats_tick(uint64_t now_ms) {
    if (last_tick && now_ms > last_tick && now_ms - last_tick <= LONGEST_FRAME_MS) live.ms += now_ms - last_tick;
    last_tick = now_ms;
}

void clim_stats_break(void) { last_tick = 0; }

const ClimStats *clim_stats_now(void) { return &live; }

const ClimStats *clim_stats_slot(int slot) {
    static const ClimStats none;
    return slot >= 0 && slot < N_SLOTS ? &slots[slot] : &none;
}
