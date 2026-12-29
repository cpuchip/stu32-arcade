"""SDK runner scripts for catch_app (sdk/runner/apprun.c), with what each must end with: the save, the tunes and the
tones, and each tick's ask for the next, from docs/catch.md's rules and the model, not from the C.

  appscript.py gentle    seed 5, no save: ENTER 30 ms into a title tick (gentle, the title's own choice); the
                         autopilot for 1,200 steps in ticks of 50 ms, then of 60, 99, 100 and 250 ms; each move key,
                         both at once, a tap against a held key, + moving nothing; the walls' bumps; the game stopped
                         by ENTER and by the arrow, played on by + and by 4, left by each; night from the title, and
                         a game in it; the script ends with the game running (gentle never ends)
  appscript.py middle    seed 5: 6 picks middle; the autopilot for 3,000 steps, then hands off to the end (five lives);
                         ENTER after the end starts middle again, left to end
  appscript.py full      seed 5: 4 at gentle stays, 6 6 to full, 6 at full stays, 4 to middle, SOFT6 full again,
                         SOFT1 SOFT1 SOFT1 to gentle and past it, 6 6 to full; the autopilot for 3,000 steps, then
                         hands off to the end; ENTER refused 0.2 s and 0.499 s after the end and taken at 0.51 s
                         inside a tick; a second full game left to end, and the arrow after it, refused at 0.499 s and
                         taken at 0.5 s
  appscript.py refuse    seed 9, a save (bests 4321, 55 and 99, 7 games, night): keys the title refuses, day and night
                         again, middle picked, a game left to end with nothing pressed, so the three bests stay
  appscript.py midsave   seed 9, full: the autopilot until 12 points, then the script ends with the game running (the
                         app saves on leaving, so the best must already be the score); catch_check.sh runs it with no
                         save and with damaged ones, which must all be refused and give the same save
  appscript.py nexts NAME  what each tick of script NAME must ask for, one line a tick
  appscript.py loadfile  the refuse script's save, as hex
Each script ends with its sound, '# sound LINE' as the runner's -v prints each tone and tune, then
'# expect save HEX tunes N tones N'.
"""
import copy
import sys

import model as M
import pilot

KEY = {'4': 31, 'S1': 0, '6': 33, 'S6': 5, 'E': 18, 'P': 46, '8': 26, 'G': 30, '0': 43, 'B': 22}
AGAIN_MS = 500
# docs/catch.md's sound, the first heard first: its mark, its notes, its length
TUNES = [('end', '392/120 0/40 330/120 0/40 262/300', 620), ('broke', '330/60 196/80 110/200', 340),
         ('lost', '330/100 262/160', 260), ('dazed', '220/60 165/60 220/60 165/100', 280),
         ('heart', '659/80 880/80 1047/140', 300), ('comet', '784/40 1047/40 1319/40 1568/120', 240),
         ('ten', '523/100 659/100 784/200', 400), ('moon', '1047/40 1319/60', 100)]


