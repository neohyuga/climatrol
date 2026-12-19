/* Sound hardware: YM2612 (ymfm) and SN76489 PSG fed by the 68000 sound engine's writes; Z80 RAM
 * that remembers what was written and a bus-request handshake that is always granted. The Z80's
 * PCM drum program is not run, so the drums are silent. */
#include "sound.h"
#include <string.h>

uint64_t sound_ticks;
static uint8_t z80_ram[0x2000];
static uint16_t busreq;

void sound_init(void) {
    memset(z80_ram, 0, sizeof z80_ram);
    busreq = 0;
    sound_ticks = 0;
    ym_reset();
    psg_reset();
}

uint8_t sound_68k_read(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) return z80_ram[a - 0xA00000];
    if (a >= 0xA04000 && a < 0xA04004) return ym_read();
    return 0;
}

void sound_68k_write(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) z80_ram[a - 0xA00000] = v;
    else if (a >= 0xA04000 && a < 0xA04004) ym_write(a & 3, v);
}

uint16_t sound_busreq_read(void) { return 0; }         /* the bus is granted at once */
void sound_busreq_write(uint16_t v) { busreq = v; }
void sound_reset_write(uint16_t v) { (void)v; }
void sound_psg_write(uint8_t v) { psg_write(v); }
void psii_sound_tick(void) { sound_ticks++; }

/* The frame's audio: 53267 / 59.92 samples (a fraction carried over). */
int sound_end_frame(const int16_t **out) {
    static int32_t l[2048], r[2048], p[2048];
    static int16_t buf[2 * 2048];
    static double frac;
    frac += (double)SOUND_RATE / 59.92;
    int n = (int)frac;
    frac -= n;
    if (n > 2048) n = 2048;
    memset(p, 0, (size_t)n * sizeof *p);
    ym_generate(l, r, n);
    psg_generate(p, n, SOUND_RATE);
    static double xl, yl, xr, yr;                    /* DC blocker: the YM2612's DAC model sits off zero */
    for (int i = 0; i < n; i++) {
        double a0 = l[i] + p[i], b0 = r[i] + p[i];
        yl = a0 - xl + 0.995 * yl; xl = a0;
        yr = b0 - xr + 0.995 * yr; xr = b0;
        int32_t a = (int32_t)yl, b = (int32_t)yr;
        buf[2 * i] = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a);
        buf[2 * i + 1] = (int16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b);
    }
    *out = buf;
    return n;
}
