/* SPDX-License-Identifier: MIT */
/* MINES' clock and best at given seconds, on each board: the title, a game, a win with a new best, and one without */
#include "mines_app.c"
#include "look.h"

int main(void)
{
    static mines_ctx c;
    static const uint32_t secs[] = {999, 1000, 1709, 99999, 100000};
    char name[40];
    mines_app.start(&c);
    show(&mines_app, &c, "title");
    stopped(&mines_app, &c, 22);
    for (size_t i = 0; i < sizeof secs / sizeof secs[0]; i++)
        for (int b = 0; b < MINES_BOARDS; b++) {
            memset(&c, 0, sizeof c);
            mines_app.start(&c);
            c.board = b;
            for (int r = 0; r < RECORDS; r++)
                c.rec[r].best = secs[i] * 1000 + 999;
            snprintf(name, sizeof name, "title %d %u", b, secs[i]);
            show(&mines_app, &c, name);
            c.now = 5000;
            new_game(&c);
            c.g.dealt = true;
            c.t0 = c.now;
            c.now += secs[i] * 1000 + 999;
            c.seen = c.now;
            c.g.flags = c.g.cells; /* the mines left at their widest */
            snprintf(name, sizeof name, "play %d %u", b, secs[i]);
            show(&mines_app, &c, name);
            c.t_end = c.now;
            c.now += 1000;
            c.state = OVER;
            c.g.state = MINES_WON;
            snprintf(name, sizeof name, "won %d %u", b, secs[i]);
            show(&mines_app, &c, name);
            c.new_best = true;
            snprintf(name, sizeof name, "newbest %d %u", b, secs[i]);
            show(&mines_app, &c, name);
        }
    return 0;
}
