#!/bin/bash
# The free games of a build, for the saber's balance (plan step 24's decisions 88 and 110): 16 saber bots, 3 minutes in
# fast mode, on mp/ffa3, mp/ctf5 and mp/ffa2, the ten servers of a map at once with the seeds 100 to 109
# (gamestats_windows.sh); the runs in <out folder>/gs_fg_<map>_<seed>. Two builds compared with gamestats_agg.py
# (their runs copied into one folder under two tags' names), per minute.
# Usage (Windows, Git Bash): free_games.sh <out folder> <bin folder: modernjkded.x86_64.exe and jampgamex86_64.dll>
set -u
OUT=$1
BIN=$2
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$OUT"
mkdir -p "$OUT"
for map in ffa3 ctf5 ffa2; do
	tags=()
	for s in 0 1 2 3 4 5 6 7 8 9; do
		tags+=("fg_${map}_$s|$(cygpath -m "$BIN")/jampgamex86_64.dll")
	done
	BUILD=$BIN GAMESTATS_DIR="$OUT" SEED=100 FAST=1 MAP=mp/$map bash "$HERE/gamestats_windows.sh" 3 "${tags[@]}" > /dev/null 2>&1
done
echo "$(ls "$OUT" | grep -c '^gs_fg_') runs in $OUT"