class Game:
    def __init__(self, seed, best=(0, 0, 0), games=0, night=0):
        self.seed, self.best, self.games, self.night = seed, list(best), games, night
        self.out, self.nexts, self.sound = [], [], []
        self.clock = self.tunes = self.tones = 0
        self.g = None
        self.level = 0                      # gentle, middle, full: the title opens on gentle
        self.state = 'title'
        self.started = self.end_at = self.tune_until = self.played = 0

    def key(self, k, down, at=None):
        at = self.clock if at is None else at
        self.out.append(f'key {KEY[k]} {1 if down else 0} {at}')
        if down and (k == 'B' or k == 'E' and self.state in ('play', 'stopped')):   # docs/pause.md, ENTER as the arrow
            if self.state == 'play':
                self.played += min(at - self.clock, at - self.started)
                self.state = 'stopped'
            elif self.state == 'stopped' or self.state == 'over' and at - self.end_at >= AGAIN_MS:
                self.state = 'title'
        elif self.state in ('play', 'stopped'):
            if down and self.state == 'stopped':
                self.state = 'play'
                self.started = at
            if k in M.ALL_KEYS:
                (self.g.down if down else self.g.up)(k)
        elif down and self.state == 'title' and k == '0':
            self.night ^= 1
        elif down and self.state == 'title' and k in ('4', 'S1', '6', 'S6'):
            self.level = max(0, self.level - 1) if k in ('4', 'S1') else min(2, self.level + 1)   # no wrap
        elif down and k == 'E' and (self.state == 'title' or at - self.end_at >= AGAIN_MS):
            self.g = M.Catch('gmf'[self.level], self.seed, self.games)
            self.games += 1
            self.started = at
            self.played = 0
            self.tune_until = 0
            self.state = 'play'

    def press(self, k, at=None):
        self.key(k, True, at)
        self.key(k, False, at)

    def tick(self, ms=50, n=1):
        for _ in range(n):
            self.clock += ms
            self.out.append(f'tick {ms}')
            if self.state != 'play':
                self.nexts.append(100)
                continue
            g = self.g
            g.acc += min(self.played + min(ms, self.clock - self.started), M.TICK_CAP)
            self.played = 0
            heard = set()
            while g.acc >= M.STEP_MS and not g.over:
                g.acc -= M.STEP_MS
                g.step()
                for what, kind, _ in g.events:
                    if what == 'caught':
                        heard.add({'s': 'star', 'm': 'moon', 'c': 'comet', 'h': 'heart'}[kind])
                    elif what == 'struck':
                        heard.add('broke' if g.mode == 'f' else 'dazed')
                    elif what == 'landed' and kind == 's':
                        heard.add('landed')
                heard |= {n for n, on in (('lost', g.ev_lost), ('ten', g.ev_ten), ('bump', g.bump), ('end', g.over)) if on}
                lv = 'gmf'.index(g.mode)
                self.best[lv] = max(self.best[lv], g.score)
            for name, notes, length in TUNES:
                if name in heard:
                    self.tune(notes, length)
                    break
            else:
                if self.clock >= self.tune_until:   # no beep while a tune plays
                    for name, hz, length in (('star', 1047, 30), ('bump', 100, 10), ('landed', 196, 30)):
                        if name in heard:
                            self.tone(hz, length)
                            break
            if g.over:
                self.state = 'over'
                self.end_at = self.clock
                self.nexts.append(100)
            else:
                self.nexts.append(M.STEP_MS - g.acc)

    def tone(self, hz, ms):
        self.tones += 1
        self.sound.append(f'tone {hz} Hz {ms} ms at {self.clock} ms')

    def tune(self, notes, length):
        self.tunes += 1
        self.tune_until = self.clock + length
        self.sound.append(f'tune of {len(notes.split())} notes at {self.clock} ms: {notes}')

    def fly(self, steps, ms=50):
        """the autopilot for about `steps` steps in ticks of ms: its keys change only before a tick"""
        held = set()
        start = self.g.step_n
        while not self.g.over and self.g.step_n - start < steps:
            m = pilot.choose(self.g)
            want = {'4'} if m < 0 else {'6'} if m > 0 else set()
            for k in sorted(held - want):
                self.key(k, False)
            for k in sorted(want - held):
                self.key(k, True)
            held = want
            self.tick(ms)
        for k in sorted(held):
            self.key(k, False)

    def bump_on_miss(self):
        """wait, a step at a time, until holding 6 from here brings the basket to the right wall on the very step a
        star lands, with no tune playing and nothing else to hear (found on copies of the model), then do it"""
        for _ in range(4000):
            h = copy.deepcopy(self.g)
            h.down('6')
            at = self.clock
            until = self.tune_until
            for t in range(80):
                h.step()
                at += M.STEP_MS
                if h.bump:
                    if at >= until and [e[:2] for e in h.events] == [('landed', 's')]:
                        self.key('6', True)
                        self.tick(50, t + 1)
                        self.key('6', False)
                        assert self.sound[-1] == f'tone 100 Hz 10 ms at {self.clock} ms'
                        return
                    break
                if h.ev_ten or any(e != ('landed', 's') for e in (x[:2] for x in h.events)):
                    until = at + 620
            self.tick(50)
        raise SystemExit('no step with a bump and a miss')

    def save(self):
        b = bytearray(21)
        b[0], b[1] = ord('K'), 1
        for i in range(3):
            b[2 + 4 * i:6 + 4 * i] = self.best[i].to_bytes(4, 'little')
        b[14:18] = self.games.to_bytes(4, 'little')
        b[20] = self.night
        return b.hex()

    def expect(self):
        return '\n'.join([f'# sound {l}' for l in self.sound]
                         + [f'# expect save {self.save()} tunes {self.tunes} tones {self.tones}'])


