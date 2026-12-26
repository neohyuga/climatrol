/* WAV files in place of the game's songs.
 *
 * SoundDriverInput runs clim_sound_tick before DoSoundQueue clears Sound_queue
 * ($FFFFD004). Those three bytes are read here. Pause ($FFFFD012) and the fade
 * counter ($FFFFD016) are read in clim_music_before_mix, after the driver has
 * written them. The file is added in sound_end_frame. While the pack owns the current song (its file is
 * loading, playing or faded out), music channels on the YM2612 are silenced and the drum DAC is held.
 * A channel an effect owns (track bit 2) is left alone.
 *
 * CLIM_MUSIC_LOG=1 prints each song id and its name from the disassembly. */
#include "music.h"
#include "m68k.h"
#include "sound.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CACHE 4
#define LEVEL 0.85f
#define LOOP_XFADE 0.015

typedef struct {
    char path[600];
    int16_t *pcm;
    int frames, rate;
    int smpl_a, smpl_b;
    int loop_start, loop_end;
    int start;
    float gain;
    unsigned used;
    int gen;
} Track;

static const char *const k_songs[] = {
    "Phantasy", "Restoration", "Silent Zone", "Pleasure", "Exciting Town", "Secret Ways",
    "Advanced", "Mystery", "Violation", "Under", "Step Up", "Bracky News", "My Home",
    "Pressure", "Dream", "Power", "Exclaim", "Rise or Fall", "The Place of Death",
    "Movement", "Over", "Movement ver.2", "Never Dream"
};

static Track cache[CACHE];
static unsigned use_count;
static char folder[600];
static int enabled, folder_gen;
static Track *cur;
static double pos;
static float ramp, ramp_to;
static int paused, file_on, hold_dac;
static int owned;      /* the pack has a file for the current song, whether or not it is sounding */
static int log_on = -1;
static int song, pending_song;
static char pending_path[600];
static char unreadable[600];
static uint8_t qcmd[3];
/* The song the game has playing, pack or no pack, and for how many output samples, so that a pack chosen
 * part way through a song starts its file at the same time into it. */
static int live_song, resume, resume_pending;
static uint64_t elapsed;
static unsigned quieted;    /* YM2612 channels silenced, a bit each */
static int dac_off;         /* the drum DAC is switched off */
static int nq;

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_t worker;
static int worker_up, worker_fail, worker_quit;
static char job_path[600];
static int job_gen, job_seq, job_taken;
static Track done_track;
static int done_ok, done_gen, done_ready;
static int exit_hooked;

static uint32_t le32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static const char *song_name(int id) {
    if (id >= 0x81 && id < 0x81 + (int)(sizeof k_songs / sizeof k_songs[0]))
        return k_songs[id - 0x81];
    return "";
}

static void remember_bad(const char *path) {
    snprintf(unreadable, sizeof unreadable, "%s", path ? path : "");
}
static int is_bad(const char *path) {
    return path && unreadable[0] && !strcmp(path, unreadable);
}

