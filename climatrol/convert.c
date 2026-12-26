/* The music pack converter (convert.h). */
#define _GNU_SOURCE
#include "convert.h"
#include "mods.h"
#include "userdir.h"

#include "dr_flac.h"
#include "dr_mp3.h"
#include "dr_wav.h"
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

#include <archive.h>
#include <archive_entry.h>

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define SONGS 23
#define FIRST_ID 0x81
#define MAX_FILES 128
#define MAX_WAV (64L * 1024 * 1024)      /* music.c's wav_load refuses more */
#define LOW_RATE 32000
#define MAX_SECONDS 900                  /* far past what can fit; refused before it is decoded */
#define SHOWN 5                          /* names listed in a message before "and N more" */
#define MAX_UNPACKED_FILE (512LL * 1024 * 1024)
#define MAX_UNPACKED (4096LL * 1024 * 1024)

static const char *const k_titles[SONGS] = {
    "Phantasy", "Restoration", "Silent Zone", "Pleasure", "Exciting Town", "Secret Ways",
    "Advanced", "Mystery", "Violation", "Under", "Step Up", "Bracky News", "My Home",
    "Pressure", "Dream", "Power", "Exclaim", "Rise or Fall", "The Place of Death",
    "Movement", "Over", "Movement ver.2", "Never Dream"
};

/* Other names music packs give these songs. Compared as normalise() leaves them. */
static const struct { const char *name; int song; } k_aliases[] = {
    {"excitetown", 4}, {"noah", 9}, {"prologue", 14}, {"deathplace", 18}, {"placeofdeath", 18},
    {"movement2", 21}, {"movementii", 21}
};

enum { KIND_WAV = 1, KIND_MP3, KIND_FLAC, KIND_OGG };

typedef struct {
    char name[256];
    int kind;
} Source;

typedef struct {
    char file[256];                      /* music.ini's "XX = name" */
    double loop_a, loop_b, start;        /* seconds; -1 when not given */
    float gain;
    int has_gain;
    double cue;                          /* a .cue's loop point, seconds; -1 */
} Song;

typedef struct {
    int16_t *pcm;
    uint64_t frames;
    int channels, rate;
    int64_t loop_a, loop_b;              /* the file's own loop in frames, -1 when none; b 0: to the end */
} Audio;

static void fail(ClimConvert *out, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out->msg, sizeof out->msg, fmt, ap);
    va_end(ap);
}

static void append(char *s, size_t n, const char *fmt, ...) {
    size_t at = strlen(s);
    if (at >= n) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s + at, n - at, fmt, ap);
    va_end(ap);
}

static const char *extension(const char *name) {
    const char *dot = strrchr(name, '.');
    return dot && dot != name ? dot + 1 : "";
}

static int one_of(const char *ext, const char *list) {
    size_t n = strlen(ext);
    for (const char *p = list; n && *p;) {
        size_t m = strcspn(p, " ");
        if (m == n && !strncasecmp(p, ext, n)) return 1;
        p += m + strspn(p + m, " ");
    }
    return 0;
}

static int kind_of(const char *name) {
    const char *e = extension(name);
    if (one_of(e, "wav")) return KIND_WAV;
    if (one_of(e, "mp3")) return KIND_MP3;
    if (one_of(e, "flac")) return KIND_FLAC;
    if (one_of(e, "ogg oga")) return KIND_OGG;
    return 0;
}

/* What packs carry beside the music. */
static int companion(const char *name) {
    return name[0] == '.' || !strcasecmp(name, "Thumbs.db") ||
           one_of(extension(name), "cue ini txt md nfo m3u m3u8 jpg jpeg png gif bmp webp pdf sfv md5 log url");
}

/* ---- which song a name is ---------------------------------------------- */

static void normalise(const char *s, size_t n, char *out, size_t out_n) {
    size_t w = 0;
    for (size_t i = 0; i < n && w + 1 < out_n; i++)
        if (isalnum((unsigned char)s[i])) out[w++] = (char)tolower((unsigned char)s[i]);
    out[w] = 0;
}

static int title_song(const char *s, size_t n) {
    char want[64], have[64];
    normalise(s, n, want, sizeof want);
    if (!want[0]) return -1;
    for (int i = 0; i < SONGS; i++) {
        normalise(k_titles[i], strlen(k_titles[i]), have, sizeof have);
        if (!strcmp(want, have)) return i;
    }
    for (size_t i = 0; i < sizeof k_aliases / sizeof k_aliases[0]; i++)
        if (!strcmp(want, k_aliases[i].name)) return k_aliases[i].song;
    return -1;
}

/* A number at the head of s: the track (1-23) or the song id in hex (81-97). *used covers it and what
 * separates it from a title. -1 when there is none. */
static int number_song(const char *s, size_t *used) {
    const char *p = s;
    if (!strncasecmp(p, "track", 5)) {
        p += 5;
        while (*p == ' ') p++;
    }
    size_t n = 0;
    while (isalnum((unsigned char)p[n])) n++;
    if (!n || n > 3) return -1;
    char word[4] = {0};
    memcpy(word, p, n);
    char *end = NULL;
    int song = -1;
    long hex = strtol(word, &end, 16);
    if (n == 2 && !*end && hex >= FIRST_ID && hex < FIRST_ID + SONGS) song = (int)hex - FIRST_ID;
    else {
        long dec = strtol(word, &end, 10);
        if (!*end && dec >= 1 && dec <= SONGS) song = (int)dec - 1;
    }
    if (song < 0) return -1;
    p += n;
    p += strspn(p, " .-_)]");
    *used = (size_t)(p - s);
    return song;
}

