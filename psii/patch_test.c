/* The BPS applier against a fake Rev A image. No window and no cartridge file. */
#include "patch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;

static void expect(const char *name, int got, int want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
    fails++;
}

static void expect_str(const char *name, const char *got, const char *want) {
    if (got && want && !strcmp(got, want)) return;
    fprintf(stderr, "FAIL %s: got [%s] want [%s]\n", name, got ? got : "(null)", want ? want : "(null)");
    fails++;
}

static uint8_t *fake_rom(void) {
    uint8_t *rom = calloc(1, PSII_ROM_BYTES);
    if (!rom) return NULL;
    rom[0x200] = 0x37;
    rom[0x201] = 0x92;
    return rom;
}

static void push(uint8_t **b, size_t *n, size_t *cap, uint8_t x) {
    if (*n + 1 > *cap) {
        size_t c = *cap ? *cap * 2 : 64;
        uint8_t *g = realloc(*b, c);
        if (!g) return;
        *b = g;
        *cap = c;
    }
    (*b)[(*n)++] = x;
}

static void emit_num(uint8_t **b, size_t *n, size_t *cap, uint64_t v) {
    for (;;) {
        uint8_t x = (uint8_t)(v & 0x7F);
        v >>= 7;
        if (v == 0) {
            push(b, n, cap, (uint8_t)(x | 0x80));
            return;
        }
        push(b, n, cap, x);
        v -= 1;
    }
}

static uint32_t crc32_of(const uint8_t *d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

static void le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* SourceRead up to the byte, TargetRead that byte, SourceRead the rest. */
static uint8_t *bps_one(const uint8_t *src, uint32_t off, uint8_t value, int bad_source, size_t *n) {
    uint8_t *b = NULL;
    size_t len = 0, cap = 0;
    push(&b, &len, &cap, 'B');
    push(&b, &len, &cap, 'P');
    push(&b, &len, &cap, 'S');
    push(&b, &len, &cap, '1');
    emit_num(&b, &len, &cap, PSII_ROM_BYTES);
    emit_num(&b, &len, &cap, PSII_ROM_BYTES);
    emit_num(&b, &len, &cap, 0);
    /* Length in a BPS action is (n >> 2) + 1, so a copy of N bytes is (N - 1) << 2. */
    emit_num(&b, &len, &cap, ((uint64_t)(off - 1) << 2) | 0);
    emit_num(&b, &len, &cap, 1);
    push(&b, &len, &cap, value);
    emit_num(&b, &len, &cap, ((uint64_t)(PSII_ROM_BYTES - off - 2) << 2) | 0);
    uint8_t *target = malloc(PSII_ROM_BYTES);
    if (!b || !target) {
        free(b);
        free(target);
        return NULL;
    }
    memcpy(target, src, PSII_ROM_BYTES);
    target[off] = value;
    uint32_t sc = crc32_of(src, PSII_ROM_BYTES);
    uint32_t tc = crc32_of(target, PSII_ROM_BYTES);
    if (bad_source) sc ^= 0xFFFFFFFFu;
    size_t body = len;
    uint8_t *out = realloc(b, body + 12);
    if (!out) {
        free(b);
        free(target);
        return NULL;
    }
    le32(out + body, sc);
    le32(out + body + 4, tc);
    le32(out + body + 8, 0);
    le32(out + body + 8, crc32_of(out, body + 8));
    free(target);
    *n = body + 12;
    return out;
}

int main(void) {
    uint8_t *rom = fake_rom();
    uint8_t *out = malloc(PSII_ROM_BYTES);
    if (!rom || !out) return 1;
    char err[192];
    size_t n = 0;
    uint8_t *bps = bps_one(rom, 0xA00, 1, 0, &n);
    err[0] = 0;
    expect("apply", psii_bps_apply(bps, n, rom, PSII_ROM_BYTES, out, PSII_ROM_BYTES, err, sizeof err), 1);
    expect("byte", out[0xA00], 1);
    expect("source kept", out[0x200], 0x37);
    expect("wrong size", psii_bps_apply(bps, n, rom, PSII_ROM_BYTES, out, PSII_ROM_BYTES - 1, err, sizeof err), 0);
    expect("cut short", psii_bps_apply(bps, n - 1, rom, PSII_ROM_BYTES, out, PSII_ROM_BYTES, err, sizeof err), 0);
    expect_str("damaged", err, "The patch is damaged or cut short.");
    free(bps);
    bps = bps_one(rom, 0xA00, 1, 1, &n);
    err[0] = 0;
    expect("wrong rom", psii_bps_apply(bps, n, rom, PSII_ROM_BYTES, out, PSII_ROM_BYTES, err, sizeof err), 0);
    expect_str("wrong rom message", err, "The patch is for a different ROM.");
    free(bps);
    free(out);
    free(rom);
    if (fails) return 1;
    fprintf(stderr, "patch ok\n");
    return 0;
}
