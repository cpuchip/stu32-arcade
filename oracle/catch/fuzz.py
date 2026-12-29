"""Fuzzed trace scripts: fuzz.py SEEDS GAMES prints, for each seed and game, random downs and ups of the four move keys
(both directions at once, taps shorter than a step, a key held long) between ticks of 0-250 ms and runs of steps, in
all three levels, long enough for middle and full games to end. A basket moved at random catches too little to bring
the pace on, so two games of three start part of the way up it (`caught` and the numbers the pace gives there), and the
lives are put back to 2-5 again and again, so that a game lasts long enough to meet every kind; none are put back near
the end, so middle and full games still end. In gentle two asteroids are never less than 30 steps apart, so now and then
the field is cleared and a pair is put on it, the second inside the first's 20 dazed steps or just after."""
import random
import sys

KEYS = ('4', 'S1', '6', 'S6')


def paced(r, mode):
    """a start part of the way up the pace: the numbers docs/catch.md's table gives after `tens` tens"""
    tens = r.randrange(0, 9)
    if mode == 'm':
        fall, gap, most = min(32 + 4 * tens, 48), max(30 - 2 * tens, 18), min(3 + tens, 4)
    elif mode == 'f':
        fall, gap, most = min(32 + 8 * tens, 96), max(30 - 3 * tens, 9), min(3 + tens, 6)
    else:
        fall, gap, most = 32, 30, 3
    return [f'set caught {10 * tens + r.randrange(10)}', f'set fall {fall}', f'set gap {gap}', f'set max {most}']


def main():
    seeds, games = int(sys.argv[1]), int(sys.argv[2])
    r = random.Random(3)
    for seed in range(seeds):
        for game in range(games):
            mode = 'gmf'[game % 3]
            print(f'game {mode} {r.getrandbits(32)} {game}')
            if r.random() < 0.67:
                print('\n'.join(paced(r, mode)))
            held = set()
            turns = r.randrange(400, 1500)
            for turn in range(turns):
                if mode != 'g' and turn < turns - 100 and r.random() < 0.3:
                    print(f'set lives {r.choice((2, 3, 4, 4, 4, 5, 5, 5))}')
                if r.random() < 0.01:       # two things at most: never more on the field than the level's limit
                    x, y = r.randrange(390), r.randrange(1500, 3000)
                    print(f'clear things\nthing r {x} {y}\nthing r {x} {y - 32 * r.randrange(1, 25)}')
                for _ in range(r.choice((0, 0, 0, 1, 1, 2))):
                    k = r.choice(KEYS)
                    if k in held:
                        print(f'up {k}')
                        held.discard(k)
                    else:
                        print(f'down {k}')
                        held.add(k)
                        if r.random() < 0.3:
                            print(f'up {k}')
                            held.discard(k)
                if r.random() < 0.3:
                    print(f'steps {r.randrange(1, 12)}')
                else:
                    print(f'tick {r.choice((0, 1, 17, 49, 50, 51, 60, 99, 100, 101, 250, r.randrange(0, 260)))}')
            print('steps 3000')


if __name__ == '__main__':
    main()