/* The song a file name stands for, 0-22. -1: none. -2: its parts name different songs. */
static int identify(const char *file) {
    char stem[256];
    snprintf(stem, sizeof stem, "%s", file);
    char *dot = strrchr(stem, '.');
    if (dot && dot != stem && kind_of(file)) *dot = 0;
    for (char *p = stem; *p; p++)
        if (*p == '_') *p = ' ';
    int lone = -1, lead = -1, title = -1, clash = 0, first = 1;
    /* the parts of "Album - 05 - Exciting Town" */
    for (char *part = stem; part;) {
        char *next = strstr(part, " - ");
        if (next) { *next = 0; next += 3; }
        while (*part == ' ') part++;
        size_t used = 0;
        int num = number_song(part, &used);
        if (num >= 0) {
            if (!part[used]) {                       /* the part is only a number */
                if (lone >= 0 && lone != num) clash = 1;
                lone = num;
            } else if (first) lead = num;
        }
        const char *t = num >= 0 ? part + used : part;
        size_t n = strlen(t);
        /* "(Remastered)" and the like at the end are not part of the title */
        while (n && (t[n - 1] == ')' || t[n - 1] == ']')) {
            char open = t[n - 1] == ')' ? '(' : '[';
            while (n && t[n - 1] != open) n--;
            if (n) n--;
            while (n && t[n - 1] == ' ') n--;
        }
        int named = title_song(t, n);
        if (named >= 0) {
            if (title >= 0 && title != named) clash = 1;
            title = named;
        }
        first = 0;
        part = next;
    }
    int number = lone >= 0 ? lone : lead;
    if (number >= 0 && title >= 0 && number != title) clash = 1;
    if (clash) return -2;
    return number >= 0 ? number : title;
}

/* ---- the folder's own notes -------------------------------------------- */

static void trim_end(char *s) {
    size_t n = strlen(s);
    while (n && strchr(" \t\r\n", s[n - 1])) s[--n] = 0;
}

static void read_ini(const char *path, Song *songs) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[700];
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        if (!strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == ';' || !*p) continue;
        unsigned id = 0;
        int used = 0;
        if (sscanf(p, "%x%n", &id, &used) != 1 || id < FIRST_ID || id >= FIRST_ID + SONGS) continue;
        Song *s = &songs[id - FIRST_ID];
        p += used;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '=') {
            p++;
            while (*p == ' ' || *p == '\t') p++;
            trim_end(p);
            snprintf(s->file, sizeof s->file, "%s", p);
        } else if (!strncmp(p, "loop", 4)) {
            double a = -1.0, b = -1.0;
            if (sscanf(p + 4, "%lf %lf", &a, &b) >= 1) { s->loop_a = a; s->loop_b = b; }
        } else if (!strncmp(p, "start", 5)) {
            double a;
            if (sscanf(p + 5, "%lf", &a) == 1) s->start = a;
        } else if (!strncmp(p, "gain", 4)) {
            float g;
            if (sscanf(p + 4, "%f", &g) == 1) { s->gain = g; s->has_gain = 1; }
        }
    }
    fclose(f);
}

static int same_stem(const char *a, const char *b) {
    const char *da = strrchr(a, '.'), *db = strrchr(b, '.');
    size_t na = da ? (size_t)(da - a) : strlen(a), nb = db ? (size_t)(db - b) : strlen(b);
    return na == nb && !strncasecmp(a, b, na);
}

/* The file of the folder a music.ini or .cue means: by name, else by name without the extension (a list
 * written for the WAVs still fits the MP3s). -1 when there is none. */
static int find_source(const Source *src, int n, const char *name) {
    const char *slash = strrchr(name, '/'), *back = strrchr(name, '\\');
    if (back && (!slash || back > slash)) slash = back;
    if (slash) name = slash + 1;
    for (int i = 0; i < n; i++)
        if (!strcasecmp(src[i].name, name)) return i;
    for (int i = 0; i < n; i++)
        if (same_stem(src[i].name, name)) return i;
    return -1;
}

