/* SPDX-License-Identifier: MIT */
/* What every game here shares for a way out and for night (docs/pause.md): the arrow key stops a running game and shows
 * one small box, the same in all of them; the arrow again goes to the game's first screen, any other key plays on. Night
 * is the whole picture turned over, dark for light. Header-only and static, as kids_draw.h. */
#ifndef KIDS_PAUSE_H
#define KIDS_PAUSE_H

#include <stddef.h>
#include <stdint.h>

#include "draw.h"
#include "kids_draw.h"

#define PAUSE_ARROW "\x1b"   /* in a text for pause_text: the arrow as the key has it */

/* how much of the running tick was played when the game stops at ms: since the last tick (now), or since the game began or
 * went on in it (started); as much of a long one as a tick counts. The game takes it at the stop, beside the 100 ms the first
 * tick after it can count: the framework's next tick comes when the stopped game asked for it, not when the key plays on */
static inline uint32_t pause_played(uint32_t ms, uint32_t now, uint32_t started)
{
    uint32_t part = ms - now < ms - started ? ms - now : ms - started;
    return part < 100 ? part : 100;
}

/* text at (x, y) where PAUSE_ARROW is drawn as an arrow (draw_text leaves its place blank) */
static inline void pause_text(ls027_frame *f, int x, int y, int scale, const char *s)
{
    static const uint8_t arrow[7] = {0x00, 0x04, 0x02, 0x1f, 0x02, 0x04, 0x00}; /* bit 0 the left column */
    draw_text(f, x, y, scale, s, 1);
    for (; *s; s++, x += 6 * scale)
        if (*s == PAUSE_ARROW[0])
            for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                    if (arrow[r] >> c & 1)
                        draw_fill(f, x + c * scale, y + r * scale, scale, scale, DRAW_DARK);
}
static inline void pause_centred(ls027_frame *f, int y, int scale, const char *s)
{
    pause_text(f, (LS027_W - draw_text_width(s, scale)) / 2, y, scale, s);
}

/* the box of a stopped game, over its picture: two bars, and what the keys do */
static inline void pause_box_says(ls027_frame *f, const char *ends)
{
    draw_fill(f, 80, 70, 240, 96, DRAW_LIGHT);
    draw_frame_rect(f, 80, 70, 240, 96, 1);
    draw_fill(f, 185, 82, 10, 30, DRAW_DARK);
    draw_fill(f, 205, 82, 10, 30, DRAW_DARK);
    pause_centred(f, 124, 2, ends);
    pause_centred(f, 148, 1, "ANY OTHER KEY PLAYS ON");
}
static inline void pause_box(ls027_frame *f) { pause_box_says(f, PAUSE_ARROW " ENDS THE GAME"); }

/* the arrow's key cap and what it does, beside kids_c_ends */
static inline void pause_key(ls027_frame *f, int x, int y)
{
    int w = kids_keycap(f, x, y, " ", 1);
    pause_text(f, x + 4, y + 3, 1, PAUSE_ARROW);
    draw_text(f, x + w + 5, y + 3, 1, "PAUSE", 1);
}

/* on a title: the 0 key and what it brings, the moon by day, the sun by night */
static inline void night_key(ls027_frame *f, int x, int y, int night)
{
    /* moon and sun: 11 x 11 */
    static const uint8_t moon[] = {
        0x78, 0x00,  /* ...####.... */
        0x3c, 0x00,  /* ..####..... */
        0x1e, 0x00,  /* .####...... */
        0x0f, 0x00,  /* ####....... */
        0x0f, 0x00,  /* ####....... */
        0x0f, 0x00,  /* ####....... */
        0x1f, 0x04,  /* #####.....# */
        0x3e, 0x06,  /* .#####...## */
        0xfe, 0x03,  /* .#########. */
        0xfc, 0x01,  /* ..#######.. */
        0xf8, 0x00,  /* ...#####... */
    };
    static const uint8_t sun[] = {
        0x20, 0x00,  /* .....#..... */
        0x22, 0x02,  /* .#...#...#. */
        0x74, 0x01,  /* ..#.###.#.. */
        0xf8, 0x00,  /* ...#####... */
        0xfc, 0x01,  /* ..#######.. */
        0xff, 0x07,  /* ########### */
        0xfc, 0x01,  /* ..#######.. */
        0xf8, 0x00,  /* ...#####... */
        0x74, 0x01,  /* ..#.###.#.. */
        0x22, 0x02,  /* .#...#...#. */
        0x20, 0x00,  /* .....#..... */
    };
    x += kids_keycap(f, x, y, "0", 1) + 4;
    draw_blit(f, x, y + 1, night ? sun : moon, 11, 11, DRAW_OR);
}

/* the whole picture turned over */
static inline void night_turn(ls027_frame *f)
{
    for (int y = 0; y < LS027_H; y++)
        for (int b = 0; b < LS027_ROW_BYTES; b++)
            f->px[y][b] ^= 0xff;
}

#endif
