#ifndef PSII_PATCH_H
#define PSII_PATCH_H
#include <stddef.h>
#include <stdint.h>

#define PSII_ROM_BYTES 786432u

/* Apply an IPS or BPS patch to a Rev A image.
 * The source must already be the Rev A cartridge (size and checksum).
 * *out_rom is a new buffer of PSII_ROM_BYTES on success. A patch that writes
 * a lifted instruction, or that changes the ROM's size, is refused. The
 * header checksum word is updated so the game's own check still passes. */
int psii_patch_rom(const uint8_t *rom, uint32_t rom_size, const uint8_t *patch, size_t patch_len,
                   uint8_t **out_rom, char *err, size_t err_n);

/* Read the patch file and apply it. Same refusal rules as psii_patch_rom. */
int psii_patch_file(const char *rom_path, const char *patch_path, uint8_t **out_rom,
                    char *err, size_t err_n);

/* Eight hex digits from the patch bytes. out needs 9 bytes. */
void psii_patch_id(const uint8_t *patch, size_t n, char out[9]);

/* base is the English save path. When patch_path is set, out names a
 * different file so a translation does not open that save. 0 if the patch
 * cannot be read or the path does not fit. */
int psii_edition_save_path(const char *base, const char *patch_path, char *out, size_t n);

#endif