/* REM LOOP n under FILE "name": the loop point in 1/75 s, the loop running to the end. */
static int read_cue(const char *path, const Source *src, int nsrc, const int *song_of, Song *songs,
                    ClimConvert *out) {
    FILE *f = fopen(path, "r");
    if (!f) { fail(out, "A .cue file could not be read."); return 0; }
    char line[700], file[256] = "";
    int ok = 1;
    while (ok && fgets(line, sizeof line, f)) {
        char *p = line;
        if (!strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
        while (*p == ' ' || *p == '\t') p++;
        long sectors;
        if (!strncasecmp(p, "FILE ", 5)) {
            char *a = strchr(p, '"'), *b = a ? strchr(a + 1, '"') : NULL;
            if (b) snprintf(file, sizeof file, "%.*s", (int)(b - a - 1), a + 1);
            else file[0] = 0;
        } else if (!strncasecmp(p, "REM LOOP", 8) && sscanf(p + 8, "%ld", &sectors) == 1 && file[0]) {
            int i = find_source(src, nsrc, file);
            int song = i >= 0 ? song_of[i] : identify(file);
            if (song < 0) {
                fail(out, "A .cue gives a loop point for \"%.60s\", which matches none of the files.", file);
                ok = 0;
            } else songs[song].cue = (double)sectors / 75.0;
        }
    }
    fclose(f);
    return ok;
}

/* ---- decoding ----------------------------------------------------------- */

/* "LOOPSTART=n", in frames. */
static int tag(const char *c, size_t n, const char *key, int64_t *v) {
    size_t k = strlen(key);
    if (n <= k || n - k > 20 || strncasecmp(c, key, k) || c[k] != '=') return 0;
    char num[24] = {0};
    memcpy(num, c + k + 1, n - k - 1);
    char *end = NULL;
    long long x = strtoll(num, &end, 10);
    if (end == num || *end || x < 0) return 0;
    *v = x;
    return 1;
}

typedef struct { int64_t start, length, end; } Tags;

static void take_tag(Tags *t, const char *c, size_t n) {
    if (tag(c, n, "LOOPSTART", &t->start)) return;
    if (tag(c, n, "LOOPLENGTH", &t->length)) return;
    tag(c, n, "LOOPEND", &t->end);
}

static void apply_tags(const Tags *t, Audio *a) {
    if (t->start < 0) return;
    a->loop_a = t->start;
    a->loop_b = t->length > 0 ? t->start + t->length : t->end > 0 ? t->end : 0;
}

static void flac_meta(void *ud, drflac_metadata *m) {
    if (m->type != DRFLAC_METADATA_BLOCK_TYPE_VORBIS_COMMENT) return;
    drflac_vorbis_comment_iterator it;
    drflac_init_vorbis_comment_iterator(&it, m->data.vorbis_comment.commentCount, m->data.vorbis_comment.pComments);
    drflac_uint32 n;
    const char *c;
    while ((c = drflac_next_vorbis_comment(&it, &n))) take_tag(ud, c, n);
}

/* The WAV and Ogg decoders take what there is of a file cut short, so these two ask the file. */
static int wav_whole(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t h[12];
    int whole = 1;
    if (fseek(f, 0, SEEK_END) == 0) {
        long size = ftell(f);
        rewind(f);
        if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4)) {
            for (long at = 12; at + 8 <= size;) {
                if (fseek(f, at, SEEK_SET) != 0 || fread(h, 1, 8, f) != 8) break;
                uint32_t n = h[4] | (uint32_t)h[5] << 8 | (uint32_t)h[6] << 16 | (uint32_t)h[7] << 24;
                if (!memcmp(h, "data", 4)) { whole = (long)n <= size - at - 8; break; }
                at += 8 + (long)n + (long)(n & 1);
            }
        }
    }
    fclose(f);
    return whole;
}

/* A whole Ogg file ends with a whole page marked as the stream's last. */
static int ogg_whole(const char *path) {
    enum { TAIL = 128 * 1024 };                  /* a page is under 64 KB */
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t *b = malloc(TAIL);
    size_t n = 0;
    if (b && fseek(f, 0, SEEK_END) == 0) {
        long size = ftell(f);
        if (fseek(f, size > TAIL ? size - TAIL : 0, SEEK_SET) == 0) n = fread(b, 1, TAIL, f);
    }
    fclose(f);
    int whole = 0;
    for (size_t i = 0; i + 27 <= n; i++) {
        if (memcmp(b + i, "OggS", 4) || i + 27 + b[i + 26] > n) continue;
        size_t end = i + 27 + b[i + 26];
        for (int k = 0; k < b[i + 26]; k++) end += b[i + 27 + k];
        if (end <= n && (b[i + 5] & 4)) whole = 1;
    }
    free(b);
    return whole;
}

/* NULL, or why this cannot be converted. */
static const char *check_shape(Audio *a) {
    if (a->channels < 1 || a->channels > 2) return "has more than two channels";
    if (a->rate < 8000 || a->rate > 192000) return "has a sample rate the game cannot play";
    if (a->frames < 2) return "has no audio in it";
    if (a->frames > (uint64_t)a->rate * MAX_SECONDS) return "is too long";
    return NULL;
}

static const char *room(Audio *a) {
    const char *why = check_shape(a);
    if (why) return why;
    a->pcm = malloc((size_t)a->frames * (size_t)a->channels * sizeof *a->pcm);
    return a->pcm ? NULL : "is too large to decode";
}

