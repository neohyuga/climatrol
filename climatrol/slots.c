/* Dates for the four save slots. The cartridge stores no clock, so the time a
 * slot last changed lives in <save>.times beside the save. */
#include "slots.h"
#include "userdir.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define SLOT_BYTES 1024
#define N_SLOTS 8

static char bound_path[4096];
static uint8_t shadow[N_SLOTS][SLOT_BYTES];
static int have_shadow;
static int64_t times_of[N_SLOTS];
static int logged;

static void log_once(const char *path) {
    if (logged) return;
    logged = 1;
    fprintf(stderr, "save times: could not update %s\n", path ? path : "(none)");
}

static void sidecar_path(const char *sram, char *out, size_t n) {
    snprintf(out, n, "%s.times", sram);
}

static void load_times(const char *sram) {
    for (int i = 0; i < N_SLOTS; i++) times_of[i] = 0;
    char path[4200];
    sidecar_path(sram, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    char line[128];
    if (!fgets(line, sizeof line, f) || strncmp(line, "CLIM1", 5)) {
        fclose(f);
        return;
    }
    while (fgets(line, sizeof line, f)) {
        int slot = -1;
        long long t = 0;
        if (sscanf(line, "%d %lld", &slot, &t) == 2 && slot >= 0 && slot < N_SLOTS && t > 0)
            times_of[slot] = (int64_t)t;
    }
    fclose(f);
}

static int write_times(const char *sram) {
    char path[4200];
    char body[512];
    sidecar_path(sram, path, sizeof path);
    int used = snprintf(body, sizeof body, "CLIM1\n");
    if (used < 0) return 0;
    for (int i = 0; i < N_SLOTS && used < (int)sizeof body; i++) {
        int w = snprintf(body + used, sizeof body - (size_t)used, "%d %lld\n", i, (long long)times_of[i]);
        if (w < 0 || used + w >= (int)sizeof body) return 0;
        used += w;
    }
    if (!clim_write_atomic(path, body, (size_t)used)) {
        log_once(path);
        return 0;
    }
    return 1;
}

static void snapshot(const uint8_t *sram) {
    for (int i = 0; i < N_SLOTS; i++)
        memcpy(shadow[i], sram + i * SLOT_BYTES, SLOT_BYTES);
    have_shadow = 1;
}

void clim_slots_bind(const char *sram_path, const uint8_t *sram) {
    bound_path[0] = 0;
    have_shadow = 0;
    logged = 0;
    for (int i = 0; i < N_SLOTS; i++) times_of[i] = 0;
    if (!sram_path || !sram_path[0] || !sram) return;
    if (strlen(sram_path) + 8 >= sizeof bound_path) {
        log_once(sram_path);
        return;
    }
    snprintf(bound_path, sizeof bound_path, "%s", sram_path);
    load_times(bound_path);
    snapshot(sram);
}

void clim_slots_after_frame(int dirty, const uint8_t *sram) {
    if (!dirty || !sram || !bound_path[0]) return;
    if (!have_shadow) snapshot(sram);
    int changed = 0;
    time_t now = time(NULL);
    for (int i = 0; i < N_SLOTS; i++) {
        uint8_t *slot = (uint8_t *)sram + i * SLOT_BYTES;
        if (memcmp(shadow[i], slot, SLOT_BYTES) == 0) continue;
        memcpy(shadow[i], slot, SLOT_BYTES);
        if (now > 0) {
            /* Slots 4-7 are the backups of 0-3, written in the same save.
             * A change to either copy dates the slot the list shows. */
            int shown = i < 4 ? i : i - 4;
            times_of[shown] = (int64_t)now;
            if (shown != i) times_of[i] = (int64_t)now;
            changed = 1;
        }
    }
    if (changed) write_times(bound_path);
}

int64_t clim_slots_time(int slot) {
    return slot >= 0 && slot < N_SLOTS / 2 ? times_of[slot] : 0;
}
