#!/bin/bash
# Every map of Jedi Academy's and Jedi Outcast's lists loaded by their engines (step 24 part 4, part 5's check of the
# maps moved to it): one client per game, a devmap after the other from a .cfg, the window shown without taking the
# focus; what the collision's loader refuses or warns of, and each map's load line, from the console's log.
# usage: sp_load_maps.sh <bin folder> <out folder>
# example: sp_load_maps.sh build/windows-clang-release/bin build/collision/sp/load
set -e
BIN=$1
mkdir -p "$2"
OUT=$(cd "$2" && pwd) # absolute: the client runs from its own folder
JA="E:/Jeux/Jedi Academy default - ModernJK"
JO="E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +set com_maxfpsUnfocused 0'
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
mkdir -p "$OUT"

# one game: <name> <game folder> <executable> <game module> <map list>
game() {
	local name=$1 folder=$2 exe=$3 module=$4 list=$5
	local home="$OUT/${name}_home"
	rm -rf "$home"
	mkdir -p "$home/base"
	cp "$BIN/$module" "$home/base/"
	{
		echo "wait 50"
		while read -r map; do
			printf 'devmap %s\nwait 100\n' "$(basename "$map" .bsp)"
		done < "$list"
		echo "quit"
	} > "$home/base/session.cfg"
	(cd "$BIN" && timeout 1200 "./$exe" +set fs_basepath "$folder" +set fs_homepath "$(cygpath -m "$home")" $COMMON +exec session.cfg > "$home/stdout.txt" 2>&1) ||
		echo "$name: the client did not end by itself"
	local log="$home/base/qconsole.log"
	echo "$name: $(grep -c 'loaded .* faces' "$log") maps loaded of $(wc -l < "$list")"
	grep -v "GL_ARB\|GL_EXT" "$log" | grep -iE "CM_LoadMap|refus|couldn't load|ERROR|out of the map" | sed "s|^|$name: |" | sort | uniq -c | head -40
}

game ja "$JA" modernjk_sp.x86_64.exe jagamex86_64.dll build/collision/ja-maps.txt
game jo "$JO" openjo_sp.x86_64.exe jospgamex86_64.dll build/collision/jo-maps.txt
