/* SPDX-License-Identifier: MIT */
/* 3720, MOLES and CATCH at given scores, on each level: the title's best, the top line in play, the end panel. Scores on
 * the command line; built with APP_FILE, APP, CTX, LEVELS and LEVEL(l), how the game picks level l. */
#include APP_FILE
#include "look.h"

int main(int argc, char **argv)
{
    static CTX c;
    char name[40];
    APP.start(&c);
    show(&APP, &c, "title");
    stopped(&APP, &c, 22);
    for (int i = 1; i < argc; i++) {
        uint32_t v = 0;
        for (const char *d = argv[i]; *d; d++)
            v = v * 10 + (uint32_t)(*d - '0');
        memset(&c, 0, sizeof c);
        APP.start(&c);
        c.now = 1000; /* the title's ENTER blinks: shown now */
        for (int l = 0; l < LEVELS; l++)
            c.best[l] = v;
        snprintf(name, sizeof name, "title - %u", v);
        show(&APP, &c, name);
        for (int l = 0; l < LEVELS; l++) {
            LEVEL(l);
            c.now = 1000;
            new_game(&c, c.now);
            c.g.score = v;
            snprintf(name, sizeof name, "play %d %u", l, v);
            show(&APP, &c, name);
            c.state = OVER;
            c.end_at = c.now;
            c.now += 1000;
            snprintf(name, sizeof name, "over %d %u", l, v);
            show(&APP, &c, name);
        }
    }
    return 0;
}