static const char *decode(const char *path, int kind, Audio *a) {
    memset(a, 0, sizeof *a);
    a->loop_a = -1;
    const char *why = NULL;
    Tags tags = {-1, 0, 0};
    if (kind == KIND_WAV) {
        drwav w;
        if (!drwav_init_file_with_metadata(&w, path, 0, NULL)) return "is not a WAV file this converter reads";
        a->channels = w.channels;
        a->rate = (int)w.sampleRate;
        a->frames = w.totalPCMFrameCount;
        if (!wav_whole(path)) { drwav_uninit(&w); return "is cut short or damaged"; }
        for (drwav_uint32 i = 0; i < w.metadataCount; i++) {
            const drwav_metadata *m = &w.pMetadata[i];
            if (m->type == drwav_metadata_type_smpl && m->data.smpl.sampleLoopCount > 0) {
                a->loop_a = m->data.smpl.pLoops[0].firstSampleOffset;
                a->loop_b = (int64_t)m->data.smpl.pLoops[0].lastSampleOffset + 1;
            }
        }
        why = room(a);
        if (!why && drwav_read_pcm_frames_s16(&w, a->frames, a->pcm) != a->frames) why = "is cut short or damaged";
        drwav_uninit(&w);
    } else if (kind == KIND_MP3) {
        drmp3 m;
        if (!drmp3_init_file(&m, path, NULL)) return "is not a readable MP3";
        a->channels = (int)m.channels;
        a->rate = (int)m.sampleRate;
        a->frames = drmp3_get_pcm_frame_count(&m);
        why = room(a);
        if (!why && drmp3_read_pcm_frames_s16(&m, a->frames, a->pcm) != a->frames) why = "is cut short or damaged";
        drmp3_uninit(&m);
    } else if (kind == KIND_FLAC) {
        drflac *f = drflac_open_file_with_metadata(path, flac_meta, &tags, NULL);
        if (!f) return "is not a readable FLAC file";
        a->channels = f->channels;
        a->rate = (int)f->sampleRate;
        a->frames = f->totalPCMFrameCount;
        why = room(a);
        if (!why && drflac_read_pcm_frames_s16(f, a->frames, a->pcm) != a->frames) why = "is cut short or damaged";
        drflac_close(f);
    } else {
        int err = 0;
        stb_vorbis *v = stb_vorbis_open_filename(path, &err, NULL);
        if (!v) return "is not Ogg Vorbis (an .ogg can also hold Opus, which is not read)";
        stb_vorbis_info info = stb_vorbis_get_info(v);
        stb_vorbis_comment c = stb_vorbis_get_comment(v);
        for (int i = 0; i < c.comment_list_length; i++)
            take_tag(&tags, c.comment_list[i], strlen(c.comment_list[i]));
        a->channels = info.channels;
        a->rate = (int)info.sample_rate;
        a->frames = stb_vorbis_stream_length_in_samples(v);
        why = room(a);
        if (!why) {
            uint64_t got = 0;
            while (got < a->frames) {
                uint64_t left = (a->frames - got) * (uint64_t)a->channels;
                int n = stb_vorbis_get_samples_short_interleaved(v, a->channels, a->pcm + got * (uint64_t)a->channels,
                                                                 left > 65536 ? 65536 : (int)left);
                if (n <= 0) break;
                got += (uint64_t)n;
            }
            if (got != a->frames || !ogg_whole(path)) why = "is cut short or damaged";
        }
        stb_vorbis_close(v);
    }
    apply_tags(&tags, a);
    if (why) { free(a->pcm); a->pcm = NULL; }
    return why;
}

/* ---- writing ------------------------------------------------------------ */

#define PHASES 512
#define ZEROS 16

/* A windowed-sinc resampler down to LOW_RATE. 0 when out of memory. */
static int lower_rate(Audio *a) {
    const double pi = 3.14159265358979323846;
    double step = (double)a->rate / LOW_RATE;
    double cut = 0.95 / step;                               /* of the source's Nyquist */
    int half = (int)ceil(ZEROS / cut), taps = 2 * half;
    uint64_t frames = (uint64_t)((double)a->frames / step);
    int ch = a->channels;
    float *table = malloc(sizeof *table * (size_t)PHASES * (size_t)taps);
    int16_t *pcm = malloc(sizeof *pcm * (size_t)frames * (size_t)ch);
    if (!table || !pcm) { free(table); free(pcm); return 0; }
    for (int p = 0; p < PHASES; p++) {
        double sum = 0.0;
        float *row = table + (size_t)p * (size_t)taps;
        for (int k = 0; k < taps; k++) {
            double x = (double)(k - half + 1) - (double)p / PHASES;
            double s = x == 0.0 ? 1.0 : sin(pi * cut * x) / (pi * cut * x);
            double w = 0.42 + 0.5 * cos(pi * x / half) + 0.08 * cos(2 * pi * x / half);
            row[k] = (float)(s * w);
            sum += row[k];
        }
        for (int k = 0; k < taps; k++) row[k] = (float)(row[k] / sum);
    }
    for (uint64_t i = 0; i < frames; i++) {
        double at = (double)i * step;
        int64_t base = (int64_t)at;
        const float *row = table + (size_t)((at - (double)base) * PHASES) * (size_t)taps;
        for (int c = 0; c < ch; c++) {
            float v = 0.0f;
            for (int k = 0; k < taps; k++) {
                int64_t j = base + k - half + 1;
                if (j < 0) j = 0;
                if (j >= (int64_t)a->frames) j = (int64_t)a->frames - 1;
                v += row[k] * (float)a->pcm[j * ch + c];
            }
            long s = lrintf(v);
            pcm[i * (uint64_t)ch + (uint64_t)c] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
        }
    }
    free(table);
    free(a->pcm);
    a->pcm = pcm;
    a->frames = frames;
    a->rate = LOW_RATE;
    return 1;
}

static void put32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static long wav_bytes(const Audio *a) { return 44 + (long)a->frames * a->channels * 2; }

