#!/bin/bash
# SPDX-License-Identifier: MIT
# CATCH's checks (docs/catch.md, "The oracle"), all on the host:
#   1 the logic against oracle/catch/model.py (written from the doc alone): 300 fuzzed games and the model's own
#     script, every state line identical;
#   2 long games: the autopilot (oracle/catch/pilot.py) in full for two seeds to the end, in gentle for 12,000 steps,
#     in middle to the end, and in middle and full from near their limits, the C and the model identical, each
#     middle and full game over and the limits reached; the reach (oracle/catch/reach.py): the rule on its own in every
#     level with its two controls, the model's own draws in every level losing no star, moon or heart, and a perfect
#     player in each level catching them all to 2,000 catches, the C and the model identical;
#   3 the rules at their edges (oracle/catch/edges.py): in the C and the model, against values worked out by hand, and
#     every state line of the C against the model's;
#   4 the app on the SDK runner: scripts from oracle/catch/appscript.py with their frame hashes (key frames too)
#     against oracle/catch/frames/, each tick's ask (-nexts), the save and the sound the rules give; a game left
#     running with no save and with seven damaged ones that must be refused; with WASI_SDK, WAMRC and WAMR_TREE set (as
#     for oracle/wasm_check.sh), the same through the .wasm and the bridge, which must give the same;
#   5 planted faults, each of which must turn its check red; a plant that does not build or changes nothing is red.
# The logic and the app build under ASan and UBSan and the frame guard. --bless rewrites the frame hashes.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
GAME=catch APP=catch_app NAME=CATCH SCRIPTS="gentle middle full refuse midsave" MID=midsave
B=$ROOT/build/${GAME}check
FW=$ROOT/build/firmware/firmware
O=$ROOT/oracle/$GAME
G=$ROOT/games/$GAME
K=$ROOT/games/kids
STRICT="-std=c11 -Wall -Wextra -Wpedantic -Werror"
SAN="$STRICT -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
make -s -C "$ROOT" build/firmware/.pin || exit 1
rm -rf "$B" && mkdir -p "$B"
ok=1
red() { echo "RED: $*"; ok=0; }

for f in "$G/${GAME}_logic.c" "$G/${GAME}_app.c"; do
    cc $STRICT -O2 -Wframe-larger-than=1024 -I"$G" -I"$K" -I"$FW" -c "$f" -o /dev/null || red "frame guard: $f"
done
build_trace() { cc $1 -I"$2" -o "$3" "$ROOT/tests/${GAME}_trace.c" "$2/${GAME}_logic.c" || { red "build in $2"; return 1; }; }
build_app() { cc $SAN -DAPP_DEF=$APP -I"$2" -I"$K" -I"$FW" -o "$3" "$ROOT/sdk/runner/apprun.c" "$2/${GAME}_app.c" \
    "$2/${GAME}_logic.c" "$FW/draw.c" "$FW/font5x7.c" || { red "build in $2"; return 1; }; }
build_trace "$SAN" "$G" "$B/trace" && build_trace "$STRICT -O2" "$G" "$B/trace_fast" && build_app x "$G" "$B/app" \
    || { echo "RED: build"; exit 1; }

# the model's outputs, once
(cd "$O" && python3 fuzz.py 30 10) > "$B/fuzz.txt"
(cd "$O" && python3 model.py "$B/fuzz.txt") > "$B/fuzz.py.txt"
OWN="smoke"
for s in $OWN; do (cd "$O" && python3 model.py "scripts/$s.txt") > "$B/own-$s.py.txt"; done
PILOTS=("f 3141592653 0 20000" "f 2718281828 1 20000" "g 0 2 6000" "f 5 3 20000 caught=75 score=75 fall=88 gap=12 max=5"
    "m 1618033988 4 20000" "m 5 5 20000 caught=55 score=55 fall=44 gap=20 max=4")
