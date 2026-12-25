/* SPDX-License-Identifier: MIT */
/* The pictures 3720, MOLES and CATCH share so a player who doesn't read can play (docs/3720.md, "The screen"): a score
 * as tally marks folding into stars, a key drawn as a keycap with its own legend, a framed picture to choose a mode or a
 * level, and stars to count a level by.
 * Header-only and static, so each game builds its own copy and no symbol is shared between games. */
#ifndef KIDS_DRAW_H
#define KIDS_DRAW_H

#include <stdint.h>

#include "draw.h"

#define KIDS_STARS_MAX 30     /* the most stars a tally draws */
#define KIDS_STAR_PITCH 9
#define KIDS_GROUP_PITCH 12
#define KIDS_STROKE_PITCH 2

/* star: 7 x 7 */
static const uint8_t KIDS_STAR[] = {
    0x08,  /* ...#... */
    0x08,  /* ...#... */
    0x7f,  /* ####### */
    0x3e,  /* .#####. */
    0x1c,  /* ..###.. */
    0x36,  /* .##.##. */
    0x41,  /* #.....# */
};

/* the tally of n: stars of 25, groups of five, strokes; its width in px */
static inline int kids_tally_width(uint32_t n)
{
    uint32_t stars = n / 25, groups = n % 25 / 5, strokes = n % 5;
    if (stars > KIDS_STARS_MAX)
        stars = KIDS_STARS_MAX;
    return (int)(stars * KIDS_STAR_PITCH + groups * KIDS_GROUP_PITCH + strokes * KIDS_STROKE_PITCH);
}

/* the tally of n from x rightward, its strokes 8 px tall from row y */
static inline void kids_tally(ls027_frame *f, int x, int y, uint32_t n)
{
    uint32_t stars = n / 25, groups = n % 25 / 5, strokes = n % 5;
    if (stars > KIDS_STARS_MAX)
        stars = KIDS_STARS_MAX;
    for (uint32_t i = 0; i < stars; i++, x += KIDS_STAR_PITCH)
        draw_blit(f, x, y, KIDS_STAR, 7, 7, DRAW_OR);
    for (uint32_t i = 0; i < groups; i++, x += KIDS_GROUP_PITCH) {
        for (int s = 0; s < 4; s++)
            draw_line(f, x + 1 + 2 * s, y, x + 1 + 2 * s, y + 7, 1);
        draw_line(f, x, y + 6, x + 8, y + 1, 1);
    }
    for (uint32_t i = 0; i < strokes; i++, x += KIDS_STROKE_PITCH)
        draw_line(f, x + 1, y, x + 1, y + 7, 1);
}

/* a score in w px: the tally as long as all of it fits, the number after that, so what is shown is always the score. A
 * tally grows inside a star and from star to star, but 25 more can be narrower than 24 (a star for four groups and four
 * strokes), so the widest tally one star below must fit too: once the number has come, it stays. The number is drawn at
 * scale (1 is the tally's height). kids_score draws from x rightward; kids_score_width is what it takes */
static inline int kids_tally_fits(uint32_t n, int w)
{
    uint32_t q = n / 25;
    return q <= KIDS_STARS_MAX && kids_tally_width(n) <= w && (q == 0 || kids_tally_width(q * 25 - 1) <= w);
}
static inline const char *kids_digits(char *end, uint32_t n)
{
    *--end = '\0';
    do {
        *--end = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    return end;
}
static inline int kids_score_width(uint32_t n, int w, int scale)
{
    char d[12];
    return kids_tally_fits(n, w) ? kids_tally_width(n) : draw_text_width(kids_digits(d + sizeof d, n), scale);
}
static inline void kids_score(ls027_frame *f, int x, int y, uint32_t n, int w, int scale)
{
    char d[12];
    if (kids_tally_fits(n, w))
        kids_tally(f, x, y, n);
    else
        draw_text(f, x, y, scale, kids_digits(d + sizeof d, n), 1);
}

/* a key as the calculator prints it, framed, with x its left edge; returns the width */
static inline int kids_keycap(ls027_frame *f, int x, int y, const char *legend, int dark)
{
    int w = draw_text_width(legend, 1) + 7;
    if (!dark)
        return w;
    draw_frame_rect(f, x, y, w, 13, 1);
    draw_line(f, x + 1, y + 13, x + w - 1, y + 13, 1);   /* a shadow under it, so it reads as a key */
    draw_text(f, x + 4, y + 3, 1, legend, 1);
    return w;
}

/* C and what it does, for the grown-up beside the player */
static inline void kids_c_ends(ls027_frame *f, int x, int y)
{
    x += kids_keycap(f, x, y, "C", 1) + 5;
    draw_text(f, x, y + 3, 1, "ENDS", 1);
}

/* a picture's frame: thick when it is the chosen one */
static inline void kids_choice(ls027_frame *f, int x, int y, int w, int h, int chosen)
{
    draw_frame_rect(f, x, y, w, h, 1);
    if (chosen) {
        draw_frame_rect(f, x - 1, y - 1, w + 2, h + 2, 1);
        draw_frame_rect(f, x - 2, y - 2, w + 4, h + 4, 1);
    }
}

/* n small stars centred on cx from row y, under a level's picture, so the level can be counted */
static inline void kids_marks(ls027_frame *f, int cx, int y, int n)
{
    for (int i = 0, x = cx - (n * KIDS_STAR_PITCH - 2) / 2; i < n; i++, x += KIDS_STAR_PITCH)
        draw_blit(f, x, y, KIDS_STAR, 7, 7, DRAW_OR);
}

/* small arrows for a turn or a move */
static inline void kids_arrow(ls027_frame *f, int x, int y, int right)
{
    int d = right ? 1 : -1;
    draw_line(f, x - 4 * d, y, x + 4 * d, y, 1);
    draw_line(f, x + 4 * d, y, x + 1 * d, y - 3, 1);
    draw_line(f, x + 4 * d, y, x + 1 * d, y + 3, 1);
}

#endif