static int write_wav(const char *path, const Audio *a) {
    uint32_t data = (uint32_t)(wav_bytes(a) - 44);
    uint8_t h[44] = "RIFF....WAVEfmt ";
    put32(h + 4, data + 36);
    put32(h + 16, 16);
    h[20] = 1;
    h[22] = (uint8_t)a->channels;
    put32(h + 24, (uint32_t)a->rate);
    put32(h + 28, (uint32_t)(a->rate * a->channels * 2));
    h[32] = (uint8_t)(a->channels * 2);
    h[34] = 16;
    memcpy(h + 36, "data", 4);
    put32(h + 40, data);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    /* the port's hosts are little-endian, so the samples go out as they are */
    int ok = fwrite(h, 1, sizeof h, f) == sizeof h && fwrite(a->pcm, 1, data, f) == data;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

/* ---- the whole job ------------------------------------------------------ */

static int by_name(const void *a, const void *b) {
    return strcmp(((const Source *)a)->name, ((const Source *)b)->name);
}

/* The folder's music files and notes. Returns the number of files, or -1. */
static int scan(const char *dir, Source *src, char *ini, char cues[][256], int *ncue, ClimConvert *out) {
    DIR *d = opendir(dir);
    if (!d) { fail(out, "That folder could not be opened."); return -1; }
    int n = 0, bad = 0;
    char first_bad[256] = "";
    struct dirent *ent;
    while ((ent = readdir(d))) {
        const char *name = ent->d_name;
        char path[4400];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", dir, name);
        if (name[0] == '.' || stat(path, &st) != 0 || S_ISDIR(st.st_mode)) continue;
        if (!strcasecmp(name, "music.ini")) snprintf(ini, 256, "%s", name);
        else if (one_of(extension(name), "cue")) {
            if (*ncue < 8) snprintf(cues[(*ncue)++], 256, "%s", name);
        } else if (kind_of(name)) {
            if (n == MAX_FILES) { fail(out, "There are far more than 23 music files."); n = -1; break; }
            snprintf(src[n].name, sizeof src[n].name, "%s", name);
            src[n++].kind = kind_of(name);
        } else if (!companion(name)) {
            if (!bad || strcmp(name, first_bad) < 0) snprintf(first_bad, sizeof first_bad, "%s", name);
            bad++;
        }
    }
    closedir(d);
    if (n >= 0 && bad) {
        fail(out, "\"%.60s\" is not a format this converter reads (WAV, MP3, FLAC or OGG).", first_bad);
        if (bad > 1) append(out->msg, sizeof out->msg, " So are %d other files.", bad - 1);
        return -1;
    }
    if (n > 0) qsort(src, (size_t)n, sizeof *src, by_name);
    return n;
}

/* Which file is which song. song_of[file] and file_of[song] are filled. */
static int match(const Source *src, int n, const Song *songs, int *song_of, int *file_of, ClimConvert *out) {
    for (int i = 0; i < n; i++) song_of[i] = -1;
    for (int s = 0; s < SONGS; s++) file_of[s] = -1;
    for (int s = 0; s < SONGS; s++) {                        /* what music.ini says wins */
        if (!songs[s].file[0]) continue;
        int i = find_source(src, n, songs[s].file);
        if (i < 0) {
            fail(out, "music.ini names \"%.60s\" for %s, but there is no such file.", songs[s].file, k_titles[s]);
            return 0;
        }
        if (song_of[i] >= 0) { fail(out, "music.ini gives \"%.60s\" to two songs.", src[i].name); return 0; }
        song_of[i] = s;
        file_of[s] = i;
    }
    int unknown = 0;
    const char *first = NULL;
    int first_clash = 0;
    for (int i = 0; i < n; i++) {
        if (song_of[i] >= 0) continue;
        int s = identify(src[i].name);
        if (s < 0) {
            if (!unknown++) { first = src[i].name; first_clash = s == -2; }
            continue;
        }
        if (file_of[s] >= 0) {
            fail(out, "\"%.60s\" and \"%.60s\" are both %02x %s.", src[file_of[s]].name, src[i].name,
                 FIRST_ID + s, k_titles[s]);
            return 0;
        }
        song_of[i] = s;
        file_of[s] = i;
    }
    if (unknown) {
        fail(out, first_clash ? "The number and title in \"%.60s\" are different songs."
                              : "\"%.60s\" matches none of the 23 songs.", first);
        if (unknown > 1) append(out->msg, sizeof out->msg, " %d other files do not match either.", unknown - 1);
        append(out->msg, sizeof out->msg, " Put the track number (1-23) or the title in the name.");
        return 0;
    }
    int missing = 0;
    for (int s = 0; s < SONGS; s++) missing += file_of[s] < 0;
    if (missing) {
        fail(out, "%d of the 23 songs %s missing:", missing, missing == 1 ? "is" : "are");
        for (int s = 0, shown = 0; s < SONGS && shown < SHOWN; s++) {
            if (file_of[s] >= 0) continue;
            append(out->msg, sizeof out->msg, "%s %d %s", shown++ ? "," : "", s + 1, k_titles[s]);
        }
        if (missing > SHOWN) append(out->msg, sizeof out->msg, " and %d more", missing - SHOWN);
        append(out->msg, sizeof out->msg, ".");
        return 0;
    }
    return 1;
}

/* The folder's name, or the file's without its extension, with anything a pack's name cannot have replaced. */
static void pack_name(const char *dir, int is_file, char *out, size_t n) {
    size_t end = strlen(dir);
    while (end > 1 && dir[end - 1] == '/') end--;
    size_t start = end;
    while (start && dir[start - 1] != '/') start--;
    if (is_file)
        for (size_t i = end; i > start + 1; i--)
            if (dir[i - 1] == '.') { end = i - 1; break; }
    size_t w = 0;
    for (size_t i = start; i < end && w + 1 < n; i++) {
        unsigned char c = (unsigned char)dir[i];
        out[w++] = isalnum(c) || c == '-' || c == '_' || c == ' ' ? (char)c : '_';
    }
    out[w] = 0;
    if (!w) snprintf(out, n, "pack");
}

/* Decode one song, write it as NN.wav into dest, and add its lines to ini. */
static int convert_one(const char *dir, const Source *src, const Song *song, int s, const char *dest, FILE *ini,
                       ClimConvert *out) {
    char path[4400];
    snprintf(path, sizeof path, "%s/%s", dir, src->name);
    Audio a;
    const char *why = decode(path, src->kind, &a);
    if (why) { fail(out, "\"%.60s\" %s.", src->name, why); return 0; }

    /* loop points in seconds, which a change of rate leaves alone */
    double la = song->loop_a, lb = song->loop_b, length = (double)a.frames / a.rate;
    if (la < 0 && song->cue >= 0) { la = song->cue; lb = -1; }
    if (la < 0 && a.loop_a >= 0) {
        la = (double)a.loop_a / a.rate;
        lb = a.loop_b > 0 ? (double)a.loop_b / a.rate : -1;
    }
    if (la >= length) {
        fail(out, "The loop point of \"%.60s\" (%.2f s) is past its end (%.2f s).", src->name, la, length);
        free(a.pcm);
        return 0;
    }
    if (lb > length) lb = length;

    int lowered = 0;
    if (wav_bytes(&a) > MAX_WAV && a.rate > LOW_RATE) {
        if (!lower_rate(&a)) {
            fail(out, "Not enough memory to convert \"%.60s\".", src->name);
            free(a.pcm);
            return 0;
        }
        lowered = 1;
    }
    if (wav_bytes(&a) > MAX_WAV) {
        fail(out, "\"%.60s\" is too long: over 64 MB as a WAV, the most the game loads.", src->name);
        free(a.pcm);
        return 0;
    }
    snprintf(path, sizeof path, "%s/%02x.wav", dest, FIRST_ID + s);
    int ok = write_wav(path, &a);
    free(a.pcm);
    if (!ok) { fail(out, "The converted files could not be written: %s.", strerror(errno)); return 0; }

    fprintf(ini, "# %02x.wav was %s\n", FIRST_ID + s, src->name);
    if (lowered) fprintf(ini, "#   saved at 32 kHz to fit the 64 MB limit\n");
    if (la >= 0) {
        if (lb > la) fprintf(ini, "%02x loop %.6f %.6f\n", FIRST_ID + s, la, lb);
        else fprintf(ini, "%02x loop %.6f\n", FIRST_ID + s, la);
        out->loops++;
    }
    if (song->start >= 0) fprintf(ini, "%02x start %.6f\n", FIRST_ID + s, song->start);
    if (song->has_gain) fprintf(ini, "%02x gain %g\n", FIRST_ID + s, (double)song->gain);
    out->lowered += lowered;
    return 1;
}

/* Is path the folder root, or inside it? */
static int inside(const char *path, const char *root) {
    char *a = realpath(path, NULL), *b = realpath(root, NULL);
    size_t n = b ? strlen(b) : 0;
    int in = a && b && !strncmp(a, b, n) && (!a[n] || a[n] == '/');
    free(a);
    free(b);
    return in;
}

/* A job's folders. '~' is in no pack's name (mods.c), so none of them is ever listed. */
typedef struct {
    char root[4096];                     /* where the packs are */
    char temp[4200], old[4200], unpack[4200], dest[4200];
    int exists;                          /* a pack of this name is installed */
} Job;

/* May the pack out->pack be written? Asks when there is one already. */
static int claim(Job *job, int replace, const ClimConvertHost *host, ClimConvert *out) {
    snprintf(job->dest, sizeof job->dest, "%s/%s", job->root, out->pack);
    struct stat st;
    job->exists = lstat(job->dest, &st) == 0;
    if (!job->exists || replace || (host && host->replace && host->replace(host->ud, out->pack))) return 1;
    fail(out, "Kept the installed pack \"%s\".", out->pack);
    return 0;
}

/* Move a finished folder into the pack's place. */
static int install(Job *job, const char *built, ClimConvert *out) {
    clim_mods_remove_tree(job->old);
    if (job->exists && rename(job->dest, job->old) != 0) { fail(out, "The old pack could not be replaced."); return 0; }
    if (rename(built, job->dest) != 0) {
        if (job->exists && rename(job->old, job->dest) != 0)
            fail(out, "The new pack could not be installed; the old one is in %s.", job->old);
        else fail(out, "The new pack could not be installed.");
        return 0;
    }
    clim_mods_remove_tree(job->old);
    return 1;
}

static int convert_folder(Job *job, const char *dir, int replace, const ClimConvertHost *host, ClimConvert *out) {
    Source *src = calloc(MAX_FILES, sizeof *src);
    Song *songs = calloc(SONGS, sizeof *songs);
    char ini_name[256] = "", cues[8][256];
    int ncue = 0, song_of[MAX_FILES], file_of[SONGS];
    int rc = CLIM_CONVERT_FAILED;
    char path[4400];
    if (!src || !songs) { fail(out, "Out of memory."); goto done; }
    for (int s = 0; s < SONGS; s++) songs[s].loop_a = songs[s].loop_b = songs[s].start = songs[s].cue = -1;

    int n = scan(dir, src, ini_name, cues, &ncue, out);
    if (n < 0) goto done;
    if (!n) { fail(out, "No WAV, MP3, FLAC or OGG files were found."); goto done; }
    if (ini_name[0]) {
        snprintf(path, sizeof path, "%s/%s", dir, ini_name);
        read_ini(path, songs);
    }
    if (!match(src, n, songs, song_of, file_of, out)) goto done;
    for (int i = 0; i < ncue; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, cues[i]);
        if (!read_cue(path, src, n, song_of, songs, out)) goto done;
    }
    if (!claim(job, replace, host, out)) { rc = CLIM_CONVERT_KEPT; goto done; }

    /* Built aside and moved into place, so that a failure leaves no half pack and keeps the old one. */
    clim_mods_remove_tree(job->temp);
    if (clim_mkdir_p(job->temp) != 0) { fail(out, "The music folder could not be written to."); goto done; }
    snprintf(path, sizeof path, "%s/music.ini", job->temp);
    FILE *ini = fopen(path, "w");
    int ok = ini != NULL;
    if (!ok) fail(out, "The music folder could not be written to.");
    else fprintf(ini, "# Made by the music converter. Loop points are in seconds.\n");
    for (int s = 0; ok && s < SONGS; s++) {
        if (host && host->progress) host->progress(host->ud, s, SONGS, src[file_of[s]].name);
        ok = convert_one(dir, &src[file_of[s]], &songs[s], s, job->temp, ini, out);
    }
    if (ini && fclose(ini) != 0 && ok) { fail(out, "The converted files could not be written."); ok = 0; }
    if (ok) ok = install(job, job->temp, out);
    if (ok) { out->converted = 1; rc = CLIM_CONVERT_OK; }
    else clim_mods_remove_tree(job->temp);
done:
    free(src);
    free(songs);
    return rc;
}

