#!/bin/bash
# The server's tick of two Windows builds, each with its own game module: one server at a time on logical core 20
# (pin_servers.ps1), 16 bots, fast mode, 3 minutes, seed 5, on mp/ffa3, mp/ctf5 and mp/ffa2, the builds alternated.
# The machine quiet, the virtual machines off. Prints "<map> <build> <us a tick> <hash>"; the hash of the game's
# statistics tells whether the two builds played the same game.
# Usage (Git Bash): REF_BIN=<folder> [NEW_BIN=<folder>] OUT=<work folder> tick_windows.sh
#   REF_BIN, NEW_BIN  the folders holding modernjkded.x86_64.exe and jampgamex86_64.dll (NEW_BIN: this repository's
#                     build/windows-clang-release/bin)
# Example (the code before plan step 24, from a worktree of its commit, against this tree):
#   REF_BIN=/e/Git/jka/ModernJK_pre24/build/windows-clang-release/bin OUT=/c/tmp/tick bash tick_windows.sh
set -u
OUT=${OUT:?}
HERE=$(cd "$(dirname "$0")" && pwd)
declare -A BIN=([ref]=${REF_BIN:?} [new]=${NEW_BIN:-$HERE/../../../../build/windows-clang-release/bin})
mkdir -p "$OUT"
stop="$(cygpath -w "$OUT")\\stop_pin"
powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$HERE/pin_servers.ps1")" -Stop "$stop" &
watcher=$!
for map in ffa3 ctf5 ffa2; do
	for b in ref new; do
		t="tk_${b}_$map"
		BUILD=$(cygpath -m "${BIN[$b]}") GAMESTATS_DIR=$(cygpath -m "$OUT") SEED=5 FAST=1 MAP=mp/$map \
			bash "$HERE/gamestats_windows.sh" 3 "$t|$(cygpath -m "${BIN[$b]}")/jampgamex86_64.dll" > /dev/null
		log="$OUT/gs_$t/base/qconsole_server.log"
		us=$(grep -a -o 'server frames [0-9]*, [0-9.]* us each' "$log" | tail -1 | awk '{print $4}')
		h=$(grep -a "game statistics" "$log" | tail -1 | cut -d' ' -f3- | md5sum | cut -c1-8)
		echo "$map $b $us $h"
	done
done
: > "$OUT/stop_pin"
wait "$watcher" 2> /dev/null
rm -f "$OUT/stop_pin"
