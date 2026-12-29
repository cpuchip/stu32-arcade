#!/usr/bin/env python3
"""The reach (docs/catch.md, "The reach", "The comet's x" and "The oracle" 5): can every star, moon and heart be caught?

The exact check: for every place the basket can be, the fewest asteroids a perfect player has walked into on the way
there (no way there: OUT), stepped one move at a time (left, stay, right, clamped at the walls) and narrowed at each
star's, moon's and heart's crossing to the places that catch it. One with no place left can't be caught. An asteroid
is counted and no more: the basket moves on as if none could daze it. So the least count left at the end of a game is
the number of asteroids that could not be dodged without losing a star, a moon or a heart. A comet may be let go; it is
checked alone, from the basket's place when it comes.

  reach.py rule GAMES STEPS        the rule on its own, from the doc's numbers: in each level, GAMES games of STEPS
                                   steps with nothing lost (so each reaches its level's limits), the kinds by their
                                   shares (an asteroid or a comet takes a place in the row, and a comet is caught or
                                   not by a coin), each x drawn uniform in its range, at a random end of it, and at the
                                   end farther from the last one; with the reach as written, with r = move * gap, and
                                   with no reach. Prints a table, how many asteroids could not be dodged with the reach
                                   as written, and the comet alone: every x it can take, from every place of the
                                   basket, in every level at every fall the pace gives, at that fall all the way and
                                   with a pace step on the way; the same with its r half as wide again for a control.
                                   Exits 1 unless the reach as written loses none, r = move * gap loses some in full,
                                   no reach loses some in every level (the control: the check must bite), no comet is
                                   out of reach, the comet's control has some that are, and the asteroids' count,
                                   seen with asteroids 60 px wider each side, can be more than 0 in full.
  reach.py model MODE SEED GAME STEPS
                                   the model's own draws: the basket set on the nearest place the check allows after
                                   each step, so the model catches every one that can be; prints 'lost N of M' (stars,
                                   moons and hearts), the comets out of reach from where the basket was, and the
                                   asteroids not to be dodged. The line starts with RED if a comet was out of reach.
  reach.py pilot MODE SEED GAME STEPS
                                   a perfect player as a key script, by the real rules (an asteroid does daze it): it
                                   plans from what is falling, and in this order loses no star, no moon or heart,
                                   walks into no asteroid, lets no comet go. The script holds every key change and
                                   step, so the C replays it alone. It is replayed through the model here first: no
                                   star may have landed. It ends with '# expect caught N', the things caught in that
                                   replay; the line before counts what was not caught and the asteroids.
"""
import random
import sys

import model as M

MOVE = {'g': 6, 'm': 8, 'f': 8}
# the doc's table: lives, fall (start, step, limit), gap (start, step, limit), at once (start, step, limit)
LEVEL = {'g': (0, (32, 0, 32), (30, 0, 30), (3, 0, 3)),
         'm': (5, (32, 4, 48), (30, 2, 18), (3, 1, 4)),
         'f': (3, (32, 8, 96), (30, 3, 9), (3, 1, 6))}
# the doc's shares of 100: moon, comet, asteroid, heart, star
SHARE = {'g': (14, 7, 12, 0, 67), 'm': (14, 7, 14, 5, 60), 'f': (14, 8, 22, 4, 52)}
SPAWN_Y, ROW, BOTTOM = -11 * 16, 202 * 16, 228 * 16
TO_CATCH = 'smh'
OUT = 1 << 40           # a place the basket can't be
WIDE = 60               # px, the control of the asteroids' count

# The places a basket started at 176 can reach, one list index each: in gentle every even px (6 px a move from 176 and
# from both walls), in middle and full every eighth.
STRIDE = {'g': 2, 'm': 8, 'f': 8}


def shifted(row, n):
    """row as the basket's move of n places right and left sees it, clamped: where it can have come from"""
    return [OUT] * n + row[:-n], row[n:] + [OUT] * n


def spread(row, n):
    """one step: stay, move right, move left; a move cut short by a wall ends on it"""
    a, b = shifted(row, n)
    out = list(map(min, row, a, b))
    out[0] = min(row[:n + 1])
    out[-1] = min(row[-n - 1:])
    return out


def hits(x, bx, wide=0):
    return x - wide < bx + 44 and x + 11 + wide > bx + 4