/* ---- archives ----------------------------------------------------------- */

/* Unpack the music files and their notes, all into one folder. Only plain files are written, under their
 * own names without any folders, so nothing an archive says can put a file elsewhere. */
static int unpack(const char *path, const char *into, const ClimConvertHost *host, ClimConvert *out) {
    struct archive *a = archive_read_new();
    if (!a) { fail(out, "Out of memory."); return 0; }
    archive_read_support_format_zip(a);
    archive_read_support_format_7zip(a);
    archive_read_support_format_rar(a);
    archive_read_support_format_rar5(a);
    /* so that names outside ASCII come out whole */
    locale_t utf8 = newlocale(LC_CTYPE_MASK, "C.UTF-8", (locale_t)0), before = (locale_t)0;
    if (utf8) before = uselocale(utf8);

    int ok = 0, files = 0;
    long long total = 0;
    static uint8_t block[65536];
    if (archive_read_open_filename(a, path, sizeof block) != ARCHIVE_OK) {
        fail(out, "That is not a zip, 7z or rar archive that can be read.");
        goto done;
    }
    for (;;) {
        struct archive_entry *e;
        int r = archive_read_next_header(a, &e);
        if (r == ARCHIVE_EOF) break;
        if (r < ARCHIVE_WARN) goto damaged;
        const char *full = archive_entry_pathname_utf8(e);
        if (!full) full = archive_entry_pathname(e);
        if (!full || archive_entry_filetype(e) != AE_IFREG || strstr(full, "__MACOSX")) continue;
        const char *name = full;
        for (const char *p = full; *p; p++)
            if (*p == '/' || *p == '\\') name = p + 1;
        if (!name[0] || name[0] == '.') continue;
        if (one_of(extension(name), "m4a aac mp4 alac opus wma aiff aif ape wv mpc mka mp2 ra au dsf mid midi vgm vgz spc gym")) {
            fail(out, "\"%.60s\" is not a format this converter reads (WAV, MP3, FLAC or OGG).", name);
            goto done;
        }
        if (!kind_of(name) && !one_of(extension(name), "cue") && strcasecmp(name, "music.ini")) continue;
        if (archive_entry_is_encrypted(e)) { fail(out, "That archive needs a password, which is not supported."); goto done; }
        if (++files > MAX_FILES) { fail(out, "There are far more than 23 music files."); goto done; }
        if (strlen(name) > 250) { fail(out, "\"%.60s...\" has too long a name.", name); goto done; }
        if (host && host->progress) host->progress(host->ud, files - 1, 0, name);

        char dest[4600];
        snprintf(dest, sizeof dest, "%s/%s", into, strcasecmp(name, "music.ini") ? name : "music.ini");
        FILE *f = fopen(dest, "wbx");
        if (!f) {
            if (errno == EEXIST) fail(out, "The archive has two files named \"%.60s\".", name);
            else fail(out, "\"%.60s\" could not be unpacked: %s.", name, strerror(errno));
            goto done;
        }
        long long size = 0;
        la_ssize_t got;
        int written = 1;
        while (written && (got = archive_read_data(a, block, sizeof block)) > 0) {
            size += got;
            total += got;
            if (size > MAX_UNPACKED_FILE || total > MAX_UNPACKED) {
                fclose(f);
                fail(out, "That archive unpacks to far more than a music pack.");
                goto done;
            }
            written = fwrite(block, 1, (size_t)got, f) == (size_t)got;
        }
        if (fclose(f) != 0) written = 0;
        if (!written) { fail(out, "The archive could not be unpacked: %s.", strerror(errno)); goto done; }
        if (got < 0) goto damaged;
    }
    ok = 1;
    goto done;
damaged:
    fail(out, "That archive is damaged, or uses something this cannot read (%.120s).",
         archive_error_string(a) ? archive_error_string(a) : "no detail");
done:
    archive_read_free(a);
    if (utf8) { uselocale(before); freelocale(utf8); }
    return ok;
}