static int wav_load(const char *path, Track *t) {
    snprintf(t->path, sizeof t->path, "%s", path);
    t->pcm = NULL;
    t->smpl_a = t->smpl_b = -1;
    t->frames = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long size = ftell(f);
    if (size < 44 || size > 64L * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    uint8_t *b = malloc((size_t)size);
    if (!b || fread(b, 1, (size_t)size, f) != (size_t)size) {
        free(b);
        fclose(f);
        return 0;
    }
    fclose(f);
    int ok = 0, fmt = 0, ch = 0, bits = 0, rate = 0, ls = -1, le = 0;
    const uint8_t *data = NULL;
    uint32_t dlen = 0;
    if (!memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4)) {
        for (long o = 12; o + 8 <= size;) {
            uint32_t n = le32(b + o + 4);
            const uint8_t *c = b + o + 8;
            if (o + 8 + (long)n > size) n = (uint32_t)(size - o - 8);
            if (!memcmp(b + o, "fmt ", 4) && n >= 16) {
                fmt = le16(c);
                ch = le16(c + 2);
                rate = (int)le32(c + 4);
                bits = le16(c + 14);
                if (fmt == 0xFFFE && n >= 26) fmt = le16(c + 24);
            } else if (!memcmp(b + o, "data", 4)) {
                data = c;
                dlen = n;
            } else if (!memcmp(b + o, "smpl", 4) && n >= 60 && le32(c + 28) > 0) {
                ls = (int)le32(c + 36 + 8);
                le = (int)le32(c + 36 + 12) + 1;
            }
            o += 8 + (long)n + (long)(n & 1);
        }
    }
    int bps = bits / 8;
    int pcm_ok = fmt == 1 && (bits == 16 || bits == 24 || bits == 32);
    int float_ok = fmt == 3 && bits == 32;
    if (data && ch >= 1 && ch <= 2 && rate >= 8000 && rate <= 192000 && (pcm_ok || float_ok)) {
        int frames = (int)(dlen / (uint32_t)(bps * ch));
        if (frames > 1) {
            t->pcm = malloc(sizeof(int16_t) * 2 * (size_t)frames);
            if (t->pcm) {
                for (int i = 0; i < frames; i++) {
                    for (int k = 0; k < 2; k++) {
                        int src = k < ch ? k : 0;
                        const uint8_t *s = data + ((size_t)i * (size_t)ch + (size_t)src) * (size_t)bps;
                        float v;
                        if (float_ok) {
                            float x;
                            memcpy(&x, s, 4);
                            v = x;
                        } else if (bps == 2) {
                            v = (float)(int16_t)le16(s) / 32768.0f;
                        } else if (bps == 3) {
                            int32_t x = (int32_t)((uint32_t)s[0] << 8 | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 24);
                            v = (float)(x >> 8) / 8388608.0f;
                        } else {
                            v = (float)(int32_t)le32(s) / 2147483648.0f;
                        }
                        if (v > 1.0f) v = 1.0f;
                        if (v < -1.0f) v = -1.0f;
                        t->pcm[(size_t)i * 2 + (size_t)k] = (int16_t)lrintf(v * 32767.0f);
                    }
                }
                t->frames = frames;
                t->rate = rate;
                t->smpl_a = ls;
                t->smpl_b = le;
                t->gain = 1.0f;
                ok = 1;
            }
        }
    }
    free(b);
    return ok;
}

static void ini_lookup(int id, char *file, size_t n, double *la, double *lb, float *gdb, double *st) {
    *la = *lb = *st = -1.0;
    *gdb = 0.0f;
    if (file && n) file[0] = 0;
    char path[700];
    snprintf(path, sizeof path, "%s/music.ini", folder);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[700];
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == ';' || !*p) continue;
        unsigned h = 0;
        int used = 0;
        if (sscanf(p, "%x%n", &h, &used) != 1 || (int)h != id) continue;
        p += used;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '=') {
            p++;
            while (*p == ' ' || *p == '\t') p++;
            size_t l = strlen(p);
            while (l && (p[l - 1] == '\n' || p[l - 1] == '\r' || p[l - 1] == ' ' || p[l - 1] == '\t'))
                p[--l] = 0;
            if (file && n) snprintf(file, n, "%s", p);
        } else if (!strncmp(p, "loop", 4)) {
            double a = -1.0, b = -1.0;
            if (sscanf(p + 4, "%lf %lf", &a, &b) >= 1) { *la = a; *lb = b; }
        } else if (!strncmp(p, "start", 5)) {
            double a;
            if (sscanf(p + 5, "%lf", &a) == 1) *st = a;
        } else if (!strncmp(p, "gain", 4)) {
            float g;
            if (sscanf(p + 4, "%f", &g) == 1) *gdb = g;
        }
    }
    fclose(f);
}

static void cache_store(Track *t) {
    Track *slot = NULL;
    for (int i = 0; i < CACHE; i++)
        if (&cache[i] != cur && (!slot || cache[i].used < slot->used)) slot = &cache[i];
    if (!slot || slot == cur) {
        free(t->pcm);
        t->pcm = NULL;
        return;
    }
    free(slot->pcm);
    *slot = *t;
    slot->used = ++use_count;
    t->pcm = NULL;
}

