# CATCH's trace format (oracle/catch/model.py and tests/catch_trace.c print the same lines)

Both read a script, one command a line (blank lines and lines starting with # are skipped), and print one state line
after every step. The rules are docs/catch.md.

## Commands

- `game MODE SEED GAME` a new game: MODE `g` (gentle), `m` (middle) or `f` (full); the draw state is `mix64(SEED ^ mix64(GAME))`; bx 176, `last` -1, nothing
  falling, `caught`, `came` and `dazed` 0, the accumulator 0, no keys held or latched.
- `down K`, `up K`: K is one of `4 S1 6 S6 E P`. Only the first four move the basket.
- `tick MS`, `steps N`, `draw?` as in oracle/salvo/TRACE.md.
- `set NAME VALUE` one of the state line's scalars (bx score caught lives fall gap max count last came dazed acc). It sets that
  one and nothing else: `set caught 79` leaves the fall, the gap and `max` where they were.
- `thing K X Y` adds a thing of kind K (below) as the newest (Y in 1/16 px; `last` and `came` are not changed);
  `clear things` removes all (and leaves `last` and `came`).

Once the game is over, ticks and steps run nothing and print nothing.

## The state line

    S step=<n> acc=<ms> bx=<px> score=<n> caught=<n> lives=<n> fall=<n> gap=<n> max=<n> count=<n> last=<-1|px>
      came=<0-5> dazed=<0-20> bump=<0|1> over=<0|1> things=<list>

(on one line). `score` is the points, `caught` the things caught (the pace goes by it), `fall` the fall a step in 1/16 px (a comet falls
twice that), `gap` the steps between two things, `max` the most falling at once, `count` the gap counter, `last` the x of
the last star, moon or heart that came (-1 before any: the reach's `last`), `came` the things that came, stopping at 5
(the first five are stars), `dazed` the dazed steps still to run (20 on the step an asteroid hits, 0 on the last dazed step),
`bump` 1 on a step whose move brought the basket to a wall (the step the bump sounds), `lives` 0 in gentle. `things` is
`<kind><x>,<y>` oldest first joined by `;` (`s231,3440;c12,-176`), or `-`. The kinds: `s` a star, `m` a moon, `c` a comet, `r` an
asteroid (a rock), `h` a heart.
