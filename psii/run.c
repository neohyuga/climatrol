#include "run.h"
#include "bus.h"
#include "cheats.h"
#include "frame.h"
#include "m68k.h"
#include "mods.h"
#include "music.h"
#include "patch.h"
#include "slots.h"
#include "userdir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROM_SIZE 786432u

static uint8_t *rom;
static char patch_path[4096];
static char load_error[192];

static void load_fail(const char *s) {
    snprintf(load_error, sizeof load_error, "%s", s ? s : "");
    if (s && s[0]) fprintf(stderr, "%s\n", s);
}

void psii_load_set_patch(const char *path) {
    patch_path[0] = 0;
    if (!path || !path[0]) return;
    snprintf(patch_path, sizeof patch_path, "%s", path);
}

const char *psii_load_error(void) { return load_error; }

static uint8_t *read_file(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)len + 1);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(b); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return b;
}

static int rom_ok(const uint8_t *b, size_t n) {
    if (n != ROM_SIZE) return 0;
    uint32_t sum = 0;
    for (size_t i = 0x200; i + 1 < n; i += 2) sum += (uint32_t)(b[i] << 8 | b[i + 1]);
    return (sum & 0xFFFF) == 0x3792;
}

int psii_rom_check(const char *path, char *why, size_t why_n) {
    if (why && why_n) why[0] = 0;
    size_t n = 0;
    uint8_t *b = read_file(path, &n);
    if (!b) {
        if (why && why_n) snprintf(why, why_n, "Cannot read that file.");
        return 0;
    }
    int ok = 1;
    if (n != ROM_SIZE) {
        if (why && why_n)
            snprintf(why, why_n,
                     "That file is %zu bytes. Phantasy Star II (Rev A) is %u bytes (SHA-1 0711080e968490a6b8c5fafbb9db3e62ba597231).",
                     n, ROM_SIZE);
        ok = 0;
    } else if (!rom_ok(b, n)) {
        if (why && why_n)
            snprintf(why, why_n,
                     "That file is not the Rev A rebuild (SHA-1 0711080e968490a6b8c5fafbb9db3e62ba597231).");
        ok = 0;
    }
    free(b);
    return ok;
}

int psii_load(const char *rom_path, const char *sram_path) {
    load_error[0] = 0;
    size_t n;
    uint8_t *fresh = read_file(rom_path, &n);
    if (!fresh) {
        load_fail("cannot read the ROM");
        return 0;
    }
    if (n != ROM_SIZE) {
        char msg[192];
        snprintf(msg, sizeof msg, "%s: %zu bytes; Phantasy Star II (Rev A) is %u", rom_path, n, ROM_SIZE);
        load_fail(msg);
        free(fresh);
        return 0;
    }
    if (!rom_ok(fresh, n)) {
        load_fail("not the USA / Europe Rev A cartridge (header checksum)");
        free(fresh);
        return 0;
    }
    uint8_t *image = fresh;
    uint32_t image_n = (uint32_t)n;
    if (patch_path[0]) {
        uint8_t *patched = NULL;
        char err[192];
        err[0] = 0;
        if (!psii_patch_file(rom_path, patch_path, &patched, err, sizeof err)) {
            load_fail(err[0] ? err : "The patch could not be applied.");
            free(fresh);
            return 0;
        }
        free(fresh);
        image = patched;
        image_n = PSII_ROM_BYTES;
    }
    free(rom);
    rom = image;
    memset(&m68k, 0, sizeof m68k);
    m68k_last_ret = 0;
    frame_count = 0;
    memset(bus_sram, 0, sizeof bus_sram);
    bus_sram_dirty = 0;
    bus_pad[0] = bus_pad[1] = 0;
    psii_cheat_reset();
    psii_music_reset();
    bus_init(rom, image_n);
    if (sram_path) {
        size_t m;
        uint8_t *s = read_file(sram_path, &m);
        if (s) {
            if (!bus_sram_import(s, m)) fprintf(stderr, "%s: not an 8 KB or 16 KB save, ignored\n", sram_path);
            free(s);
        }
    }
    psii_slots_bind(sram_path, bus_sram);
    return 1;
}

int psii_choose_save(const char *explicit, const char *rom, const char *save_dir,
                     int xlat_on, const char *xlat_id, char *out, size_t n) {
    if (!psii_resolve_save_path_in(explicit, rom, save_dir, out, n)) return 0;
    if (explicit && explicit[0]) return 1;
    if (!xlat_on || !xlat_id || !xlat_id[0]) return 1;
    char patch[4096];
    if (!psii_mods_xlat_path(xlat_id, patch, sizeof patch)) return 1;
    char edition[4096];
    if (!psii_edition_save_path(out, patch, edition, sizeof edition)) return 0;
    if (strlen(edition) + 1 > n) return 0;
    memcpy(out, edition, strlen(edition) + 1);
    return 1;
}

int psii_boot_prepare(const char *rom, const char *save_explicit, const char *save_dir,
                      int music_on, const char *music_id, int xlat_on, const char *xlat_id,
                      char *save_out, size_t save_n, char *err, size_t err_n) {
    if (err && err_n) err[0] = 0;
    if (music_on && music_id && music_id[0]) {
        char dir[4096];
        if (psii_mods_music_path(music_id, dir, sizeof dir)) psii_music_set_folder(dir);
        else psii_music_set_folder(NULL);
    } else {
        psii_music_set_folder(NULL);
    }
    if (xlat_on && xlat_id && xlat_id[0]) {
        char patch[4096];
        char why[192];
        why[0] = 0;
        if (!psii_mods_xlat_path(xlat_id, patch, sizeof patch)) {
            psii_load_set_patch(NULL);
            if (err && err_n) snprintf(err, err_n, "That translation is not installed.");
            return 0;
        }
        uint8_t *img = NULL;
        if (!rom || !psii_patch_file(rom, patch, &img, why, sizeof why)) {
            psii_load_set_patch(NULL);
            if (err && err_n) snprintf(err, err_n, "%s", why[0] ? why : "The patch could not be applied.");
            return 0;
        }
        free(img);
        psii_load_set_patch(patch);
    } else {
        psii_load_set_patch(NULL);
    }
    if (!save_out || !save_n ||
        !psii_choose_save(save_explicit, rom, save_dir, xlat_on, xlat_id, save_out, save_n)) {
        if (err && err_n) snprintf(err, err_n, "Could not choose a save file.");
        return 0;
    }
    return 1;
}

void psii_unload(void) {
    free(rom);
    rom = NULL;
    m68k_rom = NULL;
    m68k_rom_size = 0;
    m68k_rom_fast = 0;
}

void psii_save_sram(const char *path) {
    if (!path || !bus_sram_dirty) return;
    uint8_t out[BUS_SRAM_SIZE];
    size_t n = bus_sram_export(out);
    /* 8 KB packed, same bytes bus_sram_export has always produced. */
    if (psii_write_atomic(path, out, n)) bus_sram_dirty = 0;
    else fprintf(stderr, "could not write %s\n", path);
}

void psii_run(void) {
    m68k.s = 1;
    m68k.imask = 7;
    A(7) = rd32(0);
    m68k_call(rd32(4));
}
