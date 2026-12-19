#include "run.h"
#include "bus.h"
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

int psii_load(const char *rom_path, const char *sram_path) {
    size_t n;
    rom = read_file(rom_path, &n);
    if (!rom) { fprintf(stderr, "cannot read %s\n", rom_path); return 0; }
    if (n != ROM_SIZE) { fprintf(stderr, "%s: %zu bytes; Phantasy Star II (Rev A) is %u\n", rom_path, n, ROM_SIZE); return 0; }
    uint32_t sum = 0;
    for (size_t i = 0x200; i + 1 < n; i += 2) sum += (uint32_t)(rom[i] << 8 | rom[i + 1]);
    if ((sum & 0xFFFF) != 0x3792) {
        fprintf(stderr, "%s: not the USA / Europe Rev A cartridge (header checksum)\n", rom_path);
        return 0;
    }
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
