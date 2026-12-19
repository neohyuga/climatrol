#ifndef PSII_SOUND_H
#define PSII_SOUND_H
#include <stdint.h>

/* Sound hardware as the 68000 sees it. The sound engine is 68000 code in the ROM
 * that writes the YM2612 ($A04000) and PSG ($C00011) directly. For now these
 * accept the writes and play nothing (and the Z80's PCM drums are not run). */
void     sound_init(void);
uint8_t  sound_68k_read(uint32_t addr);
void     sound_68k_write(uint32_t addr, uint8_t v);
uint16_t sound_busreq_read(void);
void     sound_busreq_write(uint16_t v);
void     sound_reset_write(uint16_t v);
void     sound_psg_write(uint8_t v);
extern uint64_t sound_ticks;
#endif