/* The song id a "8F.wav" is named for, or -1. */
static int named_id(const char *name) {
    if (strlen(name) != 6 || !isxdigit((unsigned char)name[0]) || !isxdigit((unsigned char)name[1])) return -1;
    int id = (int)strtol(name, NULL, 16);
    return id >= FIRST_ID && id < FIRST_ID + SONGS && kind_of(name) == KIND_WAV ? id : -1;
}

/* Is the unpacked folder a pack the game can play as it stands? Nothing but WAVs within the game's limit,
 * each named by id or by music.ini, and no .cue whose loop points would be lost. */
static int ready_made(const char *dir) {
    Source *src = calloc(MAX_FILES, sizeof *src);
    Song *songs = calloc(SONGS, sizeof *songs);
    char ini_name[256] = "", cues[8][256], path[4400];
    int ncue = 0, ready = 0;
    ClimConvert unused;
    memset(&unused, 0, sizeof unused);
    int n = src && songs ? scan(dir, src, ini_name, cues, &ncue, &unused) : -1;
    if (n > 0 && !ncue) {
        if (ini_name[0]) {
            snprintf(path, sizeof path, "%s/%s", dir, ini_name);
            read_ini(path, songs);
        }
        ready = 1;
        for (int s = 0; s < SONGS; s++)          /* every file music.ini names is there, under that name */
            if (songs[s].file[0]) {
                int i = find_source(src, n, songs[s].file);
                if (i < 0 || strcmp(src[i].name, songs[s].file)) ready = 0;
            }
        for (int i = 0; ready && i < n; i++) {
            int listed = 0;
            for (int s = 0; s < SONGS; s++) listed |= !strcmp(src[i].name, songs[s].file);
            struct stat st;
            snprintf(path, sizeof path, "%s/%s", dir, src[i].name);
            if (src[i].kind != KIND_WAV || (!listed && named_id(src[i].name) < 0) ||
                stat(path, &st) != 0 || st.st_size > MAX_WAV)
                ready = 0;
        }
    }
    free(src);
    free(songs);
    return ready;
}

