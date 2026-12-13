#!/bin/bash
# A listen server where the player takes two models whose meshes name the same missing animation, one after the other:
# the game goes on (SESSION_END in qconsole.log) with both refused, each with its warning
# usage: missing_animation.sh <bin folder> <home folder> (plan step 34, decision 5: a model that did not load, asked again)
set -u
BIN=$1
HOME_DIR=$2
GAME="E:/Jeux/Jedi Academy default - ModernJK"
S=$(dirname "$0")
rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base"
cp "$BIN/cgamex86_64.dll" "$BIN/jampgamex86_64.dll" "$BIN/uix86_64.dll" "$HOME_DIR/base/"
: > "$HOME_DIR/base/modernjk.cfg"
python -I "$S/missing_animation_pk3.py" "$GAME/base" "$(cygpath -m "$HOME_DIR/base/zz_missing_animation.pk3")"
printf '%b' "set com_maxfpsUnfocused 0\nset g_gametype 0\ndevmap mp/ffa3\nwait 500\nteam free\nwait 200\nmodel missinganim1\nwait 300\nmodel missinganim2\nwait 300\nmodel kyle\nwait 300\necho SESSION_END\nquit\n" > "$HOME_DIR/base/session.cfg"
export SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0 SDL_WINDOW_ACTIVATE_WHEN_RAISED=0
cd "$BIN" && timeout 120 ./modernjk.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$(cygpath -m "$HOME_DIR")" +set s_initsound 0 \
	+set logfile 2 +set r_displayState 0 +set r_windowWidth 640 +set r_windowHeight 480 +set sensitivity 0 +exec session.cfg > "$HOME_DIR/stdout.txt" 2>&1
echo "exit code $?"
