#!/bin/bash
# tickbench.sh <map> <minutes> <walks...>: one batch, 3 servers per walk (TMP_WALK), 16 bots, SEED=5, fast mode, the
# worktree's server; prints each server's "server CPU" line and the gamestats line's hash.
set -u
MAP="$1"
MIN="$2"
shift 2
B=E:/Git/jka/ModernJK_bsp/build/windows-clang-release/bin
S="${SCR:?set SCR to a work folder}"
cd /e/Git/jka/ModernJK
tag=$(basename "$MAP")
for w in "$@"; do
	( TMP_WALK=$w MAP=$MAP SEED=5 FAST=1 BUILD=$B bash docs/modernization/tools/gamestats/gamestats_windows.sh "$MIN" \
		"tb_${tag}_w${w}a|$B/jampgamex86_64.dll" "tb_${tag}_w${w}b|$B/jampgamex86_64.dll" "tb_${tag}_w${w}c|$B/jampgamex86_64.dll" \
		> "$S/tb_${tag}_w$w.txt" 2>&1 ) &
done
wait
for w in "$@"; do
	for x in a b c; do
		f="${GAMESTATS_DIR:-C:/Users/$USERNAME/AppData/Local/Temp/gamestats}/gs_tb_${tag}_w${w}${x}/base/qconsole_server.log"
		cpu=$(grep -a "server CPU" "$f" | tail -1 | sed 's/.*server frames [0-9]*, \([0-9.]*\) us each.*game frames [0-9]*, \([0-9.]*\) us each.*bot frames [0-9]*, \([0-9.]*\) us each.*/frame \1 game \2 bots \3/')
		stats=$(grep -a "game statistics" "$f" | tail -1 | sed 's/^[0-9-]* [0-9:]* //' | md5sum | cut -c1-8)
		echo "walk $w $x: $cpu stats $stats"
	done
done
