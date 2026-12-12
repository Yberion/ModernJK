#!/bin/bash
# A scripted single player session (step 33 part 6): a level started by devmap, the player given god mode and every weapon,
# NPCs spawned in front of it (enemies and an ally, so that they fight), the player running, strafing, jumping, turning and
# attacking with the saber among them, in real time at a frame rate; the client silent, its window shown without the focus.
# Over the scripted part the game's posetruth and the cgame's posedrawn write posetruth.txt and posedrawn.txt in the home
# folder's base (code/game/g_pose.cpp): pose_cmp.py --tick 50 compares the poses, sp_cmp.py the frames.
# Usage: sp_session.sh <bin folder> <home folder> <ja|jo> [frames per second, 125] [seconds of play, 30] [map]
#        SETUP="<command>;..." run before the measure (each followed by 500 ms), NPCS="<npc> ..." the NPCs spawned,
#        PREFIX="<program> <arguments>" runs the game through it (a profiler), NOLOG=1 the logs left closed (a timed session), FAST=1 the frames back to back, each advancing the game by
#        1000 / fps ms (fixedtime, with com_debugSeed SEED, 7 by default, on the command line: the same run replays the same game; a level whose
#        opening cinematic has no skip script never ends its skip, fixedtime taking precedence over the skip's timescale, and is
#        not drawn: Jedi Outcast's yavin_swamp, use duel_pit), EXTRA="<cvar> <value>;..." set once the map runs, POST="<command>;..." run
#        after the NPCs, WEAPON the weapon (1 the saber, 3 the blaster; a weapon in the third person view with EXTRA="cg_gunAutoFirst 0"),
#        THIRD the third person view (1, 0 the first), MOVES=lift (short jumps and steps on a mover), plat (off t2_dpred's plat
#        and back onto it), turn (the view turned one way, then the other), strafe (a strafe one way, then the other), throw
#        (the saber thrown, then swung), toggle (the saber off, then on), save (a save and its load, then a swing), still or
#        speed (the force speed, the saber swung); none: running, strafing, jumping, turning and attacking
set -u
BIN=$1
HOME_DIR=$2
WHICH=$3
FPS=${4:-125}
SECONDS_PLAY=${5:-30}
if [ "$WHICH" = jo ]; then
	GAME="E:/Jeux/Star Wars Jedi Knight II - Jedi Outcast"; EXE=openjo_sp.x86_64.exe; MODULE=jospgamex86_64.dll
	MAP=${6:-yavin_swamp}; CFGNAME=openjo_sp.cfg; NPCS=${NPCS:-reborn stormtrooper jan}
else
	GAME="E:/Jeux/Jedi Academy default - ModernJK"; EXE=modernjk_sp.x86_64.exe; MODULE=jagamex86_64.dll
	MAP=${6:-t2_rancor}; CFGNAME=modernjk_sp.cfg; NPCS=${NPCS:-reborn stormtrooper kyle}
fi

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base"
cp "$BIN/$MODULE" "$HOME_DIR/base/"
: > "$HOME_DIR/base/$CFGNAME" # the game's defaults, not the machine's settings

