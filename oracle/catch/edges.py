"""CATCH's rules at their edges (docs/catch.md, "The oracle" 3), worked out by hand from the doc; the runner is
oracle/kids_edges.py. Most cases start from G: a gentle game with the gap counter far off (1000), so nothing comes
unless the case wants it. In 1/16 px a thing crosses the mouth's row when y + 176 goes from under 3,232 to 3,232 or
more, so a star at 3,024 crosses on a gentle step (fall 32) and one at 3,023 doesn't, and a comet (64) at 2,992 and
2,991; it is on the ground at y 3,472, so a star at 3,440 lands on a gentle step; the basket is at 176.

Where a case needs a draw at the end of its range, the seed is searched for with the doc's draws, written out again
here (nothing of the model is used), and what that draw must give is stated by hand."""
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import kids_edges  # noqa: E402

G = ['game g 1 0', 'set count 1000']
F = ['game f 1 0', 'set count 1000']
M = ['game m 1 0', 'set count 1000']
ANY_X = r'([0-9]|[1-9][0-9]|[1-3][0-9][0-9])'
B64 = (1 << 64) - 1


def mix(z):
    """SplitMix64's finalizer, as docs/salvo.md "The draws" names it"""
    z = (z + 0x9E3779B97F4A7C15) & B64
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & B64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & B64
    return z ^ (z >> 31)


def seed_where(want):
    """the first seed whose game 0 has its first two draws (whole, before the %) as wanted"""
    for seed in range(1, 1 << 20):
        a = mix(seed ^ mix(0))
        a = mix(a)
        if want(a, mix(a)):
            return seed
    raise SystemExit('no seed')


def comes(mode, sets, want):
    """a script where one thing comes on step 1, from the first seed whose draws are as wanted"""
    return [f'game {mode} {seed_where(want)} 0', 'set count 1'] + [f'set {s}' for s in sets.split(', ')] + ['steps 1']


def share(mode, n, kind, sets='came 5, last 200'):
    """the kind's draw gives n: the kind that must come, just above the field"""
    names = {'s': 'a star', 'm': 'a moon', 'c': 'a comet', 'r': 'an asteroid', 'h': 'a heart'}
    level = {'g': 'gentle', 'm': 'middle', 'f': 'full'}[mode]
    lives = f' ({sets.split("lives ")[1]} lives)' if 'lives' in sets else ''
    return (f'the shares: {n} in {level}{lives} is {names[kind]}', comes(mode, sets, lambda a, b: a % 100 == n), 1,
            {1: {'things': re.compile(kind + ANY_X + ',-176'), 'came': '5'}})


def drawn(name, mode, sets, kinds, n, at, thing, last):
    """a thing after the first five: its kind's draw in kinds, its x's draw(n) giving at; the thing and `last`"""
    return (name, comes(mode, sets, lambda a, b: a % 100 in kinds and b % n == at), 1,
            {1: {'things': thing + ',-176', 'last': last}})


def star(name, mode, sets, n, at, x, **more):
    """one of the first five (no draw for the kind): its x's draw(n) giving at; the star's x"""
    return (name, comes(mode, sets, lambda a, b: a % n == at), 1, {1: {'things': f's{x},-176', 'last': str(x), **more}})


MOONS, STARS, HEARTS = range(0, 14), range(48, 100), range(44, 48)      # MOONS in every level, the others in full
COMETS = range(14, 21)                                                  # in every level
ROCKS = range(22, 33)                                                   # in every level

