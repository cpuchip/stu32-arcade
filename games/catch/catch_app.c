/* SPDX-License-Identifier: MIT */
/* CATCH under APPS (docs/catch.md): catch the falling stars. The basket, what falls and the catches are catch_logic's;
 * this file turns keys and the clock into its keys and ticks, keeps the bests, sounds the events, and draws, with
 * nothing to read in play. */
#include <string.h>

#include "apps.h"
#include "catch_logic.h"
#include "draw.h"
#include "kids_draw.h"
#include "pause.h"

enum { TITLE, PLAY, OVER, PAUSED };
#define SAVE_MAGIC 'K'
#define SAVE_VERSION 1
#define SAVE_BYTES 21    /* magic, version, best gentle, middle, full (4 each), games (4), 2 zeros, night */
#define SAVE_V1_BYTES 20 /* the save from before night, which ends at the zeros */
#define AGAIN_MS 500     /* the end takes ENTER after this */
#define FLASH_STEPS 4
#define BURST_STEPS 8
#define RISE_STEPS 16
#define BURSTS 8

/* the steps of a tick, folded: what is heard */
enum { S_STAR = 1, S_MOON = 2, S_COMET = 4, S_HEART = 8, S_LAND = 16, S_LOST = 32, S_TEN = 64, S_BUMP = 128, S_DAZED = 256,
       S_BROKE = 512, S_END = 1024 };

typedef struct {
    int16_t x, y;        /* screen px */
    uint8_t dots, left;  /* how many fly, and the steps it still shows */
} burst;

typedef struct {
    int state;
    uint32_t played;     /* what a stop left of a tick, for the next one (pause_played) */
    uint8_t level;       /* picked on the title; it opens on gentle */
    uint32_t seed;
    uint32_t best[CATCH_LEVELS], games; /* kept */
    bool night;          /* kept */
    uint32_t now, started, end_at;
    catch_game g;
    int16_t flash_x;     /* a catch's ring of dots, over the basket */
    uint8_t flash;
    burst b[BURSTS];     /* what hit the ground, or the basket */
    int16_t rise_x;      /* a moon's 3 or a comet's 10, rising from the basket */
    uint8_t rise, rise_points;
    uint16_t sound;
    uint32_t tune_until; /* while a tune plays, no beep starts */
} catch_ctx;

