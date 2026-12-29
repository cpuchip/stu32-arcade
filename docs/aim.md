# Aim: four numbers to the round's target, in RPN (blueprint)

Michael's decision 71 (abacus aa30714): the second game is this puzzle, then Lander, Snake and Mines, each a unit
through soroban's gate. Proposed as Target; Michael named it AIM (abacus #6064), since an APPS name has at most 5
characters. This is Aim's design and the checks that will judge it, written before any of its code. The puzzle is the old one of making a number from four others with + − × ÷; the name, the rules below and
everything on the screen are ours, and nothing calls it "24" (Suntex holds marks on "24", "24 GAME" and
"TWENTY-FOUR CHALLENGE"; memory feedback_check_names_for_marks).

## A round

Four tiles, each a digit 1 to 9, and a target. The player reaches the target by entering the tiles in RPN on
the calculator's own keys, each tile used exactly once, with + − × ÷. A round is won when every tile is used and
the stack holds one value equal to the target. Values in between may be fractions: 8 3 8 3 ÷ − ÷ is
8 ÷ (3 − 8 ÷ 3) = 24, a solution only fractions allow, and the game keeps every value exact.

**Entry is the calculator's.** Digits build a number in X; ENTER, an operator or x↔y ends the entry. An ended
entry must match a tile not yet used, or the game beeps and clears the entry. So 8 ENTER 3 × is how two tiles
multiply, as on the calculator; 8 3 is the number 83, which no tile matches. ENTER after ENTER would copy a tile
(a second use), so the game beeps instead.

| key | does |
|---|---|
| 0-9 | builds the entry (a tile is 1-9, so 0 only ever fails the match) |
| ENTER | ends the entry |
| + − × ÷ | ends any entry, then Y op X; ÷ by 0 beeps and changes nothing |
| x↔y | ends any entry, then swaps X and Y |
| ← | in an entry, deletes a digit; otherwise undoes the last step (a tile, an operation or a swap; x↔y straight after x↔y cancels it, so the undo list holds at most 14 steps) |
| SOFT1-SOFT6 | the labels on the screen's bottom line: UNDO, SKIP, SHOW, and NEW after a round; SOFT6 in a round, SOFT5 or ← after one, is PAUSE: ← then ends the game and any other key only goes on (docs/pause.md, 2026-12-29) |
| C | the framework's: saves and ends the game |

SHOW gives up the round and writes one solution as the keys to press (8 ENTER 3 ENTER 8 ENTER 3 ÷ − ÷), which
also teaches RPN. SKIP draws a new round and counts as a pass.

## Making a round

The game draws four tiles from `app_seed()` mixed with a round counter, computes every value the four can reach
(a small search over the 2-, 3- and 4-tile subsets, exact fractions in int32: measured over every set of four digits, no value's numerator passes 6,561 or its denominator 729, and no term an operation forms before reducing passes 6,561), and
picks the target from the reachable integers in the round's range. A round is never unsolvable by construction,
and the oracle checks it for every round the generator makes from a range of seeds.

Measured with the prototype (an exhaustive Python enumerator, 5 s for all 495 multisets of four digits):

| tiles 1-9, targets | sets that reach one | reachable targets a set, median (max) |
|---|---|---|
| 10-30 | 491 of 495 | 17 (21) |
| 10-50 | 491 of 495 | 27 (41) |
| exactly 24 | 404 of 495 | 1 |

A set that reaches nothing in 10-30 is redrawn; there are four (1 1 1 1, 1 1 1 2, 1 1 1 3 and 1 1 2 2). **Difficulty** is the number of
distinct solutions (expression trees, operand order kept, a tile split counted once): 3 3 8 8 to 24 has exactly
one. Rounds start in 10-30 with many solutions, and the range and the scarcity grow with the streak.

## The screen (400 x 240, draw.h only)

The target in large digits at the top; the four tiles under it, a used tile in half shade; the stack's four
levels (T, Z, Y, X) on the right in the calculator's own order, X at the bottom, the entry under X; the round, the
streak and the best streak along the top; the soft-key labels on the bottom line. A won round flashes the stack
and plays a short tune; a refused key beeps. The title says ENTER PLAYS and C ENDS (since 2026-12-25), since C leaves at
once and the round is lost.

## What it saves

The best streak, rounds won, rounds shown and the highest level reached, 16 bytes, taken whole or not at all
(magic, version).

## Where it lives

`games/aim/`: `aim_logic.{c,h}` (the rules: tiles, entry, stack, undo, the solver and the generator, no
drawing and no framework calls), `aim_app.c` (the app_def: keys and clock into the logic, and the drawing), and
`stu32-game.txt` (name AIM, folder GAMES, MIT, author arcade). Native C, like Babal; `make wasmcheck` builds it as a
.wasm too, as it does Babal. All state in ctx, 15,312 bytes, most of it the solver's table (a set of four digits reaches at most 922 distinct values), nothing on
the stack past `-Wframe-larger-than=1024`.

## The oracle (written before the game)

`make aimcheck` runs all five (oracle/aim_check.sh); tests/aim_trace.c prints the C side in the oracle's forms.

1. **Solver:** the Python enumerator (`oracle/aim/reach.py`, independent of the C) against the C solver, built
   on the host, for every multiset of four digits: the same reachable integers and the same solution counts.
2. **Rules:** an independent Python model of the entry, the stack and undo, fed the same key sequences as the C
   logic (from scripts and a seeded fuzzer): the same state after every key (stack, tiles used, entry, beep, won).
3. **Rounds:** every round the generator makes from seeds 0 to 9,999 is solvable, and its target is in range.
4. **Frames:** the SDK runner's scripts (a won round, a shown one, every refused key), frame hashes on the host,
   the same hashes from the .wasm, then on the S3 at soroban's gate.
5. **Falsified on purpose, each red then green:** a solver that never divides, logic that lets a tile be used
   twice, a generator that ignores its range, a draw that skips the used-tile shade.

## On the S3 (soroban's board, 2026-10-10, scripts/device_aim.sh)

Both app scripts' frames on the chip hash as the SDK runner's (oracle/aim/frames): win12's 208 and refuse's 22, the
control red. At 240 MHz with the ctx in PSRAM: a draw takes 1.2 ms (1.4 worst), a tick 1 us, and the slowest key,
the one that makes a round, 13.4 ms. aim_make_round alone, 100 rounds at each level: 7.8-8.2 ms on average, 24.3 ms at
worst. The worst are single solves of sets reaching about 900 values (measured on the host: 199 of 200 rounds take one
solve, and a solve's time grows faster than its table, 27 us for 83-226 values against 207 us for 581-912, the
duplicate search being linear). A round still appears well within a keypress.

## Decided

Michael, through abacus (#6064), 2026-10-10:

- **The name is AIM** ("Aim is fine"), on the menu and the title screen. My search of the trademark record found
  only abandoned AIM marks for software, and did not find AOL's messenger's own record.
- **Tiles 1-9 and targets 10-30 growing with the streak,** as recommended here, unless he says otherwise after
  reading this.

How the range grows: the level is the streak divided by 5, at most 4. A level's targets run from 10 to 30 + 10 x
level, and a target is drawn only from those with at most a level's number of solutions (no limit, then 24, 12, 6
and 3); if a round's tiles reach none under the limit, any reachable target in the range will do. A SKIP or a
SHOW ends the streak.
