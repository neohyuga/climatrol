/* See bestiary.h. File: "CLIMBST1", then for each of the four slots 129 big-endian 16-bit counts and
 * 17 bytes of "met" bits. */
#include "bestiary.h"
#include "userdir.h"

#include <stdio.h>
#include <string.h>

#define N_SLOTS 4
#define MET_BYTES ((CLIM_BESTIARY_IDS + 7) / 8)
#define SLOT_BYTES (CLIM_BESTIARY_IDS * 2 + MET_BYTES)
#define FILE_BYTES (8 + N_SLOTS * SLOT_BYTES)

typedef struct {
    uint16_t kills[CLIM_BESTIARY_IDS];
    uint8_t met[MET_BYTES];
} Counts;

static Counts live, slots[N_SLOTS];
static char path[4200];
static uint16_t selected, nth;

static int is_met(int id) { return live.met[(id - 1) / 8] >> ((id - 1) % 8) & 1; }
static void set_met(int id) { live.met[(id - 1) / 8] |= (uint8_t)(1 << ((id - 1) % 8)); }
static int valid(int id) { return id >= 1 && id <= CLIM_BESTIARY_IDS; }

static void write_file(void) {
    if (!path[0]) return;
    uint8_t out[FILE_BYTES];
    memcpy(out, "CLIMBST1", 8);
    uint8_t *p = out + 8;
    for (int s = 0; s < N_SLOTS; s++) {
        for (int i = 0; i < CLIM_BESTIARY_IDS; i++) {
            *p++ = (uint8_t)(slots[s].kills[i] >> 8);
            *p++ = (uint8_t)slots[s].kills[i];
        }
        memcpy(p, slots[s].met, MET_BYTES);
        p += MET_BYTES;
    }
    if (!clim_write_atomic(path, out, sizeof out)) fprintf(stderr, "bestiary: could not write %s\n", path);
}

static void read_file(void) {
    FILE *f = fopen(path, "rb");
    if (!f) return;
    uint8_t in[FILE_BYTES + 1];
    size_t n = fread(in, 1, sizeof in, f);
    fclose(f);
    if (n != FILE_BYTES || memcmp(in, "CLIMBST1", 8)) {
        fprintf(stderr, "bestiary: %s is not a counts file, ignored\n", path);
        return;
    }
    const uint8_t *p = in + 8;
    for (int s = 0; s < N_SLOTS; s++) {
        for (int i = 0; i < CLIM_BESTIARY_IDS; i++, p += 2) slots[s].kills[i] = (uint16_t)(p[0] << 8 | p[1]);
        memcpy(slots[s].met, p, MET_BYTES);
        p += MET_BYTES;
    }
}

static uint16_t picture;
static int step;

int clim_bestiary_picture(void) { return picture; }

int clim_bestiary_take_step(void) {
    int taken = step;
    step = 0;
    return taken;
}

void clim_bestiary_bind(const char *sram_path) {
    picture = 0;
    step = 0;
    memset(&live, 0, sizeof live);
    memset(slots, 0, sizeof slots);
    selected = nth = 0;
    path[0] = 0;
    if (!sram_path || !sram_path[0]) return;
    if ((size_t)snprintf(path, sizeof path, "%s.kills", sram_path) >= sizeof path) {
        path[0] = 0;
        return;
    }
    read_file();
}

void clim_bestiary_write(uint32_t address, uint16_t value) {
    switch (address - CLIM_BESTIARY_BASE) {
    case 0x0:
        if (valid(value)) set_met(value);
        break;
    case 0x2:
        if (!valid(value)) break;
        set_met(value);
        if (live.kills[value - 1] < CLIM_BESTIARY_MAX) live.kills[value - 1]++;
        break;
    case 0x4:
        if (value < N_SLOTS) { slots[value] = live; write_file(); }
        break;
    case 0x6:
        if (value < N_SLOTS) live = slots[value];
        break;
    case 0x8:
        if (value < N_SLOTS) { memset(&slots[value], 0, sizeof slots[value]); write_file(); }
        break;
    case 0xA:
        memset(&live, 0, sizeof live);
        break;
    case 0xC: selected = value; break;
    case 0xE: nth = value; break;
    case 0x12: picture = value; break;
    case 0x14: step += (int16_t)value; break;
    }
}

uint16_t clim_bestiary_read(uint32_t address) {
    switch (address - CLIM_BESTIARY_BASE) {
    case 0xC:
        return valid(selected) ? live.kills[selected - 1] : 0;
    case 0x12: return picture;
    case 0xE: {
        int left = nth;
        for (int id = 1; id <= CLIM_BESTIARY_IDS; id++)
            if (is_met(id) && left-- == 0) return (uint16_t)id;
        return 0;
    }
    case 0x10: {
        int total = 0;
        for (int id = 1; id <= CLIM_BESTIARY_IDS; id++) total += is_met(id);
        return (uint16_t)total;
    }
    }
    return 0;
}