/* moon: 11 x 11 */
static const uint8_t MOON[] = {
    0xf0, 0x00,  /* ....####... */
    0x3c, 0x00,  /* ..####..... */
    0x1e, 0x00,  /* .####...... */
    0x0e, 0x00,  /* .###....... */
    0x0f, 0x00,  /* ####....... */
    0x0f, 0x00,  /* ####....... */
    0x0f, 0x00,  /* ####....... */
    0x0e, 0x02,  /* .###.....#. */
    0x1e, 0x03,  /* .####...##. */
    0xfc, 0x01,  /* ..#######.. */
    0xf0, 0x00,  /* ....####... */
};
/* heart: 11 x 11 */
static const uint8_t HEART[] = {
    0x8e, 0x03,  /* .###...###. */
    0xff, 0x07,  /* ########### */
    0xff, 0x07,  /* ########### */
    0xff, 0x07,  /* ########### */
    0xff, 0x07,  /* ########### */
    0xfe, 0x03,  /* .#########. */
    0xfc, 0x01,  /* ..#######.. */
    0xf8, 0x00,  /* ...#####... */
    0x70, 0x00,  /* ....###.... */
    0x20, 0x00,  /* .....#..... */
    0x00, 0x00,  /* ........... */
};
/* comet: 11 x 11, its tail in lines */
static const uint8_t COMET[] = {
    0x00, 0x00,  /* ........... */
    0x00, 0x00,  /* ........... */
    0x00, 0x00,  /* ........... */
    0x70, 0x00,  /* ....###.... */
    0xfc, 0x01,  /* ..#######.. */
    0xfe, 0x03,  /* .#########. */
    0xfe, 0x03,  /* .#########. */
    0xfe, 0x03,  /* .#########. */
    0xfe, 0x03,  /* .#########. */
    0xfc, 0x01,  /* ..#######.. */
    0x70, 0x00,  /* ....###.... */
};
/* rock: 17 x 17, around the 11 that hit */
static const uint8_t ROCK[] = {
    0xe0, 0x07, 0x00,  /* .....######...... */
    0xf8, 0x1f, 0x00,  /* ...##########.... */
    0xfc, 0x3f, 0x00,  /* ..############... */
    0x1e, 0x7f, 0x00,  /* .####...#######.. */
    0x0e, 0x7e, 0x00,  /* .###.....######.. */
    0x0f, 0xfe, 0x00,  /* ####.....#######. */
    0x1f, 0xff, 0x01,  /* #####...######### */
    0xff, 0xff, 0x01,  /* ################# */
    0xff, 0xe7, 0x01,  /* ###########..#### */
    0xff, 0xc3, 0x01,  /* ##########....### */
    0xe7, 0xc3, 0x01,  /* ###..#####....### */
    0xc3, 0xe7, 0x00,  /* ##....#####..###. */
    0xe7, 0xff, 0x00,  /* ###..###########. */
    0xfe, 0x7f, 0x00,  /* .##############.. */
    0xfc, 0x3b, 0x00,  /* ..########.###... */
    0xf8, 0x1f, 0x00,  /* ...##########.... */
    0xe0, 0x03, 0x00,  /* .....#####....... */
};
/* star: 11 x 11 */
static const uint8_t STAR[] = {
    0x20, 0x00,  /* .....#..... */
    0x20, 0x00,  /* .....#..... */
    0x70, 0x00,  /* ....###.... */
    0x70, 0x00,  /* ....###.... */
    0xff, 0x07,  /* ########### */
    0xfe, 0x03,  /* .#########. */
    0xfc, 0x01,  /* ..#######.. */
    0xf8, 0x00,  /* ...#####... */
    0xdc, 0x01,  /* ..###.###.. */
    0x8c, 0x01,  /* ..##...##.. */
    0x04, 0x01,  /* ..#.....#.. */
};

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
    catch_ctx *c = ctx;
    if (n < SAVE_V1_BYTES || save[0] != SAVE_MAGIC || save[1] != SAVE_VERSION || save[18] || save[19]
        || (n >= SAVE_BYTES && save[20] > 1))
        return;          /* taken whole or not at all */
    for (int i = 0; i < CATCH_LEVELS; i++)
        c->best[i] = get32(save + 2 + 4 * i);
    c->games = get32(save + 14);
    c->night = n >= SAVE_BYTES && save[20];
}

static void app_save_cb(void *ctx, uint8_t *save, uint32_t cap)
{
    catch_ctx *c = ctx;
    if (cap < SAVE_BYTES)
        return;
    memset(save, 0, SAVE_BYTES);
    save[0] = SAVE_MAGIC;
    save[1] = SAVE_VERSION;
    for (int i = 0; i < CATCH_LEVELS; i++)
        put32(save + 2 + 4 * i, c->best[i]);
    put32(save + 14, c->games);
    save[20] = c->night;
}

static void app_start_cb(void *ctx)
{
    catch_ctx *c = ctx;
    c->seed = app_seed();
    c->state = TITLE;
    c->level = CATCH_GENTLE;
}

static void app_stop_cb(void *ctx)
{
    (void)ctx;
}

static void new_game(catch_ctx *c, uint32_t at)
{
    catch_init(&c->g, c->level, c->seed, c->games++);
    c->flash = c->rise = 0;
    memset(c->b, 0, sizeof c->b);
    c->tune_until = 0;
    c->started = at;
    c->played = 0;
    c->state = PLAY;
}

static int key_of(int key)
{
    switch (key) {
    case APP_KEY_4: return CATCH_K4;
    case APP_KEY_SOFT1: return CATCH_KS1;
    case APP_KEY_6: return CATCH_K6;
    case APP_KEY_SOFT6: return CATCH_KS6;
    default: return -1;
    }
}

