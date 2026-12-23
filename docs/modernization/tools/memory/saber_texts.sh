#!/bin/bash
# The texts of Jedi Academy's sabers (their name, hilt, skin, broken halves), freed when a saber is replaced, removed or
# no longer looked at (plan step 38, part 4, decision 53): the same game played by each build given, all at once (about
# 20 seconds): the player's two sabers changed 50 times, six reborns spawned and killed (their sabers dropped), their
# bodies removed out of sight, a saved game written and loaded. Prints the game's blocks (the tag G_ALLOC) after each
# step, the errors and the Ghoul2 digest: the 50 changes add no block, and two builds that play the same game give the
# same digest.
# The clients are silent, their windows small and shown without taking the focus.
# usage: saber_texts.sh <out folder> <name>=<bin folder>...
# example: saber_texts.sh /e/Git/jka/ModernJK/build/saber_texts now=/e/Git/jka/ModernJK/build/windows-clang-release/bin
set -u
OUT=$1
shift
GAME="E:/Jeux/Jedi Academy default - ModernJK"
COMMON='+set s_initsound 0 +set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set fixedtime 10 +set com_debugSeed 7 +set sensitivity 0 +set com_maxfpsUnfocused 0 +set in_gamepadRumble 0 +set r_ghoul2Digest 1 +set helpUsObi 1'
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
ZONE='zone_details\n'
CHANGES=''
for _ in $(seq 25); do CHANGES="${CHANGES}saber single_4 single_5\nwait 2\nsaber single_2 single_3\nwait 2\n"; done
KILLS=''
for npc in reborn reborn_dual reborn_staff reborn reborn_dual reborn_staff; do KILLS="${KILLS}npc spawn $npc\nwait 40\nnpc kill all\nwait 60\n"; done
STEPS="wait 50\ndevmap t2_rancor\nwait 200\ngod\ngive all\nnotarget\nsaber single_2 single_3\nwait 5\necho STEP start\n${ZONE}"
STEPS="${STEPS}${CHANGES}echo STEP 50 changes\n${ZONE}${KILLS}+forward\nwait 150\n-forward\necho STEP reborns killed\n${ZONE}"
STEPS="${STEPS}noclip\n+back\nwait 1500\n-back\nnoclip\nwait 100\necho STEP bodies removed\n${ZONE}"
STEPS="${STEPS}npc spawn reborn_dual\nwait 50\nnpc spawn reborn_staff\nwait 150\nsave sabers\nwait 100\nload sabers\nwait 300\necho STEP loaded\n${ZONE}"
STEPS="${STEPS}saber single_1\nwait 150\nnpc kill all\nwait 200\ng2digest\nquit\n"

for build in "$@"; do
	bin=${build#*=}
	home="$OUT/${build%%=*}"
	rm -rf "${home:?}"
	mkdir -p "$home/base"
	cp "$bin/jagamex86_64.dll" "$home/base/"
	: > "$home/base/modernjk_sp.cfg" # the game's defaults, not the machine's settings
	printf '%b' "$STEPS" > "$home/base/steps.cfg"
	(
		cd "$bin" && timeout 100 ./modernjk_sp.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$home")" $COMMON +exec steps.cfg > "$home/stdout.txt" 2>&1
		echo "$?" > "$home/exit.txt"
	) &
done
wait
for build in "$@"; do
	home="$OUT/${build%%=*}"
	echo "== ${build%%=*}: exit $(cat "$home/exit.txt")"
	grep -a "STEP\|ZONETAG G_ALLOC\|ghoul2 digest\|ERROR" "$home/base/qconsole.log" | tr -d '\r' | cut -c21-190
done
