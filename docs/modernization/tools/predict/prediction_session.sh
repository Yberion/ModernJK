#!/bin/bash
# A scripted multiplayer session for the measures of the prediction and the interpolation: a listen server on a map with
# saber bots, the player running, strafing, jumping, turning and attacking among them, the packets delayed on the loopback
# (net_delaysim each way, net_jittersim at random), the client silent and its window not taking the focus. Over the
# scripted part the cgame's predictmiss, the server's posetruth and enttruth and the cgame's posedrawn and entdrawn write
# their files, in the home folder's base: predictmiss.txt (docs/modernization/tools/predict/ps_fields.sh names its
# fields), posetruth.txt and posedrawn.txt (docs/modernization/tools/predict/pose_cmp.py compares them), enttruth.txt and
# entdrawn.txt (docs/modernization/tools/predict/ent_cmp.py compares them).
# Usage: prediction_session.sh <bin folder> <home folder> [delay ms each way, 25] [jitter ms, 0] [frames per second, 125]
#        [seconds of play, 40] [map, mp/ffa3] [bots, 8]; EXTRA="<cvar> <value>;..." sets more once the map runs; BOTNAMES="<name> ..." the bots; GAMETYPE the game type (0); SETUP="<command>;..." run before the measure; MOVES=lift, duel, slope, shoot, watch or ride; WEAPONS=1 every weapon and force power
set -u
BIN=$1
HOME_DIR=$2
DELAY=${3:-25}
JITTER=${4:-0}
FPS=${5:-125}
SECONDS_PLAY=${6:-40}
MAP=${7:-mp/ffa3}
BOTS=${8:-8}
GAME="E:/Jeux/Jedi Academy default - ModernJK"

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base"
cp "$BIN/cgamex86_64.dll" "$BIN/jampgamex86_64.dll" "$BIN/uix86_64.dll" "$HOME_DIR/base/"
: > "$HOME_DIR/base/modernjk.cfg" # the game's defaults, not the machine's settings

