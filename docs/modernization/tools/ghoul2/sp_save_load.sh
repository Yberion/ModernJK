#!/bin/bash
# A single player's saved game written by one build and loaded by others (plan step 34, part 2: the instances' handles
# on 10 bits, the records' saved games through ojk_saved_game_class_archivers.h): a level of Jedi Academy and one of
# Jedi Outcast started as sp_sessions.sh starts them (a fixed frame time and seed, god mode and every weapon, NPCs
# spawned in front of the player), saved by the saving build (every 3 seconds for 30 seconds, the game refusing a save
# while its level's opening camera plays); each loading build loads it, plays about 3 seconds, then prints the digest
# and the count of the Ghoul2 calls over them (r_ghoul2Digest, part 1 of step 34 onwards) and the entities (a hash of
# the list). The loads replay bit for bit: a loader starts with helpUsObi 1, the server's cheat flag, which a loaded
# game does not set; without it the client resets the cheat cvars when the game starts, fixedtime among them, and the
# game after the load runs at the real time (plan step 38, part 0). Each client opens a visible window for 10 to 40
# seconds, shown without taking the focus. A loading build refuses a saved game of another version (iSAVEGAME_VERSION,
# src/code/server/server.h): 0 calls and 0 entities, its log naming both versions. ZONE=1 (plan step 38, part 0): each
# load prints the zone's tags (zone_details) after the load and at its end, kept in its log.
# usage: [ZONE=1] sp_save_load.sh <out folder> <saving bin folder> <loading bin folder>...
# example: sp_save_load.sh /e/Git/jka/ModernJK/build/ghoul2/save /e/Git/jka/ModernJK/build/windows-clang-release/bin \
#          /e/Git/jka/ModernJK/build/windows-clang-release/bin /e/Git/jka/ModernJK_ref34/build/windows-clang-release/bin
set -e
OUT=$1
SAVER=$2
shift 2
JA="E:/Jeux/Jedi Academy default - ModernJK"
JO="E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set fixedtime 10 +set com_debugSeed 7 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0'
# the window shown without being activated (SDL reads its hints from the environment): the focus stays where it was
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
mkdir -p "$OUT"
ZONE_COMMAND=''
if [ "${ZONE:-0}" = 1 ]; then
	ZONE_COMMAND='zone_details\n'
fi
SAVES=""
for i in 1 2 3 4 5 6 7 8 9 10; do SAVES="${SAVES}save part2\nwait 300\n"; done

# one client: <bin folder> <home> <game folder> <executable> <game module> <cfg text> [more arguments]
client() {
	local bin=$1 home=$2 game=$3 exe=$4 module=$5 cfg=$6
	shift 6
	cp "$bin/$module" "$home/base/"
	printf '%b' "$cfg" > "$home/base/session.cfg"
	rm -f "$home/base/qconsole.log"
	(cd "$bin" && timeout 300 "./$exe" +set fs_basepath "$game" +set fs_homepath "$(cygpath -m "$home")" $COMMON "$@" +exec session.cfg > "$home/stdout.txt" 2>&1) ||
		echo "the client did not end by itself ($bin)"
}

# one level: <name> <game folder> <executable> <game module> <map> <ally NPC> <loading bin folder>...
level() {
	local name=$1 game=$2 exe=$3 module=$4 map=$5 ally=$6
	shift 6
	local home="$OUT/${name}_home"
	rm -rf "$home"
	mkdir -p "$home/base"
	: > "$home/base/${exe%%.*}.cfg" # the game's defaults, not the machine's settings
	client "$SAVER" "$home" "$game" "$exe" "$module" \
		"wait 50\ndevmap $map\nwait 200\ngod\ngive all\nnpc spawn reborn\nwait 50\nnpc spawn stormtrooper\nwait 50\nnpc spawn $ally\nwait 100\n${SAVES}quit\n"
	# the level's autosave when the game refused every save (written at the level's start, its opening camera allowed)
	local save=part2
	if ! ls "$home/base/saves/part2."* > /dev/null 2>&1; then
		save=auto
		if ! ls "$home/base/saves/auto."* > /dev/null 2>&1; then
			echo "$name: no saved game written"
			return
		fi
	fi
	echo "$name: the saved game $save"
	local i=0 log entities
	for loader in "$@"; do
		i=$((i + 1))
		log="$OUT/${name}_load$i.log"
		client "$loader" "$home" "$game" "$exe" "$module" "wait 50\nload $save\nwait 50\n${ZONE_COMMAND}g2digest\nwait 300\ng2digest\n${ZONE_COMMAND}entitylist\nquit\n" +set r_ghoul2Digest 1 +set helpUsObi 1
		cp "$home/base/qconsole.log" "$log"
		entities=$(grep -a -E '^\S+ \S+ +[0-9]+:ET_' "$log" | cut -c21- | tr -d '\r')
		echo "$name: loader $i: $(grep -a -o 'ghoul2 digest .*' "$log" | tail -1 | sed 's/ghoul2 digest/Ghoul2 digest/' | tr -d '\r'), $(printf '%s\n' "$entities" | grep -c .) entities, list $(printf '%s\n' "$entities" | md5sum | cut -c1-16), errors $(grep -a -v 'GL_\|in shader' "$log" | grep -a -c 'ERROR')"
	done
}

level ja_t2_rancor "$JA" modernjk_sp.x86_64.exe jagamex86_64.dll t2_rancor kyle "$@"
level jo_yavin_swamp "$JO" openjo_sp.x86_64.exe jospgamex86_64.dll yavin_swamp jan "$@"