class Places:
    """the fewest asteroids walked into, for every place the basket can be"""

    def __init__(self, mode):
        self.st, self.n = STRIDE[mode], MOVE[mode] // STRIDE[mode]
        self.px = range(0, 353, self.st)
        self.row = [0 if b == 176 else OUT for b in self.px]

    def move(self):
        self.row = spread(self.row, self.n)

    def catch(self, x):
        """narrowed to the places that catch x; False, and nothing changed, when there is none"""
        row = [c if hits(x, b) else OUT for c, b in zip(self.row, self.px)]
        if min(row) >= OUT:
            return False
        self.row = row
        return True

    def asteroid(self, x, wide=0):
        self.row = [c + 1 if c < OUT and hits(x, b, wide) else c for c, b in zip(self.row, self.px)]

    def least(self):
        return min(self.row)

    def nearest(self, bx):
        """the place nearest bx among those with the fewest asteroids"""
        least = min(self.row)
        return min((b for c, b in zip(self.row, self.px) if c == least), key=lambda b: abs(b - bx))


def rule_game(mode, reach, seed, steps, how, wide=0):
    """lost, crossed, asteroids not dodged, asteroids: one game of the rule alone, everything caught that can be"""
    lives, (f0, fs, fl), (g0, gs, gl), (m0, ms, ml) = LEVEL[mode]
    v, rnd = MOVE[mode], random.Random(seed)
    things, fall, gap, most, count, caught, last, came = [], f0, g0, m0, 0, 0, None, 0
    moon, comet, rock, heart, _ = SHARE[mode]
    at, lost, crossed, rocks = Places(mode), 0, 0, 0

    def pick(lo, hi, mid):
        return (rnd.randrange(lo, hi + 1) if how == 'uniform' else rnd.choice((lo, hi)) if how == 'ends'
                else lo if mid - lo >= hi - mid else hi)

    for _ in range(steps):
        at.move()
        before, keep = caught, []
        for kind, x, y in things:
            ny = y + (2 * fall if kind == 'c' else fall)
            if y + 176 < ROW <= ny + 176:
                if kind == 'r':
                    rocks += 1
                    at.asteroid(x, wide)
                elif kind == 'c':
                    if rnd.random() < 0.5:
                        caught += 1
                        continue
                else:
                    crossed += 1
                    if at.catch(x):
                        caught += 1
                        if kind == 'h':
                            lives = min(lives + 1, 5)
                        continue
                    lost += 1
            if ny + 176 < BOTTOM:
                keep.append((kind, x, ny))
        things = keep
        if count > 0:
            count -= 1
        if count == 0 and len(things) < most:
            kind = 's'
            if came >= 5:
                n = rnd.randrange(100)
                kind = ('m' if n < moon else 'c' if n < moon + comet else 'r' if n < moon + comet + rock
                        else 'h' if n < moon + comet + rock + heart and lives < 5 else 's')
            if kind == 'c':
                x = 0           # where it falls doesn't matter here: the comet is checked alone
            elif last is None:
                x = rnd.randrange(390)
            else:
                r = 90 if kind == 'r' else reach(v, gap)
                x = pick(max(0, last - r), min(389, last + r), last)
            things.append((kind, x, SPAWN_Y))
            if kind in TO_CATCH:
                last = x
            came, count = came + 1, gap
        for _ in range(caught // 10 - before // 10):
            fall, gap, most = min(fall + fs, fl), max(gap - gs, gl), min(most + ms, ml)
    return lost, crossed, at.least(), rocks


RULES = {'3/4': lambda v, g: 3 * v * g // 4, 'move*gap': lambda v, g: v * g, 'none': lambda v, g: 1000}


def steps_to_mouth(fall, then=None):
    """the steps a comet takes from where it comes to the mouth's row; `then` the fall from its second step on"""
    n, y = 0, SPAWN_Y
    while y + 176 < ROW:
        y += 2 * (then if then and n else fall)
        n += 1
    return n


def comet_alone(r_of):
    """(places of basket and comet looked at, those out of reach): each level, each fall, each bx, each x"""
    looked = out = 0
    for mode in 'gmf':
        v, (f0, fs, fl) = MOVE[mode], LEVEL[mode][1]
        falls = sorted({min(f0 + fs * k, fl) for k in range(20)})
        for i, fall in enumerate(falls):
            for n in {steps_to_mouth(fall), steps_to_mouth(fall, falls[min(i + 1, len(falls) - 1)])}:
                r = r_of(v, fall)
                for bx in range(0, 353):
                    can = set()
                    for b in {min(max(bx + v * k, 0), 352) for k in range(-n, n + 1)}:
                        can.update(range(b - 6, b + 44))        # x + 11 > b + 4 and x < b + 44
                    xs = range(max(0, bx + 18 - r), min(389, bx + 18 + r) + 1)
                    looked += len(xs)
                    out += sum(x not in can for x in xs)
    return looked, out


def rule(games, steps):
    lost, stuck, rocks = {}, {}, {}
    print(f'{"rule":9} {"draw":8} ' + ' '.join(f'{m:>16}' for m in 'gmf'))
    for name, reach in RULES.items():
        for how in ('uniform', 'ends', 'far'):
            row = []
            for mode in 'gmf':
                got = [rule_game(mode, reach, s, steps, how) for s in range(games)]
                L, C, S, R = (sum(g[i] for g in got) for i in range(4))
                lost[name, how, mode], stuck[name, how, mode], rocks[name, how, mode] = L, S, R
                row.append(f'{L:>7} of {C:<6}')
            print(f'{name:9} {how:8} ' + ' '.join(row))
    print('asteroids that could not be dodged without losing a star, a moon or a heart, with the reach as written:')
    for how in ('uniform', 'ends', 'far'):
        print(f'{"3/4":9} {how:8} ' +
              ' '.join(f"{stuck['3/4', how, m]:>7} of {rocks['3/4', how, m]:<6}" for m in 'gmf'))
    wide = [[sum(n) for n in zip(*(rule_game(m, RULES['3/4'], s, steps, 'ends', WIDE)[2:] for s in range(games)))]
            for m in 'gmf']
    print(f'{"+60 px":9} {"ends":8} ' + ' '.join(f'{n:>7} of {of:<6}' for n, of in wide)
          + ' (the control: asteroids 60 px wider each side)')
    looked, out = comet_alone(lambda v, f: 1212 * v // f)
    _, control = comet_alone(lambda v, f: 1212 * 3 * v // (2 * f))
    print(f'the comet alone: {out} of {looked} out of reach; with its r half as wide again, {control}')
    ok = (all(lost['3/4', h, m] == 0 for h in ('uniform', 'ends', 'far') for m in 'gmf')
          and any(lost['move*gap', h, 'f'] for h in ('uniform', 'ends', 'far'))
          and all(lost['none', 'uniform', m] for m in 'gmf')
          and out == 0 and control > 0 and wide[2][0] > 0)
    print('GREEN: the reach loses no star, moon or heart in any level and no comet is out of reach, and the controls '
          'lose some' if ok else 'RED')
    return 0 if ok else 1


def forward(mode, seed, game, steps):
    """the model's game with every star, moon and heart caught that can be: the counts for the line `model` prints"""
    g, at = M.Catch(mode, seed, game), Places(mode)
    v = MOVE[mode]
    lost = crossed = rocks = comets = far = 0
    flying = []     # the comets above the mouth's row, oldest first: the basket's place when it came, the steps since
    for _ in range(steps):
        at.move()
        for comet in flying:
            comet[1] += 1
        for kind, x, y in g.things:
            if y + 176 < ROW <= y + (2 * g.fall if kind == 'c' else g.fall) + 176:
                if kind == 'r':
                    rocks += 1
                    at.asteroid(x)
                elif kind == 'c':
                    comets += 1
                    bx, n = flying.pop(0)
                    far += not any(hits(x, min(max(bx + v * k, 0), 352)) for k in range(-n, n + 1))
                else:
                    crossed += 1
                    lost += not at.catch(x)
        g.bx = b = at.nearest(g.bx)     # placed, not moved: the model tests the catch where the basket is
        g.held, g.latch_left, g.latch_right = set(), False, False
        g.step()
        g.bx, g.dazed = b, 0            # as if no asteroid could daze it, or break it
        if mode == 'f':
            g.lives += sum(what == 'struck' for what, _, _ in g.events)
        if g.over:
            break
        if g.things and g.things[-1][0] == 'c' and g.things[-1][2] == SPAWN_Y:
            flying.append([b, 0])
    return lost, crossed, far, comets, at.least(), rocks


# ---- the perfect player ----

# what each loss costs in a plan, so that no number of a cheaper one outweighs a dearer
COST = {'s': 10 ** 12, 'm': 10 ** 9, 'h': 10 ** 9, 'r': 10 ** 6, 'c': 10 ** 3}


def crossings(g):
    """[(step from now, [(kind, x)])] for everything falling, its fall paced as if all but the asteroids are caught"""
    fall, caught = g.fall, g.caught
    things = [(k, x, y) for k, x, y in g.things if y + 176 < ROW]
    out, n = [], 0
    while things:
        n += 1
        now, keep = [], []
        for kind, x, y in things:
            ny = y + (2 * fall if kind == 'c' else fall)
            (now if ny + 176 >= ROW else keep).append((kind, x, ny))
        things = keep
        if now:
            out.append((n, [(k, x) for k, x, _ in now]))
            before = caught
            caught += sum(k != 'r' for k, _, _ in now)
            if g.mode != 'g' and caught // 10 > before // 10:
                fall = min(fall + LEVEL[g.mode][1][1], LEVEL[g.mode][1][2])
    return out


def plan(g, px, n):
    """The cheapest way through all that is falling, by the real rules: worked back from the last crossing, for each
    step and each place the cost from there on. An asteroid the basket is under costs its own and whatever crosses the
    mouth's row elsewhere in the 20 steps it stands there. Returns the costs of being at each place after steps
    1, 2, ... from now."""
    events = dict(crossings(g))
    end = max(events, default=0)
    zero = [0] * len(px)
    after = {t: zero for t in range(end, end + M.DAZED + 1)}    # the cost from step t + 1 on, free to move
    still = dict(after)                                         # the same for a basket that never moves
    rows = {}
    for t in range(end, 0, -1):
        row, stay = after[t], still[t]
        if t in events:
            miss = [sum(COST[k] for k, x in events[t] if k != 'r' and not hits(x, b)) for b in px]
            hit = [any(k == 'r' and hits(x, b) for k, x in events[t]) for b in px]
            back = after[min(t + M.DAZED, end)]
            late = still[min(t + M.DAZED, end)]
            row = [m + (COST['r'] + s - l + a if h else r)
                   for m, h, s, l, a, r in zip(miss, hit, stay, late, back, row)]
            stay = [m + s for m, s in zip(miss, stay)]
        rows[t] = row
        moved = [c + 1 for c in row]
        a = moved[n:] + [moved[-1]] * n
        b = [moved[0]] * n + moved[:-n]
        after[t - 1] = list(map(min, row, a, b))
        still[t - 1] = stay
    return rows


def pilot(mode, seed, game, steps):
    g = M.Catch(mode, seed, game)
    st, n = STRIDE[mode], MOVE[mode] // STRIDE[mode]
    px = range(0, 353, st)
    out, held, rows, at, fall = [f'game {mode} {seed} {game}'], None, {}, 0, g.fall
    count = {}
    while g.step_n < steps and not g.over:
        if g.events or g.fall != fall or g.things and g.things[-1][2] == SPAWN_Y:   # what is falling, or how, is new
            rows, at, fall = plan(g, px, n), 0, g.fall
        at += 1
        want = None
        if at in rows and not g.dazed:
            i, row = g.bx // st, rows[at]
            left, right = max(i - n, 0), min(i + n, len(px) - 1)
            # of two ways as cheap, the one that moves now
            best = min((row[left] + (left != i), 0, '4'), (row[right] + (right != i), 0, '6'), (row[i], 1, None),
                       key=lambda w: w[:2])
            want = best[2] if (left if best[2] == '4' else right if best[2] == '6' else i) != i else None
        if want != held:
            if held:
                out.append(f'up {held}')
                g.up(held)
            if want:
                out.append(f'down {want}')
                g.down(want)
            held = want
        out.append('steps 1')
        g.step()
        for what, kind, _ in g.events:
            count[what, kind] = count.get((what, kind), 0) + 1
    # the script by itself, through the model as any script is
    lines = []
    M.run(out, lines.append)
    assert lines[-1] == g.line(), 'the replay is another game'
    assert not g.over and len(lines) == steps, f'the game ended at step {g.step_n} of {steps}'
    assert ('landed', 's') not in count, f"{count['landed', 's']} stars landed: not a perfect game"
    c = {k: count.get(k, 0) for k in ((w, k) for w in ('caught', 'landed', 'struck', 'glanced') for k in 'smhcr')}
    out.append(f"# landed: moons {c['landed', 'm']}, hearts {c['landed', 'h']}, comets {c['landed', 'c']}; asteroids "
               f"dodged {c['landed', 'r']}, not dodged {c['struck', 'r']}, into the dazed basket {c['glanced', 'r']}")
    out.append(f'# expect caught {g.caught}')
    return out


def main():
    cmd = sys.argv[1]
    if cmd == 'rule':
        sys.exit(rule(int(sys.argv[2]), int(sys.argv[3])))
    mode, seed, game, steps = sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
    if cmd == 'model':
        lost, crossed, far, comets, stuck, rocks = forward(mode, seed, game, steps)
        print(f"{'RED: ' if far else ''}lost {lost} of {crossed}; comets out of reach {far} of {comets}; asteroids not "
              f'to be dodged {stuck} of {rocks}')
    elif cmd == 'pilot':
        print('\n'.join(pilot(mode, seed, game, steps)))


if __name__ == '__main__':
    main()