for i in "${!PILOTS[@]}"; do
    (cd "$O" && python3 pilot.py ${PILOTS[$i]}) > "$B/pilot-$i.txt"
    (cd "$O" && python3 model.py "$B/pilot-$i.txt") > "$B/pilot-$i.py.txt"
done
# the perfect player in each level: about 2,000 catches
PERFECT=("g 11 0 82000" "m 12 1 46000" "f 13 2 27000")
for i in "${!PERFECT[@]}"; do
    (cd "$O" && python3 reach.py pilot ${PERFECT[$i]}) > "$B/perfect-$i.txt"
    (cd "$O" && python3 model.py "$B/perfect-$i.txt") > "$B/perfect-$i.py.txt"
done
(cd "$O" && python3 edges.py script) > "$B/edges.txt"
(cd "$O" && python3 model.py "$B/edges.txt") > "$B/edges.py.txt"

check1() {
    "$1" "$B/fuzz.txt" | cmp -s - "$B/fuzz.py.txt" || return 1
    for s in $OWN; do "$1" "$O/scripts/$s.txt" | cmp -s - "$B/own-$s.py.txt" || return 1; done
}
check2() {
    local i
    for i in "${!PILOTS[@]}"; do "$1" "$B/pilot-$i.txt" | cmp -s - "$B/pilot-$i.py.txt" || return 1; done
    tail -1 "$B/pilot-0.py.txt" | grep -q ' over=1 ' && tail -1 "$B/pilot-1.py.txt" | grep -q ' over=1 ' \
        && tail -1 "$B/pilot-3.py.txt" | grep -q ' fall=96 gap=9 max=6 .* over=1 ' \
        && ! grep -q ' over=1 ' "$B/pilot-2.py.txt" && tail -1 "$B/pilot-4.py.txt" | grep -q ' over=1 ' \
        && tail -1 "$B/pilot-5.py.txt" | grep -q ' fall=48 gap=18 max=4 .* over=1 ' || return 1
    for i in "${!PERFECT[@]}"; do
        "$1" "$B/perfect-$i.txt" | cmp -s - "$B/perfect-$i.py.txt" || return 1
        want=$(sed -n 's/^# expect caught //p' "$B/perfect-$i.txt")
        tail -1 "$B/perfect-$i.py.txt" | grep -q " caught=$want " && [ "$want" -ge 2000 ] || return 1
    done
}
reach_model() { # every level's own draws: no star, moon or heart lost by a perfect player
    local m s
    for m in g m f; do for s in 1 2 3 4 5 6 7 8 9 10; do
        (cd "$O" && python3 reach.py model $m $s $s 6000) | grep -q '^lost 0 of [1-9]' || return 1
    done; done
}
check3() { "$1" "$B/edges.txt" > "$1.edges" && (cd "$O" && python3 edges.py check "$1.edges") > /dev/null \
    && cmp -s "$1.edges" "$B/edges.py.txt"; }

L=${GAME}_logic.c
check1 "$B/trace" && echo "  1 logic: $(grep -c '^game' "$B/fuzz.txt") fuzzed games ($(grep -c ' over=1 ' "$B/fuzz.py.txt") ended) and the model's script, $(cat "$B/fuzz.py.txt" "$B"/own-*.py.txt | wc -l) state lines, identical to the model" \
    || red "1 logic: the C and the model differ"
if check2 "$B/trace_fast"; then
    echo "  2 long games: ${#PILOTS[@]} games, $(cat "$B"/pilot-*.py.txt | wc -l) steps, the C and the model identical; full games over, gentle still playing, full's limits reached"
else
    red "2 long games: a game differs, or a game did not end, or the limits were not reached, or a perfect game missed"
fi
if (cd "$O" && python3 reach.py rule 20 4000) > "$B/reach-rule.txt"; then
    echo "  2 reach: the rule loses nothing in any level under three draws, and its controls lose some:"
    sed 's/^/      /' "$B/reach-rule.txt"
else
    red "2 reach: the rule"; cat "$B/reach-rule.txt"
