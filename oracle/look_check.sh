#!/bin/bash
# SPDX-License-Identifier: MIT
# What the games' screens say (Michael's page of 2026-12-25, A451, letters A, B, C and E; D and BABAL's part of A and E are
# oracle/app_check.sh's). Each game's own app file is built into a small harness (oracle/look/*.c) that sets a state and
# draws it; oracle/look/look.py judges what was drawn against what the docs say, written there by hand:
#   A every title says how to leave: C ENDS, in the size of ENTER PLAYS (a C key and ENDS in 3720, MOLES and CATCH);
#     since 2026-12-29 the arrow too, the box of a stopped game in every one, and LAND's, 3720's and CATCH's night key;
#   B MOLES' title shows the keys 1 to 9 as they lie on the calculator;
#   C LAND says why it crashed: the ship set down by the app's own step at V 24 and H 14 (lands), V 25 and H 15 (crashes),
#     with negative speeds, each reason, and several at once in their order;
#   E 3720, MOLES and CATCH show the whole score, marks as long as they all fit and the number from there on: every score from 0 to 1,100
#     and three long ones, on the title, in play and at the end, on every level; MINES at 999, 1,000, 1,709, 99,999 and
#     100,000 seconds on each board, on the title, in play and at both ends.
# On every screen shown nothing may leave the screen or touch another text, key or picture.
# Then planted faults, the old behaviour first for each letter, each of which must go red.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$ROOT/build/lookcheck
FW=$ROOT/build/firmware/firmware
K=$ROOT/oracle/look
GAMES="aim snake salvo land mines moles catch rocks"
make -s -C "$ROOT" build/firmware/.pin || exit 1
rm -rf "$B" && mkdir -p "$B"
ok=1
red() { echo "RED: $*"; ok=0; }
WRAP=$(printf -- '-Wl,--wrap=%s ' draw_text draw_line draw_frame_rect draw_fill draw_blit)
SCORES=$(python3 "$K/look.py" scores)

dir_of() { [ "$1" = rocks ] && echo 3720 || echo "$1"; }
look() { # look GAME GAMES_DIR OUT: build the game from GAMES_DIR and judge it; 0 good, 1 the judge's red, 2 no build or a crash
    local d=$2/$(dir_of "$1") src args=() defs=()
    case $1 in
    land | mines) src=$K/$1.c ;;
    aim) src=$K/title.c defs=(-DSTOP=5) ;;
    snake | salvo) src=$K/title.c defs=(-DSTOP=22) ;;
    *) src=$K/kids.c args=($SCORES) defs=("-DLEVELS=3" "-DLEVEL(l)=(c.level=(uint8_t)(l))") ;;
    esac
    [ "$1" = rocks ] && defs=("-DLEVELS=2" "-DLEVEL(l)=(c.full=(l)!=0)")
    # shellcheck disable=SC2086
    cc -std=c11 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -I"$d" -I"$2/kids" -I"$FW" -I"$K" \
        "-DAPP_FILE=\"$1_app.c\"" "-DAPP=$1_app" "-DCTX=$1_ctx" "${defs[@]}" -o "$3" "$src" "$d/$1_logic.c" "$FW/draw.c" "$FW/font5x7.c" \
        $WRAP 2> "$3.cc" || return 2
    "$3" "${args[@]}" > "$3.txt" 2> "$3.err" || return 2
    python3 "$K/look.py" "$1" "$3.txt" > "$3.out" || return 1
}
for g in $GAMES; do
    if look "$g" "$ROOT/games" "$B/$g"; then echo "  $g: $(cat "$B/$g.out")"
    else red "$g"; head -5 "$B/$g.cc"; cat "$B/$g.err" "$B/$g.out" 2> /dev/null | head -14; fi
done

