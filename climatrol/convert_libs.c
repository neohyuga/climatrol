/* The decoders the music converter uses, fetched into third_party/ (see docs/BUILDING.md). All public domain.
 * Compiled apart so that their warnings are not the port's. */
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "dr_flac.h"
#include "stb_vorbis.c"
