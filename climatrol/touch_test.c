/* Headless check of the on-screen pad. No window and no touchscreen. */
#include "bus.h"
#include "touch.h"

#include <stdio.h>

static int fails;

static void expect(const char *name, unsigned got, unsigned want) {
    if (got == want) return;
    fprintf(stderr, "FAIL %s: got 0x%02x want 0x%02x\n", name, got, want);
    fails++;
}

static float mid_x(ClimTouchRect r) { return r.x + r.w * 0.5f; }
static float mid_y(ClimTouchRect r) { return r.y + r.h * 0.5f; }

static void expect_button(const char *name, const ClimTouchLayout *lay, ClimTouchRect r, uint8_t bit) {
    expect(name, clim_touch_hit(lay, mid_x(r), mid_y(r)), bit);
}

static void wide_screen(void) {
    /* 1920x1080, picture letterboxed to 320:224. Side bars are wide. */
    float gh = 1080.f;
    float gw = gh * 320.f / 224.f;
    float gx = (1920.f - gw) * 0.5f;
    ClimTouchLayout lay;
    clim_touch_layout(&lay, 0, 0, 1920, 1080, gx, 0, gw, gh);
    expect("wide over", (unsigned)lay.over_picture, 0);
    expect("wide dpad side", mid_x(lay.up) < gx, 1);
    expect("wide a side", mid_x(lay.a) > gx + gw, 1);
    expect("wide start side", mid_x(lay.start) > gx + gw, 1);
    expect_button("up", &lay, lay.up, PAD_UP);
    expect_button("down", &lay, lay.down, PAD_DOWN);
    expect_button("left", &lay, lay.left, PAD_LEFT);
    expect_button("right", &lay, lay.right, PAD_RIGHT);
    expect_button("a", &lay, lay.a, PAD_A);
    expect_button("b", &lay, lay.b, PAD_B);
    expect_button("c", &lay, lay.c, PAD_C);
    expect_button("start", &lay, lay.start, PAD_START);
    expect("picture", clim_touch_hit(&lay, gx + gw * 0.5f, gh * 0.5f), 0);
    expect("outside", clim_touch_hit(&lay, -10, -10), 0);
    /* The cross has a dead centre. */
    float cx = (lay.left.x + lay.left.w + lay.right.x) * 0.5f;
    float cy = (lay.up.y + lay.up.h + lay.down.y) * 0.5f;
    expect("dpad centre", clim_touch_hit(&lay, cx, cy), 0);
    ClimTouchPoint both[2] = {
        {mid_x(lay.up), mid_y(lay.up)},
        {mid_x(lay.a), mid_y(lay.a)},
    };
    expect("two fingers", clim_touch_bits(&lay, both, 2), PAD_UP | PAD_A);
    /* A slide is a new point. The button that was left behind is up. */
    ClimTouchPoint slid = {mid_x(lay.b), mid_y(lay.b)};
    expect("slide to b", clim_touch_bits(&lay, &slid, 1), PAD_B);
}

static void exact_picture(void) {
    ClimTouchLayout lay;
    clim_touch_layout(&lay, 0, 0, 320, 224, 0, 0, 320, 224);
    expect("exact over", (unsigned)lay.over_picture, 1);
    expect_button("exact a", &lay, lay.a, PAD_A);
    expect_button("exact left", &lay, lay.left, PAD_LEFT);
    /* The controls sit on the picture: the A button overlaps it. */
    int on = lay.a.x < 320.f && lay.a.y < 224.f && lay.a.x + lay.a.w > 0.f;
    expect("exact overlaps", (unsigned)on, 1);
}

static void tall_screen(void) {
    ClimTouchLayout lay;
    clim_touch_layout(&lay, 0, 0, 720, 1280, 0, 200, 720, 880);
    expect("tall over", (unsigned)lay.over_picture, 1);
}

int main(void) {
    expect("null hit", clim_touch_hit(NULL, 0, 0), 0);
    expect("null bits", clim_touch_bits(NULL, NULL, 1), 0);
    ClimTouchLayout lay;
    clim_touch_layout(&lay, 0, 0, 1920, 1080, 188, 0, 1543, 1080);
    expect("no points", clim_touch_bits(&lay, NULL, 0), 0);

    wide_screen();
    exact_picture();
    tall_screen();

    clim_touch_set_opacity(-1);
    expect("opacity low", clim_touch_opacity() == 0.f, 1);
    clim_touch_set_opacity(2);
    expect("opacity high", clim_touch_opacity() == 1.f, 1);
    clim_touch_set_opacity(0.25f);
    expect("opacity mid", clim_touch_opacity() == 0.25f, 1);

    if (fails) return 1;
    fprintf(stderr, "touch map ok\n");
    return 0;
}
