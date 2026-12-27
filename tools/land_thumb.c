/* SPDX-License-Identifier: MIT */
/* How often a clumsy player lands (docs/land.md, "The physics"): a simulated thumb that sees the ship late, decides
 * only now and then, and holds a turn key a little too long or too short. It is made up, not measured on people, so
 * compare two versions of the rules with it and don't read its rate as a person's.
 *
 *   cc -O2 -Igames/land -o build/land_thumb tools/land_thumb.c games/land/land_logic.c -lm
 *   build/land_thumb DELAY PERIOD SLIP [LEVEL]    steps of 20 ms; a quick thumb 8 6 1, a middling one 15 11 2.5, a
 *                                                 slow one 22 16 4; LEVEL: px above the pad where it levels out, 16 */
#include "land_logic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define GAMES 1200
#define LONGEST 6000

static uint64_t rs;

static double uniform(void)
{
    rs ^= rs << 13;
    rs ^= rs >> 7;
    rs ^= rs << 17;
    return (double)(rs >> 11) / 9007199254740992.0;
}

static double normal(void)
{
    double s = 0;
    for (int i = 0; i < 12; i++)
        s += uniform();
    return s - 6;
}

int main(int argc, char **argv)
{
    if (argc < 4)
        return 2;
    int delay = atoi(argv[1]) & 127, period = atoi(argv[2]), level = argc > 4 ? atoi(argv[4]) : 16;
    double slip = atof(argv[3]);
    int landed = 0, tilted = 0, down = 0, across = 0, off = 0, never = 0;
    for (int g = 0; g < GAMES; g++) {
        land_terrain t;
        land_ship s, seen[128];
        land_make_terrain(&t, (uint64_t)g, 0);
        land_ship_init(&s, &t, LAND_FUEL);
        rs = 88172645463325252ULL + (uint64_t)g * 7919;
        const land_pad *p = &t.pad[g % LAND_PADS];
        int hold = 0, next = 0, key = 0, mult;
        enum land_end e = LAND_FLYING;
        for (int k = 0; k < LONGEST && e == LAND_FLYING; k++) {
            seen[k & 127] = s;
            const land_ship *o = &seen[(k >= delay ? k - delay : 0) & 127];
            if (k >= next) {
                next = k + period + (int)(uniform() * period * .5);
                /* px and px/s, led by the delay as a player leads */
                double vx = o->vx / 1310.72, vy = o->vy / 1310.72, dt = delay * .02;
                double x = o->x / 65536. + vx * dt, h = p->y - 6 - (o->y / 65536. + vy * dt);
                double dx = fmod((p->x0 + p->x1) / 2. - x + 1000, 400) - 200, most = h < 45 ? 14 : 28;
                double wx = fabs(dx) < 4 ? 0 : fmax(-most, fmin(most, dx * .35)), ex = wx - vx;
                int want = h < level ? 0 : ex > 9 ? 2 : ex > 3.5 ? 1 : ex < -9 ? -2 : ex < -3.5 ? -1 : 0;
                double wy = fabs(dx) > 14 && h < 50 ? -4 : h > 60 ? 22 : h > 25 ? 16 : 11;
                int a = o->a > 12 ? o->a - 24 : o->a, d = want - a;
                land_key(&s, LAND_KEY_THRUST, vy > wy || (vy > wy - 9 && a * want > 0));
                if (!hold && d) {
                    key = d > 0 ? LAND_KEY_RIGHT : LAND_KEY_LEFT;
                    hold = (int)fmax(1, abs(d) * LAND_TURN_STEPS - 2 + normal() * slip);
                    land_key(&s, key, true);
                }
            }
            e = land_step(&s, &t, &mult);
            if (hold && --hold == 0)
                land_key(&s, key, false);
        }
        if (e == LAND_LANDED)
            landed++;
        else if (e == LAND_FLYING)
            never++;
        else if (land_tilt(&s) > LAND_TILT)
            tilted++;
        else if (abs(s.vy) > LAND_VY)
            down++;
        else if (abs(s.vx) > LAND_VX)
            across++;
        else
            off++;
    }
    printf("landed %.1f%%; crashed: tilted %.1f, fast down %.1f, fast sideways %.1f, off the pad %.1f; never down %.1f\n",
           100. * landed / GAMES, 100. * tilted / GAMES, 100. * down / GAMES, 100. * across / GAMES, 100. * off / GAMES,
           100. * never / GAMES);
    return 0;
}
