/* SPDX-License-Identifier: MIT */
/* A stop changes nothing (docs/pause.md), for one game: its own app file is built in here, and a runner script is played by
 * two of it at once. A plays it straight through. B is stopped by the arrow at random places, keys are pressed and let go
 * in the stops, and it plays on; from then on it must show A's picture after every event, turned over when night is on in
 * one of them. At random places a copy of B is left instead: it must stand on the first screen with A's bests kept, and a new
 * game must start from there. A copy that has ended must take the arrow when it takes ENTER (END_WAIT) and not before.
 * After a stop B's next tick is put on A's clock there, which no calculator does. So at random places two more copies go on by
 * the framework's own clock (app.c: the next tick comes at the last one plus what it asked for, and a key moves nothing), one
 * with a stop and one without: once both have played as long, they must have counted the same time and show the same picture.
 * Usage: pause SCRIPT WHERE [-seed N] [-load SAVE] [-night] (WHERE seeds the places, N is the app's seed); prints one line of counts, exit 1 and a line at the first miss. */
#include APP_FILE

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

enum { BACK = 22, PLUS = 46, ZERO = 43, ENTER_KEY = 18, AIMS_STOP = 5 };

static uint32_t clock_a;
static int logging = -1;                      /* whose sounds these are: 0 A, 1 B, -1 nobody's */
static char sounds[2][400000][24];
static int nsound[2];
static void heard(char kind, int hz, int n)
{
    if (logging >= 0 && nsound[logging] < 400000)
        snprintf(sounds[logging][nsound[logging]++], 24, "%c%d/%d", kind, hz, n);
}
void app_beep(uint16_t hz, uint16_t ms) { heard('b', hz, ms); }
void app_tune(const uint16_t *notes, uint8_t n) { heard('t', notes[0], n); }
static uint32_t fixed_seed;
uint32_t app_seed(void) { return fixed_seed; }
uint32_t app_now_ms(void) { return clock_a; }

static int line_no;
static void miss(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    printf("line %d, %u ms: ", line_no, clock_a);
    vprintf(fmt, ap);
    putchar('\n');
    exit(1);
}

static uint64_t rnd;
static uint32_t draw_n(uint32_t n)
{
    rnd = rnd * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)((rnd >> 33) % n);
}

static CTX *new_ctx(const uint8_t *save, uint32_t n)
{
    CTX *c = calloc(1, sizeof *c);
    if (n)
        APP.load(c, save, n);
    APP.start(c);
    return c;
}

/* a copy, its pointers into itself moved with it */
static CTX *copy_of(const CTX *c)
{
    CTX *d = malloc(sizeof *d);
    memcpy(d, c, sizeof *d);
    for (size_t i = 0; i + sizeof(uintptr_t) <= sizeof *d; i += sizeof(uintptr_t)) {
        uintptr_t p;
        memcpy(&p, (char *)d + i, sizeof p);
        if (p >= (uintptr_t)c && p < (uintptr_t)(c + 1)) {
            p = p - (uintptr_t)c + (uintptr_t)d;
            memcpy((char *)d + i, &p, sizeof p);
        }
    }
    return d;
}

static ls027_frame fa, fb, fbox;
static bool inside_box(int x, int y) { return x >= 80 && x < 320 && y >= 70 && y < 166; }
static bool dark(const ls027_frame *f, int x, int y) { return f->px[y][x / 8] >> (x % 8) & 1; }

/* the stopped game's picture: the box, whatever is round it */
static void see_box(CTX *b)
{
    APP.draw(b, &fb);
    for (int y = 70; y < 166; y++)
        for (int x = 80; x < 320; x++)
            if (dark(&fb, x, y) != (dark(&fbox, x, y) ^ NIGHT(b)))
                miss("the stopped game doesn't show the box at %d, %d", x, y);
}

/* the same picture, turned over when only one is at night, but for the night key's own picture on a first screen */
static void same(CTX *a, CTX *b, const char *when)
{
    APP.draw(a, &fa);
    APP.draw(b, &fb);
    bool turned = NIGHT(a) != NIGHT(b);
    for (int y = 0; y < LS027_H; y++)
        for (int x = 0; x < LS027_W; x++) {
            if (turned && a->state == TITLE_STATE && x >= 340 && y >= 8 && y < 26)
                continue;
            if (BLINKS && NOW(a) / 500 % 2 != NOW(b) / 500 % 2 && x >= 175 && x < 225
                && ((a->state == OVER_STATE && y >= 138 && y < 156) || (a->state == TITLE_STATE && y >= 200 && y < 224)))
                continue; /* the ENTER key's cap blinks by the clock */
            if (dark(&fa, x, y) != (dark(&fb, x, y) ^ turned))
                miss("%s: the pictures differ at %d, %d (states %d and %d)", when, x, y, a->state, b->state);
        }
}