CASES = [
    # ---- the mouth's row, each kind ----
    ('a star touching the rim is a catch, 1 point', G + ['thing s 200 3024', 'steps 1'], 1,
     {1: {'score': '1', 'caught': '1', 'things': '-'}}),
    ('one short of the rim is not yet', G + ['thing s 200 3023', 'steps 1'], 1,
     {1: {'score': '0', 'caught': '0', 'things': 's200,3055'}}),
    ('its last step above the row', G + ['thing s 200 3055', 'steps 1'], 1, {1: {'score': '1', 'things': '-'}}),
    ('on the row already is never a catch', G + ['thing s 200 3056', 'steps 1'], 1,
     {1: {'score': '0', 'things': 's200,3088'}}),
    ('a moon touching the rim, 3 points', G + ['thing m 200 3024', 'steps 1'], 1,
     {1: {'score': '3', 'caught': '1', 'things': '-'}}),
    ('a moon one short of it', G + ['thing m 200 3023', 'steps 1'], 1, {1: {'score': '0', 'things': 'm200,3055'}}),
    ('a comet touching the rim falls twice as far, 10 points', G + ['thing c 200 2992', 'steps 1'], 1,
     {1: {'score': '10', 'caught': '1', 'things': '-'}}),
    ('a comet one short of it', G + ['thing c 200 2991', 'steps 1'], 1, {1: {'score': '0', 'things': 'c200,3055'}}),
    ('a comet on the row already', G + ['thing c 200 3056', 'steps 1'], 1, {1: {'score': '0', 'things': 'c200,3120'}}),
    ('a heart touching the rim, no points', M + ['set lives 4', 'thing h 200 3024', 'steps 1'], 1,
     {1: {'score': '0', 'caught': '1', 'lives': '5', 'things': '-'}}),
    ('a heart one short of it', M + ['set lives 4', 'thing h 200 3023', 'steps 1'], 1,
     {1: {'caught': '0', 'lives': '4', 'things': 'h200,3055'}}),
    ('an asteroid touching the rim, nothing counted', G + ['thing r 200 3024', 'steps 1'], 1,
     {1: {'score': '0', 'caught': '0', 'dazed': '20', 'things': '-'}}),
    ('an asteroid one short of it', G + ['thing r 200 3023', 'steps 1'], 1, {1: {'dazed': '0', 'things': 'r200,3055'}}),
    ('a deep catch: the rim crossed by a whole fall', F + ['set fall 96', 'thing s 200 3040', 'steps 1'], 1,
     {1: {'score': '1', 'things': '-'}}),
    ("full's fastest comet: 12 px a step, exactly at the rim", F + ['set fall 96', 'thing c 200 2864', 'steps 1'], 1,
     {1: {'score': '10', 'things': '-'}}),
    ("full's fastest comet: from just above the row to 12 px past it", F + ['set fall 96', 'thing c 200 3055',
                                                                         'steps 1'], 1,
     {1: {'score': '10', 'things': '-'}}),
    ("full's fastest comet: one short", F + ['set fall 96', 'thing c 200 2863', 'steps 1'], 1,
     {1: {'score': '0', 'things': 'c200,3055'}}),

    # ---- the mouth's ends ----
    ('the mouth at its left end: 170 in, 169 out', G + ['thing s 169 3024', 'thing s 170 3024', 'steps 1'], 1,
     {1: {'score': '1', 'things': 's169,3056'}}),
    ('the mouth at its right end: 219 in, 220 out', G + ['thing s 219 3024', 'thing s 220 3024', 'steps 1'], 1,
     {1: {'score': '1', 'things': 's220,3056'}}),
    ('an asteroid brushing the left end: 169 misses', G + ['thing r 169 3024', 'steps 1'], 1,
     {1: {'dazed': '0', 'things': 'r169,3056'}}),
    ('an asteroid on the left end: 170 hits', G + ['thing r 170 3024', 'steps 1'], 1,
     {1: {'dazed': '20', 'things': '-'}}),
    ('an asteroid on the right end: 219 hits', G + ['thing r 219 3024', 'steps 1'], 1,
     {1: {'dazed': '20', 'things': '-'}}),
    ('an asteroid brushing the right end: 220 misses', G + ['thing r 220 3024', 'steps 1'], 1,
     {1: {'dazed': '0', 'things': 'r220,3056'}}),
    ("a comet at the mouth's ends", G + ['thing c 169 2992', 'thing c 170 2992', 'thing c 219 2992', 'thing c 220 2992',
                                       'steps 1'], 1,
     {1: {'score': '20', 'caught': '2', 'things': 'c169,3056;c220,3056'}}),
    ('a star at x 0 into a basket at the left wall', G + ['set bx 0', 'thing s 0 3024', 'steps 1'], 1,
     {1: {'score': '1'}}),
    ('a star at x 389 into a basket at the right wall', G + ['set bx 352', 'thing s 389 3024', 'steps 1'], 1,
     {1: {'score': '1'}}),
    ('the test is where the move left the basket', G + ['thing s 170 3024', 'thing s 220 3024', 'down 6', 'steps 1'],
     1, {1: {'bx': '182', 'score': '1', 'things': 's170,3056'}}),

    # ---- the basket and its keys ----
    ('the left wall: clamped, a bump, then none while pressed', G + ['set bx 4', 'down 4', 'steps 2'], 2,
     {1: {'bx': '0', 'bump': '1'}, 2: {'bx': '0', 'bump': '0'}}),
    ('onto the wall exactly is a bump', G + ['set bx 6', 'down S1', 'steps 1'], 1, {1: {'bx': '0', 'bump': '1'}}),
    ('the right wall', G + ['set bx 350', 'down 6', 'steps 1'], 1, {1: {'bx': '352', 'bump': '1'}}),
    ('full moves 8', F + ['down S6', 'steps 1'], 1, {1: {'bx': '184', 'bump': '0'}}),
    ('middle moves 8', M + ['down 6', 'steps 1'], 1, {1: {'bx': '184'}}),
    ('a tap shorter than a step moves once', G + ['down 4', 'up 4', 'steps 2'], 2,
     {1: {'bx': '170'}, 2: {'bx': '170'}}),
    ('both directions cancel', G + ['down 4', 'down 6', 'steps 1'], 1, {1: {'bx': '176'}}),
    ('a tap of 6 against a held SOFT1 cancels that step', G + ['down S1', 'steps 1', 'down 6', 'up 6', 'steps 2'], 3,
     {1: {'bx': '170'}, 2: {'bx': '170'}, 3: {'bx': '164'}}),

    # ---- the gap and the limit ----
    ('the first star on step 1, not falling yet', ['game g 1 0', 'steps 1'], 1,
     {1: {'count': '30', 'came': '1', 'last': re.compile(ANY_X), 'things': re.compile('s' + ANY_X + ',-176')}}),
    ('the counter at 1: a star, and the gap again', F + ['set count 1', 'steps 2'], 2,
     {1: {'count': '30', 'things': re.compile('s' + ANY_X + ',-176')},
      2: {'count': '29', 'things': re.compile('s' + ANY_X + ',-144')}}),
    ('the counter at 2: nothing yet', F + ['set count 2', 'steps 1'], 1,
     {1: {'count': '1', 'came': '0', 'things': '-'}}),
    ('no room: the counter waits at 0', G + ['set max 1', 'set count 1', 'thing s 10 0', 'steps 2'], 2,
     {1: {'count': '0', 'things': 's10,32'}, 2: {'count': '0', 'things': 's10,64'}}),
    ('six falling in full: no seventh', F + ['set max 6', 'set count 1'] + ['thing r 10 0'] * 6 + ['steps 1'], 1,
     {1: {'count': '0', 'came': '0', 'things': ';'.join(['r10,32'] * 6)}}),
    ('five falling in full: a sixth', F + ['set max 6', 'set count 1'] + ['thing r 10 0'] * 5 + ['steps 1'], 1,
     {1: {'count': '30', 'came': '1', 'things': re.compile('r10,32;' * 5 + 's' + ANY_X + ',-176')}}),
    ('a catch makes room on its own step', G + ['set max 1', 'set count 1', 'thing s 200 3024', 'steps 1'], 1,
     {1: {'count': '30', 'score': '1', 'things': re.compile('s' + ANY_X + ',-176')}}),
    ('an asteroid in the basket makes room too', G + ['set max 1', 'set count 0', 'thing r 200 3024', 'steps 1'], 1,
     {1: {'count': '30', 'dazed': '20', 'things': re.compile('s' + ANY_X + ',-176')}}),

    # ---- the ground ----
    ('a star at 3,439 stays, at 3,440 is on the ground', G + ['thing s 10 3439', 'thing s 30 3440', 'steps 1'], 1,
     {1: {'things': 's10,3471'}}),
    ('a comet at 3,407 stays, at 3,408 is on the ground', G + ['thing c 10 3407', 'thing c 30 3408', 'steps 1'], 1,
     {1: {'things': 'c10,3471'}}),
    ('a gentle star on the ground costs nothing', G + ['thing s 10 3440', 'steps 1'], 1,
     {1: {'things': '-', 'lives': '0', 'over': '0'}}),
    ('a middle star on the ground costs one of five', M + ['thing s 10 3440', 'steps 1'], 1,
     {1: {'lives': '4', 'over': '0'}}),
    ('a full star on the ground costs one of three', F + ['thing s 10 3440', 'steps 1'], 1,
     {1: {'lives': '2', 'over': '0'}}),
    ('a moon, a comet, an asteroid and a heart on the ground cost nothing', F + [
        'thing m 10 3440', 'thing c 10 3408', 'thing r 10 3440', 'thing h 10 3440', 'steps 1'], 1,
     {1: {'things': '-', 'lives': '3', 'score': '0', 'caught': '0', 'dazed': '0', 'over': '0'}}),
    ('two stars on the ground on one step with one life left', F + ['set lives 1', 'thing s 10 3440', 'thing s 20 3440',
                                                                  'thing m 30 0', 'steps 1'], 1,
     {1: {'lives': '0', 'over': '1', 'things': '-'}}),
    ('the end: nothing later is tested, nothing comes', F + ['set lives 1', 'set count 1', 'thing s 10 3440',
                                                             'thing s 200 3024', 'steps 1'], 1,
     {1: {'lives': '0', 'over': '1', 'score': '0', 'caught': '0', 'count': '1', 'came': '0', 'things': '-'}}),
    ('the end: no pace for a tenth thing caught before it', F + ['set lives 1', 'set caught 9', 'thing s 200 3024',
                                                               'thing s 10 3440', 'steps 1'], 1,
     {1: {'lives': '0', 'over': '1', 'caught': '10', 'fall': '32', 'gap': '30', 'max': '3'}}),
    ('the game over line, and nothing after', F + ['set lives 1', 'thing s 10 3440', 'steps 3', 'tick 100'], 1,
     {1: {'over': '1'}}),

    # ---- the pace ----
    ('the 10th thing caught: the pace', F + ['set caught 9', 'thing s 200 3024', 'steps 1'], 1,
     {1: {'caught': '10', 'fall': '40', 'gap': '27', 'max': '4'}}),
    ('two catches across one ten: the pace once', F + ['set caught 18', 'thing s 200 3024', 'thing s 210 3024',
                                                     'steps 1'], 1,
     {1: {'caught': '20', 'fall': '40', 'gap': '27', 'max': '4'}}),
    ('two catches past a ten without landing on it: the pace once', F + ['set caught 19', 'thing s 200 3024',
                                                                         'thing s 210 3024', 'steps 1'], 1,
     {1: {'caught': '21', 'fall': '40', 'gap': '27', 'max': '4'}}),
    ('a comet as the tenth thing: the pace', F + ['set caught 9', 'thing c 200 2992', 'steps 1'], 1,
     {1: {'score': '10', 'caught': '10', 'fall': '40', 'gap': '27', 'max': '4'}}),
    ('a comet past ten points but not ten things: no pace', F + ['set caught 5', 'set score 5', 'thing c 200 2992',
                                                               'steps 1'], 1,
     {1: {'score': '15', 'caught': '6', 'fall': '32', 'gap': '30', 'max': '3'}}),
    ('a moon and a heart count to ten', F + ['set caught 8', 'thing m 200 3024', 'thing h 200 3024', 'steps 1'], 1,
     {1: {'score': '3', 'caught': '10', 'lives': '4', 'fall': '40', 'gap': '27', 'max': '4'}}),
    ('an asteroid does not', F + ['set caught 9', 'thing r 200 3024', 'steps 1'], 1,
     {1: {'caught': '9', 'fall': '32', 'gap': '30', 'max': '3'}}),
    ("full's limits", F + ['set caught 79', 'set fall 88', 'set gap 12', 'set max 5', 'thing s 200 2984', 'steps 1'],
     1, {1: {'caught': '80', 'fall': '96', 'gap': '9', 'max': '6'}}),
    ('past the limits nothing moves', F + ['set caught 89', 'set fall 96', 'set gap 9', 'set max 6',
                                         'thing s 200 2960', 'steps 1'], 1,
     {1: {'caught': '90', 'fall': '96', 'gap': '9', 'max': '6'}}),
    ('gentle has no pace', G + ['set caught 9', 'thing s 200 3024', 'steps 1'], 1,
     {1: {'caught': '10', 'fall': '32', 'gap': '30', 'max': '3'}}),
    ("middle's 10th thing: a smaller pace", M + ['set caught 9', 'thing s 200 3024', 'steps 1'], 1,
     {1: {'caught': '10', 'fall': '36', 'gap': '28', 'max': '4'}}),
    ("middle's limits", M + ['set caught 59', 'set fall 44', 'set gap 20', 'set max 4', 'thing s 200 3024', 'steps 1'],
     1, {1: {'caught': '60', 'fall': '48', 'gap': '18', 'max': '4'}}),
    ("past middle's limits nothing moves", M + ['set caught 69', 'set fall 48', 'set gap 18', 'set max 4',
                                               'thing s 200 3024', 'steps 1'], 1,
     {1: {'caught': '70', 'fall': '48', 'gap': '18', 'max': '4'}}),
    ('a new fall is from the next step on, a comet twice it', F + ['set caught 9', 'thing s 200 3024', 'thing m 10 0',
                                                                 'thing c 20 0', 'steps 2'], 2,
     {1: {'fall': '40', 'things': 'm10,32;c20,64'}, 2: {'things': 'm10,72;c20,144'}}),

    # ---- the asteroid and the dazed basket ----
    ("gentle's asteroid: dazed for 20 steps, nothing lost", G + ['thing r 200 3024', 'down 6', 'steps 22'], 22,
     {1: {'bx': '182', 'dazed': '20', 'lives': '0', 'over': '0', 'things': '-'}, 2: {'bx': '182', 'dazed': '19'},
      20: {'bx': '182', 'dazed': '1'}, 21: {'bx': '182', 'dazed': '0'}, 22: {'bx': '188', 'dazed': '0'}}),
    ("middle's asteroid: dazed for 20 steps, no life lost", M + ['thing r 200 3024', 'down 4', 'steps 22'], 22,
     {1: {'bx': '168', 'dazed': '20', 'lives': '5'}, 2: {'bx': '168', 'dazed': '19'}, 21: {'bx': '168', 'dazed': '0'},
      22: {'bx': '160', 'dazed': '0', 'lives': '5'}}),
    ("full's asteroid: a life, and dazed for 20 steps", F + ['thing r 200 3024', 'down 6', 'steps 22'], 22,
     {1: {'bx': '184', 'dazed': '20', 'lives': '2', 'over': '0'}, 21: {'bx': '184', 'dazed': '0', 'lives': '2'},
      22: {'bx': '192', 'dazed': '0', 'lives': '2'}}),
    ("middle's last life is safe from an asteroid", M + ['set lives 1', 'thing r 200 3024', 'steps 1'], 1,
     {1: {'lives': '1', 'dazed': '20', 'over': '0'}}),
    ('the last life by an asteroid', F + ['set lives 1', 'set count 1', 'thing r 200 3024', 'thing s 200 3024',
                                         'thing s 10 0', 'steps 2'], 1,
     {1: {'lives': '0', 'over': '1', 'things': '-', 'score': '0', 'count': '1', 'came': '0'}}),
    ('a dazed basket still catches', M + ['set dazed 5', 'set lives 4', 'thing s 200 3024', 'thing m 200 3024',
                                         'thing c 200 2992', 'thing h 200 3024', 'steps 1'], 1,
     {1: {'dazed': '4', 'score': '14', 'caught': '4', 'lives': '5', 'things': '-'}}),
    ('a star on the ground on the 20th dazed step costs nothing', F + ['thing r 200 3024', 'thing s 10 2800',
                                                                    'steps 21'], 21,
     {1: {'lives': '2'}, 20: {'things': 's10,3440'}, 21: {'lives': '2', 'dazed': '0', 'things': '-'}}),
    ('a star on the ground on the step after costs a life', F + ['thing r 200 3024', 'thing s 10 2768', 'steps 22'],
     22, {21: {'lives': '2', 'dazed': '0', 'things': 's10,3440'}, 22: {'lives': '1', 'things': '-'}}),
    ('the same in middle: inside, then after', M + ['thing r 200 3024', 'thing s 10 2800', 'thing s 10 2768',
                                                   'steps 22'], 22,
     {21: {'lives': '5', 'things': 's10,3440'}, 22: {'lives': '4', 'things': '-'}}),
    ('a second asteroid on the 20th dazed step does nothing', F + ['thing r 200 3024', 'thing r 200 2384', 'steps 22'],
     22, {20: {'things': 'r200,3024'}, 21: {'lives': '2', 'dazed': '0', 'things': '-'}, 22: {'dazed': '0'}}),
    ('a second asteroid does not start the count again', G + ['thing r 200 3024', 'thing r 200 2992', 'steps 2'], 2,
     {1: {'dazed': '20', 'things': 'r200,3024'}, 2: {'dazed': '19', 'things': '-'}}),
    ('an asteroid on the step after hits again', F + ['thing r 200 3024', 'thing r 200 2352', 'steps 22'], 22,
     {21: {'lives': '2', 'dazed': '0', 'things': 'r200,3024'}, 22: {'lives': '1', 'dazed': '20', 'things': '-'}}),
    ('two asteroids on one step cost one life', F + ['thing r 200 3024', 'thing r 210 3024', 'steps 1'], 1,
     {1: {'lives': '2', 'dazed': '20', 'things': '-'}}),
    ('a star on the ground later in the step an asteroid hit', F + ['thing r 200 3024', 'thing s 10 3440', 'steps 1'],
     1, {1: {'lives': '2', 'dazed': '20', 'things': '-'}}),
    ('a star on the ground earlier in that step costs its life', F + ['thing s 10 3440', 'thing r 200 3024', 'steps 1'],
     1, {1: {'lives': '1', 'dazed': '20', 'things': '-'}}),
    ('a tap on a dazed step is gone with it', G + ['set dazed 1', 'down 4', 'up 4', 'steps 2'], 2,
     {1: {'bx': '176', 'dazed': '0'}, 2: {'bx': '176'}}),
    ('a key held through the last dazed step moves on the next', G + ['set dazed 1', 'down 4', 'steps 2'], 2,
     {1: {'bx': '176', 'dazed': '0'}, 2: {'bx': '170'}}),
    ('a dazed basket next to a wall gives no bump', G + ['set bx 4', 'set dazed 1', 'down 4', 'steps 2'], 2,
     {1: {'bx': '4', 'bump': '0'}, 2: {'bx': '0', 'bump': '1'}}),

    # ---- the heart ----
    ('a heart at five lives: still five, still a thing caught', M + ['thing h 200 3024', 'steps 1'], 1,
     {1: {'lives': '5', 'score': '0', 'caught': '1', 'things': '-'}}),
    ("gentle's lives stay 0 even with a heart put there", G + ['thing h 200 3024', 'steps 1'], 1,
     {1: {'lives': '0', 'caught': '1', 'score': '0'}}),
    ("full's lives go past its three", F + ['thing h 200 3024', 'steps 1'], 1, {1: {'lives': '4', 'caught': '1'}}),
    ('a heart before a star on the ground, on one life', F + ['set lives 1', 'thing h 200 3024', 'thing s 10 3440',
                                                             'steps 1'], 1, {1: {'lives': '1', 'over': '0'}}),
    ('a heart after it is too late', F + ['set lives 1', 'thing s 10 3440', 'thing h 200 3024', 'steps 1'], 1,
     {1: {'lives': '0', 'over': '1', 'caught': '0'}}),

    # ---- the kind: the shares' ends, the first five ----
    share('g', 0, 'm'), share('g', 13, 'm'), share('g', 14, 'c'), share('g', 20, 'c'), share('g', 21, 'r'),
    share('g', 32, 'r'), share('g', 33, 's'), share('g', 99, 's'),
    share('m', 13, 'm', 'came 5, last 200, lives 4'), share('m', 14, 'c', 'came 5, last 200, lives 4'),
    share('m', 20, 'c', 'came 5, last 200, lives 4'), share('m', 21, 'r', 'came 5, last 200, lives 4'),
    share('m', 34, 'r', 'came 5, last 200, lives 4'), share('m', 35, 'h', 'came 5, last 200, lives 4'),
    share('m', 39, 'h', 'came 5, last 200, lives 4'), share('m', 40, 's', 'came 5, last 200, lives 4'),
    share('m', 34, 'r', 'came 5, last 200, lives 5'), share('m', 35, 's', 'came 5, last 200, lives 5'),
    share('m', 39, 's', 'came 5, last 200, lives 5'),
    share('f', 13, 'm'), share('f', 14, 'c'), share('f', 21, 'c'), share('f', 22, 'r'), share('f', 43, 'r'),
    share('f', 44, 'h'), share('f', 47, 'h'), share('f', 48, 's'), share('f', 99, 's'),
    share('f', 44, 's', 'came 5, last 200, lives 5'), share('f', 47, 'h', 'came 5, last 200, lives 4'),
    # the fifth thing: 0 of 100 would be a moon, but no draw is made for it, so the star's x is the first draw
    ('the fifth thing is a star, and no draw is made for its kind',
     comes('g', 'came 4, last 200', lambda a, b: a % 100 == 0 and a % 271 == 7), 1,
     {1: {'things': 's72,-176', 'came': '5', 'last': '72'}}),
    ('the sixth has its draw: a moon, and its x is the second draw',
     comes('g', 'came 5, last 200', lambda a, b: a % 100 == 0 and b % 271 == 7), 1,
     {1: {'things': 'm72,-176', 'came': '5', 'last': '72'}}),

    # ---- the reach, at its very ends (r 135 in gentle, so 271 places inside the field) ----
    star("a game's first star can fall at 0", 'g', 'last -1', 390, 0, 0, came='1'),
    star("a game's first star can fall at 389", 'f', 'last -1', 390, 389, 389, came='1'),
    star('the reach from 200 in gentle: 65 at the left', 'g', 'last 200', 271, 0, 65),
    star('the reach from 200 in gentle: 335 at the right', 'g', 'last 200', 271, 270, 335),
    star('the reach at the right wall: from 389 down to 254', 'g', 'last 389', 136, 0, 254),
    star('the reach at the right wall: from 389 up to 389', 'g', 'last 389', 136, 135, 389),
    star('the reach at the left wall: from 0 down to 0', 'g', 'last 0', 136, 0, 0),
    star('the reach at the left wall: from 0 up to 135', 'g', 'last 0', 136, 135, 135),
    star('a pixel past the reach of the left wall: from 136 down to 1', 'g', 'last 136', 271, 0, 1),
    star('a pixel short of the right wall: from 253 up to 388', 'g', 'last 253', 271, 270, 388),
    star("middle's reach at the start: 180 from 200", 'm', 'last 200', 361, 360, 380),
    star("middle's reach at its limit: 108 from 200", 'm', 'last 200, gap 18', 217, 216, 308),
    star("full's reach at its limit: 54 from 200", 'f', 'last 200, gap 9', 109, 0, 146),
    star("full's reach at its limit, the other end", 'f', 'last 200, gap 9', 109, 108, 254),
    star("the reach's integer division: gap 27 in gentle is 121", 'g', 'last 200, gap 27', 243, 242, 321),
    drawn("a moon's x is by the reach, and it sets last", 'f', 'came 5, last 200, gap 9', MOONS, 109, 108,
          'm254', '254'),
    drawn("a heart's x is by the reach, and it sets last", 'f', 'came 5, last 200, gap 9', HEARTS, 109, 0,
          'h146', '146'),
    drawn("a later star's x too", 'f', 'came 5, last 200, gap 9', STARS, 109, 108, 's254', '254'),
    ("the reach is by the gap before this step's pace", [
        f'game f {seed_where(lambda a, b: a % 361 == 360)} 0', 'set count 1', 'set last 200', 'set caught 9',
        'thing s 200 3024', 'steps 1'], 1, {1: {'things': 's380,-176', 'gap': '27', 'count': '30'}}),
    ('the reach after a star that was missed: from its x', [
        f'game g {seed_where(lambda a, b: a % 186 == 185)} 0', 'set count 2', 'set last 50', 'thing s 300 3440',
        'steps 2'], 2, {1: {'last': '50', 'things': '-'}, 2: {'things': 's185,-176', 'last': '185'}}),
    ('a caught star leaves last', G + ['set last 7', 'thing s 200 3024', 'steps 1'], 1,
     {1: {'last': '7', 'score': '1'}}),

    # ---- the asteroid's x: 90 around last, which it leaves ----
    drawn('an asteroid 90 left of last', 'g', 'came 5, last 200', ROCKS, 181, 0, 'r110', '200'),
    drawn('an asteroid 90 right of last', 'f', 'came 5, last 200, gap 9', ROCKS, 181, 180, 'r290', '200'),
    drawn('an asteroid at the left wall', 'm', 'came 5, last 0', ROCKS, 91, 0, 'r0', '0'),
    drawn('an asteroid at the right wall', 'g', 'came 5, last 389', ROCKS, 91, 90, 'r389', '389'),

    # ---- the comet's x: around bx + 18, by the fall; last stays ----
    drawn('a comet from the left wall in gentle: 227 from 18', 'g', 'came 5, last 7, bx 0', COMETS, 246, 245,
          'c245', '7'),
    drawn('a comet from the left wall: 0 at the least', 'g', 'came 5, last 7, bx 0', COMETS, 246, 0, 'c0', '7'),
    drawn('a comet from the right wall in gentle: 143 at the least', 'g', 'came 5, last 7, bx 352', COMETS, 247, 0,
          'c143', '7'),
    drawn('a comet from the right wall: 389 at the most', 'g', 'came 5, last 7, bx 352', COMETS, 247, 246, 'c389', '7'),
    drawn("a comet at middle's start: 303 from 18", 'm', 'came 5, last 7, bx 0', COMETS, 322, 321, 'c321', '7'),
    drawn("a comet at middle's limit: 202 from 18", 'm', 'came 5, last 7, bx 0, fall 48', COMETS, 221, 220,
          'c220', '7'),
    drawn("a comet at full's limit: 101 left of 194", 'f', 'came 5, last 7, fall 96', COMETS, 203, 0, 'c93', '7'),
    drawn("a comet at full's limit: 101 right of 194", 'f', 'came 5, last 7, fall 96', COMETS, 203, 202, 'c295', '7'),
    ("the comet is around where this step's move left the basket", [
        f'game f {seed_where(lambda a, b: a % 100 in COMETS and b % 203 == 202)} 0', 'set count 1', 'set came 5',
        'set last 7', 'set fall 96', 'down 6', 'steps 1'], 1, {1: {'bx': '184', 'things': 'c303,-176', 'last': '7'}}),
    ("the comet's range is by the fall before this step's pace", [
        f'game f {seed_where(lambda a, b: a % 100 in COMETS and b % 322 == 321)} 0', 'set count 1', 'set came 5',
        'set last 7', 'set bx 0', 'set caught 9', 'thing s 10 3024', 'steps 1'], 1,
     {1: {'fall': '40', 'things': 'c321,-176'}}),
]

if __name__ == '__main__':
    kids_edges.main(CASES)
