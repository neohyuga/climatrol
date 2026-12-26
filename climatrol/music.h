#ifndef CLIM_MUSIC_H
#define CLIM_MUSIC_H
#include <stdint.h>

/* A folder of WAVs played in place of the game's songs. NULL or "" turns it off.
 * Files are named by song id (81.wav). music.ini may rename one and set its
 * loop, start, and gain. A WAV's own smpl loop is used when the ini has none.
 * The file is read on another thread. CLIM_MUSIC_LOG=1 prints each song's id
 * and name as the game requests it (Sound_queue, read at SoundDriverInput). */
void clim_music_set_folder(const char *dir);
/* Is this the folder in use (NULL or "": are packs off). A pack set part way through a song starts its file
 * the same time into it. */
int clim_music_is_folder(const char *dir);
void clim_music_reset(void);
void clim_music_shutdown(void);

/* SoundDriverInput, before DoSoundQueue clears Sound_queue. */
void clim_music_on_tick(void);

/* After the driver has run, before this frame's samples are generated.
 * Silences music channels while the current song is one the pack has a file for. */
void clim_music_before_mix(void);

/* 1 while a file owns the drum channel, so DAC writes are dropped. */
int clim_music_hold_dac(void);

/* Add the file onto stereo interleaved int16 samples at SOUND_RATE. */
void clim_music_mix(int16_t *stereo, int frames);

#endif