static void *worker_main(void *arg) {
    (void)arg;
    for (;;) {
        char path[600];
        int gen;
        pthread_mutex_lock(&mu);
        while (!worker_quit && job_seq == job_taken) pthread_cond_wait(&cv, &mu);
        if (worker_quit) {
            pthread_mutex_unlock(&mu);
            return NULL;
        }
        snprintf(path, sizeof path, "%s", job_path);
        gen = job_gen;
        job_taken = job_seq;
        pthread_mutex_unlock(&mu);
        Track t;
        memset(&t, 0, sizeof t);
        t.gen = gen;
        int ok = wav_load(path, &t);
        pthread_mutex_lock(&mu);
        if (done_ready) free(done_track.pcm);
        done_track = t;
        done_ok = ok;
        done_gen = gen;
        done_ready = 1;
        pthread_mutex_unlock(&mu);
    }
}

static void ensure_worker(void) {
    if (worker_up || worker_fail) return;
    if (pthread_create(&worker, NULL, worker_main, NULL) != 0) worker_fail = 1;
    else worker_up = 1;
}

static void poll_load(void) {
    if (!worker_up) return;
    Track t;
    int ok = 0, gen = 0, ready = 0;
    pthread_mutex_lock(&mu);
    ready = done_ready;
    if (ready) {
        t = done_track;
        ok = done_ok;
        gen = done_gen;
        memset(&done_track, 0, sizeof done_track);
        done_ready = 0;
    }
    pthread_mutex_unlock(&mu);
    if (!ready) return;
    if (!ok || gen != folder_gen) {
        if (!ok && t.path[0]) {
            if (log_on > 0) fprintf(stderr, "music: %s is not a WAV this port reads\n", t.path);
            remember_bad(t.path);
        }
        free(t.pcm);
        return;
    }
    cache_store(&t);
}

/* 1 when the file is decoded and cached. 0 when a read was posted, or it failed. */
static int request_load(const char *path) {
    ensure_worker();
    if (worker_fail) {
        Track t;
        memset(&t, 0, sizeof t);
        t.gen = folder_gen;
        if (!wav_load(path, &t)) {
            if (log_on > 0) fprintf(stderr, "music: %s is not a WAV this port reads\n", path);
            remember_bad(path);
            free(t.pcm);
            return 0;
        }
        cache_store(&t);
        return 1;
    }
    pthread_mutex_lock(&mu);
    int busy = job_seq != job_taken || done_ready;
    if (!busy) {
        snprintf(job_path, sizeof job_path, "%s", path);
        job_gen = folder_gen;
        job_seq++;
        pthread_cond_signal(&cv);
    }
    pthread_mutex_unlock(&mu);
    return 0;
}

static Track *find_path(const char *path) {
    for (int i = 0; i < CACHE; i++)
        if (cache[i].pcm && cache[i].gen == folder_gen && !strcmp(cache[i].path, path))
            return &cache[i];
    return NULL;
}

static int file_for(int id, char *path, size_t n) {
    char name[600];
    double la, lb, st;
    float gdb;
    ini_lookup(id, name, sizeof name, &la, &lb, &gdb, &st);
    if (name[0] == '/' ) snprintf(path, n, "%s", name);
    else if (name[0]) snprintf(path, n, "%s/%s", folder, name);
    else snprintf(path, n, "%s/%02x.wav", folder, id);
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return 1; }
    if (!name[0]) {
        snprintf(path, n, "%s/%02X.wav", folder, id);
        f = fopen(path, "rb");
        if (f) { fclose(f); return 1; }
    }
    path[0] = 0;
    return 0;
}

