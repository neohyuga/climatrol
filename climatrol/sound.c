/* Sound: YM2612 (ymfm), SN76489, and the Z80 that plays the PCM drums.
 *
 * The music engine is 68000 code. It writes the YM2612 and the PSG itself, and
 * it triggers a drum by stopping the Z80 and storing a command at $A01FFF.
 * LoadPCMDrums ($5DB8) has already copied the Z80 program (PCMDrums) into
 * Z80 RAM. That program streams samples to YM2612 register $2A, with $2B bit 7
 * enabling the DAC, and raises bit 7 of $1FFD while a write is in progress.
 * The 68000's StopZ80 releases the bus and retries while that bit is set, so
 * each release runs the Z80 a short slice (long enough to leave the write,
 * shorter than the gap before the next one, or the retry never finishes).
 *
 * Time base: Z80 cycles. NTSC Z80 clock is 3,579,545 Hz; one frame (59.922751 Hz)
 * is about 59,737 cycles. A YM2612 sample is one per 144 YM clocks, which is
 * 67.2 Z80 cycles. The 68000 runs in a burst, so the Z80 is advanced on each
 * bus release and for whatever is left of the frame when the audio is made.
 * DAC writes land on the sample they fall between.
 */
#include "music.h"
#include "sound.h"
#include "speed.h"
#include "z80.h"

#include <string.h>

#define Z80_CLOCK          3579545.0
#define FRAME_CYCLES       (Z80_CLOCK / 59.922751)          /* ~59736.6 */
#define CYCLES_PER_SAMPLE  (Z80_CLOCK / (double)SOUND_RATE) /* ~67.2 */
#define RELEASE_CYCLES     32                               /* see sound_busreq_write */
#define MAX_SAMPLES        2048

static z80_t z80;
static uint64_t pins;
static uint8_t z80_ram[0x2000];
static int busreq;                  /* 68000 has asked for the Z80 bus */
static int reset_held = 1;         /* $A11200 bit 8 clear: Z80 held in reset */
static double frame_pos;            /* Z80 cycles already run this frame */
static double sample_phase;
static int32_t raw_l[MAX_SAMPLES], raw_r[MAX_SAMPLES], raw_p[MAX_SAMPLES];
static int nsamples;
static uint8_t ym_reg;

/* The operator levels (registers $40-$4F) as the game last wrote them, a set for each half of the chip. */
static uint8_t ym_address[2], ym_levels[2][16];
static uint8_t ym_dac_enable;       /* register $2B */

static void game_ym_write(unsigned port, uint8_t v) {
    unsigned half = (port >> 1) & 1;
    if (!(port & 1)) ym_address[half] = v;
    else if (ym_address[half] >= 0x40 && ym_address[half] <= 0x4F) ym_levels[half][ym_address[half] - 0x40] = v;
    ym_write(port, v);
}

void sound_ym_restore_dac(void) {
    ym_write(0, 0x2B);
    ym_write(1, ym_dac_enable);
}

void sound_ym_restore_levels(int ch) {
    if (ch < 0 || ch > 5) return;
    unsigned half = ch < 3 ? 0u : 1u;
    for (unsigned op = 0; op < 4; op++) {
        unsigned reg = 4 * op + (unsigned)(ch % 3);
        ym_write(2 * half, (uint8_t)(0x40 + reg));
        ym_write(2 * half + 1, ym_levels[half][reg]);
    }
}

uint64_t sound_ticks;

/* ------------------------------------------------------------------ Z80 */
static uint8_t z80_mem_read(uint16_t a) {
    if (a < 0x4000) return z80_ram[a & 0x1FFF];             /* 8 KB, mirrored at $2000 */
    if (a < 0x6000) return (a & 3) == 0 ? ym_read() : 0xFF; /* $4000 status; data ports read open */
    return 0xFF;                                            /* this program never leaves RAM or the YM */
}

static void z80_mem_write(uint16_t a, uint8_t v) {
    if (a < 0x4000) { z80_ram[a & 0x1FFF] = v; return; }
    if (a < 0x6000) {
        unsigned port = a & 3;
        if ((port & 1) == 0) {
            ym_reg = v;
            game_ym_write(port, v);
            return;
        }
        /* A music file owns the drums: drop DAC data ($2A) and the DAC enable ($2B). */
        if (ym_reg == 0x2B) ym_dac_enable = v;
        if (clim_music_hold_dac() && (ym_reg == 0x2A || ym_reg == 0x2B)) return;
        game_ym_write(port, v);
        return;
    }
    if ((a & 0xFFF1) == 0x7F11) psg_write(v);
}

