/* SPDX-License-Identifier: MIT */
/* The recorder for oracle/look_check.sh: a harness includes a game's own app file, sets a state, and calls show(). The
 * linker (--wrap) sends the app's drawing through here, so each call is written down as it is drawn, for look.py to read:
 *   SHOW name   T x y scale text   S x y (a small star)   I x y w h (another picture)   L x0 y0 x1 y1   B x y w h (an outline)   F x y w h (a light fill) */
#include <stdio.h>
#include <string.h>

int __real_draw_text(ls027_frame *f, int x, int y, int scale, const char *s, int dark);
int __wrap_draw_text(ls027_frame *f, int x, int y, int scale, const char *s, int dark);
int __wrap_draw_text(ls027_frame *f, int x, int y, int scale, const char *s, int dark)
{
    printf("T %d %d %d %s\n", x, y, scale, s);
    return __real_draw_text(f, x, y, scale, s, dark);
}
void __real_draw_line(ls027_frame *f, int x0, int y0, int x1, int y1, int dark);
void __wrap_draw_line(ls027_frame *f, int x0, int y0, int x1, int y1, int dark);
void __wrap_draw_line(ls027_frame *f, int x0, int y0, int x1, int y1, int dark)
{
    printf("L %d %d %d %d\n", x0, y0, x1, y1);
    __real_draw_line(f, x0, y0, x1, y1, dark);
}
void __real_draw_frame_rect(ls027_frame *f, int x, int y, int w, int h, int dark);
void __wrap_draw_frame_rect(ls027_frame *f, int x, int y, int w, int h, int dark);
void __wrap_draw_frame_rect(ls027_frame *f, int x, int y, int w, int h, int dark)
{
    printf("B %d %d %d %d\n", x, y, w, h);
    __real_draw_frame_rect(f, x, y, w, h, dark);
}
void __real_draw_fill(ls027_frame *f, int x, int y, int w, int h, draw_shade shade);
void __wrap_draw_fill(ls027_frame *f, int x, int y, int w, int h, draw_shade shade);
void __wrap_draw_fill(ls027_frame *f, int x, int y, int w, int h, draw_shade shade)
{
    if (shade == DRAW_LIGHT)
        printf("F %d %d %d %d\n", x, y, w, h);
    __real_draw_fill(f, x, y, w, h, shade);
}
void __real_draw_blit(ls027_frame *f, int x, int y, const uint8_t *bits, int w, int h, enum draw_mode mode);
void __wrap_draw_blit(ls027_frame *f, int x, int y, const uint8_t *bits, int w, int h, enum draw_mode mode);
void __wrap_draw_blit(ls027_frame *f, int x, int y, const uint8_t *bits, int w, int h, enum draw_mode mode)
{
#ifdef KIDS_DRAW_H
    if (bits == KIDS_STAR)
        printf("S %d %d\n", x, y);
    else
#endif
        printf("I %d %d %d %d\n", x, y, w, h);
    __real_draw_blit(f, x, y, bits, w, h, mode);
}

/* what the framework gives a game */
void app_beep(uint16_t hz, uint16_t ms) { (void)hz; (void)ms; }
void app_tune(const uint16_t *notes, uint8_t n) { (void)notes; (void)n; }
uint32_t app_seed(void) { return 77; }
uint32_t app_now_ms(void) { return 0; }

static void show(const app_def *app, void *ctx, const char *name)
{
    static ls027_frame f;
    printf("SHOW %s\n", name);
    app->draw(ctx, &f);
}

/* a game begun by ENTER and stopped by its key (docs/pause.md), at its first pictures */
static void stopped(const app_def *app, void *ctx, int key)
{
    app->key(ctx, 18, true, 0);
    app->key(ctx, 18, false, 0);
    for (int i = 0; i < 20; i++)
        app->tick(ctx, 50);
    app->key(ctx, key, true, 1000);
    show(app, ctx, "stopped");
}