static bool app_key_cb(void *ctx, int key, bool down, uint32_t ms)
{
    catch_ctx *c = ctx;
    bool playing = c->state == PLAY || c->state == PAUSED;
    if (down && (key == APP_KEY_BACK || (key == APP_KEY_ENTER && playing))) { /* ENTER stops a game too (Michael's ask) */
        if (c->state == TITLE || (c->state == OVER && ms - c->end_at < AGAIN_MS))
            return false;
        if (c->state == PLAY)
            c->played += pause_played(ms, c->now, c->started);
        c->state = c->state == PLAY ? PAUSED : TITLE;
        return true;
    }
    if (playing) {
        bool play_on = down && c->state == PAUSED; /* any other key plays on, and does what it does */
        if (play_on) {
            c->state = PLAY;
            c->started = ms;
        }
        catch_key(&c->g, key_of(key), down);
        return play_on; /* the picture changes on the step */
    }
    if (!down)
        return false;
    if (c->state == TITLE && (key == APP_KEY_4 || key == APP_KEY_SOFT1)) {
        if (c->level == CATCH_GENTLE)
            return false;  /* the choice stops at the ends */
        c->level--;
        return true;
    }
    if (c->state == TITLE && (key == APP_KEY_6 || key == APP_KEY_SOFT6)) {
        if (c->level == CATCH_FULL)
            return false;
        c->level++;
        return true;
    }
    if (c->state == TITLE && key == APP_KEY_0) {
        c->night = !c->night;
        return true;
    }
    if (key == APP_KEY_ENTER && (c->state == TITLE || ms - c->end_at >= AGAIN_MS)) {
        new_game(c, ms);
        return true;
    }
    return false;
}

static void burst_at(catch_ctx *c, int x, int y, int dots)
{
    burst *b = &c->b[0];
    for (int i = 1; i < BURSTS; i++) /* a free one, or the oldest */
        if (c->b[i].left < b->left)
            b = &c->b[i];
    *b = (burst){(int16_t)x, (int16_t)y, (uint8_t)dots, BURST_STEPS};
}

/* after each step: the flashes and bursts age and start, the step's sounds are noted, the best kept */
static void each_step(const catch_game *g, void *arg)
{
    static const uint16_t heard[] = {[CATCH_A_STAR] = S_STAR, [CATCH_A_MOON] = S_MOON, [CATCH_A_COMET] = S_COMET,
                                     [CATCH_A_HEART] = S_HEART};
    catch_ctx *c = arg;
    if (c->flash)
        c->flash--;
    if (c->rise)
        c->rise--;
    for (int i = 0; i < BURSTS; i++)
        if (c->b[i].left)
            c->b[i].left--;
    for (int i = 0; i < g->nev; i++) {
        const catch_event *e = &g->ev[i];
        if (e->what == CATCH_CAUGHT) {
            c->flash = FLASH_STEPS;
            c->flash_x = g->bx;
            if (e->kind == CATCH_A_MOON || e->kind == CATCH_A_COMET) {
                c->rise = RISE_STEPS;
                c->rise_x = e->x;
                c->rise_points = e->kind == CATCH_A_MOON ? 3 : 10;
            }
            c->sound |= heard[e->kind];
        } else if (e->what == CATCH_LANDED) {
            burst_at(c, e->x + 5, LS027_H - 3, e->kind == CATCH_A_STAR ? 11 : e->kind == CATCH_A_ROCK ? 9 : 5);
            if (e->kind == CATCH_A_STAR)
                c->sound |= S_LAND;
        } else {
            burst_at(c, e->x + 5, CATCH_TOP + CATCH_BASKET_Y, e->what == CATCH_STRUCK && g->level == CATCH_FULL ? 16 : 9);
            if (e->what == CATCH_STRUCK)
                c->sound |= g->level == CATCH_FULL ? S_BROKE : S_DAZED;
        }
    }
    if (g->score > c->best[g->level])
        c->best[g->level] = g->score;
    c->sound |= (uint16_t)((g->ev_lost ? S_LOST : 0) | (g->ev_ten ? S_TEN : 0) | (g->bump ? S_BUMP : 0) | (g->over ? S_END : 0));
}

