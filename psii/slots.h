#ifndef PSII_SLOTS_H
#define PSII_SLOTS_H
#include <stddef.h>
#include <stdint.h>

/* Remember which save file the live SRAM belongs to. Call after a load,
 * with the packed 8 KB image. A null path turns the record off. */
void psii_slots_bind(const char *sram_path, const uint8_t *sram);

/* After a frame in which the game wrote SRAM. Compares each slot with the
 * last copy and stamps the ones that changed. A problem is logged and does
 * not fail the frame. */
void psii_slots_after_frame(int dirty, const uint8_t *sram);

typedef struct {
    int present;
    char title[64];   /* names, level, place */
    char when[32];    /* "unknown" or a local time. Never the file's mtime. */
    int dated;
    int newest;
} PsiiSlotView;

/* Four primary slots from a save file. 0 if the file is missing or not a
 * save. Missing sidecar: every date is "unknown". */
int psii_slots_describe(const char *sram_path, PsiiSlotView out[4]);

#endif