static void saves_same(CTX *a, CTX *b, const char *when)
{
    uint8_t sa[APP_SAVE_MAX] = {0}, sb[APP_SAVE_MAX] = {0};
    uint32_t n = APP.save_size ? APP.save_size : APP_SAVE_SIZE;
    CTX *x = copy_of(a), *y = copy_of(b); /* a save can add to a list */
    APP.save(x, sa, n);
    APP.save(y, sb, n);
    free(x);
    free(y);
    if (NIGHT_BYTE >= 0) {
        if (sa[NIGHT_BYTE] != NIGHT(a) || sb[NIGHT_BYTE] != NIGHT(b))
            miss("%s: night is not in the save", when);
        sa[NIGHT_BYTE] = sb[NIGHT_BYTE] = 0;
    }
    if (memcmp(sa, sb, n))
        miss("%s: the saves differ", when);
}

static int stops, leaves, ends, refusals, acted, ups;

/* a copy of b, stopped at t, is left: the first screen, the bests kept, and a new game from there */
static void leave(CTX *a, const CTX *b, int stop_key, uint32_t t)
{
    CTX *d = copy_of(b);
    if (!APP.key(d, stop_key, true, t) || d->state != PAUSED_STATE)
        miss("the arrow doesn't stop the game (state %d)", d->state);
    APP.key(d, stop_key, false, t);
    if (!APP.key(d, BACK, true, t + 200) || d->state != TITLE_STATE)
        miss("the arrow doesn't end the stopped game (state %d)", d->state);
    APP.key(d, BACK, false, t + 200);
    saves_same(a, d, "left");
    uint8_t s[APP_SAVE_MAX] = {0};
    uint32_t n = APP.save_size ? APP.save_size : APP_SAVE_SIZE;
    CTX *x = copy_of(d);
    APP.save(x, s, n);
    CTX *fresh = new_ctx(s, n);
    FRESH(fresh, d);
    same(fresh, d, "the first screen after leaving");
    bool any = APP.key(d, BACK, true, t + 300); /* BABAL draws its first screen again at any key */
    if ((any && !ONE_GAME) || d->state != TITLE_STATE)
        miss("the arrow does something on the first screen");
    APP.key(d, ENTER_KEY, true, t + 400);
    if (d->state == TITLE_STATE)
        miss("ENTER starts nothing after leaving");
    free(d);
    free(x);
    free(fresh);
    leaves++;
}

static int clocked, unlike;
static uint32_t counted;                      /* BABAL has no clock of its own to read: its ticks' lengths, added up */

/* ticks as app.c gives them, up to `end`: at the last one plus what it asked for */
static void run_to(CTX *c, uint32_t *last, uint32_t *ask, uint32_t end)
{
    while (*ask && end - *last >= *ask) {
        uint32_t ms = *ask;
        *last += ms;
        *ask = APP.tick(c, ms);
        COUNT(c);
    }
}

/* two copies of the game, last ticked at `last`, which asked for the next in `ask` ms: one goes on, one is stopped first */
static void by_the_framework(const CTX *b, uint32_t last, uint32_t ask, uint32_t script_ms, uint32_t since)
{
    uint32_t room = ask < script_ms ? ask : script_ms;
    if (since >= room)
        return;
    uint32_t t = last + since + draw_n(room - since), end = t + 250 + draw_n(250), stood = draw_n(400);
    CTX *x = copy_of(b), *y = copy_of(b);
    uint32_t lx = last, ax = ask, ly = last, ay = ask;
    counted = 0;
    run_to(x, &lx, &ax, end);
    APP.tick(x, end - lx);
    COUNT(x);
    int time_x = TIME(x, counted);
    counted = 0;
    if (!APP.key(y, STOP_KEY(y), true, t) || y->state != PAUSED_STATE)
        miss("the arrow doesn't stop the game (state %d)", y->state);
    run_to(y, &ly, &ay, t + stood);
    APP.key(y, PLUS, true, t + stood);
    APP.key(y, PLUS, false, t + stood);
    run_to(y, &ly, &ay, end + stood);
    APP.tick(y, end + stood - ly);
    COUNT(y);
    if (x->state != b->state) {
        unlike++;                             /* it ended, or a new round began: LANDED's time and the end's are the ticks' own */
    } else {
        if (y->state != x->state)
            miss("by the framework's clock: state %d after a stop of %u ms, not %d", y->state, stood, x->state);
        if (time_x != TIME(y, counted))
            miss("by the framework's clock: a stop of %u ms, %u ms into a tick, took %d ms", stood, t - last, time_x - TIME(y, counted));
        if (SAME_PICTURE)
            same(x, y, "by the framework's clock");
        clocked++;
    }
    free(x);
    free(y);
}