static uint32_t app_tick_cb(void *ctx, uint32_t ms)
{
    catch_ctx *c = ctx;
    c->now += ms;
    if (c->state != PLAY)
        return 100;
    uint32_t dt = c->played + (c->now - c->started < ms ? c->now - c->started : ms); /* not the time before the game began, or went on */
    c->played = 0;
    c->sound = 0;
    catch_tick(&c->g, dt, each_step, c);
    /* (hz, ms), 0 a rest; the first that was heard plays */
    static const struct {
        uint16_t heard, long_ms, n, notes[10];
    } tunes[] = {
        {S_END, 620, 5, {392, 120, 0, 40, 330, 120, 0, 40, 262, 300}},
        {S_BROKE, 340, 3, {330, 60, 196, 80, 110, 200}},
        {S_LOST, 260, 2, {330, 100, 262, 160}},
        {S_DAZED, 280, 4, {220, 60, 165, 60, 220, 60, 165, 100}},
        {S_HEART, 300, 3, {659, 80, 880, 80, 1047, 140}},
        {S_COMET, 240, 4, {784, 40, 1047, 40, 1319, 40, 1568, 120}},
        {S_TEN, 400, 3, {523, 100, 659, 100, 784, 200}},
        {S_MOON, 100, 2, {1047, 40, 1319, 60}},
    };
    size_t t = 0;
    while (t < sizeof tunes / sizeof tunes[0] && !(c->sound & tunes[t].heard))
        t++;
    if (t < sizeof tunes / sizeof tunes[0]) {
        app_tune(tunes[t].notes, (uint8_t)tunes[t].n);
        c->tune_until = c->now + tunes[t].long_ms;
    } else if (c->now >= c->tune_until) {
        if (c->sound & S_STAR)
            app_beep(1047, 30);
        else if (c->sound & S_BUMP)
            app_beep(100, 10);
        else if (c->sound & S_LAND)
            app_beep(196, 30);
    }
    if (c->g.over) {
        c->state = OVER;
        c->end_at = c->now;
        return 100;
    }
    return CATCH_STEP_MS - c->g.acc;           /* the next step's time */
}

/* drawing */

static void centred(ls027_frame *f, int y, int scale, const char *s)
{
    draw_text(f, (LS027_W - draw_text_width(s, scale)) / 2, y, scale, s, 1);
}

/* the basket, its top-left at (x, y): wider at the mouth, with a weave of two lines */
static void basket(ls027_frame *f, int x, int y, int w, int h)
{
    int in = w / 12;
    draw_line(f, x, y, x + w - 1, y, 1);
    draw_line(f, x, y, x + in, y + h - 1, 1);
    draw_line(f, x + w - 1, y, x + w - 1 - in, y + h - 1, 1);
    draw_line(f, x + in, y + h - 1, x + w - 1 - in, y + h - 1, 1);
    draw_line(f, x + in / 2 + 1, y + h / 3, x + w - 2 - in / 2, y + h / 3, 1);
    draw_line(f, x + in, y + 2 * h / 3, x + w - 1 - in, y + 2 * h / 3, 1);
}

static void ring(ls027_frame *f, int cx, int cy)
{
    static const int8_t d[8][2] = {{0, -9}, {6, -6}, {9, 0}, {6, 6}, {0, 9}, {-6, 6}, {-9, 0}, {-6, -6}};
    for (int i = 0; i < 8; i++)
        draw_fill(f, cx + d[i][0] - 1, cy + d[i][1] - 1, 2, 2, DRAW_DARK);
}

