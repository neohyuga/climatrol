#ifndef PSII_RUN_H
#define PSII_RUN_H
#include <stddef.h>
#include <stdint.h>

/* Load the ROM image (768 KB) and the battery save if the file exists.
 * A failed load frees what it read and leaves any previous cartridge in place
 * only when the new file could not be read; a checksum failure frees the new
 * image and does not replace the old one. */
int  psii_load(const char *rom_path, const char *sram_path);
void psii_unload(void);                         /* free the cartridge so the game can start again */
/* The next psii_load applies this IPS or BPS file in memory. NULL clears it.
 * The base ROM is still checked as Rev A. A patched image is not checked again. */
void psii_load_set_patch(const char *path);
/* One line from the last failed psii_load, or "". */
const char *psii_load_error(void);
/* Save path the game will use. An explicit path is kept. A translation that
 * is on and installed is given its own file, so it does not open the English save. */
int psii_choose_save(const char *explicit, const char *rom, const char *save_dir,
                     int xlat_on, const char *xlat_id, char *out, size_t n);
/* Point the music player and the patcher at the Mods choices, and write the
 * save path. music_on or xlat_on clear of a choice applies nothing.
 * 0 and a line in err: do not start. */
int psii_boot_prepare(const char *rom, const char *save_explicit, const char *save_dir,
                      int music_on, const char *music_id, int xlat_on, const char *xlat_id,
                      char *save_out, size_t save_n, char *err, size_t err_n);
/* 1 when the file is 786432 bytes and the header checksum matches Rev A.
 * why, when set, receives one line and nothing is printed. */
int  psii_rom_check(const char *path, char *why, size_t why_n);
void psii_save_sram(const char *sram_path);     /* writes the file if the game changed it */
void psii_run(void);                            /* start the game at the reset vector; does not return */
#endif
