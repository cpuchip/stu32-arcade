/* SPDX-License-Identifier: MIT */
#include "catch_logic.h"

#include <string.h>

static uint64_t mix64(uint64_t z)
{
    z += 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

uint32_t catch_draw(catch_game *g, uint32_t n)
{
    g->rng = mix64(g->rng);
    return (uint32_t)(g->rng % n);
}

/* each level: the basket's px a step, the lives, and the pace's steps and limits for the fall, the gap and the most
   at once (gentle has no pace) */
static const struct {
    uint8_t move, lives, fall_step, fall_limit, gap_step, gap_limit, max_step, max_limit;
} level[CATCH_LEVELS] = {{6, 0, 0, 32, 0, 30, 0, 3}, {8, 5, 4, 48, 2, 18, 1, 4}, {8, 3, 8, 96, 3, 9, 1, 6}};

void catch_init(catch_game *g, int lv, uint32_t seed, uint32_t game)
{
    memset(g, 0, sizeof *g);
    g->rng = mix64((uint64_t)seed ^ mix64(game));
    g->level = (uint8_t)(lv == CATCH_MIDDLE || lv == CATCH_FULL ? lv : CATCH_GENTLE);
    g->bx = 176;
    g->lives = level[g->level].lives;
    g->fall = 32;
    g->gap = 30;
    g->max = 3;
    g->last = -1;
}

void catch_key(catch_game *g, int key, bool down)
{
    if (key < 0 || key >= CATCH_KEYS)
        return;
    g->held[key] = down;
    if (!down)
        return;
    if (key == CATCH_K4 || key == CATCH_KS1)
        g->latch_l = true;
    else
        g->latch_r = true;
}

/* middle's and full's pace, once for each 10 things caught: faster, sooner and more at once, each to its limit */
static void pace(catch_game *g)
{
    int l = g->level, fall = g->fall + level[l].fall_step, gap = g->gap - level[l].gap_step;
    int max = g->max + level[l].max_step;
    g->fall = (uint8_t)(fall > level[l].fall_limit ? level[l].fall_limit : fall);
    g->gap = (uint16_t)(gap < level[l].gap_limit ? level[l].gap_limit : gap);
    g->max = (uint8_t)(max > level[l].max_limit ? level[l].max_limit : max);
}

/* what comes next: of 100, so many moons, comets, asteroids and hearts, the rest stars; the first five are stars */
static const uint8_t share[CATCH_LEVELS][4] = {{14, 7, 12, 0}, {14, 7, 14, 5}, {14, 8, 22, 4}};

static int kind_of(catch_game *g)
{
    static const uint8_t kinds[4] = {CATCH_A_MOON, CATCH_A_COMET, CATCH_A_ROCK, CATCH_A_HEART};
    if (g->came < 5)
        return CATCH_A_STAR;
    uint32_t d = catch_draw(g, 100);
    for (int i = 0; i < 4; i++) {
        if (d < share[g->level][i])
            return kinds[i] == CATCH_A_HEART && g->lives >= CATCH_LIVES_MAX ? CATCH_A_STAR : kinds[i];
        d -= share[g->level][i];
    }
    return CATCH_A_STAR;
}

/* an x drawn within r of `from` */
static int16_t near_x(catch_game *g, int from, int r)
{
    int lo = from - r < 0 ? 0 : from - r, hi = from + r > 389 ? 389 : from + r;
    return (int16_t)(lo + (int)catch_draw(g, (uint32_t)(hi - lo + 1)));
}

/* the next thing: an asteroid near the last star, a comet where the basket can still be in time, and the rest within
 * reach of the one before (docs/catch.md, the reach) */
static void come(catch_game *g)
{
    int k = kind_of(g), move = level[g->level].move;
    int16_t x;
    if (k == CATCH_A_ROCK)
        x = near_x(g, g->last, 90);
    else if (k == CATCH_A_COMET)
        x = near_x(g, g->bx + 18, 1212 * move / g->fall);
    else
        g->last = x = g->last < 0 ? (int16_t)catch_draw(g, 390) : near_x(g, g->last, 3 * move * g->gap / 4);
    g->thing[g->n++] = (catch_thing){x, (int16_t)(-CATCH_STAR * CATCH_SUB), (uint8_t)k};
    if (g->came < 5)
        g->came++;
}

static void note(catch_game *g, int what, const catch_thing *t)
{
    g->ev[g->nev++] = (catch_event){(uint8_t)what, t->kind, t->x};
}

/* a life gone; true when it was the last, and the game is over */
static bool lose_life(catch_game *g)
{
    g->ev_lost++;
    if (--g->lives > 0)
        return false;
    g->over = true;
    g->n = 0;
    return true;
}

void catch_step(catch_game *g)
{
    static const uint8_t points[] = {[CATCH_A_STAR] = 1, [CATCH_A_MOON] = 3, [CATCH_A_COMET] = 10, [CATCH_A_HEART] = 0};
    g->step++;
    g->nev = g->ev_lost = g->ev_ten = 0;

    /* the basket: it stands still while it is dazed */
    bool left = g->held[CATCH_K4] || g->held[CATCH_KS1] || g->latch_l;
    bool right = g->held[CATCH_K6] || g->held[CATCH_KS6] || g->latch_r;
    g->latch_l = g->latch_r = false;
    bool dazed = g->dazed > 0;
    if (dazed)
        g->dazed--;
    int v = level[g->level].move, bx = g->bx;
    if (left != right && !dazed) {
        bx += left ? -v : v;
        bx = bx < 0 ? 0 : bx > CATCH_BX_MAX ? CATCH_BX_MAX : bx;
    }
    g->bump = bx != g->bx && (bx == 0 || bx == CATCH_BX_MAX);
    g->bx = (int16_t)bx;

    /* what falls, oldest first */
    uint32_t before = g->caught;
    int k = 0;
    for (int i = 0; i < g->n; i++) {
        catch_thing s = g->thing[i];
        int was = s.y + CATCH_STAR * CATCH_SUB;
        s.y = (int16_t)(s.y + (s.kind == CATCH_A_COMET ? 2 * g->fall : g->fall));
        int now = s.y + CATCH_STAR * CATCH_SUB;
        if (was < CATCH_BASKET_Y * CATCH_SUB && now >= CATCH_BASKET_Y * CATCH_SUB && s.x < g->bx + 44
            && s.x + CATCH_STAR > g->bx + 4) {
            if (s.kind == CATCH_A_ROCK) {
                bool safe = dazed || g->dazed;
                note(g, safe ? CATCH_GLANCED : CATCH_STRUCK, &s);
                if (safe)
                    continue;
                g->dazed = CATCH_DAZED;
                if (g->level == CATCH_FULL && lose_life(g))
                    return;
                continue;
            }
            g->score += points[s.kind];
            g->caught++;
            if (s.kind == CATCH_A_HEART && g->level != CATCH_GENTLE && g->lives < CATCH_LIVES_MAX)
                g->lives++;
            note(g, CATCH_CAUGHT, &s);
            continue;
        }
        if (now >= CATCH_H * CATCH_SUB) {
            note(g, CATCH_LANDED, &s);
            if (s.kind == CATCH_A_STAR && g->level != CATCH_GENTLE && !dazed && !g->dazed && g->lives > 0 && lose_life(g))
                return;
            continue;
        }
        g->thing[k++] = s;
    }
    g->n = (uint8_t)k;

    /* the next one */
    if (g->count > 0)
        g->count--;
    if (g->count == 0 && g->n < g->max) {
        come(g);
        g->count = g->gap;
    }

    for (uint32_t t = before / 10; t < g->caught / 10; t++) {
        g->ev_ten = 1;
        if (g->level != CATCH_GENTLE)
            pace(g);
    }
}

int catch_tick(catch_game *g, uint32_t ms, void (*each_step)(const catch_game *g, void *arg), void *arg)
{
    if (g->over)
        return 0;
    g->acc += ms > 100 ? 100 : ms;
    int n = 0;
    while (g->acc >= CATCH_STEP_MS && !g->over) {
        g->acc -= CATCH_STEP_MS;
        catch_step(g);
        n++;
        if (each_step)
            each_step(g, arg);
    }
    return n;
}
