#ifndef CLIM_SOUND_H
#define CLIM_SOUND_H
#include <stdint.h>

/* Sound hardware as the 68000 sees it. The sound engine is 68000 code in the ROM
 * that writes the YM2612 ($A04000) and the PSG ($C00011) directly, and pokes the
 * Z80 ($A00000, bus request $A11100, reset $A11200) to play PCM drums. */
#define SOUND_RATE 53267                 /* the YM2612's native rate */

void     sound_init(void);
uint8_t  sound_68k_read(uint32_t addr);
void     sound_68k_write(uint32_t addr, uint8_t v);
uint16_t sound_busreq_read(void);
void     sound_busreq_write(uint16_t v);
void     sound_reset_write(uint16_t v);
void     sound_psg_write(uint8_t v);

/* One frame of audio (stereo int16, interleaved): returns the sample count */
int      sound_end_frame(const int16_t **out);
extern uint64_t sound_ticks;
void     platform_audio(const int16_t *samples, int count);   /* front end */

/* chips */
void ym_reset(void);
void ym_write(unsigned port, uint8_t v);
/* Write channel ch's (0-5) operator levels again as the game had them (after ym_quiet_channel). */
void sound_ym_restore_levels(int ch);
/* And the drum DAC's enable, after it was switched off over the game's. */
void sound_ym_restore_dac(void);
uint8_t ym_read(void);
void ym_generate(int32_t *left, int32_t *right, int n);
/* Silence one FM channel (0-5). Used while a music file replaces that channel. */
void ym_quiet_channel(int ch);
void psg_reset(void);
void psg_write(uint8_t v);
void psg_generate(int32_t *out, int n, int rate);     /* mono, added into out */
#endif