int main(int argc, char **argv)
{
    static uint8_t save[APP_SAVE_MAX];
    uint32_t nsave = 0;
    bool night = false;
    fixed_seed = 5;
    rnd = strtoull(argv[2], NULL, 10) * 977 + 13;
    for (int i = 3; i < argc; i++)
        if (!strcmp(argv[i], "-night"))
            night = true;
        else if (!strcmp(argv[i], "-seed") && i + 1 < argc)
            fixed_seed = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "-load") && i + 1 < argc) {
            FILE *f = fopen(argv[++i], "rb");
            nsave = (uint32_t)fread(save, 1, sizeof save, f);
            fclose(f);
        }
    THE_BOX(&fbox);
    CTX *a = new_ctx(save, nsave), *b = new_ctx(save, nsave);
    if (night && (!APP.key(b, ZERO, true, 0) || !NIGHT(b)))
        miss("0 doesn't bring night");
    same(a, b, "the first screen");

    static struct {
        bool key;
        int k, down;
        uint32_t ms;
    } ev[600000];
    int n = 0;
    static char line[4096];
    FILE *f = fopen(argv[1], "r");
    if (!f)
        return 2;
    while (fgets(line, sizeof line, f) && n < 600000) {
        if (sscanf(line, "key %d %d %u", &ev[n].k, &ev[n].down, &ev[n].ms) == 3)
            ev[n++].key = true;
        else if (sscanf(line, "tick %u", &ev[n].ms) == 1)
            ev[n++].key = false;
    }
    fclose(f);

    uint32_t off = 0, now_b = 0; /* how far B's clock is ahead, and its last tick */
    int every = n > 4000 ? n / 60 : 40, over_seen = 0;
    int games = 0, last_state = a->state;
    uint32_t jump_at = 0; /* BABAL: the last jump key's time */
    uint32_t key_at = 0; /* the last key's time: no stop before it */
    uint32_t asked = 0; /* A's last tick asked for the next in this */
    for (int i = 0; i < n; i++) {
        line_no = i + 1;
        uint32_t whole = 0; /* the tick a stop would fall in: of one over 100 ms A counts 100, B as much for each side of a stop */
        for (int j = i; j < n && !whole; j++)
            whole = ev[j].key ? 0 : ev[j].ms;
        /* BABAL takes a jump pressed up to 160 ms before a landing, by the clock: a stop in that time lets it go (docs/pause.md) */
        bool jumping = ONE_GAME && jump_at && clock_a < jump_at + 160;
        if (PLAYING(b) && !jumping && whole <= 100 && draw_n(HOT(b) ? 3 : (uint32_t)every) == 0 && (!ev[i].key || ev[i].ms - clock_a <= 100) && CAN_STOP(b)) {
            /* before a key, or somewhere in the time of the tick that comes: a real key falls between two ticks */
            uint32_t since = key_at > clock_a ? key_at - clock_a : 0; /* 0 also after a tick that came late */
            uint32_t part = ev[i].key ? ev[i].ms - clock_a : ev[i].ms > since ? since + draw_n(ev[i].ms - since) : ev[i].ms, t = clock_a + part;
            int stop_key = STOP_KEY(b), was = b->state;
            if (draw_n(3) == 0)
                leave(a, b, stop_key, t + off);
            if (!APP.key(b, stop_key, true, t + off) || b->state != PAUSED_STATE)
                miss("the arrow doesn't stop the game (state %d)", b->state);
            if (draw_n(2))
                APP.key(b, stop_key, false, t + off);
            see_box(b);
            uint32_t ticks = draw_n(4) ? 1 + draw_n(40) : 0; /* 0: gone on before the next tick */
            bool act = false;
            for (uint32_t k = 0; k < ticks; k++) {
                /* a key the script lets go now is let go in the stop */
                while (ev[i].key && !ev[i].down && ev[i].ms == t && i + 1 < n && draw_n(2)) {
                    APP.key(a, ev[i].k, false, t);
                    if (APP.key(b, ev[i].k, false, k ? now_b : t + off))
                        miss("a key let go plays on");
                    ups++;
                    i++;
                }
                uint32_t ask = APP.tick(b, 100);
                now_b += 100;
                if (ask == 0 || ask > 1000)
                    miss("the stopped game asks for a tick in %u ms", ask);
                if (b->state != PAUSED_STATE)
                    miss("the stopped game plays on by itself");
            }
            see_box(b);
            line_no = i + 1;
            uint32_t on = ticks ? now_b + draw_n(100) : t + off + draw_n(100);
            if (ACTS && ev[i].key && ev[i].down && ev[i].ms == t && ev[i].k != BACK && !(ENTER_STOPS && ev[i].k == ENTER_KEY)) {
                act = true; /* the script's next key plays on, and does what it does */
                APP.key(a, ev[i].k, true, t);
                if (!APP.key(b, ev[i].k, true, on))
                    miss("no new picture as the game plays on");
                acted++;
                i++;
            } else {
                if (!APP.key(b, PLUS, true, on))
                    miss("no new picture as the game plays on");
                APP.key(b, PLUS, false, on);
            }
            if (!act && b->state != was)
                miss("it plays on in state %d, not %d", b->state, was);
            off = on - t;
            stops++;
            if (i >= n)
                break;
            same(a, b, "played on");
        }
        if (!ev[i].key && asked && asked <= 100 && ev[i].ms && now_b == clock_a + off && /* not just gone on, nor BABAL's first tick */
             PLAYING(b) && CAN_STOP(b) && draw_n((uint32_t)(every + 1) / 2) == 0)
            by_the_framework(b, now_b, asked, ev[i].ms, key_at > clock_a ? key_at - clock_a : 0);
        if (ev[i].key) {
            key_at = ev[i].ms;
            if (ev[i].down && ev[i].k != 31 && ev[i].k != 33 && ev[i].k != 0 && ev[i].k != 5 && ev[i].k != PLUS)
                jump_at = ev[i].ms; /* every key of BABAL's but the four that steer and + */
            logging = 0;
            APP.key(a, ev[i].k, ev[i].down, ev[i].ms);
            logging = 1;
            APP.key(b, ev[i].k, ev[i].down, ev[i].ms + off);
        } else {
            clock_a += ev[i].ms;
            logging = 0;
            uint32_t ask_a = APP.tick(a, ev[i].ms);
            logging = 1;
            uint32_t ask_b = APP.tick(b, clock_a + off - now_b);
            now_b = clock_a + off;
            asked = ask_a;
            if (ask_a != ask_b)
                miss("A asks for %u ms and B for %u", ask_a, ask_b);
        }
        logging = -1;
        if (a->state != b->state)
            miss("A is in state %d and B in %d", a->state, b->state);
        same(a, b, "in step");
        if (last_state == TITLE_STATE && a->state != TITLE_STATE)
            games++;
        if (ONE_GAME && games && a->state == TITLE_STATE)
            break; /* BABAL's next level takes the clock: B's would be another */
        last_state = a->state;
        if (HAS_OVER && a->state == OVER_STATE && over_seen < 40 && !ev[i].key) { /* the arrow after the end */
            over_seen++;
            uint32_t now = clock_a + off, at = END_AT(b);
            CTX *d = copy_of(b);
            bool took = APP.key(d, BACK, true, now);
            if (took != (now - at >= END_WAIT) || (d->state == TITLE_STATE) != took)
                miss("the arrow %u ms after the end: %s", now - at, took ? "taken" : "refused");
            if (took)
                ends++;
            else
                refusals++;
            if (!took && (!APP.key(d, BACK, true, at + END_WAIT) || d->state != TITLE_STATE || !APP.key(copy_of(b), BACK, true, at + END_WAIT - 1) == 0))
                miss("the arrow after the end is not taken from 0.5 s on");
            free(d);
        }
    }
    saves_same(a, b, "at the end");
    /* the sounds: A's in their order; B can have a beep more, where a tune ended in a stop */
    int j = 0;
    for (int i = 0; i < nsound[1]; i++)
        if (j < nsound[0] && !strcmp(sounds[0][j], sounds[1][i]))
            j++;
        else if (sounds[1][i][0] != 'b')
            miss("B plays a tune A doesn't: %s", sounds[1][i]);
    if (j < nsound[0])
        miss("B lacks a sound of A's: %s", sounds[0][j]);
    printf("%d %d %d %d %d %d %d %d %d\n", n, stops, leaves, ends, refusals, acted, ups, clocked, unlike);
    (void)inside_box;
    return 0;
}
