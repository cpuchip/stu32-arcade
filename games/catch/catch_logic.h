/* SPDX-License-Identifier: MIT */
/* CATCH's rules (docs/catch.md): the keys' held state and latches, the clock, the step and the catches. No drawing
 * and no framework calls, so the host checks drive it directly (oracle/catch, tests/catch_trace.c). */
#ifndef CATCH_LOGIC_H
#define CATCH_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

#define CATCH_STEP_MS 50
#define CATCH_TOP 12              /* the field's top row, under the top line */
#define CATCH_H 228               /* the field's height */
#define CATCH_STARS 6             /* the most at once at any level */
#define CATCH_STAR 11             /* the side of everything that falls, px (the asteroid is drawn wider than it hits) */
#define CATCH_BASKET_W 48
#define CATCH_BASKET_H 14
#define CATCH_BASKET_Y 202        /* the basket's top row, the mouth, in field px */
#define CATCH_BX_MAX 352
#define CATCH_SUB 16              /* a y is in 1/16 px */
#define CATCH_DAZED 20            /* the steps a hit basket stands still, blinking */
#define CATCH_LIVES_MAX 5         /* a heart gives none past this */

/* the keys, as the trace names them: 4, SOFT1, 6, SOFT6 */
enum catch_key { CATCH_K4, CATCH_KS1, CATCH_K6, CATCH_KS6, CATCH_KEYS };
enum catch_level { CATCH_GENTLE, CATCH_MIDDLE, CATCH_FULL, CATCH_LEVELS };

enum catch_kind { CATCH_A_STAR, CATCH_A_MOON, CATCH_A_COMET, CATCH_A_ROCK, CATCH_A_HEART };

typedef struct {
    int16_t x, y;                 /* y in 1/16 px */
    uint8_t kind;                 /* enum catch_kind */
} catch_thing;

/* what became of a thing in the last step, for the app's sound and pictures */
enum catch_what { CATCH_CAUGHT, CATCH_LANDED /* on the ground */, CATCH_STRUCK /* the asteroid, a basket */,
                  CATCH_GLANCED /* the asteroid, a blinking basket */ };
typedef struct {
    uint8_t what, kind;
    int16_t x;
} catch_event;

typedef struct {
    uint64_t rng;
    uint32_t step, acc;
    uint8_t level;                /* enum catch_level */
    int16_t bx;
    uint32_t score, caught;       /* points, and things caught (the pace's) */
    uint8_t lives;                /* 0 in gentle */
    uint8_t fall, max;
    uint16_t gap, count;
    uint8_t came;                 /* the things that came, counted to 5 (the first five are stars) */
    uint8_t dazed;                /* steps left standing still after an asteroid */
    int16_t last;                 /* the x of the last star, moon or heart that came, -1 before any (the reach's) */
    bool bump, over;
    catch_thing thing[CATCH_STARS];
    uint8_t n;                    /* oldest first */
    bool held[CATCH_KEYS];
    bool latch_l, latch_r;
    /* what the last step did, for the app's sound and pictures (not part of the rules) */
    catch_event ev[CATCH_STARS];
    uint8_t nev, ev_lost, ev_ten;
} catch_game;

void catch_init(catch_game *g, int level, uint32_t seed, uint32_t game);
void catch_key(catch_game *g, int key, bool down);
/* a tick of ms (capped at 100): runs the steps it holds, at most 2; each_step, when given, is called after each */
int catch_tick(catch_game *g, uint32_t ms, void (*each_step)(const catch_game *g, void *arg), void *arg);
void catch_step(catch_game *g);
uint32_t catch_draw(catch_game *g, uint32_t n);

#endif