static void prepare(Track *t, int id) {
    char name[600];
    double la, lb, st;
    float gdb;
    ini_lookup(id, name, sizeof name, &la, &lb, &gdb, &st);
    if (la >= 0.0) {
        int a = (int)lround(la * t->rate);
        int b = lb > la ? (int)lround(lb * t->rate) : t->frames;
        if (a >= 0 && a < b && b <= t->frames) {
            t->loop_start = a;
            t->loop_end = b;
        } else {
            t->loop_start = 0;
            t->loop_end = t->frames;
        }
    } else if (t->smpl_a >= 0 && t->smpl_a < t->smpl_b && t->smpl_b <= t->frames) {
        t->loop_start = t->smpl_a;
        t->loop_end = t->smpl_b;
    } else {
        t->loop_start = 0;
        t->loop_end = t->frames;
    }
    t->gain = powf(10.0f, gdb / 20.0f);
    t->start = 0;
    if (st >= 0.0) t->start = (int)lround(st * t->rate);
    else {
        while (t->start < t->frames &&
               abs(t->pcm[(size_t)t->start * 2]) < 33 &&
               abs(t->pcm[(size_t)t->start * 2 + 1]) < 33)
            t->start++;
    }
    if (t->start < 0 || t->start >= t->frames) t->start = 0;
}

/* The frame of a track `elapsed` samples into the song, round its loop. */
static double seek(const Track *t) {
    double p = (double)t->start + (double)elapsed * (double)t->rate / (double)SOUND_RATE;
    double len = (double)(t->loop_end - t->loop_start);
    if (len >= 1.0 && p >= (double)t->loop_end) p = (double)t->loop_start + fmod(p - (double)t->loop_start, len);
    return p;
}

static void begin_play(Track *t, int id) {
    prepare(t, id);
    cur = t;
    pos = resume_pending ? seek(t) : (double)t->start;
    resume_pending = 0;
    ramp = 0.0f;
    ramp_to = 1.0f;
    file_on = 1;
    t->used = ++use_count;
}

static void log_song(int id, const char *path) {
    if (log_on <= 0) return;
    const char *name = song_name(id);
    if (path && path[0]) fprintf(stderr, "music: song %02x %s -> %s\n", id, name, path);
    else if (name[0]) fprintf(stderr, "music: song %02x %s\n", id, name);
    else fprintf(stderr, "music: song %02x\n", id);
}

static void start_song(int id) {
    song = id;
    resume_pending = 0;
    char path[600];
    int exists = file_for(id, path, sizeof path);
    log_song(id, exists ? path : NULL);
    pending_song = 0;
    pending_path[0] = 0;
    owned = exists && !is_bad(path);
    if (!owned) {
        cur = NULL;
        file_on = 0;
        ramp_to = 0.0f;
        return;
    }
    Track *t = find_path(path);
    if (t) {
        begin_play(t, id);
        return;
    }
    pending_song = id;
    snprintf(pending_path, sizeof pending_path, "%s", path);
    cur = NULL;
    file_on = 0;
    if (request_load(path)) {
        t = find_path(path);
        if (t) begin_play(t, id);
        pending_song = 0;
    }
}

static void try_pending(void) {
    if (!pending_song || song != pending_song || !pending_path[0]) return;
    if (is_bad(pending_path)) {
        owned = 0;
        pending_song = 0;
        return;
    }
    Track *t = find_path(pending_path);
    if (!t) {
        request_load(pending_path);
        return;
    }
    begin_play(t, song);
    pending_song = 0;
}

static int ym_index(int ch) {
    if (ch >= 0 && ch <= 2) return ch;
    if (ch >= 4 && ch <= 6) return ch - 1;
    return -1;
}

/* Give back the levels of the channels quieted before: the driver writes them only with a new instrument or
 * volume, so a song the pack let go of part way through would otherwise stay silent. */
static void restore_music(void) {
    if (dac_off) sound_ym_restore_dac();
    dac_off = 0;
    for (int ch = 0; ch < 6; ch++)
        if (quieted & (1u << ch)) sound_ym_restore_levels(ch);
    quieted = 0;
}

