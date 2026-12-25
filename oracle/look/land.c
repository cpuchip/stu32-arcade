/* SPDX-License-Identifier: MIT */
/* LAND's title, and its ends: the ship set down on the x2 pad of a real terrain by one last step of the app's own tick */
#include "land_app.c"
#include "look.h"

static land_ctx c;

/* the speeds are the ship's at contact, in LAND_Q a step; dx moves it off the pad's middle */
static void meet(const char *name, int32_t vx, int32_t vy, int a, int off, int32_t fuel)
{
    memset(&c, 0, sizeof c);
    land_app.start(&c);
    c.now = 1000;
    new_game(&c, 1000);
    const land_pad *p = &c.t.pad[0];
    for (int i = 1; i < LAND_PADS; i++)
        if (c.t.pad[i].mult == 2)
            p = &c.t.pad[i];
    int dx = off ? (p->x1 - p->x0) / 2 : 0;
    c.s.x = ((p->x0 + p->x1) / 2 + dx) * LAND_Q - vx;
    c.s.y = (p->y - 6 + (vy < 0)) * LAND_Q - vy; /* rising, it starts inside the ground */
    c.s.vx = vx;
    c.s.vy = vy - LAND_G;
    c.s.a = (uint8_t)a;
    c.s.fuel = fuel;
    land_app.tick(&c, LAND_STEP_MS);
    if (c.state != ENDED || c.s.vx != vx || c.s.vy != vy) {
        printf("SHOW %s\nT 0 0 1 THE ROUND DID NOT END ON THE STEP\n", name);
        return;
    }
    show(&land_app, &c, name);
}

int main(void)
{
    land_app.start(&c);
    show(&land_app, &c, "title");
    const int32_t H = 13107, V = 26214; /* docs/land.md's limits, the most that lands */
    meet("v19-h9", H, V, 0, 0, 1500);
    meet("h-9", -H, 9000, 0, 0, 1500);
    meet("v20", 0, V + 1, 0, 0, 1500);
    meet("h10", H + 1, 9000, 0, 0, 1500);
    meet("h-10", -H - 1, 9000, 0, 0, 1500);
    meet("h-12", -16107, 9000, 0, 0, 1500);
    meet("v-20", 0, -V - 1, 0, 0, 1500);
    meet("v-44", 0, -58000, 0, 0, 1500);
    meet("tilted", 1000, 9000, 1, 0, 1500);
    meet("tilted-left", 1000, 9000, 23, 0, 1500);
    meet("off", 0, 9000, 0, 1, 1500);
    meet("all-four", -16107, 58000, 1, 1, 1500);
    meet("sideways-tilted-off", -16107, 9000, 1, 1, 1500);
    meet("tilted-off", 0, 9000, 1, 1, 1500);
    meet("fuel-201", 0, 9000, 1, 0, 201);
    meet("fuel-200", 0, 58000, 0, 0, 200);
    meet("widest", 0, 262144, 0, 0, 100);
    return 0;
}
