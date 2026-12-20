/* IPS and BPS appliers. A patch may change data. A patch that writes a byte
 * the recompiler lifted as an instruction is refused: that ROM needs its own
 * build. The ranges are the lifted blocks in code_ranges.h. */
#include "patch.h"
#include "code_ranges.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void say(char *err, size_t n, const char *s) {
    if (err && n) snprintf(err, n, "%s", s);
}

static int in_code(uint32_t off) {
    int lo = 0, hi = (int)PSII_CODE_RANGE_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t a = psii_code_ranges[mid][0], b = psii_code_ranges[mid][1];
        if (off < a) hi = mid - 1;
        else if (off >= b) lo = mid + 1;
        else return 1;
    }
    return 0;
}

static int rev_a(const uint8_t *rom, uint32_t n) {
    if (n != PSII_ROM_BYTES) return 0;
    uint32_t sum = 0;
    for (uint32_t i = 0x200; i + 1 < n; i += 2)
        sum += (uint32_t)(rom[i] << 8 | rom[i + 1]);
    return (sum & 0xFFFF) == 0x3792;
}

static void fix_checksum(uint8_t *rom) {
    uint32_t sum = 0;
    for (uint32_t i = 0x200; i + 1 < PSII_ROM_BYTES; i += 2)
        sum += (uint32_t)(rom[i] << 8 | rom[i + 1]);
    rom[0x18E] = (uint8_t)((sum >> 8) & 0xFF);
    rom[0x18F] = (uint8_t)(sum & 0xFF);
}

static int code_untouched(const uint8_t *src, const uint8_t *dst, char *err, size_t err_n) {
    for (uint32_t i = 0; i < PSII_ROM_BYTES; i++) {
        if (src[i] != dst[i] && in_code(i)) {
            say(err, err_n, "This patch changes the game's code and needs its own build");
            return 0;
        }
    }
    return 1;
}

static int ips_apply(const uint8_t *p, size_t n, uint8_t *rom, uint32_t *size, char *err, size_t err_n) {
    if (n < 8 || memcmp(p, "PATCH", 5)) {
        say(err, err_n, "This isn't an IPS patch.");
        return 0;
    }
    size_t i = 5;
    while (i + 3 <= n) {
        if (!memcmp(p + i, "EOF", 3) && (i + 3 == n || i + 6 == n)) {
            if (i + 6 == n) {
                uint32_t cut = (uint32_t)p[i + 3] << 16 | (uint32_t)p[i + 4] << 8 | p[i + 5];
                if (cut && cut < *size) *size = cut;
            }
            return 1;
        }
        uint32_t off = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2];
        i += 3;
        if (i + 2 > n) break;
        uint32_t len = (uint32_t)p[i] << 8 | p[i + 1];
        i += 2;
        if (len) {
            if (i + len > n) break;
            if (off + len > PSII_ROM_BYTES) {
                say(err, err_n, "This patch changes the ROM's size and needs its own build");
                return 0;
            }
            memcpy(rom + off, p + i, len);
            i += len;
        } else {
            if (i + 3 > n) break;
            uint32_t run = (uint32_t)p[i] << 8 | p[i + 1];
            if (!run || off + run > PSII_ROM_BYTES) {
                say(err, err_n, "This patch changes the ROM's size and needs its own build");
                return 0;
            }
            memset(rom + off, p[i + 2], run);
            i += 3;
        }
    }
    say(err, err_n, "The patch is cut short.");
    return 0;
}

