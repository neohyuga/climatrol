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

/* One slot as the Modern save screen draws it, from the live SRAM (the packed 8 KB image) and the dates this
 * run has. The same slot test as psii_slots_describe. */
typedef struct {
    int present;
    int newest;          /* the slot written last, by the recorded dates */
    int dated;
    int members;         /* 0 to 5 */
    char names[5][8];
    int levels[5];
    int planet;          /* 0 Motavia, 1 Dezolis, 2 Algo */
    int lead;            /* first member's character id, or -1 when the slot is empty */
    char when[32];       /* "unknown" or a local time, YYYY-MM-DD HH:MM */
} PsiiSlotCard;

void psii_slots_cards(const uint8_t *sram, PsiiSlotCard out[4]);

/* Charset index to ASCII, from the same table the slot names use. 0x00 is a space. 0xC4 is the string
 * terminator and also lands on a space in the table, so a reader stops on 0xC4 before calling this. */
int psii_glyph_char(unsigned g);

#endif
