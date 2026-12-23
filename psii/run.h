#ifndef PSII_RUN_H
#define PSII_RUN_H
#include <stddef.h>
#include <stdint.h>

/* Load the Rev A ROM (768 KB), make the edition from it, and load the battery save if the file exists.
 * A failed load frees what it read and leaves any previous cartridge in place
 * only when the new file could not be read; a checksum failure frees the new
 * image and does not replace the old one. */
int  psii_load(const char *rom_path, const char *sram_path);
void psii_unload(void);                         /* free the cartridge so the game can start again */
/* One line from the last failed psii_load, or "". */
const char *psii_load_error(void);
/* Point the music player at the chosen pack and write the save path (psii_resolve_save_path_in).
 * 0 and a line in err: do not start. */
int psii_boot_prepare(const char *rom, const char *save_explicit, const char *save_dir,
                      int music_on, const char *music_id,
                      char *save_out, size_t save_n, char *err, size_t err_n);
/* 1 when the file is 786432 bytes and the header checksum matches Rev A.
 * why, when set, receives one line and nothing is printed. */
int  psii_rom_check(const char *path, char *why, size_t why_n);
void psii_save_sram(const char *sram_path);     /* writes the file if the game changed it */
void psii_run(void);                            /* start the game at the reset vector; does not return */
#endif
