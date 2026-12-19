/* Silent sound hardware: Z80 RAM that remembers what was written, the bus-request
 * handshake (always granted), YM2612 reads (never busy), PSG writes dropped. */
#include "sound.h"
#include <string.h>

uint64_t sound_ticks;
static uint8_t z80_ram[0x2000];
static uint16_t busreq;

void sound_init(void) {
    memset(z80_ram, 0, sizeof z80_ram);
    busreq = 0;
    sound_ticks = 0;
}

uint8_t sound_68k_read(uint32_t a) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) return z80_ram[a - 0xA00000];
    return 0;                              /* YM2612 status: not busy, no timer flags */
}

void sound_68k_write(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a < 0xA02000) z80_ram[a - 0xA00000] = v;
}

uint16_t sound_busreq_read(void) { return 0; }         /* the bus is granted at once */
void sound_busreq_write(uint16_t v) { busreq = v; }
void sound_reset_write(uint16_t v) { (void)v; }
void sound_psg_write(uint8_t v) { (void)v; }

void psii_sound_tick(void) { sound_ticks++; }
