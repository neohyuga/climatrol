#include "touch.h"
#include "bus.h"

static float opacity = PSII_TOUCH_OPACITY_DEFAULT;

void psii_touch_set_opacity(float a) {
    if (a < 0.f) a = 0.f;
    if (a > 1.f) a = 1.f;
    opacity = a;
}

float psii_touch_opacity(void) { return opacity; }

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void dpad(PsiiTouchLayout *lay, float rx, float ry, float rw, float rh) {
    float s = clampf((rw < rh ? rw : rh) * 0.28f, 28.f, 180.f);
    float gap = s * 0.18f;
    float cx = rx + rw * 0.5f;
    float cy = ry + rh * 0.5f;
    lay->up = (PsiiTouchRect){cx - s * 0.5f, cy - gap * 0.5f - s, s, s};
    lay->down = (PsiiTouchRect){cx - s * 0.5f, cy + gap * 0.5f, s, s};
    lay->left = (PsiiTouchRect){cx - gap * 0.5f - s, cy - s * 0.5f, s, s};
    lay->right = (PsiiTouchRect){cx + gap * 0.5f, cy - s * 0.5f, s, s};
}

static void buttons(PsiiTouchLayout *lay, float rx, float ry, float rw, float rh) {
    float s = clampf((rw < rh ? rw : rh) * 0.28f, 28.f, 180.f);
    float gap = s * 0.18f;
    float total = s * 3.f + gap * 2.f;
    float x0 = rx + (rw - total) * 0.5f;
    float by = ry + rh * 0.58f;
    lay->a = (PsiiTouchRect){x0, by, s, s};
    lay->b = (PsiiTouchRect){x0 + s + gap, by, s, s};
    lay->c = (PsiiTouchRect){x0 + (s + gap) * 2.f, by, s, s};
    float sw = total * 0.72f;
    float sh = s * 0.62f;
    lay->start = (PsiiTouchRect){x0 + (total - sw) * 0.5f, by - gap - sh, sw, sh};
}

void psii_touch_layout(PsiiTouchLayout *lay,
                       float win_x, float win_y, float win_w, float win_h,
                       float game_x, float game_y, float game_w, float game_h) {
    float left_bar = game_x - win_x;
    float right_bar = (win_x + win_w) - (game_x + game_w);
    int wider = win_w * 224.f > win_h * 320.f;
    int side = wider && left_bar >= 96.f && right_bar >= 96.f;
    lay->over_picture = !side;
    if (side) {
        dpad(lay, win_x, win_y, left_bar, win_h);
        buttons(lay, game_x + game_w, win_y, right_bar, win_h);
    } else {
        float y = win_y + win_h * 0.22f;
        float h = win_h * 0.72f;
        dpad(lay, win_x + win_w * 0.02f, y, win_w * 0.40f, h);
        buttons(lay, win_x + win_w * 0.58f, y, win_w * 0.40f, h);
    }
    (void)game_y;
    (void)game_h;
}

static int inside(const PsiiTouchRect *r, float x, float y) {
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

uint8_t psii_touch_hit(const PsiiTouchLayout *lay, float x, float y) {
    uint8_t p = 0;
    if (!lay) return 0;
    if (inside(&lay->up, x, y)) p |= PAD_UP;
    if (inside(&lay->down, x, y)) p |= PAD_DOWN;
    if (inside(&lay->left, x, y)) p |= PAD_LEFT;
    if (inside(&lay->right, x, y)) p |= PAD_RIGHT;
    if (inside(&lay->a, x, y)) p |= PAD_A;
    if (inside(&lay->b, x, y)) p |= PAD_B;
    if (inside(&lay->c, x, y)) p |= PAD_C;
    if (inside(&lay->start, x, y)) p |= PAD_START;
    return p;
}

uint8_t psii_touch_bits(const PsiiTouchLayout *lay, const PsiiTouchPoint *pts, int n) {
    uint8_t p = 0;
    if (!lay || !pts || n <= 0) return 0;
    for (int i = 0; i < n; i++) p |= psii_touch_hit(lay, pts[i].x, pts[i].y);
    return p;
}
