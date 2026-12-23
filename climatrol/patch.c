/* The BPS applier: how the Rev A cartridge becomes the game this port runs (climatrol/patch.h). */
#include "patch.h"

#include <stdio.h>
#include <string.h>

static void say(char *err, size_t n, const char *s) {
    if (err && n) snprintf(err, n, "%s", s);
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

int clim_bps_apply(const uint8_t *p, size_t n, const uint8_t *src, uint32_t src_size,
                   uint8_t *out, uint32_t out_size, char *err, size_t err_n) {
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
    if (ssize != src_size || tsize != out_size || crc32_of(src, src_size) != le32_at(p + end)) {
        say(err, err_n, "The patch is for a different ROM.");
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
    return 1;
}