static void mute_music(void) {
    hold_dac = 0;
    if (!owned) {
        restore_music();
        return;
    }
    /* The six music tracks only: the three after them ($D150) are the sound effects'. A track in chord mode
     * ($21: how many tracks, its own included) also plays its notes on the channels of the tracks that follow,
     * which are not marked in use. */
    int chord = 0;                              /* tracks still covered by an earlier one's chord */
    for (int i = 0; i < 6; i++) {
        unsigned a = 0xD030u + (unsigned)i * 0x30u;
        uint8_t flags = m68k_ram[a];
        uint8_t chn = m68k_ram[a + 1];
        int plays = chord > 0;
        if (plays) chord--;
        if (flags & 0x80) {
            plays = 1;
            if (m68k_ram[a + 0x21] > chord + 1) chord = m68k_ram[a + 0x21] - 1;
        }
        if (!plays || (flags & 0x04) != 0) continue;
        if (chn == 0x80) hold_dac = 1;
        else {
            int ym = ym_index(chn);
            if (ym >= 0) {
                ym_quiet_channel(ym);
                quieted |= 1u << ym;
            }
        }
    }
    if (hold_dac) {
        ym_write(0, 0x2B);
        ym_write(1, 0x00);
    } else if (dac_off) sound_ym_restore_dac();
    dac_off = hold_dac;
}

static void frame_at(const Track *t, double p, float *l, float *r) {
    if (t->frames < 2) { *l = *r = 0.0f; return; }
    if (p < 0.0) p = 0.0;
    int i = (int)p;
    if (i < 0) i = 0;
    if (i >= t->frames - 1) i = t->frames - 2;
    float frac = (float)(p - (double)i);
    const int16_t *a = t->pcm + (size_t)i * 2;
    const int16_t *b = a + 2;
    *l = (float)a[0] + ((float)b[0] - (float)a[0]) * frac;
    *r = (float)a[1] + ((float)b[1] - (float)a[1]) * frac;
}

