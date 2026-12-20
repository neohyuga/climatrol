#ifndef PSII_MUSIC_H
#define PSII_MUSIC_H
#include <stdint.h>

/* A folder of WAVs played in place of the game's songs. NULL or "" turns it off.
 * Files are named by song id (81.wav). music.ini may rename one and set its
 * loop, start, and gain. A WAV's own smpl loop is used when the ini has none.
 * The file is read on another thread. PSII_MUSIC_LOG=1 prints each song's id
 * and name as the game requests it (Sound_queue, read at SoundDriverInput). */
void psii_music_set_folder(const char *dir);
void psii_music_reset(void);
void psii_music_shutdown(void);

/* SoundDriverInput, before DoSoundQueue clears Sound_queue. */
void psii_music_on_tick(void);

/* After the driver has run, before this frame's samples are generated.
 * Silences music channels while a file is actually playing. */
void psii_music_before_mix(void);

/* 1 while a file owns the drum channel, so DAC writes are dropped. */
int psii_music_hold_dac(void);

/* Add the file onto stereo interleaved int16 samples at SOUND_RATE. */
void psii_music_mix(int16_t *stereo, int frames);

#endif
