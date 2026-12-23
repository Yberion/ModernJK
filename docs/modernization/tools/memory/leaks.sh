#!/bin/bash
# The memory that must not grow (plan step 38, part 3), four clients at once (about 35 seconds), each printing its tags
# (zone_details) at each step: a level then five vid_restarts, in the multiplayer (a listen server on mp/ffa3 with bots,
# then two other maps) and in the single player (t2_rancor): the models' files (MODEL_MD3, MODEL_GLM, MODEL_GLA) and the
# totals the same after each; five maps of the multiplayer one after the other: no curve's grid left (GRIDMESH;
# r_patchStitching 0 is for the builds of before, which kept them all with it); a demo of bots with 64 gore marks a
# model: the bytes of a mark (GHOUL2, its bytes over its blocks).
# The clients are silent, their windows small and shown without taking the focus.
# usage: leaks.sh <bin folder> <out folder> <demo of the current protocol>
set -u
BIN=$1
OUT=$2
DEMO=$3
GAME="E:/Jeux/Jedi Academy default - ModernJK"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0'
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
mkdir -p "$OUT"
ZONE='zone_details\n'

# <name> <executable> <steps> <settings> <module...>: one client, its home folder made anew by its name
client() {
	local name=$1 exe=$2 steps=$3 settings=$4
	shift 4
	local home="$OUT/$name"
	rm -rf "${home:?}"
	mkdir -p "$home/base/demos"
	for module in "$@"; do cp "$BIN/$module" "$home/base/"; done
	: > "$home/base/${exe%%.*}.cfg" # the game's defaults, not the machine's settings
	cp "$DEMO" "$home/base/demos/play.${DEMO##*.}"
	printf '%b' "$steps" > "$home/base/steps.cfg"
	(cd "$BIN" && timeout 150 "./$exe" +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$home")" $COMMON $settings +exec steps.cfg > "$home/stdout.txt" 2>&1)
	echo "$?" > "$home/exit.txt"
}
mp() { client "$1" modernjk.x86_64.exe "$2" "$3" cgamex86_64.dll jampgamex86_64.dll uix86_64.dll; }
sp() { client "$1" modernjk_sp.x86_64.exe "$2" "$3" jagamex86_64.dll; }

restarts=""
for i in 1 2 3 4 5; do restarts+="vid_restart\nwait 300\necho STEP vid_restart $i\n${ZONE}"; done
maps=""
for m in ffa1 ffa2 ffa3 ffa4 ffa5; do maps+="devmap mp/$m\nwait 300\necho STEP $m\n${ZONE}"; done

mp mp_restarts "wait 50\nset bot_minplayers 4\ndevmap mp/ffa3\nwait 500\necho STEP level\n${ZONE}${restarts}map mp/ffa1\nwait 400\necho STEP ffa1\n${ZONE}map mp/ffa3\nwait 400\necho STEP ffa3\n${ZONE}quit\n" "" &
sp sp_restarts "wait 50\ndevmap t2_rancor\nwait 300\necho STEP level\n${ZONE}${restarts}quit\n" "" &
mp mp_patches "wait 50\n${maps}quit\n" "+set r_patchStitching 0" &
mp mp_gore "wait 50\ndemo play\nwait 1500\necho STEP demo\n${ZONE}quit\n" "+set cg_ghoul2Marks 64" &
wait

for name in mp_restarts sp_restarts mp_patches mp_gore; do
	echo "== $name: exit $(cat "$OUT/$name/exit.txt")"
	grep -a "STEP\|ZONESTATS\|ZONETAG \(MODEL_\|ANIM\|GRID\|GHOUL2\)" "$OUT/$name/base/qconsole.log" | tr -d '\r' | sed 's/^[0-9-]* [0-9:]* //' | cut -c1-140
done
