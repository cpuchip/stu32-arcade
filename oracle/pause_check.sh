#!/bin/bash
# SPDX-License-Identifier: MIT
# The way out and night (docs/pause.md), all on the host:
#   1 a stop changes nothing: each game's own app plays its scripts twice at once, straight through and with stops at random
#     places (oracle/pause/pause.c), and must show the same pictures, ask the same ticks, sound the same and save the same;
#     copies are left in the stops and after the end; in LAND, 3720 and CATCH also with one of the two at night; and with the
#     ticks where the firmware's app.c puts them, a stop must cost no time;
#   2 the saves both ways: the app of the version before night (OLD, from git) finds its bests in a save of now, and the
#     app of now finds them in a save of then; a save of now with a night byte of 2 is refused in 3720 and CATCH;
#   3 planted faults, each of which must turn its check red; one that doesn't build or changes nothing is red.
# usage: pause_check.sh [GAME...]   (all nine; the games run side by side)
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$ROOT/build/pausecheck
FW=$ROOT/build/firmware/firmware
OLD=dd2df7d
make -s -C "$ROOT" build/firmware/.pin || exit 1
GAMES=${*:-aim land snake mines salvo rocks moles catch babal}
export ASAN_OPTIONS=detect_leaks=0 # the copies pause.c leaves behind are its own
SAN="-std=c11 -Wall -Wextra -Werror -Wno-overlength-strings -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"

