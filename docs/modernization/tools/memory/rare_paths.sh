#!/bin/bash
# The paths where the engines' memory starts and ends that no other scripted check goes through (plan step 38, part 2's
# audit), each a client of its own, all at once (about 25 seconds): a level left for the menu, twice (single player and a
# multiplayer listen server); a map, a vid_restart, another map while hosting; a vid_restart in a level; a demo played
# while hosting; a vid_restart in the same frame as a map's load. Each prints its steps, the errors of its log, the
# arenas and the totals (zone_details): the memory in the menu after a level is what it was before it (but the models'
# files and the images kept), no ERROR line.
# The clients are silent, their windows small and shown without taking the focus.
# usage: rare_paths.sh <bin folder> <out folder> <demo of the current protocol>
set -u
BIN=$1
OUT=$2
DEMO=$3
GAME="E:/Jeux/Jedi Academy default - ModernJK"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0'
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
mkdir -p "$OUT"
ZONE='zone_details\n'
HOST='wait 50\nset bot_minplayers 4\ndevmap mp/ffa3\n'

# <name> <executable> <steps> <module...>: one client, its home folder made anew by its name
client() {
	local name=$1 exe=$2 steps=$3
	shift 3
	local home="$OUT/$name"
	rm -rf "${home:?}"
	mkdir -p "$home/base/demos"
	for module in "$@"; do cp "$BIN/$module" "$home/base/"; done
	: > "$home/base/${exe%%.*}.cfg" # the game's defaults, not the machine's settings
	cp "$DEMO" "$home/base/demos/play.${DEMO##*.}"
	printf '%b' "$steps" > "$home/base/steps.cfg"
	(cd "$BIN" && timeout 90 "./$exe" +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$home")" $COMMON +exec steps.cfg > "$home/stdout.txt" 2>&1)
	echo "$?" > "$home/exit.txt"
}
mp() { client "$1" modernjk.x86_64.exe "$2" cgamex86_64.dll jampgamex86_64.dll uix86_64.dll; }
sp() { client "$1" modernjk_sp.x86_64.exe "$2" jagamex86_64.dll; }

sp sp_leave "wait 50\necho STEP menu\n${ZONE}devmap t2_rancor\nwait 300\necho STEP level\n${ZONE}disconnect\nwait 200\necho STEP menu after\n${ZONE}devmap t2_rancor\nwait 300\ndisconnect\nwait 200\necho STEP menu after the second\n${ZONE}quit\n" &
mp mp_leave "wait 50\necho STEP menu\n${ZONE}${HOST}wait 500\necho STEP level\n${ZONE}disconnect\nwait 200\necho STEP menu after\n${ZONE}quit\n" &
mp mp_restart "${HOST}wait 500\necho STEP hosting\n${ZONE}vid_restart\nwait 500\necho STEP restarted\n${ZONE}map mp/ffa1\nwait 500\necho STEP another map\n${ZONE}quit\n" &
sp sp_restart "wait 50\ndevmap t2_rancor\nwait 300\necho STEP level\n${ZONE}vid_restart\nwait 300\necho STEP restarted\n${ZONE}quit\n" &
mp mp_demo "${HOST}wait 400\necho STEP hosting\ndemo play\nwait 500\necho STEP demo\n${ZONE}quit\n" &
mp mp_restart_loading "${HOST}vid_restart\nwait 500\necho STEP restarted\n${ZONE}quit\n" &
sp sp_restart_loading "wait 50\ndevmap t2_rancor\nvid_restart\nwait 400\necho STEP restarted\n${ZONE}quit\n" &
wait

for name in sp_leave mp_leave mp_restart sp_restart mp_demo mp_restart_loading sp_restart_loading; do
	echo "== $name: exit $(cat "$OUT/$name/exit.txt")"
	grep -a "STEP\|ERROR\|ZONEARENA\|ZONESTATS\|ZONETAG WORLD" "$OUT/$name/base/qconsole.log" | tr -d '\r' | sed 's/^[0-9-]* [0-9:]* //' | cut -c1-140
done