def gentle():
    g = Game(5)
    g.out.append('# appscript.py gentle: seed 5, no save')
    g.tick(100)
    g.key('E', True, g.clock + 30)
    g.key('E', False, g.clock + 30)
    g.tick(100)                             # it counts 70 ms of the game
    g.fly(1200)
    for ms in (60, 99, 100, 250):
        g.out.append(f'# ticks of {ms} ms')
        g.fly(150, ms)
    g.out.append('# each move key to its wall, both at once, a tap against a held key')
    for k in ('S1', 'S6', '4', '6'):
        g.key(k, True)
        g.tick(50, 70)
        g.key(k, False)
    g.key('4', True)
    g.key('S6', True)
    g.tick(50, 10)
    g.key('S6', False)
    g.tick(50, 5)
    g.press('6')
    g.tick(50, 3)
    g.key('4', False)
    g.out.append('# +, 0, 8 and GOLD move nothing')
    for k in ('P', '0', '8', 'G'):
        g.key(k, True)
        g.tick(50, 10)
        g.key(k, False)
    g.tick(50, 40)
    g.out.append("# the wall's bump on the step a star is missed: the bump is heard")
    g.bump_on_miss()
    g.tick(50, 20)
    g.out.append('# in and out of the right wall until something caught there plays a tune: no bump is heard in it')
    g.key('6', True)
    g.tick(50, 70)
    g.key('6', False)
    n, more = g.tunes, 4
    while more:
        for k in ('4', '6'):
            g.key(k, True)
            g.tick(50)
            g.key(k, False)
        more -= g.tunes > n
    g.out.append('# stopped 20 ms into a tick by ENTER with 6 held, which is let go in the stop; + goes on')
    g.key('6', True)
    g.tick(50, 3)
    g.press('E', g.clock + 20)
    g.tick(100, 5)
    g.key('6', False)
    g.tick(100, 5)
    g.press('P', g.clock + 40)
    g.tick(50, 10)
    g.out.append('# stopped by the arrow, and 4 goes on and moves')
    g.press('B')
    g.tick(100, 12)
    g.key('4', True)
    g.tick(50, 10)
    g.key('4', False)
    g.out.append('# stopped and gone on inside one tick, then left by ENTER twice; ENTER plays again')
    g.press('B', g.clock + 10)
    g.press('P', g.clock + 25)
    g.tick(50, 20)
    g.press('E')
    g.tick(100, 2)
    g.press('E')
    assert g.state == 'title'
    g.tick(100, 2)
    g.press('B')                            # nothing to leave
    g.press('0')
    g.tick(100, 6)
    g.press('E')
    g.out.append('# a game at night, stopped, left by the arrow, day and night again, and one more')
    g.fly(400)
    g.press('B')
    g.tick(100, 2)
    g.press('B')
    g.tick(100)
    g.press('0')
    g.tick(100)
    g.press('0')
    g.tick(100)
    g.press('E')
    g.fly(100)
    assert g.state == 'play' and g.night
    return g


def middle():
    g = Game(5)
    g.out.append('# appscript.py middle: seed 5, no save')
    g.tick(100)
    g.press('6')
    g.tick(100)
    g.press('E')
    g.tick(50)
    g.fly(3000)
    g.out.append('# hands off to the end')
    while g.state == 'play':
        g.tick(100)
    g.tick(100, 6)
    g.press('E')
    while g.state == 'play':
        g.tick(100)
    g.tick(100, 3)
    assert g.g.mode == 'm' and g.best[1] > 0 and g.best[0] == g.best[2] == 0
    return g


def full():
    g = Game(5)
    g.out.append('# appscript.py full: seed 5, no save')
    g.tick(100)
    for k in ('4', '6', '6', '6', '4', 'S6', 'S1', 'S1', 'S1', '6', '6'):
        g.press(k)
        g.tick(100)
    g.press('E')
    g.tick(50)
    g.fly(3000)                             # the reach lets the autopilot catch nearly all, so it lets go
    g.out.append('# hands off to the end')
    while g.state == 'play':
        g.tick(100)
    g.tick(20, 10)                          # 0.2 s after the end: ENTER refused
    g.press('E')
    g.tick(20, 14)
    g.press('E', g.end_at + 499)            # 0.499 s: refused
    g.tick(20)
    g.press('E', g.end_at + 510)            # 0.51 s, 10 ms into a tick: taken, and its first tick counts 10 ms
    while g.state == 'play':
        g.tick(100)
    g.tick(100, 4)
    g.press('B', g.end_at + 499)
    assert g.state == 'over'
    g.press('B', g.end_at + 500)
    assert g.state == 'title'
    g.tick(100, 3)
    return g


REFUSE_SAVE = ((4321, 55, 99), 7, 1)


def refuse():
    g = Game(9, *REFUSE_SAVE)
    g.out.append('# appscript.py refuse: seed 9, loads the save from appscript.py loadfile')
    g.tick(100)
    for k in ('8', 'P', 'G', 'B'):          # the title takes only the level keys, 0 and ENTER
        g.press(k)
    g.tick(100)
    for _ in range(2):
        g.press('0')
        g.tick(100)
    g.press('S6')
    g.tick(100)
    g.press('E')
    while g.state == 'play':
        g.tick(100)
    g.tick(100, 3)
    assert g.best == list(REFUSE_SAVE[0])
    return g


def midsave():
    g = Game(9)
    g.out.append('# appscript.py midsave: seed 9, full; the script ends with the game running')
    g.tick(100)
    g.press('6')
    g.press('6')
    g.press('E')
    while g.g.score < 12:
        g.fly(20)
    assert g.state == 'play' and g.best[2] == g.g.score
    return g


SCRIPTS = {'gentle': gentle, 'middle': middle, 'full': full, 'refuse': refuse, 'midsave': midsave}


def main():
    if sys.argv[1] == 'loadfile':
        print(Game(9, *REFUSE_SAVE).save())
        return
    if sys.argv[1] == 'nexts':
        print('\n'.join(str(n) for n in SCRIPTS[sys.argv[2]]().nexts))
        return
    g = SCRIPTS[sys.argv[1]]()
    print('\n'.join(g.out))
    print(g.expect())


if __name__ == '__main__':
    main()
