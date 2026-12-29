/* SPDX-License-Identifier: MIT */
/* LAND under APPS (docs/land.md): set the ship down on a pad, upright and slowly. The physics, the contact test and
 * the terrain are land_logic's; this file turns keys and the clock into steps, keeps the score and the fuel, and
 * draws. */
#include <stdlib.h>
#include <string.h>

#include "apps.h"
#include "draw.h"
#include "land_logic.h"
#include "pause.h"

enum { TITLE, FLY, ENDED, OVER, PAUSED };
#define SAVE_MAGIC 'L'
#define SAVE_VERSION 1
#define SAVE_BYTES 16   /* magic, version, best (4), landings (4), crashes (4), night, a zero */
#define TICK_MAX_MS 100 /* a long tick is taken as this, so nothing jumps */
#define ENDED_MS 1500   /* LANDED or CRASHED shows this long */
#define AGAIN_MS 500    /* GAME OVER takes ENTER after this */
#define LOW_FUEL 200
#define HUD_H 22

typedef struct {
    int state;
    int was;                          /* PAUSED: the state the arrow stopped, */
    uint32_t paused_at, played;       /* when, and what it left of a tick, for the next one (pause_played) */
    bool night;                       /* kept */
    uint64_t seed;
    uint32_t best, landings, crashes; /* kept */
    uint32_t score;
    int points;                       /* the last round's: > 0 landed, 0 crashed */
    bool low_beeped;
    uint32_t now, end_at, acc, steps;
    uint32_t started;                 /* when this round began, on the game's clock */
    uint16_t keys_down;               /* SHIP_KEYS down, a bit each */
    land_terrain t;
    land_ship s;
} land_ctx;

static void put32(uint8_t *b, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        b[i] = (uint8_t)(v >> (8 * i));
}
static uint32_t get32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static void app_load_cb(void *ctx, const uint8_t *save, uint32_t n)
{
    land_ctx *c = ctx;
    /* taken whole or not at all */
    if (n < SAVE_BYTES || save[0] != SAVE_MAGIC || save[1] != SAVE_VERSION)
        return;
    c->best = get32(save + 2);
    c->landings = get32(save + 6);
    c->crashes = get32(save + 10);
    c->night = save[14] == 1;         /* 0 in every save from before night */
}

static void app_save_cb(void *ctx, uint8_t *save, uint32_t cap)
{
    land_ctx *c = ctx;
    if (cap < SAVE_BYTES)
        return;
    memset(save, 0, SAVE_BYTES);
    save[0] = SAVE_MAGIC;
    save[1] = SAVE_VERSION;
    put32(save + 2, c->best);
    put32(save + 6, c->landings);
    put32(save + 10, c->crashes);
    save[14] = c->night;
}

static void app_start_cb(void *ctx)
{
    land_ctx *c = ctx;
    c->seed = (uint64_t)app_seed() << 32;
    c->state = TITLE;
}

static void app_stop_cb(void *ctx)
{
    (void)ctx;
}

/* the next round from `at` ms, with the fuel left; a key still held stays held */
static void new_round(land_ctx *c, int32_t fuel, uint32_t at)
{
    uint8_t held = c->s.held;
    land_make_terrain(&c->t, c->seed, c->landings + c->crashes);
    land_ship_init(&c->s, &c->t, fuel);
    c->s.held = held;
    c->acc = 0;
    c->started = at;
    c->played = 0;
    c->state = FLY;
}

static void new_game(land_ctx *c, uint32_t at)
{
    c->score = 0;
    c->low_beeped = false;
    new_round(c, LAND_FUEL, at);
}

/* one beep the first time a game's fuel drops under LOW_FUEL, by the engine or by a crash */
static void low_fuel(land_ctx *c)
{
    if (!c->low_beeped && c->s.fuel < LOW_FUEL) {
        c->low_beeped = true;
        app_beep(880, 60);
    }
}

/* Michael's layout (2026-10-23, the same in BABAL and SALVO): each hand can turn or fire, so two keys turn each way and
 * seven fire the engine. Each key's down reaches the ship (a press counts), and its ship key is let go with the last. */
