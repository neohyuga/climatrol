#ifndef CLIM_SLOTS_H
#define CLIM_SLOTS_H
#include <stddef.h>
#include <stdint.h>

/* Remember which save file the live SRAM belongs to. Call after a load,
 * with the packed 8 KB image. A null path turns the record off. */
void clim_slots_bind(const char *sram_path, const uint8_t *sram);

/* After a frame in which the game wrote SRAM. Compares each slot with the
 * last copy and stamps the ones that changed. A problem is logged and does
 * not fail the frame. */
void clim_slots_after_frame(int dirty, const uint8_t *sram);

/* When the slot (0-3) was last written, as time() gives it; 0 if not recorded. */
int64_t clim_slots_time(int slot);

#endif
