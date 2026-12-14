#!/bin/bash
# The renderer's models' and images' caches of a multiplayer client on a dedicated server that changes its map (plan
# step 34, decision 13): the dedicated server (the bin folder's modernjkded.x86_64.exe) on PORT (29171) with saber
# bots, the client connected to it over UDP, the server's maps changed one after the other by rcon; once each map runs,
# the client's modelcacheinfo and imagecacheinfo print its caches' totals, and CL_InitCGame the time its cgame took to
# load. The client is silent, its window shown without taking the focus.
# usage: [POOL=<megabytes>] [SHOTS=1] model_cache_levels.sh <bin folder> <home folder> [map...]; POOL sets the client's
# r_modelpoolmegs (20 by default), past which a level's end frees the models of the levels before; SHOTS=1 takes a
# screenshot of the game once each map runs (in <home folder>/base/screenshots); ZONE=1 (plan step 38, part 0) prints the
# zone's tags (zone_details) of the client, then of the server by rcon, at the half and at the end of each map's play,
# each block after an "echo ZONE client" or "rcon echo ZONE server" line, then makes a vid_restart and prints the
# client's again; the processes' memory peaks are written to <home folder>/peak_memory.txt (../memory/peak_memory.ps1)
# then:  grep -a -o "CL_InitCGame: .* seconds\|[0-9]* bytes total.*\|[0-9]* Images. .* texels" <home folder>/base/qconsole.log
set -u
BIN=$1
HOME_DIR=$2
shift 2
MAPS=${*:-mp/ffa1 mp/ffa2 mp/ffa3 mp/ffa4 mp/ffa5 mp/duel1 mp/ffa1 mp/ffa2}
GAME="E:/Jeux/Jedi Academy default - ModernJK"
PORT=${PORT:-29171}
FPS=125
frames() { echo $(( $1 * FPS / 1000 )); }
HERE=$(cd "$(dirname "$0")" && pwd)
# a map played <milliseconds>; with ZONE=1 the client's and the server's zone printed at its half and at its end
play() {
	if [ "${ZONE:-0}" = 1 ]; then
		for _ in 1 2; do
			echo "wait $(frames $(( $1 / 2 )))"
			echo "echo ZONE client"
			echo "zone_details"
			echo "rcon echo ZONE server"
			echo "rcon zone_details"
		done
	else
		echo "wait $(frames "$1")"
	fi
}

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base" "$HOME_DIR/server/base"
cp "$BIN/cgamex86_64.dll" "$BIN/jampgamex86_64.dll" "$BIN/uix86_64.dll" "$HOME_DIR/base/"
cp "$BIN/jampgamex86_64.dll" "$HOME_DIR/server/base/"
: > "$HOME_DIR/base/modernjk.cfg" # the game's defaults, not the machine's settings
: > "$HOME_DIR/server/base/modernjk_server.cfg"
read -ra maps <<< "$MAPS"
{
	echo "set com_maxfps $FPS"
	echo "set com_maxfpsUnfocused 0"
	echo "set rconpassword session"
	echo "connect 127.0.0.1:$PORT"
	echo "wait $(frames 8000)"
	for b in Reborn Jedi Desann Tavion Alora Cultist; do echo "rcon addbot $b 4"; done
	play 6000
	echo "modelcacheinfo"
	echo "imagecacheinfo"
	[ "${SHOTS:-0}" = 1 ] && echo "screenshot"
	for m in "${maps[@]:1}"; do
		echo "rcon map $m"
		play 12000
		echo "modelcacheinfo"
		echo "imagecacheinfo"
		[ "${SHOTS:-0}" = 1 ] && echo "screenshot"
	done
	if [ "${ZONE:-0}" = 1 ]; then
		echo "vid_restart"
		echo "wait $(frames 8000)"
		echo "echo ZONE client after vid_restart"
		echo "zone_details"
		echo "modelcacheinfo"
	fi
	echo "rcon quit"
	echo "wait $(frames 1000)"
	echo "quit"
} > "$HOME_DIR/base/session.cfg"

export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
if [ "${ZONE:-0}" = 1 ]; then
	powershell -NoProfile -File "$(cygpath -w "$HERE/../memory/peak_memory.ps1")" -Bin "$(cygpath -w "$BIN")" -Names modernjk.x86_64,modernjkded.x86_64 \
		-Out "$(cygpath -w "$HOME_DIR/peak_memory.txt")" &
	PEAK=$!
fi
cd "$BIN" || exit 1
# under lldb, as gamestats_windows.sh runs it: the clang dedicated server crashes without a console
_NO_DEBUG_HEAP=1 lldb -b -o run -- ./modernjkded.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR/server")" \
	+set net_port "$PORT" +set logfile 2 +set rconpassword session +set sv_maxclients 12 +set g_gametype 0 +set fraglimit 0 +set timelimit 0 \
	+set com_debugSeed 7 +devmap "${maps[0]}" > "$HOME_DIR/server/lldb.txt" 2>&1 &
timeout $(( ${#maps[@]} * 12 + 120 )) ./modernjk.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +set r_modelpoolmegs "${POOL:-20}" +exec session.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit $?"
# the server left by an rcon quit that did not come: stopped by its home folder
powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='modernjkded.x86_64.exe'\" | Where-Object { \$_.CommandLine -like '*$(cygpath -m "$HOME_DIR/server")*' } | ForEach-Object { Stop-Process -Id \$_.ProcessId -Force }" > /dev/null 2>&1
if [ "${ZONE:-0}" = 1 ]; then
	wait "$PEAK"
fi
