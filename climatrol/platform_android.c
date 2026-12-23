/* Copy a content:// URI, and send the activity to the background.
 * Compiled only for Android. */
#include "platform_android.h"
#include "userdir.h"

#include <SDL3/SDL.h>

#include <jni.h>
#include <stdio.h>
#include <stdlib.h>

int clim_android_copy_uri(const char *uri, const char *dest) {
    if (!uri || !uri[0] || !dest || !dest[0]) return 0;
    SDL_IOStream *in = SDL_IOFromFile(uri, "rb");
    if (!in) {
        fprintf(stderr, "cannot open %s: %s\n", uri, SDL_GetError());
        return 0;
    }
    /* A cartridge image is 786432 bytes. Stop past 2 MB so a wrong pick
     * cannot fill the phone's storage. content:// often has no known length. */
    const size_t cap_max = 2u * 1024u * 1024u;
    size_t cap = 65536;
    size_t n = 0;
    uint8_t *buf = malloc(cap);
    if (!buf) { SDL_CloseIO(in); return 0; }
    for (;;) {
        if (n == cap) {
            if (cap >= cap_max) {
                fprintf(stderr, "refusing %s (larger than %zu bytes)\n", uri, cap_max);
                free(buf);
                SDL_CloseIO(in);
                return 0;
            }
            size_t ncap = cap * 2;
            if (ncap > cap_max) ncap = cap_max;
            uint8_t *grown = realloc(buf, ncap);
            if (!grown) { free(buf); SDL_CloseIO(in); return 0; }
            buf = grown;
            cap = ncap;
        }
        size_t got = SDL_ReadIO(in, buf + n, cap - n);
        if (got == 0) break;
        n += got;
    }
    SDL_CloseIO(in);
    if (n == 0) {
        fprintf(stderr, "cannot read %s\n", uri);
        free(buf);
        return 0;
    }
    int ok = clim_write_atomic(dest, buf, n);
    free(buf);
    if (!ok) fprintf(stderr, "could not write %s\n", dest);
    return ok;
}

int clim_android_export_file(const char *src, const char *uri) {
    if (!src || !src[0] || !uri || !uri[0]) return 0;
    FILE *f = fopen(src, "rb");
    if (!f) return 0;
    uint8_t buf[16384];
    size_t n = fread(buf, 1, sizeof buf, f);
    int extra = fgetc(f);
    fclose(f);
    if (extra != EOF || (n != 8192 && n != 16384)) return 0;
    SDL_IOStream *out = SDL_IOFromFile(uri, "wb");
    if (!out) {
        fprintf(stderr, "cannot open %s: %s\n", uri, SDL_GetError());
        return 0;
    }
    size_t wrote = SDL_WriteIO(out, buf, n);
    SDL_CloseIO(out);
    if (wrote != n) fprintf(stderr, "could not write %s\n", uri);
    return wrote == n;
}

void clim_android_move_to_back(void) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (!env || !activity) return;
    jclass cls = (*env)->GetObjectClass(env, activity);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    jmethodID mid = cls ? (*env)->GetMethodID(env, cls, "moveTaskToBack", "(Z)Z") : NULL;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (mid) (*env)->CallBooleanMethod(env, activity, mid, JNI_TRUE);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}