static void z80_step(void) {
    pins = z80_tick(&z80, pins);
    if (pins & Z80_MREQ) {
        uint16_t a = Z80_GET_ADDR(pins);
        if (pins & Z80_RD) {
            Z80_SET_DATA(pins, z80_mem_read(a));
        } else if (pins & Z80_WR) {
            z80_mem_write(a, Z80_GET_DATA(pins));
        }
    } else if ((pins & Z80_IORQ) && ((pins & Z80_M1) || (pins & Z80_RD))) {
        Z80_SET_DATA(pins, 0xFF);                           /* no I/O devices; the driver runs with DI */
    }
}

/* Advance the Z80 (when it is running) and the audio clock by n cycles. */
static void advance(double n) {
    int run = !reset_held && !busreq;
    double end = frame_pos + n;
    while (frame_pos + 1.0 <= end) {
        if (run) z80_step();
        frame_pos += 1.0;
        sample_phase += 1.0;
        if (sample_phase >= CYCLES_PER_SAMPLE) {
            sample_phase -= CYCLES_PER_SAMPLE;
            if (nsamples < MAX_SAMPLES) {
                ym_generate(&raw_l[nsamples], &raw_r[nsamples], 1);
                raw_p[nsamples] = 0;
                psg_generate(&raw_p[nsamples], 1, SOUND_RATE);
                nsamples++;
            }
        }
    }
}

/* ------------------------------------------------------------------ 68000 side */
void sound_init(void) {
    memset(z80_ram, 0, sizeof z80_ram);
    pins = z80_init(&z80);
    busreq = 0;
    reset_held = 1;
    frame_pos = sample_phase = 0;
    nsamples = 0;
    sound_ticks = 0;
    ym_reset();
    psg_reset();
}

uint8_t sound_68k_read(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) return z80_ram[a & 0x1FFF];
    if (a >= 0xA04000 && a < 0xA04004) return ym_read();
    return 0;
}

void sound_68k_write(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) z80_ram[a & 0x1FFF] = v;
    else if (a >= 0xA04000 && a < 0xA04004) {
        if ((a & 3) == 1 && ym_address[0] == 0x2B) ym_dac_enable = v;
        game_ym_write(a & 3, v);
    }
}

uint16_t sound_busreq_read(void) {
    /* Bit 0 of $A11100 is 0 only while the Z80 is stopped. The 68000 spins
     * (`btst #0`) until then. Stopped means reset is held, or the bus was requested. */
    return (reset_held || busreq) ? 0x0000 : 0x0100;
}

void sound_busreq_write(uint16_t v) {
    int want = (v & 0x100) != 0;
    if (busreq && !want) {
        busreq = 0;
        /* StopZ80 lets go and retries while $1FFD bit 7 is set. That bit stays
         * set for ~89 cycles inside each DAC write and clear for ~177 cycles
         * before the next (the shortest drum). 32 cycles leaves the write
         * without landing in the next one, so the retry ends. */
        advance(RELEASE_CYCLES);
    }
    busreq = want;
}

void sound_reset_write(uint16_t v) {
    int hold = (v & 0x100) == 0;                            /* bit 8 clear: assert reset */
    if (reset_held && !hold) pins = z80_reset(&z80);        /* release: start at address 0 */
    reset_held = hold;
}

void sound_psg_write(uint8_t v) { psg_write(v); }
int clim_sound_tick(void) {
    /* A fast-forwarded frame that is not shown does not run the driver: the music and the effects it starts
     * stay at 1x. The game has one queue, and the driver clears it. A second effect written before the next
     * driver run replaces the first. At 4x that run is one frame in four, so a doubled effect can be dropped.
     * That is left as the game wrote it. */
    if (clim_speed_skipping()) return 1;
    sound_ticks++;
    clim_music_on_tick();
    return 0;
}

int sound_end_frame(const int16_t **out) {
    static int16_t buf[2 * MAX_SAMPLES];
    static double xl, yl, xr, yr;
    clim_music_before_mix();
    if (frame_pos < FRAME_CYCLES) advance(FRAME_CYCLES - frame_pos);
    frame_pos -= FRAME_CYCLES;
    int n = nsamples;
    for (int i = 0; i < n; i++) {
        double a0 = (double)raw_l[i] + (double)raw_p[i];
        double b0 = (double)raw_r[i] + (double)raw_p[i];
        yl = a0 - xl + 0.995 * yl; xl = a0;
        yr = b0 - xr + 0.995 * yr; xr = b0;
        int32_t a = (int32_t)yl, b = (int32_t)yr;
        buf[2 * i] = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a);
        buf[2 * i + 1] = (int16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b);
    }
    clim_music_mix(buf, n);
    nsamples = 0;
    *out = buf;
    return n;
}