dir_of() { [ "$1" = rocks ] && echo 3720 || echo "$1"; }
sources() { # sources GAME GAMES_DIR: all but the app's own file
    if [ "$1" = babal ]; then echo "$2/babal/app/render.c $2/babal/core/*.c"; else echo "$2/$(dir_of "$1")/$1_logic.c"; fi
}
incs() { if [ "$1" = babal ]; then echo "-I$2/babal/app -I$2/babal/core"; else echo "-I$2/$(dir_of "$1")"; fi; }
build() { # build GAME GAMES_DIR OUT
    local g=$1 d
    # each game's states, its night, what the arrow is, and what a fresh first screen takes over from a left one
    d='-DTITLE_STATE=TITLE -DPAUSED_STATE=PAUSED -DOVER_STATE=OVER -DHAS_OVER=1 -DEND_AT(c)=(c)->end_at -DPLAYING(c)=((c)->state==PLAY)'
    d+=' -DSTOP_KEY(c)=BACK -DCAN_STOP(c)=true -DNIGHT(c)=false -DNIGHT_BYTE=-1 -DACTS=1 -DENTER_STOPS=0 -DONE_GAME=0 -DBLINKS=0 -DEND_WAIT=500 -DNOW(c)=(c)->now -DHOT(c)=false'
    case $g in
    land) d=${d/'((c)->state==PLAY)'/'((c)->state==FLY||(c)->state==ENDED)'}; d=${d/'NIGHT(c)=false -DNIGHT_BYTE=-1'/'NIGHT(c)=(c)->night -DNIGHT_BYTE=14'} ;;
    rocks) d=${d/'NIGHT(c)=false -DNIGHT_BYTE=-1'/'NIGHT(c)=(c)->night -DNIGHT_BYTE=16'} ;;
    catch) d=${d/'NIGHT(c)=false -DNIGHT_BYTE=-1'/'NIGHT(c)=(c)->night -DNIGHT_BYTE=20'}; d=${d/ENTER_STOPS=0/ENTER_STOPS=1} ;;
    aim) d=${d/'((c)->state==PLAY)'/'((c)->state!=TITLE)'}; d=${d/'STOP_KEY(c)=BACK'/'STOP_KEY(c)=((c)->state==PLAY?AIMS_STOP:BACK)'}
         d=${d/ACTS=1/ACTS=0}; d=${d/'HOT(c)=false'/'HOT(c)=((c)->state==WON)'}; d=${d/'STATE=OVER -DHAS_OVER=1'/'STATE=TITLE -DHAS_OVER=0'}; d=${d/'(c)->end_at'/0} ;;
    mines) d=${d/ACTS=1/ACTS=0}; d=${d/'(c)->end_at'/'(c)->t_end'} ;;
    babal) d='-DTITLE_STATE=BABAL_TITLE -DPAUSED_STATE=BABAL_PAUSED -DOVER_STATE=BABAL_DONE -DHAS_OVER=0 -DEND_AT(c)=0 -DPLAYING(c)=((c)->state==BABAL_PLAY)'
         d+=' -DSTOP_KEY(c)=BACK -DCAN_STOP(c)=(!(c)->left_held&&!(c)->right_held) -DNIGHT(c)=false -DNIGHT_BYTE=-1 -DACTS=1 -DENTER_STOPS=0 -DONE_GAME=1 -DBLINKS=0 -DEND_WAIT=500 -DNOW(c)=(c)->now_ms -DHOT(c)=false' ;;
    esac
    # the time a game has counted, less whole steps (those show), and what COUNT adds up for BABAL
    local time='TIME(c,n)=0' count='COUNT(c)=((void)0)' box='THE_BOX=pause_box' pic=1
    case $g in
    salvo | rocks | moles | catch) time='TIME(c,n)=(int)(c)->g.acc' ;;
    land | snake) time='TIME(c,n)=(int)(c)->acc' ;;
    mines) time='TIME(c,n)=(int)((c)->seen-(c)->t0)' ;;
    aim) time='TIME(c,n)=((c)->state==WON?(int)((c)->seen-(c)->flash_at):0)' ;;
    babal) time='TIME(c,n)=(int)(n)' count='COUNT(c)=(counted+=(c)->state==BABAL_PLAY?(uint32_t)((c)->last_delta*1000+.5):0)' pic=0 ;;
    esac
    [ "$g" = catch ] && box='THE_BOX(f)=pause_box_says(f,PAUSE_ARROW" OR ENTER ENDS IT")'
    local fresh='((f)->now=(d)->now)' app=$2/$(dir_of "$g")/$g'_app.c'
    case $g in rocks | moles | catch) d=${d/BLINKS=0/BLINKS=1} ;; salvo) d=${d/END_WAIT=500/END_WAIT=1500} ;; esac
    case $g in
    rocks) fresh='((f)->now=(d)->now,(f)->full=(d)->full)' ;;
    moles | catch) fresh='((f)->now=(d)->now,(f)->level=(d)->level)' ;;
    babal) fresh='((f)->now_ms=(d)->now_ms)'; app=$2/babal/app/babal_app.c ;;
    esac
    # shellcheck disable=SC2046,SC2086
    cc $SAN -ffp-contract=off $d "-DFRESH(f,d)=$fresh" "-D$time" "-D$count" "-D$box" "-DSAME_PICTURE=$pic" "-DAPP_FILE=\"$app\"" "-DAPP=${g}_app" "-DCTX=${g}_ctx" $(incs "$g" "$2") -I"$2/kids" -I"$FW" \
        -o "$3" "$ROOT/oracle/pause/pause.c" $(sources "$g" "$2") "$FW/draw.c" "$FW/font5x7.c" -lm 2> "$3.cc"
}
runner() { # runner GAME ROOT OUT: the SDK runner with a game's sources at ROOT
    local g=$1 r=$2
    # shellcheck disable=SC2046,SC2086
    cc -std=c11 -O1 -ffp-contract=off "-DAPP_DEF=${g}_app" $(incs "$g" "$r/games") -I"$r/games/kids" -I"$FW" -o "$3" "$ROOT/sdk/runner/apprun.c" \
        "$r/games/$(dir_of "$g")/${g}_app.c" $(sources "$g" "$r/games") "$FW/draw.c" "$FW/font5x7.c" 2> "$3.cc"
}
scripts() { # scripts GAME DIR: the runner scripts the game's own check plays, a file each
    local s
    case $1 in
    aim) cp "$ROOT"/oracle/aim/scripts/app-*.txt "$2/" ;;
    land | snake | mines) cp "$ROOT/oracle/$1"/scripts/app-*.txt "$2/" ;;
    babal) python3 "$ROOT/oracle/gen_appscripts.py" "$2" 3 > /dev/null ;;
    salvo) for s in play refuse midsave; do (cd "$ROOT/oracle/salvo" && python3 appscript.py "$s") > "$2/app-$s.txt"; done ;;
    *) for s in $(sed -n 's/^GAME=.*SCRIPTS="\([^"]*\)".*/\1/p' "$ROOT/oracle/$1_check.sh"); do
           (cd "$ROOT/oracle/$1" && python3 appscript.py "$s") > "$2/app-$s.txt"
       done ;;
    esac
}
seed_of() { # the app's seed a script was made for (each game's own check has them)
    case $1 in
    */aim/*) echo 7 ;;
    */mines/*/app-cursor.txt) echo 3 ;; */app-settings.txt) echo 4 ;; */app-hard.txt) echo 2441 ;;
    */app-quiet.txt) echo 6 ;; */app-instant.txt) echo 4976 ;; */app-loadset.txt) echo 8 ;;
    */app-refuse.txt | */app-midsave.txt) echo 9 ;;
    *) echo 5 ;;
    esac
}
play() { # play BIN SCRIPTS OUT [-night]: every script, SEEDS each, side by side
    local s k n=0
    rm -f "${3:?}".*
    for s in "$2"/*.txt; do for k in $SEEDS; do
        (timeout -k 5 100 "$1" "$s" "$k" -seed "$(seed_of "$s")" "${@:4}" > "$3.$(basename "$s" .txt).$k" 2>&1 || echo "no: $(basename "$s" .txt) $k ${*:4}" >> "$3.$(basename "$s" .txt).$k") &
        n=$((n + 1)); [ $((n % 4)) = 0 ] && wait
    done; done
    wait
    cat "$3".* > "$3"
    grep -B1 '^no: ' "$3" | head -2
    ! grep -q '^no: ' "$3"
}

one() { # one GAME: everything for a game; its last line is GREEN or RED
    local SEEDS="1 2"
    [ "$1" = aim ] && SEEDS="1 2 3 4 5 6 7 8" # few events, and a stop has to fall in the flash after a win
    [ "$1" = babal ] && SEEDS="1 2 3 4 5 6 7 8" # few places without a jump just before
    local g=$1 W=$B/$1 ok=1 n what file perl sel
    mkdir -p "$W/s"
    red() { echo "  RED $g: $*"; ok=0; }
    scripts "$g" "$W/s"
    build "$g" "$ROOT/games" "$W/pause" || { red "build"; head -5 "$W/pause.cc"; echo RED; return; }
    n=""
    case $g in land | rocks | catch) n=1 ;; esac
    play "$W/pause" "$W/s" "$W/day.out" || red "1 a stop"
    awk -v g="$g" '{e+=$1; s+=$2; l+=$3; o+=$4; r+=$5; a+=$6; u+=$7; c+=$8; x+=$9} END {
        printf "  1 %s: %d runs, %d events; %d stops (%d gone on by the game'"'"'s own next key, %d keys let go inside), %d left, %d ended by the arrow after the end, %d refused too soon; %d stops on the firmware'"'"'s clock, %d more not compared (the round ended)\n", g, NR, e, s, a, u, l, o, r, c, x
        exit !(s >= 10 && l >= 3 && c >= 10)}' "$W/day.out" || red "1 too few stops to mean anything"
    if [ -n "$n" ]; then
        play "$W/pause" "$W/s" "$W/night.out" -night && echo "  1 $g: the same with one of the two at night, its picture turned over" || red "1 night"
        saves "$g" "$W" || red "2 the saves"
    fi
    while IFS='|' read -r sel file perl what; do
        [ -n "$what" ] || continue
        local p=$W/plant
        rm -rf "${p:?}" && mkdir -p "$p" && cp -r "$ROOT/games/$(dir_of "$g")" "$ROOT/games/kids" "$p/"
        perl -0pi -e "$perl" "$p/$file"
        cmp -s "$p/$file" "$ROOT/games/$file" && { red "3 plant: $what: the substitution matched nothing"; continue; }
        build "$g" "$p" "$W/pl" || { red "3 plant: $what: did not build"; head -3 "$W/pl.cc"; continue; }
        if play "$W/pl" "$W/s" "$W/pl.out" ${sel:+$sel} > "$W/pl.why"; then red "3 plant: $what passes"
        else echo "  3 plant $g: $what: red ($(sed -n '1s/.*ms: //p' "$W/pl.why" | cut -c1-90))"; fi
    done < <(plants "$g")
    [ "$ok" = 1 ] && echo GREEN || echo RED
}

saves() { # saves GAME W
    local g=$1 W=$2 was at bests
    case $g in land) was=16 at=14 ;; rocks) was=16 at=16 ;; catch) was=20 at=20 ;; esac
    git -C "$ROOT" cat-file -e "$OLD" 2> /dev/null || { echo "  2 $g: skipped ($OLD is not in this clone)"; return 0; }
    mkdir -p "$W/old" && git -C "$ROOT" archive "$OLD" games | tar -x -C "$W/old"
    runner "$g" "$W/old" "$W/run-old" && runner "$g" "$ROOT" "$W/run-now" || { head -3 "$W"/run-*.cc; return 1; }
    # bests and counts no game would reach, so what is found is what was kept
    python3 - "$g" "$W/then.save" <<'PY'
import struct, sys
g, out = sys.argv[1:]
open(out, 'wb').write({'land': b'L\1' + struct.pack('<3I', 12350, 77, 88) + bytes(2),
                       'rocks': b'7\1' + struct.pack('<3I', 4321, 8765, 99) + bytes(2),
                       'catch': b'K\1' + struct.pack('<4I', 4321, 55, 99, 7) + bytes(2)}[g])
PY
    printf 'tick 100\nkey 43 1 100\nkey 43 0 100\ntick 100\n' > "$W/night.txt"
    printf 'tick 100\n' > "$W/open.txt"
    hex() { od -An -v -tx1 "$1" | tr -d ' \n'; }
    "$W/run-now" "$W/open.txt" -seed 1 -load "$W/then.save" -save "$W/now-day.save" > /dev/null || return 1
    "$W/run-now" "$W/night.txt" -seed 1 -load "$W/then.save" -save "$W/now.save" > /dev/null || return 1
    "$W/run-old" "$W/open.txt" -seed 1 -load "$W/now.save" -save "$W/back.save" > /dev/null || return 1
    "$W/run-now" "$W/open.txt" -seed 1 -load "$W/now.save" -save "$W/again.save" > /dev/null || return 1
    bests=$(hex "$W/then.save" | cut -c1-28)
    [ "$(hex "$W/now-day.save" | cut -c1-$((2 * was)))" = "$(hex "$W/then.save")" ] || { echo "  then to now: $(hex "$W/now-day.save")"; return 1; }
    [ "$(od -An -j $at -N1 -tu1 "$W/now.save" | tr -d ' ')" = 1 ] || { echo "  night is not kept: $(hex "$W/now.save")"; return 1; }
    cmp -s "$W/again.save" "$W/now.save" || { echo "  now to now: $(hex "$W/again.save")"; return 1; }
    [ "$(hex "$W/back.save" | cut -c1-28)" = "$bests" ] || { echo "  now to then: $(hex "$W/back.save")"; return 1; }
    if [ "$g" != land ]; then
        python3 - "$W/now.save" "$W/two.save" <<'PY'
import sys
b = bytearray(open(sys.argv[1], 'rb').read()); b[-1] = 2
open(sys.argv[2], 'wb').write(b)
PY
        "$W/run-now" "$W/open.txt" -seed 1 -load "$W/two.save" -save "$W/two-out.save" > /dev/null || return 1
        [ "$(hex "$W/two-out.save" | cut -c5-28 | tr -d 0)" = "" ] || { echo "  a night byte of 2 taken"; return 1; }
    fi
    echo "  2 $g: the app before night finds its bests in a save of now, the app of now finds them in a save of then, night is kept"
}

plants() { # plants GAME: SEL|FILE|PERL|WHAT a line (no | inside)
    local f=$(dir_of "$1")/$1_app.c
    [ "$1" = babal ] && f=babal/app/babal_app.c
    case $1 in
    salvo | rocks | moles | catch | snake)
        local acc='c->g.acc'
        [ "$1" = snake ] && acc='c->acc'
        echo "|$f|s/            c->(g\\.)?acc \\+= pause_played.*\\n//|the part of a tick before a stop lost"
        echo "|$f|s/(    uint32_t dt = .*\\n)/\$1    if (dt < ms \\&\\& $acc + dt > 100)\\n        dt = 100 - $acc;\\n/|100 ms the most for both sides of a stop"
        echo "|$f|s/            c->started = ms;\\n//|the time stood still counted"
        echo "|$f|s/    if \\(c->state != PLAY\\)\\n/    if (c->state != PLAY \\&\\& c->state != PAUSED)\\n/|the game going on under the box"
        echo "|$f|s/ms - c->end_at < AGAIN_MS\\)\\)\\n            return false;\\n        if/ms - c->end_at < 100))\\n            return false;\\n        if/|the arrow taken 0.1 s after the end"
        ;;
    land)
        echo "|$f|s/            if \\(c->state == FLY\\)\\n                c->acc \\+= pause_played.*\\n//|the part of a tick before a stop lost"
        echo "|$f|s/(    uint32_t dt = .*\\n)/\$1    if (dt < ms \\&\\& c->acc + dt > 100)\\n        dt = 100 - c->acc;\\n/|100 ms the most for both sides of a stop"
        echo "|$f|s/        c->started = ms;\\n//|the time stood still counted"
        echo "|$f|s/        c->end_at \\+= ms - c->paused_at;\\n//|LANDED's time running in a stop"
        echo "|$f|s/            c->was = c->state;/            c->was = FLY;/|a stop in LANDED flying on"
        ;;
    aim)
        echo "|$f|s/            c->flash_at \\+= ms - c->paused_at;\\n//|the flash's time running in a stop"
        echo "|$f|s/        \\} else \\{ \\/\\* any other key plays on, and does only that \\*\\/\\n            c->state = c->was;/        } else {\\n            c->state = PLAY;/|a won round opened again by a stop"
        ;;
    mines)
        echo "|$f|s/        c->t0 \\+= ms - c->paused_at;\\n//|the clock running in a stop"
        echo "|$f|s/        c->repeat_at \\+= ms - c->paused_at;\\n//|a held key's moves made up after a stop"
        ;;
    babal)
        echo "|$f|s/        c->played \\+= pause_played.*\\n//|the part of a tick before a stop lost"
        echo "|$f|s/BABAL_PAUSED \\? 50 : 200/BABAL_PAUSED ? 200 : 200/|a stopped game that asks for its next tick in 200 ms"
        echo "|$f|s/        c->since = ms;\\n//|the time stood still counted"
        echo "|$f|s/            leave_game\\(c\\);\\n            c->state = BABAL_TITLE;/            c->state = BABAL_TITLE;/|a left run's score dropped"
        ;;
    esac
    case $1 in land | rocks | catch)
        echo "-night|$f|s/    if \\(c->night\\)\\n        night_turn\\(f\\);/    if (c->night \\&\\& c->state != PAUSED)\\n        night_turn(f);/|the box by day at night"
        ;;
    esac
}

rm -rf "$B" && mkdir -p "$B"
for g in $GAMES; do one "$g" > "$B/$g.log" 2>&1 & done
wait
good=1
for g in $GAMES; do grep -v '^GREEN$\|^RED$' "$B/$g.log"; [ "$(tail -1 "$B/$g.log")" = GREEN ] || good=0; done
[ "$good" = 1 ] && echo "pausecheck: GREEN" || { echo "pausecheck: RED"; exit 1; }