/* one of the things that fall, its 11 x 11 at (x, y) */
static void thing(ls027_frame *f, int kind, int x, int y)
{
    static const uint8_t *const art[] = {[CATCH_A_STAR] = STAR, [CATCH_A_MOON] = MOON, [CATCH_A_COMET] = COMET,
                                         [CATCH_A_HEART] = HEART};
    if (kind == CATCH_A_ROCK) {
        draw_blit(f, x - 3, y - 3, ROCK, 17, 17, DRAW_OR);
        return;
    }
    draw_blit(f, x, y, art[kind], CATCH_STAR, CATCH_STAR, DRAW_OR);
    if (kind == CATCH_A_COMET)          /* its tail */
        for (int i = 0; i < 4; i++)
            draw_line(f, x + 2 + 2 * i, y + 1 - 3 * (i & 1), x + 3 + 2 * i, y - 12 - 7 * (i & 1), 1);
}

/* a burst's dots, thrown up and out and falling back */
static void burst_draw(ls027_frame *f, const burst *b)
{
    static const int8_t v[16][2] = {{0, -11}, {-5, -10}, {5, -10}, {-10, -8}, {10, -8}, {-14, -5}, {14, -5}, {-3, -15}, {3, -15},
                                    {-8, -13}, {8, -13}, {-13, -10}, {13, -10}, {-17, -8}, {17, -8}, {0, -18}}; /* 1/4 px a step */
    int t = BURST_STEPS - b->left + 1;
    for (int i = 0; i < b->dots; i++)
        draw_fill(f, b->x + v[i][0] * t / 4 - 1, b->y + (v[i][1] * t + t * t) / 4 - 1, 2, 2, DRAW_DARK);
}

static void draw_play(ls027_frame *f, const catch_ctx *c)
{
    const catch_game *g = &c->g;
    for (int i = 0; i < g->n; i++) {
        int y = g->thing[i].y >= 0 ? g->thing[i].y / CATCH_SUB : -((-g->thing[i].y + CATCH_SUB - 1) / CATCH_SUB);
        thing(f, g->thing[i].kind, g->thing[i].x, CATCH_TOP + y);
    }
    if (!(g->dazed / 2 & 1))                            /* drawn as wide as it catches; dazed, it blinks */
        basket(f, g->bx + 4, CATCH_TOP + CATCH_BASKET_Y, CATCH_BASKET_W - 8, CATCH_BASKET_H);
    if (g->dazed && g->level != CATCH_FULL) {           /* three dots going round over it */
        static const int8_t round[12][2] = {{18, 0}, {16, 2}, {9, 3}, {0, 4}, {-9, 3}, {-16, 2},
                                            {-18, 0}, {-16, -2}, {-9, -3}, {0, -4}, {9, -3}, {16, -2}};
        for (int i = 0; i < 3; i++) {
            const int8_t *d = round[(4 * i + CATCH_DAZED - g->dazed) % 12];
            draw_fill(f, g->bx + 23 + d[0], CATCH_TOP + CATCH_BASKET_Y - 9 + d[1], 2, 2, DRAW_DARK);
        }
    }
    if (c->flash)
        ring(f, c->flash_x + CATCH_BASKET_W / 2, CATCH_TOP + CATCH_BASKET_Y - 4);
    for (int i = 0; i < BURSTS; i++)
        if (c->b[i].left)
            burst_draw(f, &c->b[i]);
    if (c->rise && !g->over)
        draw_text(f, c->rise_x - (c->rise_points > 9 ? 6 : 0), CATCH_TOP + 172 - 2 * (RISE_STEPS - c->rise), 2,
                  c->rise_points > 9 ? "10" : "3", 1);

    /* the top line, over anything that fell into it */
    draw_fill(f, 0, 0, LS027_W, CATCH_TOP, DRAW_LIGHT);
    for (int i = 0; i < g->lives; i++)
        basket(f, 4 + 16 * i, 2, 13, 7);
    int w = LS027_W - 12 - 16 * g->lives;   /* clear of the lives */
    kids_score(f, LS027_W - 4 - kids_score_width(g->score, w, 1), 2, g->score, w, 1);
    draw_line(f, 0, CATCH_TOP - 1, LS027_W - 1, CATCH_TOP - 1, 1);
}