# a wait of $1 ms: a client frame runs the command buffer twice (Com_Frame, before the server's frame and the client's),
# so a wait counts half frames
frames() { echo $(( $1 * FPS / 500 > 0 ? $1 * FPS / 500 : 1 )); }
{
	echo "set com_maxfps $FPS"
	echo "set com_maxfpsUnfocused 0"
	echo "set sv_maxclients 20"
	echo "set g_gametype ${GAMETYPE:-0}" # GAMETYPE: 3 for a duel, where every clash may lock the sabers
	echo "set fraglimit 0"
	echo "set timelimit 0"
	if [ "${WEAPONS:-}" = 1 ]; then # the missiles: the bots shoot with what they pick up
		echo "set g_weaponDisable 0"
		echo "set g_forcePowerDisable 0"
	else
		echo "set g_weaponDisable 524279"
		echo "set g_forcePowerDisable 163837"
	fi
	echo "set g_saberLocking 0"
	echo "set g_privateDuel 0"
	echo "set com_debugSeed 7"
	echo "set net_delaysim $DELAY"
	echo "set net_jittersim $JITTER"
	echo "devmap $MAP"
	echo "wait $(frames 6000)"
	# EXTRA: more settings once the map runs (cheat cvars, the cgame's), "<cvar> <value>" separated by ";" (the switches of an A/B)
	IFS=';' read -ra extra <<< "${EXTRA:-}"
	for c in "${extra[@]}"; do echo "set $c"; done
	echo "team free"
	echo "wait $(frames 2000)"
	echo "togglemenu"
	echo "wait $(frames 2000)"
	# BOTNAMES: the bots' names, taken in turn (Alora fights with two sabers)
	read -ra names <<< "${BOTNAMES:-Reborn Jedi Reborn Desann Reborn Tavion Jedi Alora Cultist Reborn Jedi Reborn Cultist Reborn Jedi Cultist}"
	for (( i = 0; i < BOTS; i++ )); do echo "addbot ${names[i % ${#names[@]}]} 4"; done
	echo "wait $(frames 3000)"
	# SETUP: console commands once the bots are in, separated by ";" (setviewpos onto a mover), each followed by 500 ms;
	# "wait <ms>" waits that long instead, a command ending with "!" is not followed by a wait (a jump, then a spawn at
	# its top: "+moveup!;wait 250;npc spawn vehicle x-wing")
	IFS=';' read -ra setup <<< "${SETUP:-}"
	for c in "${setup[@]}"; do
		if [[ "$c" =~ ^wait\ ([0-9]+)$ ]]; then echo "wait $(frames "${BASH_REMATCH[1]}")"
		elif [[ "$c" == *! ]]; then echo "${c%!}"
		else echo "$c"; echo "wait $(frames 500)"; fi
	done
	echo "predictmiss"
	echo "posetruth"
	echo "posedrawn"
	echo "enttruth"
	echo "entdrawn"
	# one round of moves lasts 3.2 s; MOVES=lift: short jumps and steps that come back, to stay on a mover
	for (( r = 0; r < SECONDS_PLAY * 10 / 32; r++ )); do
		if [ "${MOVES:-}" = lift ]; then
			echo "wait $(frames 700)"; echo "+moveup"; echo "wait $(frames 50)"; echo "-moveup"; echo "wait $(frames 800)"
			echo "+moveleft"; echo "wait $(frames 150)"; echo "-moveleft"; echo "wait $(frames 400)"
			echo "+moveright"; echo "wait $(frames 150)"; echo "-moveright"; echo "wait $(frames 400)"
			echo "+moveup"; echo "+forward"; echo "wait $(frames 50)"; echo "-moveup"; echo "-forward"; echo "wait $(frames 500)"
			continue
		fi
		if [ "${MOVES:-}" = slope ]; then # standing in place, turning by a quarter of a turn: the slope's animations
			echo "+right"; echo "wait $(frames 650)"; echo "-right"; echo "wait $(frames 950)"
			echo "+right"; echo "wait $(frames 650)"; echo "-right"; echo "wait $(frames 950)"
			continue
		fi
		if [ "${MOVES:-}" = watch ]; then # no move: a spectator following a bot (SETUP "team spectator;follow 1"), a scenario
			echo "wait $(frames 3200)"
			continue
		fi
		if [ "${MOVES:-}" = shoot ]; then # a weapon given by SETUP ("give all;weapon 5"), cg_testChase 1: the attack held, strafing
			echo "+attack"; echo "+moveleft"; echo "wait $(frames 800)"; echo "-moveleft"
			echo "+moveright"; echo "wait $(frames 800)"; echo "-moveright"
			echo "+forward"; echo "wait $(frames 800)"; echo "-forward"
			echo "+back"; echo "wait $(frames 800)"; echo "-back"; echo "-attack"
			continue
		fi
		if [ "${MOVES:-}" = ride ]; then # a vehicle boarded by SETUP, steered by cg_testOrbit: forward held; a brake every other round, the
			# alternate attack otherwise (a speeder's turbo; RIDE_ALT=0 none, RIDE_STRAFE=1 a strafe to the right in its place;
			# RIDE_UP=1 the jump held the first second of each round)
			echo "+forward"
			if [ "${RIDE_UP:-0}" = 1 ]; then # the jump held 1 s with forward: a fighter's take-off and climb
				echo "+moveup"; echo "wait $(frames 1000)"; echo "-moveup"; echo "wait $(frames 600)"
			else
				echo "wait $(frames 1600)"
			fi
			if (( r % 2 )); then
				echo "-forward"; echo "+back"; echo "wait $(frames 400)"; echo "-back"; echo "+forward"; echo "wait $(frames 1200)"
			elif [ "${RIDE_STRAFE:-0}" = 1 ]; then
				echo "+moveright"; echo "wait $(frames 1000)"; echo "-moveright"; echo "wait $(frames 600)"
			elif [ "${RIDE_ALT:-1}" = 1 ]; then
				echo "+altattack"; echo "wait $(frames 200)"; echo "-altattack"; echo "wait $(frames 1400)"
			else
				echo "wait $(frames 1600)"
			fi
			echo "-forward"
			continue
		fi
		if [ "${MOVES:-}" = duel ]; then # with cg_testChase 1 and bot_honorableduelacceptance 1: the saber put away, a bot accepts
			echo "sv_saberswitch"; echo "wait $(frames 500)"; echo "engage_duel"; echo "wait $(frames 1500)"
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
	echo "predictmiss"
	echo "posetruth"
	echo "posedrawn"
	echo "enttruth"
	echo "entdrawn"
	echo "wait $(frames 500)"
	echo "quit"
} > "$HOME_DIR/base/session.cfg"

export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
cd "$BIN" || exit 1
timeout $(( SECONDS_PLAY + 120 )) ./modernjk.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +exec session.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit $?"
ls -la "$HOME_DIR/base/"*.txt 2>/dev/null