static const struct {
    int key;
    uint8_t ship;
} SHIP_KEYS[] = {
    {APP_KEY_4, LAND_KEY_LEFT},      {APP_KEY_SOFT1, LAND_KEY_LEFT},   {APP_KEY_6, LAND_KEY_RIGHT},
    {APP_KEY_SOFT6, LAND_KEY_RIGHT}, {APP_KEY_8, LAND_KEY_THRUST},     {APP_KEY_7, LAND_KEY_THRUST},
    {APP_KEY_9, LAND_KEY_THRUST},    {APP_KEY_TIMES, LAND_KEY_THRUST}, {APP_KEY_GOLD, LAND_KEY_THRUST},
    {APP_KEY_SOFT2, LAND_KEY_THRUST}, {APP_KEY_SOFT5, LAND_KEY_THRUST},
};
#define N_SHIP_KEYS (int)(sizeof SHIP_KEYS / sizeof SHIP_KEYS[0])

static int ship_key(int key)
{
    for (int i = 0; i < N_SHIP_KEYS; i++)
        if (SHIP_KEYS[i].key == key)
            return i;
    return -1;
}

/* whether any key of `ship` is down */
static bool ship_held(const land_ctx *c, uint8_t ship)
{
    for (int i = 0; i < N_SHIP_KEYS; i++)
        if (SHIP_KEYS[i].ship == ship && c->keys_down & (1u << i))
            return true;
    return false;
}

static bool app_key_cb(void *ctx, int key, bool down, uint32_t ms)
{
    land_ctx *c = ctx;
    bool play_on = false;
    if (down && key == APP_KEY_BACK) {
        if (c->state == TITLE || (c->state == OVER && ms - c->end_at < AGAIN_MS))
            return false;
        if (c->state == FLY || c->state == ENDED) {
            c->was = c->state;
            c->paused_at = ms;
            c->played += pause_played(ms, c->now, c->started);
            c->state = PAUSED;
        } else {
            c->state = TITLE;
        }
        return true;
    }
    if (down && c->state == PAUSED) { /* the key plays on, and does what it does */
        c->state = c->was;
        c->started = ms;
        c->end_at += ms - c->paused_at;
        play_on = true;
    }
    int i = ship_key(key);
    if (i >= 0 && (c->state != TITLE || !down)) { /* held through a round's end, a key stays held into the next */
        c->keys_down = (uint16_t)(down ? c->keys_down | 1u << i : c->keys_down & ~(1u << i));
        if (down || !ship_held(c, SHIP_KEYS[i].ship))
            land_key(&c->s, SHIP_KEYS[i].ship, down);
        return play_on;
    }
    if (down && key == APP_KEY_0 && c->state == TITLE) {
        c->night = !c->night;
        return true;
    }
    if (down && key == APP_KEY_ENTER && (c->state == TITLE || (c->state == OVER && ms - c->end_at >= AGAIN_MS))) {
        new_game(c, ms);
        return true;
    }
    return play_on;
}

static void round_end(land_ctx *c, enum land_end e, int mult)
{
    if (e == LAND_LANDED) {
        static const uint16_t up[] = {523, 80, 659, 80, 784, 80, 1047, 160};
        c->points = 50 * mult;
        c->score += (uint32_t)c->points;
        if (c->score > c->best)
            c->best = c->score;
        c->landings++;
        app_tune(up, 4);
    } else {
        static const uint16_t fall[] = {392, 120, 0, 40, 330, 120, 0, 40, 262, 300};
        c->points = 0;
        c->s.fuel = c->s.fuel > LAND_CRASH_COST ? c->s.fuel - LAND_CRASH_COST : 0;
        low_fuel(c);
        c->crashes++;
        app_tune(fall, 5);
    }
    c->state = ENDED;
    c->end_at = c->now;
}

static uint32_t app_tick_cb(void *ctx, uint32_t ms)
{
    land_ctx *c = ctx;
    c->now += ms;
    if (c->state == TITLE || c->state == PAUSED)
        return 100;
    if (c->state == ENDED && c->now - c->end_at >= ENDED_MS) {
        /* a round starts on a tick or a key, and its first step is on the next tick */
        if (c->s.fuel > 0) {
            new_round(c, c->s.fuel, c->now);
        } else {
            c->state = OVER;
            c->end_at = c->now;
        }
        return LAND_STEP_MS;
    }
    if (c->state != FLY)
        return LAND_STEP_MS;
    uint32_t dt = c->played + (c->now - c->started < ms ? c->now - c->started : ms); /* not the time before the round began, or went on */
    c->played = 0;
    c->acc += dt > TICK_MAX_MS ? TICK_MAX_MS : dt;
    while (c->acc >= LAND_STEP_MS && c->state == FLY) {
        c->acc -= LAND_STEP_MS;
        c->steps++;
        int mult = 0;
        enum land_end e = land_step(&c->s, &c->t, &mult);
        low_fuel(c);
        if (e != LAND_FLYING)
            round_end(c, e, mult);
    }
    return LAND_STEP_MS;
}

