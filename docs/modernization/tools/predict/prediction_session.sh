#!/bin/bash
# A scripted multiplayer session for the measures of the prediction and the interpolation: a listen server on a map with
# saber bots, the player running, strafing, jumping, turning and attacking among them, the packets delayed on the loopback
# (net_delaysim each way, net_jittersim at random), the client silent and its window not taking the focus. Over the
# scripted part the cgame's predictmiss, the server's posetruth and enttruth and the cgame's posedrawn and entdrawn write
# their files, in the home folder's base: predictmiss.txt (docs/modernization/tools/predict/ps_fields.sh names its
# fields), posetruth.txt and posedrawn.txt (docs/modernization/tools/predict/pose_cmp.py compares them), enttruth.txt and
# entdrawn.txt (docs/modernization/tools/predict/ent_cmp.py compares them), and the cgame's extrapmiss its extrapmiss.txt (the other
# players' extrapolation against the later snapshots). The client's netstats and the server's
# svnetstats print the clocks over the same part in qconsole.log (the drawn delay, the input margin, the commands).
# Usage: prediction_session.sh <bin folder> <home folder> [delay ms each way, 25] [jitter ms, 0] [frames per second, 125]
#        [seconds of play, 40] [map, mp/ffa3] [bots, 8]; EXTRA="<cvar> <value>;..." sets more once the map runs; BOTNAMES="<name> ..." the bots; GAMETYPE the game type (0); SETUP="<command>;..." run before the measure; MOVES=lift, duel, slope, shoot, watch or ride; WEAPONS=1 every weapon and force power
#        DEDICATED=1: a dedicated server (the bin folder's modernjkded.x86_64.exe) on PORT (29170) and the client connected
#        to it over UDP, each delaying what it receives by the delay and the jitter, so that the server's ticks do not
#        follow the client's frames, as on a real server: the server's commands go by rcon (EXTRA's settings both ways,
#        SETUP's commands on the client: "rcon <command>" for the server's), its files in <home folder>/server/base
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
DEDICATED=${DEDICATED:-0}
PORT=${PORT:-29170}

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base"
cp "$BIN/cgamex86_64.dll" "$BIN/jampgamex86_64.dll" "$BIN/uix86_64.dll" "$HOME_DIR/base/"
: > "$HOME_DIR/base/modernjk.cfg" # the game's defaults, not the machine's settings

# the server's settings: set before the map on a listen server, on the dedicated server's command line
GAME_SETTINGS=(sv_maxclients 20 g_gametype "${GAMETYPE:-0}" fraglimit 0 timelimit 0 g_saberLocking 0 g_privateDuel 0 com_debugSeed 7
	net_delaysim "$DELAY" net_jittersim "$JITTER") # GAMETYPE: 3 for a duel, where every clash may lock the sabers
if [ "${WEAPONS:-}" = 1 ]; then # the missiles: the bots shoot with what they pick up
	GAME_SETTINGS+=(g_weaponDisable 0 g_forcePowerDisable 0)
else
	GAME_SETTINGS+=(g_weaponDisable 524279 g_forcePowerDisable 163837)
fi

# a wait of $1 ms: a client frame runs the command buffer twice (Com_Frame, before the server's frame and the client's),
# so a wait counts half frames
frames() { echo $(( $1 * FPS / 500 > 0 ? $1 * FPS / 500 : 1 )); }
# a server's command: by rcon to a dedicated server
sv() { if [ "$DEDICATED" = 1 ]; then echo "rcon $*"; else echo "$*"; fi; }
{
	echo "set com_maxfps $FPS"
	echo "set com_maxfpsUnfocused 0"
	if [ "$DEDICATED" = 1 ]; then
		echo "set net_delaysim $DELAY"
		echo "set net_jittersim $JITTER"
		echo "set com_debugSeed 7"
		echo "set rconpassword session"
		echo "connect 127.0.0.1:$PORT"
	else
		for (( i = 0; i < ${#GAME_SETTINGS[@]}; i += 2 )); do echo "set ${GAME_SETTINGS[i]} ${GAME_SETTINGS[i + 1]}"; done
		echo "devmap $MAP"
	fi
	echo "wait $(frames 6000)"
	# EXTRA: more settings once the map runs (cheat cvars, the cgame's), "<cvar> <value>" separated by ";" (the switches of an A/B)
	IFS=';' read -ra extra <<< "${EXTRA:-}"
	for c in "${extra[@]}"; do
		echo "set $c"
		if [ "$DEDICATED" = 1 ]; then echo "rcon set $c"; fi
	done
	echo "team free"
	echo "wait $(frames 2000)"
	echo "togglemenu"
	echo "wait $(frames 2000)"
	# BOTNAMES: the bots' names, taken in turn (Alora fights with two sabers)
	read -ra names <<< "${BOTNAMES:-Reborn Jedi Reborn Desann Reborn Tavion Jedi Alora Cultist Reborn Jedi Reborn Cultist Reborn Jedi Cultist}"
	for (( i = 0; i < BOTS; i++ )); do sv "addbot ${names[i % ${#names[@]}]} 4"; done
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
	sv posetruth
	echo "posedrawn"
	sv enttruth
	echo "entdrawn"
	echo "extrapmiss"
	# the statistics since the connection printed and reset, once the frame that opened the files is past: its length
	# (more than an interval) delayed a command after its tick, which the statistics counted
	echo "wait $(frames 200)"
	echo "netstats"
	sv svnetstats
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
	echo "netstats" # the scripted part's
	sv svnetstats
	echo "predictmiss"
	sv posetruth
	echo "posedrawn"
	sv enttruth
	echo "entdrawn"
	echo "extrapmiss"
	echo "wait $(frames 500)"
	if [ "$DEDICATED" = 1 ]; then echo "rcon quit"; echo "wait $(frames 500)"; fi
	echo "quit"
} > "$HOME_DIR/base/session.cfg"

export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
cd "$BIN" || exit 1
if [ "$DEDICATED" = 1 ]; then
	mkdir -p "$HOME_DIR/server/base"
	cp "$BIN/jampgamex86_64.dll" "$HOME_DIR/server/base/"
	: > "$HOME_DIR/server/base/modernjk_server.cfg"
	args=()
	for (( i = 0; i < ${#GAME_SETTINGS[@]}; i += 2 )); do args+=(+set "${GAME_SETTINGS[i]}" "${GAME_SETTINGS[i + 1]}"); done
	# under lldb, as gamestats_windows.sh runs it: the clang dedicated server crashes without a console
	_NO_DEBUG_HEAP=1 lldb -b -o run -- ./modernjkded.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR/server")" \
		+set net_port "$PORT" +set logfile 2 +set rconpassword session "${args[@]}" +devmap "$MAP" > "$HOME_DIR/server/lldb.txt" 2>&1 &
fi
timeout $(( SECONDS_PLAY + 120 )) ./modernjk.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +exec session.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit $?"
if [ "$DEDICATED" = 1 ]; then # the server left by an rcon quit that did not come: stopped by its home folder
	powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='modernjkded.x86_64.exe'\" | Where-Object { \$_.CommandLine -like '*$(cygpath -m "$HOME_DIR/server")*' } | ForEach-Object { Stop-Process -Id \$_.ProcessId -Force }" > /dev/null 2>&1
fi
ls -la "$HOME_DIR/base/"*.txt 2>/dev/null