static int16_t clamp16(int32_t v) {
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

void clim_music_shutdown(void) {
    if (worker_up) {
        pthread_mutex_lock(&mu);
        worker_quit = 1;
        pthread_cond_signal(&cv);
        pthread_mutex_unlock(&mu);
        pthread_join(worker, NULL);
        worker_up = 0;
    }
    for (int i = 0; i < CACHE; i++) {
        free(cache[i].pcm);
        memset(&cache[i], 0, sizeof cache[i]);
    }
    free(done_track.pcm);
    memset(&done_track, 0, sizeof done_track);
    done_ready = 0;
    cur = NULL;
    file_on = 0;
    hold_dac = 0;
    owned = 0;
    enabled = 0;
    folder[0] = 0;
}

static void hook_exit(void) {
    if (exit_hooked) return;
    exit_hooked = 1;
    atexit(clim_music_shutdown);
}

void clim_music_set_folder(const char *dir) {
    hook_exit();
    int on = dir && dir[0];
    if (on && enabled && !strcmp(dir, folder)) return;
    folder_gen++;
    if (worker_up) {
        pthread_mutex_lock(&mu);
        if (done_ready) {
            free(done_track.pcm);
            memset(&done_track, 0, sizeof done_track);
            done_ready = 0;
        }
        pthread_mutex_unlock(&mu);
    }
    for (int i = 0; i < CACHE; i++) {
        free(cache[i].pcm);
        memset(&cache[i], 0, sizeof cache[i]);
    }
    cur = NULL;
    file_on = 0;
    hold_dac = 0;
    owned = 0;
    pending_song = 0;
    pending_path[0] = 0;
    unreadable[0] = 0;
    nq = 0;
    song = 0;
    ramp = ramp_to = 0.0f;
    if (on) snprintf(folder, sizeof folder, "%s", dir);
    else folder[0] = 0;
    enabled = on;
    resume_pending = 0;
    resume = on && live_song;
}

int clim_music_is_folder(const char *dir) {
    if (!dir || !dir[0]) return !enabled;
    return enabled && !strcmp(dir, folder);
}

void clim_music_reset(void) {
    cur = NULL;
    file_on = 0;
    hold_dac = 0;
    owned = 0;
    pending_song = 0;
    pending_path[0] = 0;
    nq = 0;
    song = 0;
    paused = 0;
    ramp = 0.0f;
    ramp_to = 0.0f;
    pos = 0.0;
    live_song = resume = resume_pending = 0;
    elapsed = 0;
    quieted = 0;
    dac_off = 0;
}

void clim_music_on_tick(void) {
    if (log_on < 0) {
        const char *v = getenv("CLIM_MUSIC_LOG");
        log_on = (v && v[0] && strcmp(v, "0") != 0) ? 1 : 0;
    }
    poll_load();
    for (int i = 0; i < 3; i++) {
        uint8_t id = m68k_ram[0xD004 + i];
        if (id == 0 || nq >= 3) continue;
        int take = (id >= 0x81 && id <= 0x9F) || id == 0xE0 || id < 0x80 || id >= 0xE4;
        if (take) qcmd[nq++] = id;
    }
}

void clim_music_before_mix(void) {
    if (enabled) {
        poll_load();
        try_pending();
    }
    int started = 0;
    for (int i = 0; i < nq; i++) {
        uint8_t id = qcmd[i];
        if (id >= 0x81 && id <= 0x9F) {
            live_song = id;
            elapsed = 0;
            resume = 0;
            if (enabled) start_song(id);
            started = 1;
        } else if (id == 0xE0) {
            live_song = 0;
            ramp_to = 0.0f;
        } else {
            live_song = 0;
            pending_song = 0;
            song = 0;
            ramp_to = 0.0f;
        }
    }
    nq = 0;
    if (!started && m68k_ram[0xD016]) {
        live_song = 0;
        ramp_to = 0.0f;
    }
    paused = m68k_ram[0xD012] != 0;
    if (enabled && resume && live_song) {
        start_song(live_song);
        /* cached, it is playing already; else begin_play seeks when the load is done */
        if (file_on) pos = seek(cur);
        else resume_pending = 1;
    }
    resume = 0;
    mute_music();
}

int clim_music_hold_dac(void) { return hold_dac; }

void clim_music_mix(int16_t *stereo, int frames) {
    if (live_song && !paused && frames > 0) elapsed += (unsigned)frames;
    if (!enabled || !file_on || !cur || !cur->pcm || paused || !stereo || frames <= 0) return;
    Track *t = cur;
    for (int n = 0; n < frames; n++) {
        double len = (double)(t->loop_end - t->loop_start);
        if (t->loop_end > t->loop_start && pos >= (double)t->loop_end) pos -= len;
        if ((int)pos + 1 >= t->frames) {
            if (t->loop_end > t->loop_start) pos = (double)t->loop_start;
            else {
                file_on = 0;
                cur = NULL;
                return;
            }
        }
        float l, r;
        frame_at(t, pos, &l, &r);
        if (t->loop_end > t->loop_start) {
            double xf = LOOP_XFADE * (double)t->rate;
            double into = pos - ((double)t->loop_end - xf);
            if (into > 0.0 && xf > 1.0) {
                double src = pos - len;
                if (src < 0.0) src = (double)t->loop_start + into;
                if (src >= 0.0 && src + 1.0 < (double)t->frames) {
                    float w = (float)(into / xf);
                    if (w > 1.0f) w = 1.0f;
                    float l2, r2;
                    frame_at(t, src, &l2, &r2);
                    l += (l2 - l) * w;
                    r += (r2 - r) * w;
                }
            }
        }
        ramp += (ramp_to - ramp) * (ramp_to > ramp ? 0.004f : 0.0012f);
        if (ramp_to == 0.0f && ramp < 0.0005f) {
            file_on = 0;
            cur = NULL;
            return;
        }
        float g = t->gain * ramp * LEVEL;
        stereo[2 * n] = clamp16((int32_t)stereo[2 * n] + (int32_t)lrintf(l * g));
        stereo[2 * n + 1] = clamp16((int32_t)stereo[2 * n + 1] + (int32_t)lrintf(r * g));
        pos += (double)t->rate / (double)SOUND_RATE;
    }
}