np=0
plant() { # plant LETTER GAME FILE PERL WHAT: in the background, twelve at a time; what it says goes to its own file
    np=$((np + 1))
    plant_ "$(printf %03d $np)" "$@" > "$B/plant-out-$(printf %03d $np)" 2>&1 &
    [ $((np % 12)) = 0 ] && wait
}
plant_() {
    local n=$1 p=$B/plant-$1
    shift
    mkdir -p "$p" && cp -r "$ROOT/games/$(dir_of "$2")" "$ROOT/games/kids" "$p/"
    perl -0pi -e "$4" "$p/$3"
    cmp -s "$p/$3" "$ROOT/games/$3" && { red "plant $1 $5: the substitution matched nothing"; return; }
    look "$2" "$p" "$B/p$n"
    case $? in
    1) echo "  plant $1 $2: $5: red ($(head -1 "$B/p$n.out"))" ;;
    0) red "plant $1 $2: $5 passes" ;;
    *) red "plant $1 $2: $5 did not build or run"; head -3 "$B/p$n.cc" "$B/p$n.err" ;;
    esac
    rm -f "${B:?}/p$n.txt"
}
plant A aim aim/aim_app.c 's/ENTER PLAYS   C ENDS/ENTER PLAYS/' "the old title, no way out on it"
for g in snake land salvo; do
    plant A $g $g/${g}_app.c 's/ PAUSES  C ENDS/ PAUSES/' "no C ENDS on the title"
    plant A $g $g/${g}_app.c 's/" PAUSE_ARROW " PAUSES  C ENDS/ C ENDS/' "no arrow on the title"
done
plant A mines mines/mines_app.c 's/        pause_centred\(f, 183, 1, PAUSE_ARROW " IN A GAME PAUSES IT"\);\n//' "no arrow on the title"
plant A mines mines/mines_app.c 's/ENTER PLAYS  0 SETTINGS  C ENDS/ENTER PLAYS   0 SETTINGS/' "the old title, no way out on it"
for g in moles catch rocks; do
    plant A $g $(dir_of $g)/${g}_app.c 's/    kids_c_ends\(f, 36, 206\);\n//' "the old title, no way out on it"
    plant A $g $(dir_of $g)/${g}_app.c 's/    pause_key\(f, 90, 206\);\n//' "no arrow on the title"
done
plant A mines mines/mines_app.c 's/ENTER PLAYS  0 SETTINGS  C ENDS/ENTER PLAYS   0 SETTINGS   C ENDS/' "a title line wider than the screen"

for g in aim snake salvo land mines moles catch rocks; do
    plant A $g kids/pause.h 's/ANY OTHER KEY PLAYS ON/ANY KEY PLAYS ON/' "other words in the box of a stopped game"
done
for g in land catch rocks; do
    plant A $g $(dir_of $g)/${g}_app.c 's/    night_key\(f, \d+, 10, c->night\);\n//' "no night key on the title"
done

M=moles/moles_app.c
plant B moles $M 's/    for \(int i = 0; i < 9; i\+\+\)  .*?\n.*?\n//; s/    draw_text\(f, 350, 194, 1, "HIT", 1\);\n//' "the old title, no keys on it"
plant B moles $M 's/"7", "8", "9", "4", "5", "6", "1", "2", "3"/"1", "2", "3", "4", "5", "6", "7", "8", "9"/' "the keys as a telephone has them"
plant B moles $M 's/i < 9; i\+\+\)  /i < 8; i++)  /' "3 left out"

L=land/land_app.c
plant C land $L 's/            draw_why\(f, &c->s\);/            (void)draw_why;\n            centred(f, 106, 1, c->s.fuel > 0 ? "-200 FUEL" : "NO FUEL LEFT");/' "the old end, CRASHED and the fuel"
plant C land $L 's/number\(e, abs\(s->vx\) \* 50/number(e, s->vx * 50/' "H with its sign"
plant C land $L 's/number\(e, abs\(s->vy\) \* 50/number(e, s->vy * 50/' "V with its sign"
plant C land $L 's/ \|\| s->vy < -LAND_VY\) \{/) {/' "too fast up not told"
plant C land $L 's/ \|\| s->vx < -LAND_VX\) \{/) {/' "too fast to the left not told"
plant C land $L 's/s->vy > 0 \? "TOO FAST DOWN" : "TOO FAST UP"/"TOO FAST DOWN"/' "up called down"
plant C land $L 's/if \(s->vy > LAND_VY/if (s->a == 0 \&\& (s->vy > LAND_VY/; s/s->vy < -LAND_VY\) \{/s->vy < -LAND_VY)) {/; s/else if \(s->vx > LAND_VX \|\| s->vx < -LAND_VX\)/else if (s->a == 0 \&\& (s->vx > LAND_VX || s->vx < -LAND_VX))/' "not upright told before the speeds"
plant C land $L 's/if \(s->vy > LAND_VY/if (s->vx <= LAND_VX \&\& s->vx >= -LAND_VX \&\& (s->vy > LAND_VY/; s/s->vy < -LAND_VY\) \{/s->vy < -LAND_VY)) {/' "sideways told before down"
plant C land $L 's/if \(land_tilt\(s\) > LAND_TILT\)/if (land_tilt(s) <= LAND_TILT)/' "not upright and off the pad changed about"
plant C land $L 's/s->vy > LAND_VY \|\|/s->vy > LAND_VY + 1 ||/' "V 25 not told at the limit"
plant C land $L 's/s->vx > LAND_VX \|\|/s->vx > LAND_VX + 1 ||/' "H 15 not told at the limit"
plant C land $L 's/c->points > 0 \? 50 : 69/50/' "the old, lower panel"