/* Check each WAV of a ready-made pack, and give the id-named ones the spelling the game looks for. */
static int tidy(const char *dir, ClimConvert *out) {
    char names[MAX_FILES][256];
    int n = 0, ok = 1;
    DIR *d = opendir(dir);
    if (!d) { fail(out, "The unpacked files could not be read."); return 0; }
    struct dirent *ent;
    while ((ent = readdir(d)) && n < MAX_FILES)
        if (kind_of(ent->d_name) == KIND_WAV) snprintf(names[n++], 256, "%s", ent->d_name);
    closedir(d);
    Song songs[SONGS];
    memset(songs, 0, sizeof songs);
    char path[4400];
    snprintf(path, sizeof path, "%s/music.ini", dir);
    read_ini(path, songs);
    for (int i = 0; ok && i < n; i++) {
        Audio a;
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        const char *why = decode(path, KIND_WAV, &a);
        if (why) { fail(out, "\"%.60s\" %s.", names[i], why); return 0; }
        free(a.pcm);
        int id = named_id(names[i]), listed = 0;
        for (int s = 0; s < SONGS; s++) listed |= !strcmp(names[i], songs[s].file);
        if (id < 0 || listed) continue;
        char want[4400];
        snprintf(want, sizeof want, "%s/%02x.wav", dir, id);
        struct stat st;
        if (!strcmp(path, want)) continue;
        if (lstat(want, &st) == 0 || rename(path, want) != 0) {
            fail(out, "There are two files for song %02x.", id);
            ok = 0;
        }
    }
    return ok;
}

static int add_archive(Job *job, const char *path, int replace, const ClimConvertHost *host, ClimConvert *out) {
    const char *part = strcasestr(path, ".part");
    if (part && isdigit((unsigned char)part[5]) && !strcasecmp(extension(path), "rar")) {
        fail(out, "An archive split into parts is not supported. Unpack it and add the folder.");
        return CLIM_CONVERT_FAILED;
    }
    clim_mods_remove_tree(job->unpack);
    if (clim_mkdir_p(job->unpack) != 0) {
        fail(out, "The music folder could not be written to.");
        return CLIM_CONVERT_FAILED;
    }
    int rc = CLIM_CONVERT_FAILED;
    if (unpack(path, job->unpack, host, out)) {
        if (!ready_made(job->unpack)) rc = convert_folder(job, job->unpack, replace, host, out);
        else if (tidy(job->unpack, out)) {
            if (!claim(job, replace, host, out)) rc = CLIM_CONVERT_KEPT;
            else if (install(job, job->unpack, out)) rc = CLIM_CONVERT_OK;
        }
    }
    clim_mods_remove_tree(job->unpack);
    return rc;
}

/* One WAV goes in as it is (mods.c). */
static int add_wav(Job *job, const char *path, int replace, const ClimConvertHost *host, ClimConvert *out) {
    if (!claim(job, replace, host, out)) return CLIM_CONVERT_KEPT;
    char id[CLIM_MOD_NAME], err[192] = "";
    if (!clim_mods_install_music(path, id, sizeof id, err, sizeof err)) {
        fail(out, "%s", err[0] ? err : "That file could not be installed.");
        return CLIM_CONVERT_FAILED;
    }
    return CLIM_CONVERT_OK;
}

int clim_add_music(const char *path, int replace, const ClimConvertHost *host, ClimConvert *out) {
    memset(out, 0, sizeof *out);
    Job job;
    memset(&job, 0, sizeof job);
    if (!clim_mods_music_root(job.root, sizeof job.root) || clim_mkdir_p(job.root) != 0) {
        fail(out, "The music folder could not be created.");
        return CLIM_CONVERT_FAILED;
    }
    snprintf(job.temp, sizeof job.temp, "%s/~convert", job.root);
    snprintf(job.old, sizeof job.old, "%s/~old", job.root);
    snprintf(job.unpack, sizeof job.unpack, "%s/~unpack", job.root);

    struct stat st;
    if (stat(path, &st) != 0) { fail(out, "That file or folder could not be opened."); return CLIM_CONVERT_FAILED; }
    int folder = S_ISDIR(st.st_mode);
    pack_name(path, !folder, out->pack, sizeof out->pack);
    if (folder) {
        if (inside(path, job.root)) {
            fail(out, "That folder is already an installed pack. Choose your own copy of the files.");
            return CLIM_CONVERT_FAILED;
        }
        return convert_folder(&job, path, replace, host, out);
    }
    if (!strcasecmp(extension(path), "wav")) return add_wav(&job, path, replace, host, out);
    return add_archive(&job, path, replace, host, out);
}