/* drawing */

static int px(int32_t q)
{
    return (int)(q >= 0 ? q / LAND_Q : -((-q + LAND_Q - 1) / LAND_Q)); /* floor */
}

static char *number(char *out, int32_t v)
{
    char d[12];
    int n = 0;
    uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0)
        *out++ = '-';
    do {
        d[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u);
    while (n)
        *out++ = d[--n];
    *out = '\0';
    return out;
}

static void label(char *out, const char *s, int32_t v)
{
    while (*s)
        *out++ = *s++;
    number(out, v);
}

static void centred(ls027_frame *f, int y, int scale, const char *s)
{
    draw_text(f, (LS027_W - draw_text_width(s, scale)) / 2, y, scale, s, 1);
}

/* a point of the ship's frame (px, y down) turned with it, in screen px, shifted by dx px */
static void turned(const land_ship *s, int hx, int hy, int dx, int *x, int *y)
{
    int32_t c = land_cos[s->a], sn = land_sin[s->a];
    *x = px(s->x + (hx * c - hy * sn) * 4) + dx;
    *y = px(s->y + (hx * sn + hy * c) * 4);
}

static void ship_line(ls027_frame *f, const land_ship *s, int dx, int ax, int ay, int bx, int by)
{
    int x0, y0, x1, y1;
    turned(s, ax, ay, dx, &x0, &y0);
    turned(s, bx, by, dx, &x1, &y1);
    draw_line(f, x0, y0, x1, y1, 1);
}

static void draw_ship(ls027_frame *f, const land_ctx *c, int dx)
{
    const land_ship *s = &c->s;
    /* the outline without its base, so the sides are the legs; the deck across */
    for (int i = 1; i < LAND_OUTLINE; i++) {
        int j = (i + 1) % LAND_OUTLINE;
        ship_line(f, s, dx, land_outline_px[i][0], land_outline_px[i][1], land_outline_px[j][0], land_outline_px[j][1]);
    }
    ship_line(f, s, dx, -6, 1, 6, 1);
    ship_line(f, s, dx, -8, 6, -4, 6);
    ship_line(f, s, dx, 4, 6, 8, 6);
    if ((c->state == FLY || (c->state == PAUSED && c->was == FLY)) && s->fired && (c->steps & 1)) {
        ship_line(f, s, dx, -2, 2, 0, 11);
        ship_line(f, s, dx, 2, 2, 0, 11);
    }
}

static void draw_play(ls027_frame *f, const land_ctx *c)
{
    const land_terrain *tr = &c->t;
    for (int i = 1; i < tr->n; i++)
        draw_line(f, tr->v[i - 1].x, tr->v[i - 1].y, tr->v[i].x, tr->v[i].y, 1);
    for (int k = 0; k < LAND_PADS; k++) {
        const land_pad *p = &tr->pad[k];
        char m[3] = {(char)0xd7, (char)('0' + p->mult), 0}; /* the font's x sign */
        draw_fill(f, p->x0, p->y, p->x1 - p->x0 + 1, 3, DRAW_DARK);
        draw_text(f, (p->x0 + p->x1 - draw_text_width(m, 1)) / 2, p->y + 6, 1, m, 1);
    }
    int sx = px(c->s.x);
    for (int dx = -LAND_W; dx <= LAND_W; dx += LAND_W)
        if (dx == 0 || (dx > 0 ? sx < 12 : sx > LAND_W - 12))
            draw_ship(f, c, dx);

    /* the top line over the ship, which passes under it; a mark below it while the ship is hidden there */
    char t[24];
    draw_fill(f, 0, 0, LS027_W, HUD_H, DRAW_LIGHT);
    label(t, "SCORE ", (int32_t)c->score);
    draw_text(f, 4, 4, 2, t, 1);
    label(t, "FUEL ", c->s.fuel);
    draw_text(f, 140, 4, 2, t, 1);
    char *e = t;
    *e++ = 'H';
    e = number(e, c->s.vx * 50 / LAND_Q);
    *e++ = ' ';
    *e++ = 'V';
    number(e, c->s.vy * 50 / LAND_Q);
    draw_text(f, LS027_W - 4 - draw_text_width(t, 2), 4, 2, t, 1);
    draw_fill(f, 0, HUD_H, LS027_W, 1, DRAW_DARK);
    if (px(c->s.y) < HUD_H)
        for (int dx = -LAND_W; dx <= LAND_W; dx += LAND_W) {
            draw_line(f, sx + dx - 4, HUD_H + 6, sx + dx, HUD_H + 2, 1);
            draw_line(f, sx + dx, HUD_H + 2, sx + dx + 4, HUD_H + 6, 1);
        }
}

