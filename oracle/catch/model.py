#!/usr/bin/env python3
"""CATCH reference model, written from docs/catch.md alone (the new sky, 2026-12-29; plus SALVO's clock, latch and
draw conventions from docs/salvo.md and oracle/salvo/TRACE.md, and the trace format of TRACE.md). Not derived from
the C.

Usage: python3 oracle/catch/model.py [SCRIPT]   (stdin when no script is named)

Units: bx and a thing's x in px; a thing's y in 1/16 px (the state line prints it so); fall in 1/16 px a step.
A thing is [kind, x, y], its kind s (star), m (moon), c (comet), r (asteroid) or h (heart).
The choices this model makes where the doc is silent are marked CHOICE below.

For a caller after each step(): events, a list of (what, kind, x) in the order the things were tested, what one of
'caught', 'landed' (on the ground), 'struck' (an asteroid hit a basket that was not dazed) and 'glanced' (an asteroid
into a dazed basket); ev_lost, the lives lost in the step; ev_ten, 1 when the things caught passed a multiple of 10
in it.
"""
import sys

M64 = (1 << 64) - 1

STEP_MS = 50
TICK_CAP = 100

FIELD_H = 228          # px, the field's height under the 12 px top line
MOUTH_ROW = 202        # px, the basket's top row
BASKET_MAX = 352       # 400 - 48
BX_START = 176
STAR_W = 11            # every kind's box is 11 x 11, the asteroid's too
STAR_SPAWN_Y = -11 * 16
STAR_X_DRAW = 390      # the first star of a game: x = draw(390), so x is 0-389
STAR_X_MAX = 389       # the reach clamps to 0-389 (hi = min(389, last + r))

KINDS = ('s', 'm', 'c', 'r', 'h')
REACHED = ('s', 'm', 'h')      # drawn within the reach of last, and set it
POINTS = {'s': 1, 'm': 3, 'c': 10, 'h': 0}
FIRST_STARS = 5        # a game's first five things are stars, with no draw for their kind
LIVES_MAX = 5
DAZED = 20             # steps
COMET_R = 1212         # the comet's r = 1212 * move / fall
ASTEROID_R = 90        # px each side of last
# the shares of 100 in the order they are read; the rest are stars
SHARES = {
    'g': (('m', 14), ('c', 7), ('r', 12), ('h', 0)),
    'm': (('m', 14), ('c', 7), ('r', 14), ('h', 5)),
    'f': (('m', 14), ('c', 8), ('r', 22), ('h', 4)),
}

# the table in docs/catch.md "The kind": (start, each 10 caught, limit) for the levels that pace; gentle never paces
FALL_START = 32
GAP_START = 30
MAX_START = 3
PACE = {
    'm': {'fall': (32, 4, 48), 'gap': (30, -2, 18), 'max': (3, 1, 4)},
    'f': {'fall': (32, 8, 96), 'gap': (30, -3, 9), 'max': (3, 1, 6)},
}
LIVES = {'g': 0, 'm': 5, 'f': 3}
MOVE = {'g': 6, 'm': 8, 'f': 8}

LEFT_KEYS = ('4', 'S1')
RIGHT_KEYS = ('6', 'S6')
ALL_KEYS = ('4', 'S1', '6', 'S6', 'E', 'P')


def mix64(z):
    z = (z + 0x9E3779B97F4A7C15) & M64
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return z ^ (z >> 31)