static void draw_title(ls027_frame *f, const catch_ctx *c)
{
    /* each level's picture: what falls in it, and its lives */
    static const struct {
        uint8_t kind, x, y;
    } at[CATCH_LEVELS][6] = {
        {{CATCH_A_STAR, 30, 24}, {CATCH_A_MOON, 78, 32}},
        {{CATCH_A_STAR, 30, 20}, {CATCH_A_MOON, 92, 24}, {CATCH_A_STAR, 60, 34}, {CATCH_A_ROCK, 14, 42}},
        {{CATCH_A_STAR, 14, 22}, {CATCH_A_MOON, 74, 14}, {CATCH_A_COMET, 48, 32}, {CATCH_A_ROCK, 16, 48}, {CATCH_A_STAR, 78, 36},
         {CATCH_A_ROCK, 98, 34}}};
    static const uint8_t things[CATCH_LEVELS] = {2, 4, 6};
    centred(f, 14, 5, "CATCH");
    for (int m = 0; m < CATCH_LEVELS; m++) {
        int x = 14 + 126 * m;
        kids_choice(f, x, 66, 120, 80, c->level == m);
        basket(f, x + 36, 124, 48, 14);
        for (int i = 0; i < things[m]; i++)
            thing(f, at[m][i].kind, x + at[m][i].x, 66 + at[m][i].y);
        for (int i = 0; i < (m == CATCH_MIDDLE ? 5 : m == CATCH_FULL ? 3 : 0); i++)
            basket(f, x + 6 + 16 * i, 70, 13, 7);
        kids_marks(f, x + 60, 150, m + 1);
        if (c->best[m])
            kids_score(f, x + 60 - kids_score_width(c->best[m], 116, 1) / 2, 162, c->best[m], 116, 1);
    }
    int x = 150;
    x += kids_keycap(f, x, 176, "4", 1) + 10;
    kids_arrow(f, x, 182, 0);
    x += 14;
    kids_arrow(f, x, 182, 1);
    x += 10;
    kids_keycap(f, x, 176, "6", 1);
    kids_c_ends(f, 36, 206);
    pause_key(f, 90, 206);
    night_key(f, 336, 10, c->night);
    if (c->now / 500 % 2 == 0)
        kids_keycap(f, (LS027_W - kids_keycap(f, 0, 0, "ENTER", 0)) / 2, 206, "ENTER", 1);
}

static void draw_all(ls027_frame *f, const catch_ctx *c)
{
    draw_clear(f);
    if (c->state == TITLE) {
        draw_title(f, c);
        return;
    }
    draw_play(f, c);
    if (c->state == OVER) {
        uint32_t best = c->best[c->g.level];
        draw_fill(f, 80, 56, 240, 112, DRAW_LIGHT);
        draw_frame_rect(f, 80, 56, 240, 112, 1);
        basket(f, 176, 66, 48, 14);
        kids_score(f, 200 - kids_score_width(c->g.score, 140, 2) / 2, 92, c->g.score, 140, 2);
        draw_blit(f, 120, 112, KIDS_STAR, 7, 7, DRAW_OR);   /* the best, beside a star */
        kids_score(f, 200 - kids_score_width(best, 140, 2) / 2, 112, best, 140, 2);
        if (c->now - c->end_at >= AGAIN_MS && c->now / 500 % 2 == 0)
            kids_keycap(f, (LS027_W - kids_keycap(f, 0, 0, "ENTER", 0)) / 2, 140, "ENTER", 1);
    } else if (c->state == PAUSED) {
        pause_box(f);
    }
}

static void app_draw_cb(void *ctx, ls027_frame *f)
{
    const catch_ctx *c = ctx;
    draw_all(f, c);
    if (c->night)
        night_turn(f);
}

const app_def catch_app = {"CATCH", sizeof(catch_ctx), app_load_cb, app_start_cb, app_key_cb, app_tick_cb,
                           app_draw_cb, app_save_cb, app_stop_cb, SAVE_BYTES};