static uint32_t crc32_of(const uint8_t *d, size_t n) {
    static uint32_t table[256];
    if (!table[1]) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static uint32_t le32_at(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int bps_number(const uint8_t *p, size_t end, size_t *i, uint64_t *v) {
    uint64_t data = 0, shift = 1;
    while (*i < end) {
        uint8_t x = p[(*i)++];
        data += (uint64_t)(x & 0x7F) * shift;
        if (x & 0x80) { *v = data; return 1; }
        shift <<= 7;
        data += shift;
        if (shift > ((uint64_t)1 << 56)) return 0;
    }
    return 0;
}

static int bps_apply(const uint8_t *p, size_t n, const uint8_t *src, uint8_t *out, uint32_t *size,
                     char *err, size_t err_n) {
    const char *damaged = "The patch is damaged or cut short.";
    if (n < 4 + 3 + 12 || memcmp(p, "BPS1", 4)) {
        say(err, err_n, "This isn't a BPS patch.");
        return 0;
    }
    if (crc32_of(p, n - 4) != le32_at(p + n - 4)) {
        say(err, err_n, damaged);
        return 0;
    }
    size_t i = 4, end = n - 12;
    uint64_t ssize, tsize, msize;
    if (!bps_number(p, end, &i, &ssize) || !bps_number(p, end, &i, &tsize) ||
        !bps_number(p, end, &i, &msize) || msize > end - i) {
        say(err, err_n, damaged);
        return 0;
    }
    i += (size_t)msize;
    if (ssize != PSII_ROM_BYTES || crc32_of(src, PSII_ROM_BYTES) != le32_at(p + end)) {
        say(err, err_n, "This patch is for a different ROM. It needs the Rev A cartridge.");
        return 0;
    }
    if (tsize != PSII_ROM_BYTES) {
        say(err, err_n, "This patch changes the ROM's size and needs its own build");
        return 0;
    }
    uint64_t op = 0, sro = 0, tro = 0;
    while (i < end) {
        uint64_t d, len, off;
        if (!bps_number(p, end, &i, &d)) { say(err, err_n, damaged); return 0; }
        len = (d >> 2) + 1;
        if (op + len > tsize) { say(err, err_n, damaged); return 0; }
        switch (d & 3) {
        case 0:
            if (op + len > ssize) { say(err, err_n, damaged); return 0; }
            memcpy(out + op, src + op, (size_t)len);
            break;
        case 1:
            if (len > end - i) { say(err, err_n, damaged); return 0; }
            memcpy(out + op, p + i, (size_t)len);
            i += (size_t)len;
            break;
        case 2:
            if (!bps_number(p, end, &i, &off)) { say(err, err_n, damaged); return 0; }
            if (off & 1) {
                if ((off >> 1) > sro) { say(err, err_n, damaged); return 0; }
                sro -= off >> 1;
            } else sro += off >> 1;
            if (sro + len > ssize) { say(err, err_n, damaged); return 0; }
            memcpy(out + op, src + sro, (size_t)len);
            sro += len;
            break;
        default:
            if (!bps_number(p, end, &i, &off)) { say(err, err_n, damaged); return 0; }
            if (off & 1) {
                if ((off >> 1) > tro) { say(err, err_n, damaged); return 0; }
                tro -= off >> 1;
            } else tro += off >> 1;
            for (uint64_t k = 0; k < len; k++) {
                if (tro >= op + k) { say(err, err_n, damaged); return 0; }
                out[op + k] = out[tro++];
            }
            break;
        }
        op += len;
    }
    if (op != tsize || crc32_of(out, (size_t)tsize) != le32_at(p + end + 4)) {
        say(err, err_n, "The patch did not apply cleanly.");
        return 0;
    }
    *size = (uint32_t)tsize;
    return 1;
}

int psii_patch_rom(const uint8_t *rom, uint32_t rom_size, const uint8_t *patch, size_t patch_len,
                   uint8_t **out_rom, char *err, size_t err_n) {
    if (out_rom) *out_rom = NULL;
    if (!rom || !patch || !out_rom) {
        say(err, err_n, "The patch could not be read.");
        return 0;
    }
    if (!rev_a(rom, rom_size)) {
        say(err, err_n, "That file is not the Rev A rebuild.");
        return 0;
    }
    uint8_t *out = malloc(PSII_ROM_BYTES);
    if (!out) {
        say(err, err_n, "The patch could not be applied.");
        return 0;
    }
    memcpy(out, rom, PSII_ROM_BYTES);
    uint32_t size = PSII_ROM_BYTES;
    int ok;
    if (patch_len >= 4 && !memcmp(patch, "BPS1", 4))
        ok = bps_apply(patch, patch_len, rom, out, &size, err, err_n);
    else
        ok = ips_apply(patch, patch_len, out, &size, err, err_n);
    if (!ok || size != PSII_ROM_BYTES) {
        if (ok) say(err, err_n, "This patch changes the ROM's size and needs its own build");
        free(out);
        return 0;
    }
    if (!code_untouched(rom, out, err, err_n)) {
        free(out);
        return 0;
    }
    fix_checksum(out);
    *out_rom = out;
    return 1;
}

static uint8_t *read_all(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len < 0 || len > 32 * 1024 * 1024) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t *b = malloc((size_t)len + 1);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) {
        free(b);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *n = (size_t)len;
    return b;
}

int psii_patch_file(const char *rom_path, const char *patch_path, uint8_t **out_rom,
                    char *err, size_t err_n) {
    if (out_rom) *out_rom = NULL;
    size_t rn = 0, pn = 0;
    uint8_t *rom = read_all(rom_path, &rn);
    uint8_t *patch = read_all(patch_path, &pn);
    if (!rom || !patch) {
        say(err, err_n, "The patch could not be read.");
        free(rom);
        free(patch);
        return 0;
    }
    int ok = psii_patch_rom(rom, (uint32_t)rn, patch, pn, out_rom, err, err_n);
    free(rom);
    free(patch);
    return ok;
}

void psii_patch_id(const uint8_t *patch, size_t n, char out[9]) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= patch[i];
        h *= 16777619u;
    }
    snprintf(out, 9, "%08x", h);
}

int psii_edition_save_path(const char *base, const char *patch_path, char *out, size_t n) {
    if (!base || !out || !n) return 0;
    if (!patch_path || !patch_path[0]) {
        int w = snprintf(out, n, "%s", base);
        return w > 0 && (size_t)w < n;
    }
    size_t pn = 0;
    uint8_t *patch = read_all(patch_path, &pn);
    if (!patch) return 0;
    char id[9];
    psii_patch_id(patch, pn, id);
    free(patch);
    const char *dot = strrchr(base, '.');
    const char *slash = strrchr(base, '/');
    int w;
    if (dot && dot > slash && !strcmp(dot, ".sram")) {
        w = snprintf(out, n, "%.*s-%s.sram", (int)(dot - base), base, id);
    } else {
        w = snprintf(out, n, "%s-%s", base, id);
    }
    return w > 0 && (size_t)w < n;
}