# the old title: the stars that fit; the old top line and end: the tally whatever its width, 30 stars at most
for g in moles catch; do
    f=$g/${g}_app.c
    plant E $g $f 's/kids_score\(f, x \+ 60 - kids_score_width\(c->best\[m\], 116, 1\) \/ 2, (\d+), c->best\[m\], 116, 1\);/{\n            uint32_t n = c->best[m], rest = n % 25, fit = (uint32_t)(116 - kids_tally_width(rest)) \/ KIDS_STAR_PITCH;\n            n = n \/ 25 > fit ? fit * 25 + rest : n;\n            kids_tally(f, x + 60 - kids_tally_width(n) \/ 2, $1, n);\n        }/' "the old title, the stars that fit"
    plant E $g $f 's/kids_score\(f, 200 - kids_score_width\(best, 140, 2\) \/ 2, 112, best, 140, 2\);/kids_tally(f, 200 - kids_tally_width(best) \/ 2, 112, best);/' "the old end, a best's tally of any width"
    plant E $g $f 's/kids_score\(f, 200 - kids_score_width\(c->g.score, 140, 2\) \/ 2, (\d+), c->g.score, 140, 2\);/kids_tally(f, 200 - kids_tally_width(c->g.score) \/ 2, $1, c->g.score);/' "the old end, a score's tally of any width"
done
plant E moles $M 's/    kids_score\(f, LS027_W - 4 - kids_score_width\(g->score, w, 1\), 2, g->score, w, 1\);/    (void)w;\n    kids_tally(f, LS027_W - 4 - kids_tally_width(g->score), 2, g->score);/' "the old top line, 30 stars at most"
plant E rocks 3720/rocks_app.c 's/    kids_score\(f, LS027_W - 4 - kids_score_width\(g->score, w, 1\), 2, g->score, w, 1\);/    (void)w;\n        kids_tally(f, LS027_W - 4 - kids_tally_width(g->score), 2, g->score);/' "the old top line, 30 stars at most"
plant E rocks 3720/rocks_app.c 's/        kids_score\(f, x - kids_score_width\(v, w, 2\) \/ 2, y, v, w, 2\);/        (void)w;\n        kids_tally(f, x - kids_tally_width(v) \/ 2, y, v);/' "the old title and end, a tally of any width"
for g in moles catch rocks; do
    plant E $g kids/kids_draw.h 's/ && \(q == 0 \|\| kids_tally_width\(q \* 25 - 1\) <= w\);/;/' "marks again after a number, as first built"
    plant E $g kids/kids_draw.h 's/kids_tally_width\(n\) <= w &&/kids_tally_width(n) < w - 1 \&\&/' "the number early"
    plant E $g kids/kids_draw.h 's/kids_tally_width\(n\) <= w &&/kids_tally_width(n) <= w + 2 \&\&/' "the number one score late"
    plant E $g kids/kids_draw.h 's/q <= KIDS_STARS_MAX && //' "more stars than a tally draws"
done
plant E mines mines/mines_app.c 's/s < 99999 \? s : 99999/s < 999 ? s : 999/' "the old clock, stopped at 999"
plant E mines mines/mines_app.c 's/s < 99999 \? s : 99999/s < 9999 ? s : 9999/' "the clock stopped at 9999"
plant E mines mines/mines_app.c 's/\(int32_t\)\(s < 99999 \? s : 99999\)/(int32_t)s/' "no stop at 99999"

wait
cat "$B"/plant-out-*
grep -q '^RED' "$B"/plant-out-* && ok=0
[ "$ok" = 1 ] && echo "lookcheck: GREEN" || { echo "lookcheck: RED"; exit 1; }
