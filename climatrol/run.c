#include "run.h"
#include "bestiary.h"
#include "bus.h"
#include "frame.h"
#include "map.h"
#include "m68k.h"
#include "mods.h"
#include "music.h"
#include "musicscreen.h"
#include "patch.h"
#include "slots.h"
#include "stats.h"
#include "statscreen.h"
#include "userdir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROM_SIZE CLIM_ROM_BYTES

static uint8_t *rom;
static char load_error[192];

static void load_fail(const char *s) {
    snprintf(load_error, sizeof load_error, "%s", s ? s : "");
    if (s && s[0]) fprintf(stderr, "%s\n", s);
}

const char *clim_load_error(void) { return load_error; }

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

int clim_rom_check(const char *path, char *why, size_t why_n) {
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

int clim_load(const char *rom_path, const char *sram_path) {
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
    /* the game runs from the edition: Rev A with the compiled-in difference applied */
    uint8_t *image = calloc(1, CLIM_EDITION_BYTES);
    char err[192];
    err[0] = 0;
    if (!image || !clim_bps_apply(clim_edition_delta, clim_edition_delta_size, fresh, ROM_SIZE, image,
                                  CLIM_EDITION_BYTES, err, sizeof err)) {
        load_fail(err[0] ? err : "not enough memory");
        free(image);
        free(fresh);
        return 0;
    }
    free(fresh);
    free(rom);
    rom = image;
    memset(&m68k, 0, sizeof m68k);
    m68k_last_ret = 0;
    frame_count = 0;
    memset(bus_sram, 0, sizeof bus_sram);
    bus_sram_dirty = 0;
    bus_pad[0] = bus_pad[1] = 0;
    clim_music_reset();
    clim_map_reset();
    clim_statscreen_reset();
    clim_musicscreen_reset();
    bus_init(rom, CLIM_EDITION_BYTES);
    if (sram_path) {
        size_t m;
        uint8_t *s = read_file(sram_path, &m);
        if (s) {
            if (!bus_sram_import(s, m)) fprintf(stderr, "%s: not an 8 KB or 16 KB save, ignored\n", sram_path);
            free(s);
        }
    }
    clim_slots_bind(sram_path, bus_sram);
    clim_bestiary_bind(sram_path);
    clim_stats_bind(sram_path);
    clim_map_bind(sram_path);
    return 1;
}

int clim_boot_prepare(const char *rom, const char *save_explicit, const char *save_dir,
                      int music_on, const char *music_id,
                      char *save_out, size_t save_n, char *err, size_t err_n) {
    if (err && err_n) err[0] = 0;
    char dir[4096];
    if (music_on && music_id && music_id[0] && clim_mods_music_path(music_id, dir, sizeof dir))
        clim_music_set_folder(dir);
    else
        clim_music_set_folder(NULL);
    if (!save_out || !save_n || !clim_resolve_save_path_in(save_explicit, rom, save_dir, save_out, save_n)) {
        if (err && err_n) snprintf(err, err_n, "Could not choose a save file.");
        return 0;
    }
    return 1;
}

void clim_unload(void) {
    free(rom);
    rom = NULL;
    m68k_rom = NULL;
    m68k_rom_size = 0;
    m68k_rom_fast = 0;
}

void clim_save_sram(const char *path) {
    if (!path || !bus_sram_dirty) return;
    uint8_t out[BUS_SRAM_SIZE];
    size_t n = bus_sram_export(out);
    /* 8 KB packed, same bytes bus_sram_export has always produced. */
    if (clim_write_atomic(path, out, n)) bus_sram_dirty = 0;
    else fprintf(stderr, "could not write %s\n", path);
}

void clim_run(void) {
    m68k.s = 1;
    m68k.imask = 7;
    A(7) = rd32(0);
    m68k_call(rd32(4));
}
