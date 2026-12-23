#!/bin/bash
# Which code allocates while a game is played, and how often (plan step 38, part 5): a build of its own whose modules
# count their allocations (alloc_sites.cpp, linked in without a change of the sources), one client per game, one after
# the other: a multiplayer listen server on mp/ffa3 with 8 bots, Jedi Academy's t2_rancor and Jedi Outcast's
# artus_detention with NPCs that fight the player. Each counts 10 seconds of play at 125 frames a second once the level
# is loaded (about 25 seconds a client). alloc_sites.py prints the report of each game.
# live: what is never given back: two maps loaded in turn, five or six loads, then three vid_restart (the level's
# automatic saved game loaded three times too in the single players), and the blocks each of these steps left in use at the end (about a minute a client).
# The clients are silent (the sound runs, its volumes at 0), their windows small and shown without taking the focus.
# usage: alloc_sites.sh build                          (Windows, llvm-mingw, cmake and ninja in the PATH)
#        alloc_sites.sh run <out folder> [mp ja jo]    then <out folder>/<game>.txt
#        alloc_sites.sh live <out folder> [mp ja jo]   the same
set -u
ROOT=$(cygpath -m "$(cd "$(dirname "$0")/../../../.." && pwd)")
BUILD=$ROOT/build/alloc-sites
HERE=$ROOT/docs/modernization/tools/memory

if [ "$1" = build ]; then
	mkdir -p "$BUILD"
	# without exceptions nor guarded statics: the object is linked into CMake's C test programs too
	clang++ -std=c++23 -O2 -Wall -fno-exceptions -fno-threadsafe-statics -c "$HERE/alloc_sites.cpp" -o "$BUILD/alloc_sites.o" || exit 1
	LINK="$BUILD/alloc_sites.o -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free"
	# no link-time optimization: it would merge the callers
	cmake --preset windows-clang-release -S "$ROOT" -B "$BUILD" -Dmodernjk_ENABLE_IPO=OFF -DCMAKE_CXX_FLAGS=-gline-tables-only -DCMAKE_C_FLAGS=-gline-tables-only \
		"-DCMAKE_SHARED_LINKER_FLAGS=$LINK" "-DCMAKE_MODULE_LINKER_FLAGS=$LINK" "-DCMAKE_EXE_LINKER_FLAGS=$LINK" > "$BUILD/configure.log" || exit 1
	exec ninja -C "$BUILD" bin/modernjk.x86_64.exe bin/{jampgame,cgame,ui,rd-vanilla_}x86_64.dll bin/{modernjk,openjo}_sp.x86_64.exe \
		bin/{jagame,rdsp-vanilla_,rdjosp-vanilla_,jospgame}x86_64.dll
fi

USE=$1
mkdir -p "$2"
OUT=$(cd "$2" && pwd)
shift 2
JA="E:/Jeux/Jedi Academy default - ModernJK"
JO="E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"
COMMON='+set s_volume 0 +set s_musicvolume 0 +set s_volumeVoice 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set com_maxfps 125 +set com_debugSeed 7 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0'
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
[ "$USE" = run ] && export ALLOC_SITES_FROM=13000 ALLOC_SITES_FOR=10000
# saber, blaster, then thermal detonators and the Force, the player walking and turning; repeated until the client is stopped
FIGHT='weapon 1\n+attack\n+forward\nwait 200\n-forward\n+left\nwait 100\n-left\n-attack\nweapon 3\n+attack\nwait 250\n-attack\n+back\nwait 100\n-back\nweapon 11\n+attack\nwait 60\n-attack\nforce_throw\nwait 100\n'

# <name> <game folder> <executable> <steps> <module...>
client() {
	local name=$1 game=$2 exe=$3 steps=$4
	shift 4
	local home="$OUT/$name"
	rm -rf "${home:?}"
	mkdir -p "$home/base" "$home/sites"
	for module in "$@"; do cp "$BUILD/bin/$module" "$home/base/"; done
	: > "$home/base/${exe%%.*}.cfg" # the game's defaults, not the machine's settings
	printf '%b' "$steps" > "$home/base/steps.cfg"
	local use=ALLOC_SITES folder="$home/sites"
	[ "$USE" = live ] && use=ALLOC_LIVE folder="$home/base"
	(cd "$BUILD/bin" && env "$use=$(cygpath -m "$folder")" timeout 150 "./$exe" +set fs_basepath "$game" +set fs_homepath "$(cygpath -m "$home")" $COMMON +exec steps.cfg > "$home/stdout.txt" 2>&1)
	echo "$name: exit $?"
	if [ "$USE" = live ]; then
		python -I "$HERE/alloc_sites.py" --live "$home/base/live.txt" "$BUILD/bin" > "$OUT/$name.txt"
	else
		python -I "$HERE/alloc_sites.py" "$home/sites" "$BUILD/bin" $((ALLOC_SITES_FOR / 1000)) > "$OUT/$name.txt"
	fi
}

REPEATED=''
for _ in $(seq 10); do REPEATED="${REPEATED}npc spawn reborn\nwait 20\nnpc spawn stormtrooper\nwait 20\n${FIGHT}"; done
# the steps of a session of maps: each command, then the mark that starts the next step
steps() {
	local n=0
	for command in "$@"; do
		n=$((n + 1))
		printf '%s' "condump step$n.txt\\nwait 40\\n$command\\nwait 250\\n"
	done
	printf '%s' 'condump end.txt\nwait 400\nquit\n'
}
for game in "${@:-mp}"; do
	if [ "$USE" = live ]; then
		R='vid_restart'
		case $game in
		mp) client mp "$JA" modernjk.x86_64.exe "wait 50\nset bot_minplayers 4\n$(steps "devmap mp/ffa3" "map mp/ffa1" "map mp/ffa3" "map mp/ffa1" "map mp/ffa3" "map mp/ffa1" $R $R $R)" \
			cgamex86_64.dll jampgamex86_64.dll uix86_64.dll ;;
		ja) client ja "$JA" modernjk_sp.x86_64.exe "wait 50\n$(steps "devmap t2_rancor" "devmap kor1" "devmap t2_rancor" "devmap kor1" "devmap t2_rancor" "load auto" "load auto" "load auto" $R $R $R)" jagamex86_64.dll ;;
		jo) client jo "$JO" openjo_sp.x86_64.exe "wait 50\n$(steps "devmap artus_mine" "devmap kejim_post" "devmap artus_mine" "devmap kejim_post" "devmap artus_mine" "load auto" "load auto" "load auto" $R $R $R)" jospgamex86_64.dll ;;
		esac
		continue
	fi
	case $game in
	mp) client mp "$JA" modernjk.x86_64.exe "wait 50\nset bot_minplayers 8\nset g_weaponDisable 0\ndevmap mp/ffa3\nwait 400\nteam free\nwait 50\ngod\ngive all\n$(printf '%s' "${FIGHT}"{,,,,,,,,,,,})quit\n" \
		cgamex86_64.dll jampgamex86_64.dll uix86_64.dll ;;
	ja) client ja "$JA" modernjk_sp.x86_64.exe "wait 50\ndevmap t2_rancor\nwait 200\ngod\ngive all\n${REPEATED}quit\n" jagamex86_64.dll ;;
	jo) client jo "$JO" openjo_sp.x86_64.exe "wait 50\ndevmap artus_detention\nwait 200\ngod\ngive all\n${REPEATED}quit\n" jospgamex86_64.dll ;;
	esac
done
