#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Judges what a game's screens say (oracle/look_check.sh), from the calls oracle/look/look.h wrote down.

  look.py scores          the scores to try, for 3720, MOLES and CATCH
  look.py GAME FILE       exit 1 and one line a miss (at most 12)

What each screen must say is written here by hand from docs/, never read from the game. On every screen, no text, key cap,
star or small picture may leave the 400 x 240 screen or touch another."""
import functools
import sys

W, H = 400, 240
CASES = list(range(0, 1101)) + [9999, 99999, 4294967295]

# docs/land.md, "The screen": the ship at contact -> the headline, and the line under it
LAND = {
    'v24-h14': ('H14 V24', None), 'h-14': ('H-14 V6', None),
    'v25': ('H0 V25', 'TOO FAST DOWN', 'V25, LANDS UNDER 25   -200 FUEL'),
    'h15': ('H15 V6', 'TOO FAST SIDEWAYS', 'H15, LANDS UNDER 15   -200 FUEL'),
    'h-15': ('H-15 V6', 'TOO FAST SIDEWAYS', 'H15, LANDS UNDER 15   -200 FUEL'),
    'h-17': ('H-17 V6', 'TOO FAST SIDEWAYS', 'H17, LANDS UNDER 15   -200 FUEL'),
    'v-25': ('H0 V-25', 'TOO FAST UP', 'V25, LANDS UNDER 25   -200 FUEL'),
    'v-44': ('H0 V-44', 'TOO FAST UP', 'V44, LANDS UNDER 25   -200 FUEL'),
    'one-turn': ('H0 V6', None), 'one-turn-left': ('H0 V6', None),
    'tilted': ('H0 V6', 'NOT UPRIGHT', '-200 FUEL'), 'tilted-left': ('H0 V6', 'NOT UPRIGHT', '-200 FUEL'),
    'off': ('H0 V6', 'OFF THE PAD', '-200 FUEL'),
    # several hold: down, sideways, not upright, off the pad, in that order
    'all-four': ('H-17 V44', 'TOO FAST DOWN', 'V44, LANDS UNDER 25   -200 FUEL'),
    'sideways-tilted-off': ('H-17 V6', 'TOO FAST SIDEWAYS', 'H17, LANDS UNDER 15   -200 FUEL'),
    'tilted-off': ('H0 V6', 'NOT UPRIGHT', '-200 FUEL'),
    'fuel-201': ('H0 V6', 'NOT UPRIGHT', '-200 FUEL'),
    'fuel-200': ('H0 V44', 'TOO FAST DOWN', 'V44, LANDS UNDER 25   NO FUEL LEFT'),
    'widest': ('H0 V200', 'TOO FAST DOWN', 'V200, LANDS UNDER 25   NO FUEL LEFT'),
}
ARROW = '\x1b'         # the arrow key's sign in a text (games/kids/pause.h)
# the lines of each title that say how to leave
ENDS = {'aim': ['ENTER PLAYS   C ENDS'], 'land': [f'ENTER PLAYS  {ARROW} PAUSES  C ENDS'], 'snake': [f'ENTER PLAYS  {ARROW} PAUSES  C ENDS'],
        'salvo': [f'ENTER PLAYS  {ARROW} PAUSES  C ENDS'], 'mines': ['ENTER PLAYS  0 SETTINGS  C ENDS', f'{ARROW} IN A GAME PAUSES IT']}
# docs/pause.md: what a stopped game says, in every game the same, and where
BOX = [('T', 110, 124, 2, f'{ARROW} ENDS THE GAME'), ('T', 134, 148, 1, 'ANY OTHER KEY PLAYS ON')]
CATCH_BOX = [('T', 92, 124, 2, f'{ARROW} OR ENTER ENDS IT'), BOX[1]]  # ENTER ends it there too
NIGHT = {'land': 362, 'catch': 336, 'rocks': 336}      # the 0 key's x on the title, with a moon or a sun 13 px after it
MINES_BOARDS = 3
# 3720, MOLES, CATCH: the title's (centre, row, px, the number's scale) a level, px a life, lives a level, the end's rows and
# the star that marks the best there, and the last score in marks on the title and at the end, worked out by hand
KIDS = {
    'moles': dict(last=(197, 271), title=[(74, 160, 116, 1), (200, 160, 116, 1), (326, 160, 116, 1)], life=12, lives=(0, 5, 3), over=(88, 112), w=140, mark=(120, 112)),
    'catch': dict(last=(197, 271), title=[(74, 162, 116, 1), (200, 162, 116, 1), (326, 162, 116, 1)], life=16, lives=(0, 5, 3), over=(92, 112), w=140, mark=(120, 112)),
    'rocks': dict(last=(294, 322), title=[(111, 152, 146, 2), (289, 152, 146, 2)], life=12, lives=(0, 3), over=(84, 110), w=160, digits=(1,)),
}


def tally_width(n):   # docs/3720.md: a star 25 (9 px), a group of five (12 px), a stroke (2 px)
    return n // 25 * 9 + n % 25 // 5 * 12 + n % 5 * 2


@functools.lru_cache
def last_marks(w, stars=30):
    """the last score in marks: from the first whose marks don't fit in w px, or take more stars than 30, it is the number"""
    n = 0
    while tally_width(n + 1) <= w and (n + 1) // 25 <= stars:
        n += 1
    return n


