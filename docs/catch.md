# CATCH: catch the falling stars (blueprint)

Michael's ask (abacus #10256): a basket on 4 and 6 (and SOFT1 and SOFT6) catches falling stars; a gentle default
where nothing is lost and a missed star just falls away; the full mode adds a pace and lives as icons; nothing to
read. Then (basecamp #10367, Michael): every star within reach of the basket, "hard, not impossible", and difficulty
levels with one a young player can enjoy, so a middle level sits between gentle and full (blueprint read by abacus,
#10387). CATCH is a plain word for the game's one action, 5 letters, and fits the menu; a web search found no game
trademark on it, which is not a register search. The rules, the numbers and every sprite below are ours. This is the
design and the checks that will judge it, written before any of its code.

**The new sky (Michael and a player, 2026-12-29).** Until then only stars fell. They asked for asteroids that break the
basket in the hard game and daze it in the easier ones, moons worth more, a fast comet worth a lot, hearts that give a
life, stars that burst on the ground, and night. They tried it in a browser first ("Lets try it", Michael); the numbers
below are the ones tried.

## A game

A basket sits at the bottom of the screen and moves left and right. Things fall from the top. What drops into the basket
is caught, with a chime and a mark on the score. What misses hits the ground and bursts.

| falls | in | caught | on the ground |
|---|---|---|---|
| star | all levels | 1 point | in middle and full it costs a life |
| moon | all levels | 3 points | nothing |
| comet, twice as fast | all levels | 10 points | nothing |
| heart | middle, full, while there are fewer than five lives | a life | nothing |
| asteroid | all levels | it hits the basket: see below | nothing |

**The asteroid is the one thing not to catch.** In gentle and middle the basket is dazed: it blinks and stands still for
a second, and nothing is lost. In full it breaks: a life is gone, and a new basket blinks for a second in the same place
before it can move. While a basket blinks no asteroid can hurt it and no missed star costs a life; it still catches.

- **Gentle (the default):** things fall slowly, at most 3 at once, at least 1.5 s apart. Nothing costs anything. Every 10
  things caught a tune plays. The game goes on until it is left.
- **Middle:** five lives, drawn as small baskets. A missed star costs one. Every 10 things caught they fall a little faster
  and come a little sooner (and one more may fall at once, at 10), and the pace stops early (at 60). The game ends when the
  lives are gone.
- **Full:** three lives. A missed star costs one, and so does an asteroid. Every 10 things caught they fall faster, come
  more often and more fall at once, up to 80. The game ends when the lives are gone.

Each star, moon and heart falls within reach of the one before it (the reach, below), so a game where every star is
caught is always possible.

| key | does |
|---|---|
| 4 or SOFT1 | moves the basket left while held |
| 6 or SOFT6 | moves it right while held |
| 4/SOFT1 and 6/SOFT6 on the title | move the choice one picture left or right: gentle, middle, full; it stops at the ends |
| ENTER | starts a game from the title, or a new one after the end; in a game it stops it, as ← does (Michael asked for both) |
| ← | stops the game and shows the box of docs/pause.md; again, it goes to the title; after the end, to the title |
| 0 on the title | night: the whole picture dark for light, kept for next time |
| C | the framework's: saves and ends the game |

No other key does anything in play, so a young player pressing around can't lose a game by it.

## The rules (all integers)

**The clock, the keys, the draws.** SALVO's clock (50 ms steps, at most two a tick, the 100 ms cap). A bit for each
of the four keys; a down latches its direction for the next step, so a tap moves the basket once. Left is a left key
held or latched, right the same; both cancel. The draws as in SALVO.

**The field.** 400 × 228 px under a 12 px top line, y downward from the top line.

**The basket.** 48 × 14 at (bx, 202), its mouth the top row from bx + 4 to bx + 43. It moves 6 px a step in gentle
and 8 in middle and full, clamped to 0-352 (it stops at the walls; nothing wraps). A game starts with bx = 176.

**What falls.** Each thing is 11 × 11 at (x, y), its y in 1/16 px (the asteroid is drawn 17 × 17 around those 11, so it
looks as big as it is dangerous and hits only with its middle). A new thing comes when the gap counter reaches 0 and fewer
than the limit are falling: first its kind, then its x, y = −11 px (just above the field), and the counter is set to the
gap. A thing falls by the current fall each step, a comet by twice that.

**The kind.** A game's first five things are stars, and no draw is made for them. After that one `draw(100)`, read against
the level's shares in the order moon, comet, asteroid, heart (with gentle's 14, 7 and 12: 0-13 a moon, 14-20 a comet, 21-32
an asteroid, the rest stars). A heart drawn while there are five lives is a star.

| of 100 | moon | comet | asteroid | heart | star |
|---|---|---|---|---|---|
| gentle | 14 | 7 | 12 | 0 | 67 |
| middle | 14 | 7 | 14 | 5 | 60 |
| full | 14 | 8 | 22 | 4 | 52 |

| | gentle | middle: start, each 10 catches, limit | full: start, each 10 catches, limit |
|---|---|---|---|
| fall a step | 32 (2 px) | 32, +4, 48 (3 px) | 32, +8, 96 (6 px) |
| gap (steps) | 30 | 30, −2, 18 | 30, −3, 9 |
| falling at once (`max`) | 3 | 3, +1, 4 | 3, +1, 6 |
| lives | none | 5 | 3 |

**The reach.** A star's, a moon's or a heart's x is drawn within r px of `last`, the x of the star, moon or heart that came
before it, caught or missed: r = 3 × move × gap / 4 (integer division; move the level's px a step, gap the current gap),
lo = max(0, last − r), hi = min(389, last + r), x = lo + `draw(hi − lo + 1)`. A game's first star has x = `draw(390)`. So r is
135 in gentle, 180 falling to 108 in middle, and 180 falling to 54 in full. Two of them cross the mouth's row about a gap
apart or more (no less than 0.8 of it across a pace step; play can't fit two pace steps between two stars), and the mouth catches with the basket anywhere in a 50 px span, so
the 3/4 leaves room for both; `oracle/catch/reach.py` checks it exactly (below).

**The comet's x** is drawn the same way around bx + 18, where the basket is when the comet comes, with r = 1212 × move /
fall (integer division): 3/4 of what the basket can move while a comet falls to the mouth. So it can always be caught, by a
player who lets something else go. **The asteroid's x** is drawn the same way around `last`, with r = 90, so it falls where
the player is likely to be. Neither changes `last`.

**The catch.** On the step a thing's bottom moves from above the mouth's row to at or below it (before < 202 ≤ after),
it is caught if its 11 px overlap the mouth (x < bx + 44 and x + 11 > bx + 4), and then it is gone. Otherwise it keeps
falling and is on the ground when its bottom reaches the field's bottom (y + 11 ≥ 228); then it is gone too. The test is
on the crossing, so a fast comet can't skip the mouth. (Before the new sky a star was a miss only when its top had passed
the bottom; now it bursts where the ground is.)

**An asteroid in the basket.** On the step it would be caught it is gone, and the basket is dazed for the next 20 steps
(1 s); in full the lives also go down by 1. If the basket is dazed already, the asteroid is gone and nothing else happens.

**Dazed.** The basket doesn't move. It catches what falls into it. A star on the ground costs nothing.

**A star on the ground:** in gentle nothing; in middle and full, unless the basket is dazed, the lives go down by 1.

**When the lives reach 0,** by a star or an asteroid, everything falling is gone and the game is over.

**One step:** the basket moves; the things fall, in the order they came, each tested; the gap counter counts down and
one may come; every 10 things caught, the pace (middle and full).

**Score:** the points. The best is kept for each level. The pace counts things caught (stars, moons, comets and hearts), not
points, or one comet would speed the game up at once.

## The fine print

The first model's author read the rules with no C in sight and listed what they left open (2026-10-24); each answer
below is a rule, and the C and the model both follow it. 12 to 16 came with the new sky.

1. **A thing's bottom** is its edge, y + 11 px (SALVO's shot bottom is y + 6 the same way), so a star is caught when its
   last row moves from above 201 to 201 or below: touching the rim. In 1/16 px a new thing is at y −176; it crosses when
   y + 176 goes from under 3,232 to 3,232 or more; it is on the ground at y + 176 ≥ 3,648, so at y ≥ 3,472.
2. **The gap counter** starts at 0, so the first star comes on step 1. Each step it goes down by 1 if above 0; then
   one comes if it is 0 and there is room, counted after this step's catches and misses, and the counter is set to
   the gap, so they come exactly `gap` steps apart. With no room it waits at 0. Draws are made only when one comes.
3. **A new thing** doesn't fall on the step it appears (the fall comes before the counter).
4. **The mouth** is the exclusive test above, in px with the basket where this step's move left it: the rim's outer
   4 px each side don't catch. It is the same for every kind, so the asteroid's drawn edge can brush the basket.
5. **Catch before ground** for each thing; one that crosses the row outside the mouth keeps falling.
6. **The pace** comes at the end of the step, once for each new multiple of 10 the things caught reached in it, each of the
   three to its own limit (full: one more at once to 6 at 30, the gap to 9 at 70, the fall to 96 at 80;
   middle: 4 at once at 10, the fall to 48 at 40, the gap to 18 at 60). The counter is not changed when the gap
   shrinks. Everything falls by the current fall, including what is already falling.
7. **The end.** When the lives reach 0 everything falling is cleared, the game is over and the rest of the step is skipped:
   nothing later is tested, no counter, nothing comes and no pace.
8. **The bump** is 1 only on a step whose move changed bx and left it at 0 or 352, clamped or exactly. Pressing
   against a wall gives 0. The clamp applies only when the basket moves.
9. **Latches** are kept for each direction, set by any down and not cleared by an up, and cleared after every step, a dazed
   one too. A tap of 6 against a held SOFT1 cancels for that step.
10. **Gentle** keeps lives at 0 and never ends; its tune every 10 things caught changes no state.
11. **The reach** is worked out when the thing comes, in step 3, so its gap (and a comet's fall and bx) is the one before
    this step's pace. `last` is set to the x of each new star, moon and heart and to nothing else (a catch or a miss leaves
    it); it is unset at a game's start, and only then is the draw `draw(390)`. The draw is made even when lo = hi. The
    trace's `set last` takes -1 (the next star anywhere, as at a start) or 0-389; `set lives 0` in middle or full, a kind
    drawn with `last` unset, and a stay or gap set out of the rules' range are outside the rules, and no check uses them.
12. **The dazed count.** It starts at 0. An asteroid that hits sets it to 20, on step t. At the start of each step it goes
    down by 1 if above 0, and a step that found it above 0 is a dazed step: so steps t + 1 to t + 20 are dazed, and the
    basket moves again on t + 21. On step t itself the basket has moved already; things later in that step's order are
    tested as if the basket were dazed.
13. **Dazed** (a dazed step, or the rest of step t): an asteroid in the basket is only gone, the count is not set again; a
    star on the ground costs nothing.
14. **The first five things** are counted as they come, `came`, which stops at 5. The kind's draw comes before the x's.
15. **A heart** adds 1 to the lives when caught, never past 5 (one that came at four lives can be caught at five), 0 points,
    and counts as a thing caught. In middle and full only, by the shares.
16. **Things caught** count from 0 in each game: `caught`, apart from `score`. An asteroid counts nothing.

## The screen (400 × 240, draw.h only)

**No words are needed to play.**
- **The top line:** in middle and full, a small basket for each life, at the left; the catches at the right as 3720's
  tally. Since 2026-12-25 a score shows in marks as long as they all fit in their place (clear of the lives here, 116 px
  under a title's picture, 140 px at the end) and as its number after that, so what is shown is always the score. Once the
  number has come it stays: under a title's picture 197 is marks, 198 and on a number.
- **The field:** the basket's outline with a weave of two lines, drawn over its mouth only (bx + 4 to bx + 43, its
  sides slanting in), so the basket a player sees is the part that catches; 5-point stars, a crescent moon, a comet with a
  tail behind it, a heart, and the asteroid, dark and round with craters. What is caught flashes a ring of dots over the
  basket for 4 steps; a moon's 3 and a comet's 10 rise from it as numbers. What hits the ground bursts, a star the widest. A
  dazed basket blinks, with three dots circling over it in gentle and middle; in full its pieces fly first.
- **The title:** the name, and three framed pictures, 120 px wide: gentle (a star and a moon), middle (two stars, a moon,
  an asteroid and five small baskets) and full (a comet and a second asteroid too, and three small baskets), with 1, 2 or 3 small stars under each so the
  level can be counted, the chosen one in a thick frame; the 4 and 6 keycaps with arrows; the ENTER keycap blinking;
  a C keycap with ENDS and an ← keycap with PAUSE, for the grown-up beside the player; the 0 keycap with a moon by day and a
  sun by night; each level's best under its picture once
  there is one. The title opens on gentle; after the end, ENTER starts the same level again.
- **The end (middle and full):** this game's tally and the best, and after 0.5 s the ENTER keycap blinking.

- **Night** is the whole picture turned over (docs/pause.md).

**What still carries words or digits:** the name on the title and the keycap legends (4, 6, 0, C, ENTER), ENDS and PAUSE, the box
of a stopped game, 3 and 10 rising from the basket, and a score too long for its marks.

**Sound.** Notes are Hz/ms, 0 a rest. Each tick, the steps it ran are taken together, and one plays:
1. the end: 392/120 0/40 330/120 0/40 262/300, a tune of 620 ms;
2. else a basket broken (full): 330/60 196/80 110/200, 340 ms;
3. else a lost life: 330/100 262/160, 260 ms;
4. else a basket dazed (gentle, middle): 220/60 165/60 220/60 165/100, 280 ms;
5. else a heart: 659/80 880/80 1047/140, 300 ms;
6. else a comet: 784/40 1047/40 1319/40 1568/120, 240 ms;
7. else a tenth thing caught: 523/100 659/100 784/200, 400 ms;
8. else a moon: 1047/40 1319/60, 100 ms;
9. else, when no tune is playing, one beep: a star's chime (1,047 Hz, 30 ms); else a soft bump (100 Hz, 10 ms) when
   the basket reaches a wall, once each time it arrives, so a player hears where the edge is; else a star's soft low
   note on the ground (196 Hz, 30 ms).

A new tune can start over one still playing. The bump outranks the missed star so the stand-in's wall check can't lose it
to a star missed on the same tick.

## Frame, state, flash

- **Rows:** the basket's 14 rows when it moves, and about 12 rows for each falling star that moved a whole pixel: in
  gentle about 50 rows at most (21 ms); in full with 6 stars about 90 (38 ms). All under the 50 ms step. Reasoned from
  the layout, not modelled; Rev A's bench measures them.
- **State:** the ctx is 136 B on the host (x86-64, the SDK runner's count; the blueprint estimated about 80), the
  same as before the levels: the third best and the reach's `last` fit in what was padding. 6 slots, the basket,
  the counters, the draws, the bests, the flashes.
- **Flash:** about 3 KB. Internal RAM +0.

## The WebAssembly gate

As 3720 and MOLES: it builds as a .wasm from the same source and its host check runs the .wasm against the native
frames. It ships native.

## What it saves

21 bytes: 'K', version 1, the best gentle, middle and full (u32 each), the games started (u32), two zeros, then night (0 or
1). Taken whole or not at all. The save from before night is the first 20 of them and is taken too, as day; the firmware cuts
this one to 20 for a CATCH from before night, which then finds its own save with the bests in it. (The 16-byte layout before
the levels never shipped; its length is refused.)

## Where it lives

`games/catch/catch_logic.{h,c}`, `games/catch/catch_app.c`, `games/catch/stu32-game.txt` (name CATCH, folder GAMES,
MIT), `tests/catch_trace.c`.

## The oracle

`oracle/catch/`, from this file alone (the first model by a fresh agent on 2026-10-24, the new sky by another on 2026-12-29):
1. **The model:** every step's basket, things, counters, score, lives, against the C, for fuzzed key scripts in all three
   levels.
2. **Long games:** an autopilot that moves under what comes first and doesn't look out for asteroids, in all three levels,
   to the limits, and one that never moves, to the end of middle and of full. Traces identical.
3. **Edges by hand:** each kind crossing the mouth's row exactly at 202; the mouth's overlap at each end by one pixel
   and missing by one; the basket at both walls; a thing at x 0 and 389; the gap and the limit at their bounds; two
   stars on the ground on one step with one life left; the reach at both walls and after a missed star; an asteroid in
   each level, its 20 steps, a star on the ground inside them and on the step after, a second asteroid inside them; the
   last life by an asteroid; a heart at four lives and at five; a comet past ten things caught or not; the shares' ends.
4. **The app on the runner:** frames, tones, the title's choice (the frame stopping at both ends), each level's best
   kept apart, the save, odd ticks, damaged saves (a 16-byte one among them), the save from before night and this one read
   by the app from before night, the .wasm.
5. **The reach** (`oracle/catch/reach.py`): the set of every basket position a perfect player could hold, stepped
   with the model and narrowed to the catching positions at each star's, moon's and heart's crossing; one with none left
   can't be caught. On the model's own draws (games in every level) and on draws forced to the ends of the reach, every
   level must lose none. Its control: with r = move × gap it must find some lost in full, and with no reach in every level,
   so the check is seen to bite before its zero is trusted. A comet, taken alone, can be caught from where the basket is
   when it comes. The check moves the basket as if no asteroid could daze it, and says how often one could not be dodged
   without losing a star.
6. **Plants:** each move key left out, the latch dropped, the wall clamp off by one, the catch tested at the end
   position only, the mouth's ends off by one, the pace's limits off, the pace by points, a gentle miss costing a life; the
   reach off, the reach without its 3/4, `last` not set at a spawn or set by an asteroid, a comet at a star's speed, the
   dazed count off by one, a dazed basket moving, a second asteroid costing a life, a sixth life, middle's numbers off by
   one, the title's frame wrapping, a best kept for the wrong level, the 16-byte save taken.

## On the board

- **Stand-in:** `device/standin/catch.txt` reaches CATCH through GAMES and plays gentle. Catches depend on the
  seed, so they can't tell a live key from a dead one; the wall's bump can. From bx 176, 4 held reaches the left wall
  in 30 steps (1.5 s) and bumps once; then 6 held crosses to the right wall in 59 steps (about 3 s) and bumps once;
  SOFT1 and SOFT6 the same. The control, + held, gives no bump. Then C and the X lines.
  `scripts/device_catch.sh` runs the app scripts on the S3 against the host's frames, with a control.
- **Rollover:** not needed (one key at a time).

GAMES with nine games: see 3720.md, last section.