fi
reach_model && echo "  2 reach: the model's own draws, 10 games of 6,000 steps a level, no star, moon or heart lost by a perfect player" \
    || red "2 reach: a thing the model drew can't be caught"
(cd "$O" && python3 edges.py check "$B/edges.py.txt") > "$B/edges.model.txt" || { red "3 edges: the model"; cat "$B/edges.model.txt"; }
if check3 "$B/trace"; then
    echo "  3 edges: $(grep -c '^# case' "$B/edges.txt") cases, the C and the model give the values worked out by hand, every state line identical"
else
    red "3 edges: the C"; (cd "$O" && python3 edges.py check "$B/trace.edges") | grep -v '^ok'
fi

# 4: the app; each script names its seed, its save, and last what it must end with
[ "${1:-}" = --bless ] && BLESS=1
for s in $SCRIPTS; do
    (cd "$O" && python3 appscript.py "$s") > "$B/app-$s.txt"
    (cd "$O" && python3 appscript.py nexts "$s") > "$B/app-$s.nexts"
done
good=$(cd "$O" && python3 appscript.py loadfile)
printf '%s' "$good" | xxd -r -p > "$B/refuse.load"
# seven damaged saves: the wrong magic, the wrong version, 19 bytes, the 16 bytes from before the levels, a non-zero
# byte 19, a non-zero byte 18, a night of 2
printf '%s' "58${good:2}" | xxd -r -p > "$B/bad-magic.load"
printf '%s' "${good:0:2}02${good:4}" | xxd -r -p > "$B/bad-version.load"
printf '%s' "${good:0:38}" | xxd -r -p > "$B/bad-short.load"
printf '%s' "${good:0:28}0000" | xxd -r -p > "$B/bad-old16.load"
printf '%s' "${good:0:38}01${good:40}" | xxd -r -p > "$B/bad-tail.load"
printf '%s' "${good:0:36}05${good:38}" | xxd -r -p > "$B/bad-tail18.load"
printf '%s' "${good:0:40}02" | xxd -r -p > "$B/bad-night.load"
script_of() { echo "$B/app-${1%%-*}.txt"; }
app_run() { # app_run RUNNER NAME SUFFIX -> $B/NAME.SUFFIX.{hashes,save,out,nexts}
    local seed=5 load=()
    [ "$2" = refuse ] && seed=9 load=(-load "$B/refuse.load")
    case "$2" in $MID*) seed=9 ;; esac
    case "$2" in $MID-*) load=(-load "$B/bad-${2#$MID-}.load") ;; esac
    "$1" "$(script_of "$2")" -seed $seed "${load[@]}" -v -keyframes -hashes "$B/$2.$3.hashes" -nexts "$B/$2.$3.nexts" \
        -save "$B/$2.$3.save" > "$B/$2.$3.out" 2>&1
}
expect() { # expect NAME SUFFIX: the script's last line, '# expect save HEX tunes N tones N', the sound and the asks
    local t s sfx=${2:-app}
    read -r _ _ _ save _ tunes _ tones < <(tail -1 "$(script_of "$1")")
    t=$(tail -1 "$B/$1.$sfx.out")
    s=$(od -An -v -tx1 "$B/$1.$sfx.save" | tr -d ' \n')
    case "$t" in *" $tones tones, $tunes tunes,"*) ;; *) red "4 app $1: '$t' (want $tunes tunes, $tones tones)"; return ;; esac
    [ "$s" = "$save" ] || { red "4 app $1: save $s, want $save"; return; }
    cmp -s <(grep -E '^(tone|tune) ' "$B/$1.$sfx.out") <(grep '^# sound ' "$(script_of "$1")" | sed 's/^# sound //') \
        || { red "4 app $1: the sound differs from the script's"; return; }
    cmp -s "$B/$1.$sfx.nexts" "$B/app-${1%%-*}.nexts" || { red "4 app $1: a tick's ask differs from the rules'"; return; }
    case "$1" in $MID*)
        echo "  4 app $1: left running, the save as the rules give it (the best kept at each step), every tick's ask"; return ;;
    esac
    if [ "${BLESS:-0}" = 1 ]; then mkdir -p "$O/frames" && cp "$B/$1.$sfx.hashes" "$O/frames/$1.hashes"; fi
    cmp -s "$B/$1.$sfx.hashes" "$O/frames/$1.hashes" || { red "4 app $1: frame hashes differ from oracle/$GAME/frames"; return; }
    echo "  4 app $1: $(wc -l < "$B/$1.$sfx.hashes") frames as committed, $(wc -l < "$B/$1.$sfx.nexts") ticks' asks; $tunes tunes, $tones tones; save as expected"
}
APPRUNS="$SCRIPTS $MID-magic $MID-version $MID-short $MID-old16 $MID-tail $MID-tail18 $MID-night"
h=$(cat "$B"/app-*.txt | sed -n 's/^# sound \(t[uo]n[a-z]* .*\) at [0-9]* ms/\1/p' | sort -u | wc -l)
[ "$h" = 11 ] && echo "  4 the scripts hear all 8 tunes and 3 beeps" || red "4 the scripts hear $h of the 11 sounds"
for s in $APPRUNS; do
    app_run "$B/app" "$s" app || red "4 app $s: the runner failed ($(tail -1 "$B/$s.app.out"))"
    expect "$s"