# a wait of $1 ms: a frame runs the command buffer twice (Com_Frame, before the server's frame and the client's), so a
# wait counts half frames
frames() { echo $(( $1 * FPS / 500 > 0 ? $1 * FPS / 500 : 1 )); }
{
	echo "set com_maxfps $([ -n "${FAST:-}" ] && echo 0 || echo $FPS)"
	echo "set com_maxfpsUnfocused 0"
	[ -z "${FAST:-}" ] && echo "set com_debugSeed 7" # cheat protected here: refused (FAST passes it on the command line)
	echo "devmap $MAP"
	echo "wait $(frames 3000)"
	# the level's opening cinematic skipped (the use button in a cinematic, ClientCinematicThink), its end waited for
	echo "+use"; echo "wait $(frames 100)"; echo "-use"; echo "wait $(frames 4000)"
	IFS=';' read -ra extra <<< "${EXTRA:-}"
	for c in "${extra[@]}"; do echo "set $c"; done
	echo "god"
	echo "give all"
	echo "wait $(frames 500)"
	IFS=';' read -ra setup <<< "${SETUP:-}"
	for c in "${setup[@]}"; do echo "$c"; echo "wait $(frames 500)"; done
	for n in $NPCS; do echo "npc spawn $n"; echo "wait $(frames 500)"; done
	IFS=';' read -ra post <<< "${POST:-}"
	for c in "${post[@]}"; do echo "$c"; echo "wait $(frames 500)"; done
	echo "weapon ${WEAPON:-1}"
	echo "set cg_thirdPerson ${THIRD:-1}" # the saber in third person, as Jedi Academy always draws it and Jedi Outcast does when it is drawn (cg_saberAutoThird)
	echo "wait $(frames 1000)"
	[ -z "${NOLOG:-}" ] && echo "posetruth" && echo "posedrawn"
	# one round of moves lasts 3.2 s
	for (( r = 0; r < SECONDS_PLAY * 10 / 32; r++ )); do
		if [ "${MOVES:-}" = lift ]; then
			echo "wait $(frames 700)"; echo "+moveup"; echo "wait $(frames 50)"; echo "-moveup"; echo "wait $(frames 800)"
			echo "+moveleft"; echo "wait $(frames 150)"; echo "-moveleft"; echo "wait $(frames 400)"
			echo "+moveright"; echo "wait $(frames 150)"; echo "-moveright"; echo "wait $(frames 400)"
			echo "+moveup"; echo "+forward"; echo "wait $(frames 50)"; echo "-moveup"; echo "-forward"; echo "wait $(frames 500)"
			continue
		fi
		if [ "${MOVES:-}" = plat ]; then # off a plat, which lowers, then back onto it, which rises with the player
			echo "setviewpos -1920 -3776 40 0"; echo "wait $(frames 4000)"
			echo "+forward"; echo "wait $(frames 300)"; echo "-forward"; echo "wait $(frames 3000)"
			continue
		fi
		if [ "${MOVES:-}" = turn ]; then # standing, the view turned 400 ms one way, then the other: the legs catching up
			echo "+right"; echo "wait $(frames 400)"; echo "-right"; echo "wait $(frames 1200)"
			echo "+left"; echo "wait $(frames 400)"; echo "-left"; echo "wait $(frames 1200)"
			continue
		fi
		if [ "${MOVES:-}" = strafe ]; then # standing, a strafe one way, a stop, the other way: the legs swung by the move
			echo "+moveleft"; echo "wait $(frames 600)"; echo "-moveleft"; echo "wait $(frames 1000)"
			echo "+moveright"; echo "wait $(frames 600)"; echo "-moveright"; echo "wait $(frames 1000)"
			continue
		fi
		if [ "${MOVES:-}" = throw ]; then # the saber thrown, back in hand, swung
			echo "+altattack"; echo "wait $(frames 300)"; echo "-altattack"; echo "wait $(frames 1700)"
			echo "+attack"; echo "wait $(frames 300)"; echo "-attack"; echo "wait $(frames 900)"
			continue
		fi
		if [ "${MOVES:-}" = toggle ]; then # the saber turned off, then on, standing
			echo "weapon 1"; echo "wait $(frames 1500)"; echo "weapon 1"; echo "wait $(frames 1700)"
			continue
		fi
		if [ "${MOVES:-}" = save ]; then # a save and its load, then a swing
			echo "save t75"; echo "wait $(frames 1000)"; echo "load t75"; echo "wait $(frames 1500)"
			echo "+attack"; echo "wait $(frames 300)"; echo "-attack"; echo "wait $(frames 400)"
			continue
		fi
		if [ "${MOVES:-}" = speed ]; then # the force speed (its slow motion: the cgame runs the saber's trace), the saber swung forward
			echo "force_speed"; echo "wait $(frames 200)"
			echo "+forward"; echo "+attack"; echo "wait $(frames 600)"; echo "-attack"; echo "-forward"; echo "wait $(frames 400)"
			echo "+attack"; echo "+moveleft"; echo "wait $(frames 600)"; echo "-attack"; echo "-moveleft"; echo "wait $(frames 1400)"
			continue
		fi
		if [ "${MOVES:-}" = still ]; then
			echo "wait $(frames 3200)"
			continue
		fi
		echo "+forward"; echo "wait $(frames 800)"
		echo "+moveleft"; echo "wait $(frames 300)"; echo "-moveleft"
		echo "+moveup"; echo "wait $(frames 50)"; echo "-moveup"; echo "wait $(frames 400)"
		echo "+attack"; echo "wait $(frames 300)"; echo "-attack"
		echo "+right"; echo "wait $(frames 300)"; echo "-right"
		echo "+moveright"; echo "wait $(frames 300)"; echo "-moveright"
		echo "-forward"
		echo "+back"; echo "wait $(frames 300)"; echo "-back"
		echo "+left"; echo "wait $(frames 200)"; echo "-left"
		echo "+attack"; echo "+moveleft"; echo "wait $(frames 250)"; echo "-attack"; echo "-moveleft"
	done
	[ -z "${NOLOG:-}" ] && echo "posetruth" && echo "posedrawn"
	echo "wait $(frames 500)"
	echo "quit"
} > "$HOME_DIR/base/session.cfg"

export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
cd "$BIN" || exit 1
timeout $(( SECONDS_PLAY + 120 )) ${PREFIX:-} "./$EXE" +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 ${FAST:++set fixedtime $(( 1000 / FPS )) +set com_debugSeed ${SEED:-7}} \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +exec session.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit $?"
ls -la "$HOME_DIR/base/"*.txt 2>/dev/null
