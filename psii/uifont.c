#include "uifont.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-qual"
#endif
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

static SDL_Texture *font_tex;
static stbtt_bakedchar font_ch[96];
static int font_ok, font_tried;

#if !defined(__ANDROID__) && !defined(PSII_SWITCH)
static void *file_bytes(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long len = ftell(f);
    if (len <= 0 || len > 8 * 1024 * 1024) { fclose(f); return NULL; }
    rewind(f);
    void *b = malloc((size_t)len);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(b); return NULL; }
    fclose(f);
    *n = (size_t)len;
    return b;
}
#endif

/* Returns memory to free with free(). */
static void *load_font_file(size_t *n) {
#ifdef __ANDROID__
    size_t len = 0;
    void *b = SDL_LoadFile("NotoSans-Regular.ttf", &len);
    if (!b) return NULL;
    void *copy = malloc(len);
    if (copy) { memcpy(copy, b, len); *n = len; }
    SDL_free(b);
    return copy;
#elif defined(PSII_SWITCH)
    return psii_switch_font_copy(n);
#else
    const char *rel[] = {
        "res/fonts/NotoSans-Regular.ttf",
        "../../res/fonts/NotoSans-Regular.ttf",
        "../share/psii-recomp/NotoSans-Regular.ttf",
        "NotoSans-Regular.ttf",
    };
    char base_path[1024];
    const char *base = SDL_GetBasePath();
    for (int i = 0; i < 4; i++) {
        if (base && snprintf(base_path, sizeof base_path, "%s%s", base, rel[i]) < (int)sizeof base_path) {
            void *b = file_bytes(base_path, n);
            if (b) return b;
        }
        void *b = file_bytes(rel[i], n);
        if (b) return b;
    }
    return NULL;
#endif
}

int psii_font_init(SDL_Renderer *ren) {
    if (font_ok) return 1;
    if (font_tried || !ren) return 0;
    font_tried = 1;
    size_t n = 0;
    unsigned char *ttf = load_font_file(&n);
    if (!ttf) return 0;
    const int dim = 512;
    unsigned char *alpha = calloc((size_t)dim * (size_t)dim, 1);
    if (!alpha) { free(ttf); return 0; }
    int rows = stbtt_BakeFontBitmap(ttf, 0, PSII_FONT_PX, alpha, dim, dim, 32, 96, font_ch);
    free(ttf);
    if (rows <= 0) { free(alpha); return 0; }
    SDL_Surface *surf = SDL_CreateSurface(dim, dim, SDL_PIXELFORMAT_RGBA32);
    if (!surf) { free(alpha); return 0; }
    if (!SDL_LockSurface(surf)) { SDL_DestroySurface(surf); free(alpha); return 0; }
    Uint32 *out = (Uint32 *)surf->pixels;
    int pitch = surf->pitch / 4;
    for (int y = 0; y < dim; y++)
        for (int x = 0; x < dim; x++)
            out[y * pitch + x] = (Uint32)alpha[y * dim + x] << 24 | 0x00FFFFFFu;
    SDL_UnlockSurface(surf);
    free(alpha);
    font_tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_DestroySurface(surf);
    if (!font_tex) return 0;
    SDL_SetTextureBlendMode(font_tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(font_tex, SDL_SCALEMODE_LINEAR);
    font_ok = 1;
    return 1;
}

float psii_font_width(const char *s, float scale) {
    if (!s) return 0;
    if (!font_ok) return (float)strlen(s) * 8.f * scale;
    float w = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int c = (*p < 32 || *p > 126) ? '?' : (int)*p;
        w += font_ch[c - 32].xadvance * scale;
    }
    return w;
}

void psii_font_draw(SDL_Renderer *ren, float x, float y, float scale, const char *s, int r, int g, int b, int a) {
    if (!s || !s[0]) return;
    if (!font_ok) {
        SDL_SetRenderScale(ren, scale, scale);
        SDL_SetRenderDrawColor(ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
        SDL_RenderDebugText(ren, x / scale, y / scale, s);
        SDL_SetRenderScale(ren, 1.f, 1.f);
        return;
    }
    SDL_SetTextureColorMod(font_tex, (Uint8)r, (Uint8)g, (Uint8)b);
    SDL_SetTextureAlphaMod(font_tex, (Uint8)a);
    float pen = x;
    float base = y + PSII_FONT_PX * scale * 0.8f;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        int c = (*p < 32 || *p > 126) ? '?' : (int)*p;
        const stbtt_bakedchar *ch = &font_ch[c - 32];
        SDL_FRect src = {(float)ch->x0, (float)ch->y0, (float)(ch->x1 - ch->x0), (float)(ch->y1 - ch->y0)};
        SDL_FRect dst = {pen + ch->xoff * scale, base + ch->yoff * scale, src.w * scale, src.h * scale};
        SDL_RenderTexture(ren, font_tex, &src, &dst);
        pen += ch->xadvance * scale;
    }
}