done
. "$ROOT/oracle/kids_wasm.sh"
wasm_leg

# 5: planted faults, each in a copy of the game's sources, twelve at a time; what each says goes to its own file
np=0
start() { # start COMMAND...: one plant, in the background
    np=$((np + 1))
    ( ok=1; "$@" ) > "$B/plant-out-$(printf %03d $np)" 2>&1 &
    [ $((np % 12)) = 0 ] && wait
}
plant() { # plant NAME FILE PERL -> $B/plant-NAME holding the games/$GAME copy
    local d="$B/plant-$1"
    mkdir -p "$d" && cp "$G"/* "$d/" && perl -0pi -e "$3" "$d/$2"
    cmp -s "$d/$2" "$G/$2" && { red "5 plant $1: the substitution matched nothing"; return 1; }
    return 0
}
logic_plant_() { # NAME PERL CHECK WHAT
    if plant "$1" $L "$2" && build_trace "$STRICT -O2" "$B/plant-$1" "$B/p-$1"; then
        "$3" "$B/p-$1" && red "5 plant: $4 passes $3" || echo "  5 plant: $4: $3 red"
    fi
}
logic_plant() { start logic_plant_ "$@"; }
logic_plant latch 's/        g->latch_l = true;/        (void)key;/' check3 "a left tap shorter than a step dropped"
logic_plant clamp 's/bx > CATCH_BX_MAX \? CATCH_BX_MAX : bx;/bx > CATCH_BX_MAX - 1 ? CATCH_BX_MAX - 1 : bx;/' check3 "the right wall a pixel short"
logic_plant mouthl 's/s.x \+ CATCH_STAR > g->bx \+ 4/s.x + CATCH_STAR > g->bx + 5/' check3 "the mouth's left end a pixel in"
logic_plant mouthr 's/s.x < g->bx \+ 44/s.x <= g->bx + 44/' check3 "the mouth's right end a pixel out"
logic_plant endonly 's/if \(was < CATCH_BASKET_Y \* CATCH_SUB && now >= CATCH_BASKET_Y \* CATCH_SUB/if (was > -100000 \&\& now >= CATCH_BASKET_Y * CATCH_SUB \&\& now < (CATCH_BASKET_Y + 1) * CATCH_SUB/' check3 "the catch tested in a row where a thing ends, not over its fall"
logic_plant ground 's/now >= CATCH_H \* CATCH_SUB/s.y >= CATCH_H * CATCH_SUB/' check3 "the ground at a thing's top"
logic_plant fall96 's/\{8, 3, 8, 96, 3, 9, 1, 6\}/{8, 3, 8, 104, 3, 9, 1, 6}/' check3 "the fall's limit at 104"
logic_plant gap9 's/\{8, 3, 8, 96, 3, 9, 1, 6\}/{8, 3, 8, 96, 3, 8, 1, 6}/' check3 "the gap's limit at 8"
logic_plant max6 's/\{8, 3, 8, 96, 3, 9, 1, 6\}/{8, 3, 8, 96, 3, 9, 1, 5}/' check3 "five at once at most"
logic_plant fulllives 's/\{8, 3, 8, 96, 3, 9, 1, 6\}/{8, 2, 8, 96, 3, 9, 1, 6}/' check1 "full with 2 lives"
logic_plant gentlemove 's/\{6, 0, 0, 32, 0, 30, 0, 3\}/{7, 0, 0, 32, 0, 30, 0, 3}/' check1 "gentle's basket 7 px a step"
logic_plant gentlelife 's/g->level != CATCH_GENTLE && !dazed && !g->dazed && g->lives > 0 && lose_life/!dazed \&\& !g->dazed \&\& lose_life/' check3 "a star on the ground costing a life in gentle"
logic_plant midlives 's/\{8, 5, 4, 48, 2, 18, 1, 4\}/{8, 4, 4, 48, 2, 18, 1, 4}/' check1 "middle with 4 lives"
logic_plant midfall 's/\{8, 5, 4, 48, 2, 18, 1, 4\}/{8, 5, 4, 52, 2, 18, 1, 4}/' check2 "middle's fall to 52"
logic_plant midgap 's/\{8, 5, 4, 48, 2, 18, 1, 4\}/{8, 5, 4, 48, 2, 17, 1, 4}/' check2 "middle's gap to 17"
logic_plant midmove 's/\{8, 5, 4, 48, 2, 18, 1, 4\}/{7, 5, 4, 48, 2, 18, 1, 4}/' check1 "middle's basket 7 px a step"
logic_plant noreach 's/g->last < 0 \? /true ? /' check1 "everything anywhere (the reach off)"
logic_plant reachwide 's/3 \* move \* g->gap \/ 4/move * g->gap/' check1 "the reach without its 3\/4"
logic_plant nolast 's/        g->last = x = /        x = /' check1 "last not set when a thing comes"
logic_plant rocklast 's/x = near_x\(g, g->last, 90\)/g->last = x = near_x(g, g->last, 90)/' check1 "last set by an asteroid"
logic_plant reachedge 's/hi = from \+ r > 389 \? 389 :/hi = from + r > 388 ? 388 :/' check1 "the reach a pixel short of the right wall"
logic_plant cometslow 's/\(s.kind == CATCH_A_COMET \? 2 \* g->fall : g->fall\)/g->fall/' check3 "a comet at a star's speed"
logic_plant cometfar 's/1212 \* move/1616 * move/' check1 "a comet too far off to catch"
logic_plant dazed19 's/g->dazed = CATCH_DAZED;/g->dazed = CATCH_DAZED - 1;/' check3 "the basket dazed for 19 steps"
logic_plant dazedmove 's/if \(left != right && !dazed\)/if (left != right)/' check3 "a dazed basket moving"
logic_plant dazedcost 's/!dazed && !g->dazed && g->lives > 0/g->lives > 0/' check3 "a star on the ground costing a life in a dazed basket"
logic_plant secondrock 's/bool safe = dazed \|\| g->dazed;/bool safe = false;/' check3 "a second asteroid hitting a dazed basket"
logic_plant midbroke 's/if \(g->level == CATCH_FULL && lose_life/if (g->level != CATCH_GENTLE \&\& lose_life/' check3 "an asteroid costing a life in middle"
logic_plant sixth 's/g->lives < CATCH_LIVES_MAX\)\n/g->lives < 6)\n/' check3 "a sixth life"
logic_plant sixthdrawn 's/kinds\[i\] == CATCH_A_HEART && g->lives >= CATCH_LIVES_MAX \? CATCH_A_STAR : kinds\[i\]/kinds[i]/' check1 "a heart coming at five lives"
logic_plant share 's/\{14, 7, 14, 5\}/{14, 8, 13, 5}/' check1 "a comet for an asteroid in middle's shares"
logic_plant firstfive 's/if \(g->came < 5\)\n        return/if (g->came < 4)\n        return/' check1 "the fifth thing drawn a kind"
logic_plant pacepoints 's/uint32_t before = g->caught;/uint32_t before = g->score;/; s/t < g->caught \/ 10/t < g->score \/ 10/' check3 "the pace by points"
logic_plant firstwait 's/    g->max = 3;\n/    g->max = 3;\n    g->count = 30;\n/' check3 "the first star a gap late"
logic_plant noroom 's/        g->count = g->gap;\n    \}/        g->count = g->gap;\n    } else if (g->count == 0) {\n        g->count = g->gap;\n    }/' check3 "the counter reset when there is no room"
logic_plant bumpheld 's/g->bump = bx != g->bx && /g->bump = (left != right) \&\& /' check3 "a bump while pressed against the wall"
logic_plant tens 's/t < g->caught \/ 10; t\+\+/t < g->caught \/ 10 \&\& g->caught % 10 == 0; t++/' check3 "the pace missed when a ten is passed, not landed on"
logic_plant nocap 's/g->acc \+= ms > 100 \? 100 : ms;/g->acc += ms;/' check1 "no 100 ms cap on a tick"
logic_plant lateover 's/    g->over = true;\n    g->n = 0;\n    return true;/    g->over = true;\n    return false;/' check3 "the rest of the step played after the last life"
app_plant_() { # NAME PERL RUN WHAT: a plant in the app, judged by check 4's run RUN
    if plant "$1" ${GAME}_app.c "$2" && build_app x "$B/plant-$1" "$B/pa-$1"; then
        BLESS=0
        app_run "$B/pa-$1" "$3" "$1"
        expect "$3" "$1" > /dev/null
        [ "$ok" = 0 ] && { ok=1; echo "  5 plant: $4: check 4 red"; } || red "5 plant: $4 passes check 4"
    fi
}
app_plant() { start app_plant_ "$@"; }
app_plant tailok 's/ \|\| save\[18\] \|\| save\[19\]/ || save[18]/' $MID-tail "a save with byte 19 set taken"
app_plant tail18 's/ \|\| save\[18\] \|\|/ ||/' $MID-tail18 "a save with byte 18 set taken"
app_plant night2 's/save\[20\] > 1/save[20] > 2/' $MID-night "a save with a night of 2 taken"
app_plant short19 's/if \(n < SAVE_V1_BYTES \|\|/if (n < 19 ||/' $MID-short "a 19-byte save taken"
app_plant old16 's/if \(n < SAVE_V1_BYTES \|\|/if (n < 16 ||/' $MID-old16 "the 16-byte save from before the levels taken"
app_plant nomagic 's/save\[0\] != SAVE_MAGIC \|\| //' $MID-magic "a save with the wrong magic taken"
app_plant ask50 's/return CATCH_STEP_MS - c->g.acc;/return CATCH_STEP_MS;/' gentle "a tick asking 50 ms whatever is held"
app_plant early 's/uint32_t dt = c->played \+ \(c->now - c->started < ms \? c->now - c->started : ms\);/uint32_t dt = c->played + ms;/' gentle "the first tick counting time before ENTER"
app_plant bestlate 's/    if \(g->score > c->best\[g->level\]\)\n        c->best\[g->level\] = g->score;\n//' $MID "the best not kept at each catch"
for k in 4:K4 SOFT1:KS1 6:K6 SOFT6:KS6; do
    app_plant "no${k%:*}" "s/    case APP_KEY_${k%:*}: return CATCH_${k#*:};\\n//" gentle "${k%:*} not moving the basket"
done
app_plant plusmoves 's/    default: return -1;/    case APP_KEY_PLUS: return CATCH_K6;\n    default: return -1;/' gentle "+ moving the basket"
app_plant fullfirst 's/    c->state = TITLE;\n    c->level = CATCH_GENTLE;/    c->state = TITLE;\n    c->level = CATCH_MIDDLE;/' gentle "the title opening on middle"
app_plant onemode 's/c->best\[g->level\] = g->score;/c->best[0] = g->score;/' full "full's best kept as gentle's"
app_plant midbest 's/c->best\[g->level\] = g->score;/c->best[g->level == CATCH_MIDDLE ? CATCH_FULL : g->level] = g->score;/' middle "middle's best kept as full's"
app_plant wrapright 's/        if \(c->level == CATCH_FULL\)\n            return false;\n        c->level\+\+;/        c->level = (uint8_t)((c->level + 1) % CATCH_LEVELS);/' full "the title's choice wrapping past full"
app_plant wrapleft 's/        if \(c->level == CATCH_GENTLE\)\n            return false;  \/\* the choice stops at the ends \*\/\n        c->level--;/        c->level = (uint8_t)((c->level + 2) % CATCH_LEVELS);/' full "the title's choice wrapping past gentle"
app_plant chime 's/app_beep\(1047, 30\);/app_beep(1047, 40);/' gentle "the catch's chime 40 ms"
app_plant nobump 's/        else if \(c->sound & S_BUMP\)\n            app_beep\(100, 10\);\n//' gentle "the wall's bump silent"
app_plant missfirst 's/if \(c->sound & S_BUMP\)\n            app_beep\(100, 10\);\n        else if \(c->sound & S_LAND\)\n            app_beep\(196, 30\);/if (c->sound \& S_LAND)\n            app_beep(196, 30);\n        else if (c->sound \& S_BUMP)\n            app_beep(100, 10);/' gentle "a star's note on the ground over the wall's bump"
app_plant tunecut 's/\} else if \(c->now >= c->tune_until\) \{/} else if (c->tune_until || 1) {/' gentle "a beep cutting a tune short"
app_plant tenfirst 's/(        \{S_COMET, [^\n]*\n)(        \{S_TEN, [^\n]*\n)/$2$1/' middle "the ten's tune over a comet's"
app_plant dazedfull 's/g->level == CATCH_FULL \? S_BROKE : S_DAZED/S_DAZED/' full "a broken basket heard as a dazed one"
app_plant again300 's/#define AGAIN_MS 500/#define AGAIN_MS 300/' full "the end taking ENTER at 0.3 s"
app_plant enterplay 's/key == APP_KEY_ENTER && playing/false \&\& playing/' gentle "ENTER not stopping a game"
app_plant backend 's/        if \(c->state == TITLE \|\| \(c->state == OVER && ms - c->end_at < AGAIN_MS\)\)/        if (c->state == TITLE || c->state == OVER)/' full "the arrow refused after the end"
app_plant lostpart 's/            c->played \+= pause_played[^\n]*\n//' gentle "the part of a tick before a stop lost"
app_plant nonight 's/    if \(c->night\)\n        night_turn\(f\);\n//' gentle "night not drawn"
app_plant nightkept 's/save\[20\] = c->night;/save[20] = 0;/' gentle "night not kept"
app_plant nobasket 's/        basket\(f, g->bx \+ 4, CATCH_TOP/        if (0) basket(f, g->bx + 4, CATCH_TOP/' gentle "the basket not drawn"
app_plant widebasket 's/        basket\(f, g->bx \+ 4, CATCH_TOP \+ CATCH_BASKET_Y, CATCH_BASKET_W - 8,/        basket(f, g->bx, CATCH_TOP + CATCH_BASKET_Y, CATCH_BASKET_W,/' gentle "the basket drawn wider than it catches"
app_plant noblink 's/    if \(!\(g->dazed \/ 2 & 1\)\)/    if (true)/' middle "a dazed basket not blinking"
wait
cat "$B"/plant-out-*
grep -q '^RED' "$B"/plant-out-* && ok=0

[ "$ok" = 1 ] && echo "${GAME}check: GREEN" || { echo "${GAME}check: RED"; exit 1; }
