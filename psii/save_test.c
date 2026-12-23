/* Checks the save directory, the one-time copy, the atomic write, and one
 * in-game save. Run on copies:
 *
 *   psii_save_test rom.bin save.sram
 *
 * The in-game part loads the save the way a player continues, then calls the
 * game's own SaveData ($D610) and checks the file that lands in a temporary
 * XDG_DATA_HOME. Nothing here writes to the path you pass in.
 */
#include "bus.h"
#include "diag.h"
#include "frame.h"
#include "m68k.h"
#include "run.h"
#include "sound.h"
#include "userdir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char save_path[4096];
static char legacy_path[4096];
static uint8_t legacy_before[8192];
static int loaded;

static int fail(const char *msg) {
    fprintf(stderr, "FAIL: %s\n", msg);
    return 0;
}

static int read_all(const char *path, uint8_t *dst, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(dst, 1, n, f) == n && fgetc(f) == EOF;
    fclose(f);
    return ok;
}

static int write_all(const char *path, const uint8_t *src, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(src, 1, n, f) == n;
    fclose(f);
    return ok;
}

static int copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) ok = 0;
    if (fclose(out) != 0) ok = 0;
    fclose(in);
    return ok;
}

static int test_paths(void) {
    char tmpl[] = "/tmp/psii-paths-XXXXXX";
    if (!mkdtemp(tmpl)) return fail("mkdtemp");
    char xdg[256], rom[256], legacy[256], out[4096];
    snprintf(xdg, sizeof xdg, "%s/xdg", tmpl);
    snprintf(rom, sizeof rom, "%s/game.bin", tmpl);
    snprintf(legacy, sizeof legacy, "%s/game.bin.sram", tmpl);
    uint8_t body[8192];
    for (int i = 0; i < 8192; i++) body[i] = (uint8_t)(i * 3 + 1);
    if (!write_all(legacy, body, sizeof body)) return fail("write legacy");
    setenv("XDG_DATA_HOME", xdg, 1);
    if (!psii_resolve_save_path(NULL, rom, out, sizeof out)) return fail("resolve");
    char expect[512];
    snprintf(expect, sizeof expect, "%s/psii-recomp/" PSII_SAVE_NAME, xdg);
    if (strcmp(out, expect) != 0) return fail("default path");
    uint8_t got[8192];
    if (!read_all(out, got, sizeof got) || memcmp(got, body, sizeof body) != 0)
        return fail("migrated bytes");
    if (!read_all(legacy, got, sizeof got) || memcmp(got, body, sizeof body) != 0)
        return fail("legacy was modified");

    body[0] = 0xFF;
    if (!write_all(legacy, body, sizeof body)) return fail("rewrite legacy");
    if (!psii_resolve_save_path(NULL, rom, out, sizeof out)) return fail("resolve again");
    if (!read_all(out, got, sizeof got) || got[0] == 0xFF) return fail("copied twice");

    char explicit[256];
    snprintf(explicit, sizeof explicit, "%s/chosen.sram", tmpl);
    if (!psii_resolve_save_path(explicit, rom, out, sizeof out) || strcmp(out, explicit) != 0)
        return fail("explicit path");
    if (access(explicit, F_OK) == 0) return fail("explicit path was created");

    uint8_t wide[16384];
    for (int i = 0; i < 16384; i++) wide[i] = (uint8_t)(i + 7);
    char wide_legacy[256], wide_rom[256];
    snprintf(wide_rom, sizeof wide_rom, "%s/wide.bin", tmpl);
    snprintf(wide_legacy, sizeof wide_legacy, "%s/wide.bin.sram", tmpl);
    if (!write_all(wide_legacy, wide, sizeof wide)) return fail("write 16 KB");
    unlink(expect);
    if (!psii_resolve_save_path(NULL, wide_rom, out, sizeof out)) return fail("resolve 16 KB");
    uint8_t wide_got[16384];
    if (!read_all(out, wide_got, sizeof wide_got) || memcmp(wide_got, wide, sizeof wide) != 0)
        return fail("16 KB copy");

    char *home = getenv("HOME");
    char home_keep[4096];
    home_keep[0] = 0;
    if (home) snprintf(home_keep, sizeof home_keep, "%s", home);
    unsetenv("XDG_DATA_HOME");
    unsetenv("HOME");
    if (!psii_resolve_save_path(NULL, rom, out, sizeof out)) return fail("resolve without home");
    snprintf(expect, sizeof expect, "%s.sram", rom);
    if (strcmp(out, expect) != 0) return fail("fallback path");
    if (home_keep[0]) setenv("HOME", home_keep, 1);
    fprintf(stderr, "path checks ok\n");
    return 1;
}

static int test_atomic(void) {
    char tmpl[] = "/tmp/psii-atomic-XXXXXX";
    if (!mkdtemp(tmpl)) return fail("mkdtemp atomic");
    static uint8_t dummy[16];
    bus_init(dummy, sizeof dummy);
    memset(bus_sram, 0, sizeof bus_sram);
    bus_sram_dirty = 0;
    bus_wr8(0x200000, 0x99);                /* even address: not a save byte */
    if (bus_sram_dirty) return fail("even address marked the save dirty");
    bus_wr8(0x200001, 0x11);
    bus_wr8(0x200003, 0x22);
    if (!bus_sram_dirty) return fail("odd address did not mark the save dirty");
    char path[256];
    snprintf(path, sizeof path, "%s/out.sram", tmpl);
    psii_save_sram(path);
    if (bus_sram_dirty) return fail("dirty flag stayed set");
    uint8_t got[8192];
    if (!read_all(path, got, sizeof got) || got[0] != 0x11 || got[1] != 0x22 || got[2] != 0)
        return fail("atomic file contents");
    bus_wr8(0x200005, 0x33);
    psii_save_sram(path);
    if (!read_all(path, got, sizeof got) || got[0] != 0x11 || got[1] != 0x22 || got[2] != 0x33)
        return fail("second write did not replace the file");

    uint8_t wide[16384];
    memset(wide, 0, sizeof wide);
    wide[1] = 0xAB;
    wide[3] = 0xCD;
    if (!bus_sram_import(wide, sizeof wide) || bus_sram[0] != 0xAB || bus_sram[1] != 0xCD)
        return fail("16 KB import");
    if (bus_sram_import(got, 100)) return fail("short file was accepted");
    fprintf(stderr, "atomic write ok\n");
    return 1;
}

