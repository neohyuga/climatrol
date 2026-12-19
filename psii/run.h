#ifndef PSII_RUN_H
#define PSII_RUN_H
#include <stddef.h>
#include <stdint.h>

/* Load the ROM image (768 KB, checked by the caller), and the battery save if the file exists. */
int  psii_load(const char *rom_path, const char *sram_path);
void psii_save_sram(const char *sram_path);     /* writes the file if the game changed it */
void psii_run(void);                            /* start the game at the reset vector; does not return */
#endif
