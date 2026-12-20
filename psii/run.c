#include "run.h"
#include "bus.h"
#include "cheats.h"
#include "frame.h"
#include "m68k.h"
#include "userdir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROM_SIZE 786432u

static uint8_t *rom;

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
    size_t n;
    uint8_t *fresh = read_file(rom_path, &n);
    if (!fresh) { fprintf(stderr, "cannot read %s\n", rom_path); return 0; }
    if (n != ROM_SIZE) {
        fprintf(stderr, "%s: %zu bytes; Phantasy Star II (Rev A) is %u\n", rom_path, n, ROM_SIZE);
        free(fresh);
        return 0;
    }
    if (!rom_ok(fresh, n)) {
        fprintf(stderr, "%s: not the USA / Europe Rev A cartridge (header checksum)\n", rom_path);
        free(fresh);
        return 0;
    }
    free(rom);
    rom = fresh;
    memset(&m68k, 0, sizeof m68k);
    m68k_last_ret = 0;
    frame_count = 0;
    memset(bus_sram, 0, sizeof bus_sram);
    bus_sram_dirty = 0;
    bus_pad[0] = bus_pad[1] = 0;
    psii_cheat_reset();
    bus_init(rom, (uint32_t)n);
    if (sram_path) {
        size_t m;
        uint8_t *s = read_file(sram_path, &m);
        if (s) {
            if (!bus_sram_import(s, m)) fprintf(stderr, "%s: not an 8 KB or 16 KB save, ignored\n", sram_path);
            free(s);
        }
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