static void box(ls027_frame *f, int y, int h)
{
    draw_fill(f, 80, y, 240, h, DRAW_LIGHT);
    draw_frame_rect(f, 80, y, 240, h, 1);
}

/* why the ship crashed, the first that holds: a speed (its number is the top line's, which reads 25 or 15 as soon as
 * it is over the limit, and is said here without its sign), the tilt, or the ground it met */
static void draw_why(ls027_frame *f, const land_ship *s)
{
    const char *fuel = s->fuel > 0 ? "-200 FUEL" : "NO FUEL LEFT";
    char t[48], *e = t;
    const char *why = "OFF THE PAD";
    if (s->vy > LAND_VY || s->vy < -LAND_VY) {
        why = s->vy > 0 ? "TOO FAST DOWN" : "TOO FAST UP";
        *e++ = 'V';
        e = number(e, abs(s->vy) * 50 / LAND_Q);
        strcpy(e, ", LANDS UNDER 25   ");
    } else if (s->vx > LAND_VX || s->vx < -LAND_VX) {
        why = "TOO FAST SIDEWAYS";
        *e++ = 'H';
        e = number(e, abs(s->vx) * 50 / LAND_Q);
        strcpy(e, ", LANDS UNDER 15   ");
    } else {
        *e = '\0';
        if (land_tilt(s) > LAND_TILT)
            why = "NOT UPRIGHT";
    }
    strcat(t, fuel);
    centred(f, 107, 2, why);
    centred(f, 127, 1, t);
}

static void draw_all(ls027_frame *f, const land_ctx *c)
{
    char t[24];
    draw_clear(f);
    if (c->state == TITLE) {
        centred(f, 40, 5, "LAND");
        centred(f, 100, 2, "4 6 OR SOFT 1 6 TURN");
        centred(f, 120, 2, "7 8 9 \xd7 GOLD SOFT 2 5 THRUST");
        centred(f, 144, 1, "SET IT DOWN ON A PAD, UPRIGHT AND SLOW");
        pause_centred(f, 168, 2, "ENTER PLAYS  " PAUSE_ARROW " PAUSES  C ENDS");
        night_key(f, 362, 10, c->night);
        if (c->best > 0) {
            label(t, "BEST ", (int32_t)c->best);
            centred(f, 200, 2, t);
        }
        return;
    }
    draw_play(f, c);
    if (c->state == ENDED) {
        box(f, 70, c->points > 0 ? 50 : 69);
        if (c->points > 0) {
            centred(f, 80, 3, "LANDED");
            label(t, "+", c->points);
            centred(f, 106, 1, t);
        } else {
            centred(f, 80, 3, "CRASHED");
            draw_why(f, &c->s);
        }
    } else if (c->state == OVER) {
        box(f, 56, 104);
        centred(f, 66, 3, "GAME OVER");
        label(t, "SCORE ", (int32_t)c->score);
        centred(f, 96, 2, t);
        label(t, "BEST ", (int32_t)c->best);
        centred(f, 116, 2, t);
        if (c->now - c->end_at >= AGAIN_MS)
            pause_centred(f, 142, 1, "ENTER PLAYS   " PAUSE_ARROW " TITLE");
    } else if (c->state == PAUSED) {
        pause_box(f);
    }
}

static void app_draw_cb(void *ctx, ls027_frame *f)
{
    const land_ctx *c = ctx;
    draw_all(f, c);
    if (c->night)
        night_turn(f);
}

const app_def land_app = {"LAND", sizeof(land_ctx), app_load_cb, app_start_cb, app_key_cb, app_tick_cb,
                          app_draw_cb, app_save_cb, app_stop_cb, SAVE_BYTES};