void platform_audio(const int16_t *s, int n) { (void)s; (void)n; }

void platform_fatal(const char *report) {
    fprintf(stderr, "FATAL: %s\n", report);
    exit(1);
}

void platform_frame(const uint32_t *px, int w, int h) {
    (void)px; (void)w; (void)h;
    long n = (long)frame_count;
    uint8_t pad = 0;
    /* title, Continue, then through the Data Memory clerk until the field */
    if ((n + 1 >= 600 && n + 1 < 604) || (n + 1 >= 780 && n + 1 < 784)) pad |= PAD_START;
    for (long at = 960; at <= 1860; at += 180)
        if (n + 1 >= at && n + 1 < at + 4) pad |= PAD_C;
    bus_pad[0] = pad;
    if (!loaded && frame_count >= 2000 && memcmp(m68k_ram + 0xC000, bus_sram, 32) == 0) {
        loaded = 1;
        uint8_t neu = (uint8_t)(m68k_ram[0xC010] ^ 0x5A);
        if (!neu) neu = 1;
        fprintf(stderr, "continue loaded the save at frame %llu\n", (unsigned long long)frame_count);
        m68k_ram[0xC010] = neu;
        D(5) = 0;
        m68k_call(0xD610u);
        if (bus_sram[0x10] != neu) {
            fprintf(stderr, "FAIL: SaveData stored %02x, expected %02x\n", bus_sram[0x10], neu);
            exit(1);
        }
        psii_save_sram(save_path);
        if (bus_sram_dirty) { fprintf(stderr, "FAIL: save file was not written\n"); exit(1); }
        uint8_t disk[8192];
        if (!read_all(save_path, disk, sizeof disk) || memcmp(disk, bus_sram, sizeof disk) != 0) {
            fprintf(stderr, "FAIL: file does not match the save RAM\n");
            exit(1);
        }
        unsigned sum = 0;
        for (int i = 0; i < 0x39E; i++) sum += disk[i];
        unsigned stored = (unsigned)(disk[0x39E] << 8 | disk[0x39F]);
        if ((sum & 0xFFFF) != stored) {
            fprintf(stderr, "FAIL: slot checksum %04x, file has %04x\n", sum & 0xFFFF, stored);
            exit(1);
        }
        uint8_t again[8192];
        memset(bus_sram, 0xFF, sizeof bus_sram);
        if (!bus_sram_import(disk, sizeof disk) || memcmp(bus_sram, disk, sizeof disk) != 0) {
            fprintf(stderr, "FAIL: reload\n");
            exit(1);
        }
        if (!read_all(legacy_path, again, sizeof again) || memcmp(again, legacy_before, sizeof again) != 0) {
            fprintf(stderr, "FAIL: the old save file changed\n");
            exit(1);
        }
        fprintf(stderr, "in-game save ok: %s\n", save_path);
        exit(0);
    }
    if (frame_count >= 8000) {
        fprintf(stderr, "FAIL: continue had not loaded the save by frame 8000\n");
        exit(1);
    }
}

static int test_ingame(const char *rom, const char *sram) {
    char tmpl[] = "/tmp/psii-ingame-XXXXXX";
    if (!mkdtemp(tmpl)) return fail("mkdtemp ingame");
    char rom_copy[256], xdg[256];
    snprintf(rom_copy, sizeof rom_copy, "%s/psii.bin", tmpl);
    snprintf(legacy_path, sizeof legacy_path, "%s/psii.bin.sram", tmpl);
    snprintf(xdg, sizeof xdg, "%s/xdg", tmpl);
    if (!copy_file(rom, rom_copy) || !copy_file(sram, legacy_path)) return fail("copy rom or save");
    if (!read_all(legacy_path, legacy_before, sizeof legacy_before)) return fail("read legacy");
    int nonzero = 0;
    for (int i = 0; i < 32; i++) if (legacy_before[i]) nonzero = 1;
    if (!nonzero) return fail("save starts with 32 zero bytes; the load check would be ambiguous");
    setenv("XDG_DATA_HOME", xdg, 1);
    if (!psii_resolve_save_path(NULL, rom_copy, save_path, sizeof save_path)) return fail("resolve ingame");
    uint8_t migrated[8192];
    if (!read_all(save_path, migrated, sizeof migrated) || memcmp(migrated, legacy_before, sizeof migrated) != 0)
        return fail("ingame migration");
    fprintf(stderr, "running the game from %s\n", save_path);
    if (!psii_load(rom_copy, save_path)) return fail("load");
    psii_run();
    return fail("the game returned");
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: psii_save_test rom.bin save.sram\n");
        return 2;
    }
    if (!test_paths() || !test_atomic()) return 1;
    return test_ingame(argv[1], argv[2]) ? 0 : 1;
}