def screens(path):
    out = []
    for line in open(path, encoding='latin-1'):
        kind, _, rest = line.rstrip('\n').partition(' ')
        if kind == 'SHOW':
            out.append((rest, []))
        elif kind == 'T':
            x, y, s, text = rest.split(' ', 3)
            out[-1][1].append(('T', int(x), int(y), int(s), text))
        else:
            item = (kind, *map(int, rest.split()))
            if kind == 'F':   # a panel: what it covers is gone
                x, y, w, h = item[1:]
                out[-1][1][:] = [i for i in out[-1][1] if not covered(i, x, y, w, h)]
            else:
                out[-1][1].append(item)
    return out


def box(i):
    if i[0] == 'T':
        return i[1], i[2], len(i[4]) * 6 * i[3] - i[3], 7 * i[3]
    if i[0] == 'S':
        return i[1], i[2], 7, 7
    if i[0] == 'L':
        return min(i[1], i[3]), min(i[2], i[4]), abs(i[1] - i[3]) + 1, abs(i[2] - i[4]) + 1
    return i[1:]


def covered(i, x, y, w, h):
    a, b, c, d = box(i)
    return a >= x and b >= y and a + c <= x + w and b + d <= y + h


def caps(items):      # {legend: (x, y)} of the key caps: a frame 13 px high with its legend 4 and 3 px in
    frames = {(i[1], i[2]) for i in items if i[0] == 'B' and i[4] == 13}
    return {i[4]: (i[1] - 4, i[2] - 3) for i in items if i[0] == 'T' and (i[1] - 4, i[2] - 3) in frames}


def fits(items):
    caplike = set(caps(items).values())
    at = []
    for i in items:
        if i[0] == 'T' and (i[1] - 4, i[2] - 3) in caplike:
            continue
        if i[0] == 'B' and (i[1], i[2]) in caplike and i[4] == 13:
            at.append(((i[1], i[2], i[3], 14), 'a key cap'))      # with its shadow
        elif i[0] == 'T' and i[4].strip():
            at.append((box(i), i[4]))
        elif i[0] == 'S' or (i[0] == 'I' and i[4] <= 14):
            at.append((box(i), 'a picture'))
    for n, ((x, y, w, h), s) in enumerate(at):
        if x < 0 or y < 0 or x + w > W or y + h > H:
            yield f'{s!r} leaves the screen'
        for (a, b, c, d), r in at[:n]:
            if x < a + c and a < x + w and y < b + d and b < y + h:
                yield f'{s!r} touches {r!r}'


def said(items, x0, x1, y):
    """the score drawn at row y between x0 and x1: (value, 'tally' or the number's scale, left, right)"""
    strokes = groups = stars = 0
    ends = []
    for i in items:
        a, b, c, d = box(i)
        if a < x0 or a + c > x1:
            continue
        if i[0] == 'T' and i[2] == y and i[4].isdigit():
            return int(i[4]), i[3], a, a + c
        if i[0] == 'S' and i[2] == y:
            stars += 1
        elif i[0] == 'L' and i[1] == i[3] and i[2] == y and i[4] == y + 7:
            strokes += 1
        elif i[0] == 'L' and i[2] == y + 6 and i[4] == y + 1 and i[3] == i[1] + 8:
            groups += 1
        else:
            continue
        ends.append((a, a + c))
    v = 25 * stars + 5 * groups + strokes - 4 * groups
    return v, 'tally', min((e[0] for e in ends), default=0), max((e[1] for e in ends), default=0)


def score(items, v, x0, w, y, scale, digits, centre=None, past=0):
    """past: how far beyond its place to look, so what runs out of it is seen (a title's neighbour starts 10 px on)"""
    if centre is not None:
        x0 = centre - w // 2
    lo, hi = max(0, x0 - past), min(W, x0 + w + past)
    got = said(items, lo, hi, y)
    form = scale if digits or v > last_marks(w) else 'tally'
    if v == 0 and got[0] == 0:
        return
    if got[:2] != (v, form):
        yield f'row {y}: {got[0]} as {got[1]}, want {v} as {form}'
    elif got[2] < x0 - 1 or got[3] > x0 + w + 1:
        yield f'row {y}: {v} drawn over {got[2]} to {got[3]}, its place is {x0} to {x0 + w}'
    elif centre is not None and abs(got[2] + got[3] - 2 * centre) > 5:
        yield f'row {y}: {v} is off its centre {centre}'


