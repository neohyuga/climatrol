/* SN76489 PSG: three square waves and a noise channel, clock 3.579545 MHz / 16. */
#include "sound.h"
#include <string.h>

static struct {
    uint16_t tone[3];       /* 10-bit period */
    uint8_t vol[4];         /* 0 loudest .. 15 off */
    uint8_t noise;          /* 3 bits: FB, NF1, NF0 */
    uint8_t latch;          /* channel << 1 | is_volume */
    uint16_t count[4];
    uint8_t out[4];
    uint16_t lfsr;
} psg;

static const int32_t level[16] = {1800, 1430, 1135, 900, 715, 568, 451, 358, 284, 226, 179, 142, 113, 90, 71, 0};

void psg_reset(void) {
    memset(&psg, 0, sizeof psg);
    for (int i = 0; i < 4; i++) psg.vol[i] = 15;
    psg.lfsr = 0x8000;
    for (int i = 0; i < 3; i++) psg.tone[i] = 1;
}

void psg_write(uint8_t v) {
    if (v & 0x80) {
        psg.latch = (v >> 4) & 7;
        int ch = psg.latch >> 1;
        if (psg.latch & 1) psg.vol[ch] = v & 15;
        else if (ch == 3) { psg.noise = v & 7; psg.lfsr = 0x8000; }
        else psg.tone[ch] = (uint16_t)((psg.tone[ch] & 0x3F0) | (v & 15));
    } else {
        int ch = psg.latch >> 1;
        if (psg.latch & 1) psg.vol[ch] = v & 15;
        else if (ch < 3) psg.tone[ch] = (uint16_t)((psg.tone[ch] & 0x00F) | (v & 0x3F) << 4);
    }
}

/* one PSG tick (3579545 / 16 Hz) */
static void tick(void) {
    for (int c = 0; c < 4; c++) {
        if (psg.count[c]) { psg.count[c]--; continue; }
        if (c < 3) {
            psg.count[c] = psg.tone[c];
            psg.out[c] ^= 1;
        } else {
            static const uint16_t nf[3] = {0x10, 0x20, 0x40};
            int sel = psg.noise & 3;
            psg.count[3] = sel == 3 ? psg.tone[2] : nf[sel];
            psg.out[3] ^= 1;
            if (psg.out[3]) {
                int fb = psg.noise & 4 ? ((psg.lfsr ^ psg.lfsr >> 3) & 1) : (psg.lfsr & 1);
                psg.lfsr = (uint16_t)(psg.lfsr >> 1 | fb << 15);
            }
        }
    }
}

void psg_generate(int32_t *out, int n, int rate) {
    static double acc;
    const double step = 3579545.0 / 16.0 / rate;
    for (int i = 0; i < n; i++) {
        acc += step;
        while (acc >= 1.0) { tick(); acc -= 1.0; }
        int32_t s = 0;
        for (int c = 0; c < 3; c++) s += psg.out[c] ? level[psg.vol[c]] : -level[psg.vol[c]];
        s += (psg.lfsr & 1) ? level[psg.vol[3]] : -level[psg.vol[3]];
        out[i] += s;
    }
}
