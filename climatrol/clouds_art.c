/* The cloud pattern and its colours. No game state: clouds_test.c links this alone. */
#include "clouds.h"

#define SIZE CLIM_CLOUD_SIZE

static unsigned lattice(unsigned x, unsigned y, unsigned seed) {
    uint32_t h = x * 374761393u + y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (h ^ (h >> 16)) & 255u;
}

/* Smooth noise, 0..255, repeating every SIZE pixels. cell must divide SIZE. */
static unsigned noise(int x, int y, int cell, unsigned seed) {
    unsigned n = SIZE / (unsigned)cell;
    unsigned cx = (unsigned)x / (unsigned)cell, cy = (unsigned)y / (unsigned)cell;
    int fx = x % cell * 256 / cell, fy = y % cell * 256 / cell;
    fx = fx * fx * (768 - 2 * fx) >> 16;
    fy = fy * fy * (768 - 2 * fy) >> 16;
    int a = (int)lattice(cx % n, cy % n, seed), b = (int)lattice((cx + 1) % n, cy % n, seed);
    int c = (int)lattice(cx % n, (cy + 1) % n, seed), d = (int)lattice((cx + 1) % n, (cy + 1) % n, seed);
    int top = a * 256 + (b - a) * fx, bottom = c * 256 + (d - c) * fx;
    return (unsigned)((top * 256 + (bottom - top) * fy) >> 16);
}

void clim_clouds_make(uint8_t *alpha) {
    static const int bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++) {
            /* wider than tall, as clouds are */
            unsigned v = (noise(x, (y * 2) % SIZE, 128, 1) * 4 + noise(x, (y * 2) % SIZE, 64, 2) * 2 +
                          noise(x, y, 32, 3) + noise(x, y, 16, 4)) / 8;
            v = (unsigned)((int)v + bayer[y & 3][x & 3] - 8);   /* a 16-bit machine's ragged edge */
            alpha[y * SIZE + x] = v > 156 ? 96 : v > 138 ? 58 : 0;
        }
}

uint32_t clim_clouds_blend(uint32_t p, unsigned alpha, uint32_t color) {
    uint32_t out = p & 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        unsigned a = p >> s & 255u, b = color >> s & 255u;
        out |= ((a * (256u - alpha) + b * alpha) >> 8) << s;
    }
    return out;
}

uint32_t clim_clouds_lit(const uint16_t *cram) {
    unsigned top[3] = {0, 0, 0};                              /* red, green, blue, 0..7 */
    for (int i = 0; i < 64; i++)
        for (int k = 0; k < 3; k++) {
            unsigned v = cram[i] >> (1 + 4 * k) & 7u;
            if (v > top[k]) top[k] = v;
        }
    return (232u * top[0] / 7u) << 16 | (238u * top[1] / 7u) << 8 | (255u * top[2] / 7u);
}
