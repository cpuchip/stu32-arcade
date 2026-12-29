# A way out of every game, and night

Michael, 2026-12-29, while a player had CATCH on the calculator: "back arrow or enter should end the current game so you
can get to the main menu, I dont see a way to get there without c", and of the other games "we may want f6 or back go
always get out of a current game". Until then only C left a running game, and it left to the calculator. And: "night mode is
awesome I love it. Lets add night mode to both lander and 3720."

## The arrow

**← stops a running game and shows one small box, the same in all nine games. ← again ends the game and goes to its first
screen, the best kept. Any other key plays on.** So a slip on the arrow costs nothing (abacus). After a game has ended,
and in MINES' settings, ← goes to the first screen at once. On the first screen it does nothing; C leaves, as before.

| game | what is different |
|---|---|
| CATCH | ENTER does what ← does in a game (asked for by name), so its box says `← OR ENTER ENDS IT`; after the end ENTER starts a new one, as before |
| AIM | ← is its undo, so in a round SOFT6 stops it (PAUSE on the bottom line); after a round ← and SOFT5 do. In the box ← ends it |
| MINES | the field is not shown while its clock stands still; the deal, a moment long, can't be stopped |
| BABAL | the steering keys count as let go when it stops; a finished run goes to the title by any key, as before |

- **Nothing moves or counts while a game is stopped.** The part of a tick played before the stop is counted when it goes on,
  so a stop neither gives nor takes time: a game with stops in it plays the same frames as one without. The framework's next
  tick comes when the stopped game asked for it and no key moves it up, so after going on a game can stand for up to 100 ms
  more; that time is counted too, beside the part from before the stop (abacus, 2026-12-29).
- Two small things a stop does change: BABAL forgets a jump pressed up to 160 ms before a landing, and LAND's banner after a
  landing (1.5 s) can stay about 80 ms longer.
- **The key that plays on also does what it does** in LAND, 3720, SALVO, SNAKE, MOLES, CATCH and BABAL: holding 4 goes on and
  moves left. In AIM and MINES it only goes on, so it can't open a cell or enter a digit nobody meant.
- A key held when the game stops and let go while it stands still is let go; one still held goes on.
- After the end ← is refused for as long as ENTER is (0.5 s, SALVO 1.5 s), so a press meant for the running game doesn't skip the score.
- A best is kept when it is reached, as before; BABAL's unfinished run is put in its list when it is left, as with C. AIM's
  streak ends when a round is left.

**The box** is 240 × 96 px in the middle of the picture: two bars, `← ENDS THE GAME`, `ANY OTHER KEY PLAYS ON`. A player who
doesn't read plays on with any key; in CATCH, where ENTER ends the game too, the first line names both keys. Each first screen
says ← PAUSES (3720, MOLES and CATCH a keycap with PAUSE), but not AIM's, where ← is the undo: there PAUSE is on SOFT6's place
in the round.

## Night

In LAND, 3720 and CATCH, 0 on the first screen turns the whole picture over, dark for light, on every screen of that game; a
0 keycap with a moon (or, at night, a sun) in the first screen's corner says so. It is kept in the game's save, at a place no
older version reads: LAND's byte 14, which was a zero nobody checked, and one byte after the end of 3720's and CATCH's. So an
older save opens as day with its bests, and an older game finds its bests in a newer save (the firmware cuts a longer save to
the length the game asks for); if the older game saves, night is forgotten and nothing else.

## Where it lives

`games/kids/pause.h`, header-only like `kids_draw.h`: the box, the arrow, the key caps, the turning over, and the one line
that counts the part of a tick. The states are in each game's app.

## The oracle

`oracle/pause_check.sh`: each game's app is played twice from the same script, once straight through and once with stops put
in at random places, keys pressed and let go inside them, and every frame outside the stops must be the same picture; with
night on, the same picture turned over. That run puts the first tick after a stop where the other game has its own, which no
calculator does, so at random places two more copies go on with their ticks where the firmware's app.c puts them (at the last
one plus what it asked for), one with a stop and one without: after the same time played, both must have counted the same time
and show the same picture (BABAL: the same time only). Two things are left out: a stop in the 160 ms after a BABAL jump key, and
in a tick longer than 100 ms, which counts as 100. Leaving at random places must show the first screen with the best kept. The saves both
ways are read by the apps of the version before (from git). Then planted faults. BABAL's rules are checked by `oracle/app_check.sh`
as before; its stops are checked here. The words of the box, the arrow on every title and the night key are checked by
`oracle/look_check.sh`.
