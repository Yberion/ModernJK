#!/bin/bash
# Plays a demo with a fixed frame time and writes the cgame's posedrawn.txt over it: the paired measure of a change of
# the drawing. Each build plays the same snapshots at the same drawn times (two plays of one build write the same file,
# byte for byte), and pose_cmp.py compares its file with the server's posetruth.txt written while the demo was
# recorded. The demo is recorded by prediction_session.sh with SETUP="record <name>" and EXTRA="...;com_demoAllSnapshots 1"
# (a demo keeps one snapshot in two otherwise, so that an animation change would show up to a tick late); it is then in
# <home folder>/base/demos/<name>.dm_26 and the server's poses in <home folder>/base/posetruth.txt.
# The client is silent and its window does not take the focus.
# Usage: pose_demo.sh <bin folder> <home folder> <demo file> [frame msec, 8] [seconds to write, 40]; CGAME=<dll> plays
# with another build's cgame (the A/B of a change, each build's cgame kept); EXTRA="<cvar> <value>;..." sets more before
# the demo starts
set -u
BIN=$1
HOME_DIR=$2
DEMO=$3
MSEC=${4:-8}
SECONDS_PLAY=${5:-40}
GAME="E:/Jeux/Jedi Academy default - ModernJK"

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base/demos"
cp "${CGAME:-$BIN/cgamex86_64.dll}" "$HOME_DIR/base/cgamex86_64.dll"
cp "$BIN/jampgamex86_64.dll" "$BIN/uix86_64.dll" "$HOME_DIR/base/"
cp "$DEMO" "$HOME_DIR/base/demos/play.dm_26"
: > "$HOME_DIR/base/modernjk.cfg" # the game's defaults, not the machine's settings

# a wait of $1 ms: a frame runs the command buffer twice, so a wait counts half frames
FPS=$((1000 / MSEC))
wait_ms() { echo "wait $(($1 * FPS / 500 > 0 ? $1 * FPS / 500 : 1))"; }
{
	echo "set com_maxfps $FPS"
	echo "set com_maxfpsUnfocused 0"
	echo "set fixedtime $MSEC"
	IFS=';' read -ra extra <<< "${EXTRA:-}"
	for c in "${extra[@]}"; do echo "set $c"; done
	echo "demo play"
	wait_ms 300
	echo "posedrawn"
	wait_ms $((SECONDS_PLAY * 1000))
	echo "posedrawn"
	wait_ms 500
	echo "quit"
} > "$HOME_DIR/base/play.cfg"

export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
cd "$BIN" || exit 1
timeout $((SECONDS_PLAY + 90)) ./modernjk.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +exec play.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit $?"
ls -la "$HOME_DIR/base/posedrawn.txt" 2>/dev/null
