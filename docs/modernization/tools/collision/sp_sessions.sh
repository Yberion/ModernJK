#!/bin/bash
# The single player's scripted sessions (step 24 part 4, decision 49): two levels of Jedi Academy and two of Jedi
# Outcast, each started by devmap with a fixed frame time and seed, the player given god mode and every weapon, NPCs
# spawned in front of it (enemies and an ally, so that they fight), the player walking, turning and attacking, read
# from a .cfg; with the recorder's build (the worktree ModernJK_bsp, tmptrace_sp.inc) every collision call is written
# to <out>/<tag>_<session>.trc. Two runs of the same build give the same files byte for byte when the sessions replay.
# Each client opens a visible window for about 10 seconds, shown without taking the focus (SDL's hints below); the
# mouse turns nothing (sensitivity 0) even if the window is given the focus. DIGEST=1: the renderer's Ghoul2 digest
# (src/shared/ghoul2/engine/G2_digest.h) over the session, printed with the session's name (plan step 34, decision 1).
# ja_ragdoll, run only when named: the NPCs killed at once with broadsword 2, each body falling into the ragdoll (none of
# the four sessions reaches it), then 6 seconds of their fall (plan step 34, part 4). ZONE=1 (plan step 38, part 0): the
# zone's tags (zone_details) printed before the player's moves and after them, their totals' lines echoed with the
# session's name, and the client's memory peaks written to <out>/<tag>_<session>_home/peak_memory.txt
# (../memory/peak_memory.ps1).
# usage: [DIGEST=1] [ZONE=1] sp_sessions.sh <bin folder> <out folder> <tag> [session...]
# example: sp_sessions.sh /e/Git/jka/ModernJK_bsp/build/windows-clang-release/bin /e/Git/jka/ModernJK/build/collision/sp a
#          sp_sessions.sh /e/Git/jka/ModernJK_bsp/build/windows-clang-release/bin /e/Git/jka/ModernJK/build/collision/sp b
#          for f in /e/Git/jka/ModernJK/build/collision/sp/a_*.trc; do cmp "$f" "${f/a_/b_}"; done
set -e
BIN=$1
OUT=$2
TAG=$3
shift 3
SESSIONS=${*:-ja_t2_rancor ja_kor1 jo_artus_detention jo_yavin_swamp}
JA="E:/Jeux/Jedi Academy default - ModernJK"
JO="E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set fixedtime 10 +set com_debugSeed 7 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0'
DIGEST_COMMAND=''
if [ "${DIGEST:-0}" = 1 ]; then
	COMMON="$COMMON +set r_ghoul2Digest 1"
	DIGEST_COMMAND='g2digest\n'
fi
ZONE_COMMAND=''
if [ "${ZONE:-0}" = 1 ]; then
	ZONE_COMMAND='zone_details\n'
fi
HERE=$(cd "$(dirname "$0")" && pwd)
# the window shown without being activated (SDL reads its hints from the environment): the focus stays where it was
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
mkdir -p "$OUT"

# the player's moves and attacks after the NPCs: about 30 seconds of game at 10 ms a frame
MOVES='weapon 1\nwait 20\n+attack\nwait 60\n-attack\n+forward\nwait 150\n+left\nwait 40\n-left\n+attack\nwait 200\n-attack\n-forward\n+back\nwait 80\n-back\n+right\nwait 60\n-right\nweapon 3\n+attack\nwait 150\n-attack\n+moveleft\nwait 100\n-moveleft\n+forward\n+moveup\nwait 30\n-moveup\nwait 120\n-forward\nweapon 1\n+attack\n+left\nwait 300\n-left\n-attack\nwait 300\n'

# the NPCs killed at once, each body falling into the ragdoll
RAGDOLL='broadsword 2\nnpc spawn stormtrooper\nwait 50\nnpc spawn stormtrooper\nwait 50\nnpc kill all\nwait 600\n'

# one session: <name> <game folder> <executable> <game module> <map> <ally NPC> [the moves, MOVES]
session() {
	local name=$1 game=$2 exe=$3 module=$4 map=$5 ally=$6 moves=${7:-$MOVES}
	local home="$OUT/${TAG}_${name}_home"
	rm -rf "$home"
	mkdir -p "$home/base"
	: > "$home/base/${exe%%.*}.cfg" # the game's defaults, not the machine's settings
	cp "$BIN/$module" "$home/base/"
	printf '%b' "wait 50\ndevmap $map\nwait 200\ngod\ngive all\nnpc spawn reborn\nwait 50\nnpc spawn stormtrooper\nwait 50\nnpc spawn $ally\nwait 50\n${ZONE_COMMAND}${moves}${DIGEST_COMMAND}${ZONE_COMMAND}viewpos\nentitylist\nquit\n" > "$home/base/session.cfg"
	local peak=''
	if [ "${ZONE:-0}" = 1 ]; then
		powershell -NoProfile -File "$(cygpath -w "$HERE/../memory/peak_memory.ps1")" -Bin "$(cygpath -w "$BIN")" -Names "${exe%.exe}" \
			-Out "$(cygpath -w "$home/peak_memory.txt")" &
		peak=$!
	fi
	local trc
	trc=$(cygpath -m "$OUT/${TAG}_${name}.trc")
	rm -f "$OUT/${TAG}_${name}.trc"*
	(cd "$BIN" && timeout 300 "./$exe" +set fs_basepath "$game" +set fs_homepath "$(cygpath -m "$home")" $COMMON +set tmp_tracerec "$trc" +exec session.cfg > "$home/stdout.txt" 2>&1) ||
		echo "$name: the client did not end by itself"
	echo "$name: $(ls -l "$OUT/${TAG}_${name}.trc"* 2>/dev/null | awk '{s += $5} END {print s + 0}') bytes recorded"
	if [ "${DIGEST:-0}" = 1 ]; then
		echo "$name: $(grep -a -o 'ghoul2 digest .*' "$home/base/qconsole.log" | tr -d '\r')"
	fi
	if [ -n "$peak" ]; then
		wait "$peak"
		grep -a -o 'ZONESTATS .*' "$home/base/qconsole.log" | tr -d '\r' | sed "s/^/$name: /"
		echo "$name: $(cat "$home/peak_memory.txt")"
	fi
}

for s in $SESSIONS; do
	case $s in
	ja_t2_rancor) session "$s" "$JA" modernjk_sp.x86_64.exe jagamex86_64.dll t2_rancor kyle ;;
	ja_kor1) session "$s" "$JA" modernjk_sp.x86_64.exe jagamex86_64.dll kor1 kyle ;;
	ja_ragdoll) session "$s" "$JA" modernjk_sp.x86_64.exe jagamex86_64.dll t2_rancor kyle "$RAGDOLL" ;;
	jo_artus_detention) session "$s" "$JO" openjo_sp.x86_64.exe jospgamex86_64.dll artus_detention jan ;;
	jo_yavin_swamp) session "$s" "$JO" openjo_sp.x86_64.exe jospgamex86_64.dll yavin_swamp jan ;;
	*) echo "unknown session $s" ;;
	esac
done