class Catch:
    def __init__(self, mode, seed, game):
        if mode not in ('g', 'm', 'f'):
            raise ValueError('mode must be g, m or f: %r' % mode)
        self.mode = mode
        self.x = mix64((seed ^ mix64(game & M64)) & M64)
        self.step_n = 0
        self.acc = 0
        self.bx = BX_START
        self.score = 0
        self.caught = 0            # things caught (not asteroids): the pace goes by it (fine print 16)
        self.lives = LIVES[mode]
        self.fall = FALL_START
        self.gap = GAP_START
        self.max = MAX_START
        # the gap counter starts at 0, so the first thing comes on the game's first step (fine print 2)
        self.count = 0
        # the reach's last: the x of the last star, moon or heart that came, -1 while unset (fine print 11, TRACE.md)
        self.last = -1
        self.came = 0              # the things that came, stopping at 5 (fine print 14)
        self.dazed = 0             # the dazed steps still to run (fine print 12)
        self.bump = 0
        self.over = 0
        self.things = []           # [kind, x px, y 1/16 px], oldest first
        self.events, self.ev_lost, self.ev_ten = [], 0, 0
        self.held = set()
        self.latch_left = False
        self.latch_right = False

    def draw(self, n):
        if n <= 0:
            # only reachable through a `set` that makes no sense (a negative gap, last out of range)
            raise ValueError('draw of %d' % n)
        self.x = mix64(self.x)
        return self.x % n

    # keys
    def down(self, k):
        self.held.add(k)
        if k in LEFT_KEYS:
            self.latch_left = True
        elif k in RIGHT_KEYS:
            self.latch_right = True

    def up(self, k):
        self.held.discard(k)       # the latch stays until the next step

    # the clock
    def tick(self, ms, out):
        if self.over:
            return
        self.acc += min(max(ms, 0), TICK_CAP)
        while self.acc >= STEP_MS and not self.over:
            self.acc -= STEP_MS
            self.step()
            out(self.line())

    def steps(self, n, out):
        for _ in range(n):
            if self.over:
                return
            self.step()
            out(self.line())

    # one step
    def step(self):
        self.step_n += 1
        self.bump = 0
        self.events, self.ev_lost, self.ev_ten = [], 0, 0

        # 0. the dazed count: a step that finds it above 0 is a dazed step, the one that takes it to 0 too
        dazed = self.dazed > 0
        if dazed:
            self.dazed -= 1

        # 1. the basket moves, unless dazed; the latches are cleared either way
        left = self.latch_left or any(k in self.held for k in LEFT_KEYS)
        right = self.latch_right or any(k in self.held for k in RIGHT_KEYS)
        self.latch_left = self.latch_right = False
        d = 0
        if dazed:
            pass
        elif left and not right:
            d = -MOVE[self.mode]
        elif right and not left:
            d = MOVE[self.mode]
        if d:
            old = self.bx
            nb = min(max(old + d, 0), BASKET_MAX)
            self.bx = nb
            # the bump: the move ended at a wall it was not already at (arrival, once)
            if nb != old and nb in (0, BASKET_MAX):
                self.bump = 1

        # 2. the things fall, oldest first, each tested: the mouth's row, then the ground
        caught_before = self.caught
        keep = []
        for kind, x, y in self.things:
            ny = y + (2 * self.fall if kind == 'c' else self.fall)
            lost = False
            if y + STAR_W * 16 < MOUTH_ROW * 16 <= ny + STAR_W * 16 and x < self.bx + 44 and x + STAR_W > self.bx + 4:
                if kind != 'r':
                    self.events.append(('caught', kind, x))
                    self.score += POINTS[kind]
                    self.caught += 1
                    # CHOICE: a heart put into gentle by a script leaves its lives at 0 (fine print 10)
                    if kind == 'h' and self.mode != 'g' and self.lives < LIVES_MAX:
                        self.lives += 1
                elif dazed:
                    self.events.append(('glanced', kind, x))
                else:
                    # dazed from here on: what comes later in this step is tested so (fine print 12)
                    self.events.append(('struck', kind, x))
                    self.dazed = DAZED
                    dazed = True
                    # CHOICE: on the last life the count is left at 20 on the game's last line (the doc sets it on
                    # every hit and names no exception at the end)
                    lost = self.mode == 'f'
            elif ny + STAR_W * 16 >= FIELD_H * 16:
                self.events.append(('landed', kind, x))
                lost = kind == 's' and self.mode != 'g' and not dazed
            else:
                keep.append([kind, x, ny])
            if lost:
                self.lives -= 1
                self.ev_lost += 1
                if self.lives <= 0:
                    # everything falling is gone and the game is over; nothing else in this step runs
                    self.things = []
                    self.over = 1
                    break
        # CHOICE: ev_ten tells of a ten passed before the end on the step that ends the game too (no pace then)
        tens = self.caught // 10 - caught_before // 10
        self.ev_ten = 1 if tens else 0
        if self.over:
            return
        self.things = keep

        # 3. the gap counter counts down (never below 0); at 0 a thing comes if there is room
        if self.count > 0:
            self.count -= 1
        if self.count <= 0 and len(self.things) < self.max:
            kind = self.new_kind()
            x = self.new_x(kind)
            self.things.append([kind, x, STAR_SPAWN_Y])
            if kind in REACHED:
                self.last = x
            self.came = min(self.came + 1, FIRST_STARS)
            self.count = self.gap

        # 4. the pace (middle and full): once for each multiple of 10 the things caught reached in this step, each
        # number to its own limit
        if self.mode in PACE:
            pace = PACE[self.mode]
            for _ in range(tens):
                self.fall = self.paced(self.fall, pace['fall'])
                self.gap = self.paced(self.gap, pace['gap'])
                self.max = self.paced(self.max, pace['max'])

    @staticmethod
    def paced(v, rule):
        _, d, lim = rule
        return min(v + d, lim) if d > 0 else max(v + d, lim)

    def new_kind(self):
        """The kind (docs/catch.md "The kind"): no draw for the first five, then one draw(100) read against the
        shares. A heart drawn at five lives is a star."""
        if self.came < FIRST_STARS:
            return 's'
        n = self.draw(100)
        for kind, share in SHARES[self.mode]:
            if n < share:
                return 's' if kind == 'h' and self.lives >= LIVES_MAX else kind
            n -= share
        return 's'

    def new_x(self, kind):
        """One draw for a thing's x: within r of a centre, clamped to 0-389. A star's, a moon's and a heart's by the
        reach (r = 3 * move * gap / 4 around last), an asteroid's 90 around last, a comet's 1212 * move / fall around
        the basket's middle. The gap, the fall and bx are this step's before its pace (step 3 runs before step 4)."""
        if kind == 'c':
            return self.around(self.bx + 18, COMET_R * MOVE[self.mode] // self.fall)
        if self.last < 0:
            # a game's first star. CHOICE: any kind but a comet drawn with last unset (only a script's `set` gets
            # there; fine print 11 puts it outside the rules) falls anywhere too
            return self.draw(STAR_X_DRAW)
        return self.around(self.last, ASTEROID_R if kind == 'r' else 3 * MOVE[self.mode] * self.gap // 4)

    def around(self, mid, r):
        lo = max(0, mid - r)
        hi = min(STAR_X_MAX, mid + r)
        return lo + self.draw(hi - lo + 1)

    def line(self):
        things = ';'.join('%s%d,%d' % (k, x, y) for k, x, y in self.things) or '-'
        return ('S step=%d acc=%d bx=%d score=%d caught=%d lives=%d fall=%d gap=%d max=%d count=%d last=%d came=%d '
                'dazed=%d bump=%d over=%d things=%s'
                % (self.step_n, self.acc, self.bx, self.score, self.caught, self.lives, self.fall, self.gap, self.max,
                   self.count, self.last, self.came, self.dazed, self.bump, self.over, things))


SETTABLE = ('bx', 'score', 'caught', 'lives', 'fall', 'gap', 'max', 'count', 'last', 'came', 'dazed', 'acc')


def run(lines, out):
    g = None
    for n, raw in enumerate(lines, 1):
        s = raw.strip()
        if not s or s.startswith('#'):
            continue
        w = s.split()
        cmd = w[0]
        try:
            if cmd == 'game':
                g = Catch(w[1], int(w[2], 0), int(w[3], 0))
                continue
            if g is None:
                raise ValueError('no game yet')
            if cmd in ('down', 'up'):
                if w[1] not in ALL_KEYS:
                    raise ValueError('unknown key %r' % w[1])
                (g.down if cmd == 'down' else g.up)(w[1])
            elif cmd == 'tick':
                g.tick(int(w[1]), out)
            elif cmd == 'steps':
                g.steps(int(w[1]), out)
            elif cmd == 'draw?':
                out('draw %d' % g.draw(1000))
            elif cmd == 'set':
                if w[1] not in SETTABLE:
                    raise ValueError('cannot set %r' % w[1])
                v = int(w[2])
                # CHOICE: last takes -1 (unset: the next star is draw(390)) or an x 0-389; anything else is
                # a script error rather than a draw the doc never defines
                if w[1] == 'last' and not -1 <= v <= STAR_X_MAX:
                    raise ValueError('last must be -1 or 0-%d' % STAR_X_MAX)
                setattr(g, w[1], v)
            elif cmd == 'thing':
                if w[1] not in KINDS:
                    raise ValueError('unknown kind %r' % w[1])
                g.things.append([w[1], int(w[2]), int(w[3])])     # last and came are not changed (TRACE.md)
            elif cmd == 'clear' and w[1:] == ['things']:
                g.things = []                              # CHOICE: last and came are not changed either
            else:
                raise ValueError('unknown command')
        except (ValueError, IndexError) as e:
            sys.stderr.write('line %d: %s: %s\n' % (n, s, e))
            sys.exit(2)


def main():
    if len(sys.argv) > 1:
        with open(sys.argv[1]) as f:
            lines = f.read().splitlines()
    else:
        lines = sys.stdin.read().splitlines()
    buf = []
    run(lines, buf.append)
    sys.stdout.write('\n'.join(buf) + ('\n' if buf else ''))


if __name__ == '__main__':
    main()