def judge(game, name, items):
    texts = [i[4] for i in items if i[0] == 'T']
    yield from fits(items)
    words = name.split()
    if words[0] == 'title':
        for t in ENDS.get(game, ()):
            if t not in texts:
                yield f'no {t!r}'
        if game in NIGHT:
            z = caps(items).get('0')
            if not z or z[0] != NIGHT[game] or not any(i[0] == 'I' and i[3:] == (11, 11) and 13 < i[1] - z[0] < 20 for i in items):
                yield 'no 0 key with a moon or a sun beside it'
    if name == 'stopped':
        if [i for i in items if i[0] == 'T' and 80 <= i[1] < 320 and 70 <= i[2] < 166] != (CATCH_BOX if game == 'catch' else BOX) or ('B', 80, 70, 240, 96) not in items:
            yield 'no box of a stopped game'
        return
    if words[0] == 'title' and game in KIDS:
        c = caps(items).get('C')
        if not c or not any(i[0] == 'T' and i[4] == 'ENDS' and i[2] == c[1] + 3 and 13 < i[1] - c[0] < 24 for i in items):
            yield 'no C key with ENDS beside it'
        c = [i for i in items if i[0] == 'T' and i[4] == 'PAUSE']
        if len(c) != 1 or not any(i[0] == 'B' and i[4] == 13 and i[2] == c[0][2] - 3 and 13 < c[0][1] - i[1] < 24 for i in items):
            yield 'no arrow key with PAUSE beside it'
    if words[0] == 'title' and game == 'moles':
        k = caps(items)
        rows = [[k.get(d) for d in r] for r in ('789', '456', '123')]      # as the calculator has them
        if any(p is None for r in rows for p in r) or 'HIT' not in texts:
            yield 'the keys 1 to 9 and HIT are not all there'
        elif any(len({p[1] for p in r}) > 1 or not r[0][0] < r[1][0] < r[2][0] for r in rows) \
                or any(len({r[c][0] for r in rows}) > 1 for c in range(3)) or not rows[0][0][1] < rows[1][0][1] < rows[2][0][1]:
            yield 'the keys 1 to 9 are not laid out as on the calculator'
    if game == 'land' and name not in ('title', 'stopped'):
        top, *why = LAND[name]
        if top not in texts:
            yield f'the top line is not {top!r}'
        if why == [None]:
            if 'LANDED' not in texts or 'CRASHED' in texts:
                yield 'it did not land'
        else:
            end = [i for i in items if i[0] == 'T' and i[2] >= 80 and i[2] < 139 and 80 <= i[1] < 320]
            if [i[4] for i in end] != ['CRASHED', *why]:
                yield f'it says {[i[4] for i in end]}, want {["CRASHED", *why]}'
            panel = [i for i in items if i[0] == 'B']
            if any(box(i)[1] + box(i)[3] > panel[0][2] + panel[0][4] - 2 for i in end):
                yield 'a line runs out of its panel'
    if game == 'mines' and len(words) == 3:
        s = min(int(words[2]), 99999)
        want = {'title': [f'BEST {s}'], 'play': [f'TIME {s}', f'BEST {s}'], 'won': [f'TIME {s}', f'BEST {s}'],
                'newbest': [f'TIME {s}', 'NEW BEST']}[words[0]]
        for t in want:
            if t not in texts:
                yield f'no {t!r}'
    if game in KIDS and len(words) == 3:
        k, v, digits = KIDS[game], int(words[2]), KIDS[game].get('digits', ())
        if words[0] == 'title':
            for level, (x, y, w, scale) in enumerate(k['title']):
                yield from score(items, v, 0, w, y, scale, level in digits, centre=x, past=5)
        else:
            level = int(words[1])
            w = W - 12 - k['life'] * k['lives'][level]
            if words[0] == 'play':
                yield from score(items, v, W - 4 - w, w, 2, 1, level in digits, past=4)
            else:
                items = [i for i in items if i != ('S', *k.get('mark', ()))]
                for y in k['over']:
                    yield from score(items, v, 0, k['w'], y, 2, level in digits, centre=200, past=60)


def expected(game):
    if game == 'land':
        return ['title', 'stopped', *LAND]
    if game == 'mines':
        return ['title', 'stopped'] + [f'{s} {b} {v}' for v in (999, 1000, 1709, 99999, 100000) for b in range(MINES_BOARDS)
                            for s in ('title', 'play', 'won', 'newbest')]
    if game in KIDS:
        levels = range(len(KIDS[game]['title']))
        return ['title', 'stopped'] + [n for v in CASES for n in [f'title - {v}'] + [f'{s} {l} {v}' for l in levels for s in ('play', 'over')]]
    return ['title', 'stopped']


def main():
    if sys.argv[1] == 'scores':
        print(*CASES)
        return 0
    game, shown = sys.argv[1], screens(sys.argv[2])
    misses = [f'{name}: {m}' for name, items in shown for m in judge(game, name, items)]
    if game in KIDS and KIDS[game]['last'] != (last_marks(KIDS[game]['title'][0][2]), last_marks(KIDS[game]['w'])):
        misses.insert(0, 'the last score in marks is not the one worked out by hand')
    if [n for n, _ in shown] != expected(game):
        misses.insert(0, 'the screens shown are not the list expected')
    if misses:
        print('\n'.join(misses[:12]) + (f'\n... {len(misses)} misses' if len(misses) > 12 else ''))
        return 1
    edges = ''
    if game in KIDS:
        edges = '; marks to %d on the title and to %d at the end, the number from there on' % KIDS[game]['last']
    print(f'{len(shown)} screens{edges}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
