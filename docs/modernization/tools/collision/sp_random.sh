#!/bin/bash
# The single player's collision before the library against the library on calls drawn at random (step 24 part 4,
# decision 49), every map of Jedi Academy's and Jedi Outcast's lists: collision_replay_sp (or _jo) draws the calls and
# writes the single player's results as a recording, collision_replay compares them with the multiplayer's collision
# before the library, classes each difference, then explains the library against the multiplayer's as for its own
# recordings. One line per map and comparison in <out>/summary.txt, each map's whole output beside it.
# usage: sp_random.sh <bin folder> <out folder> [calls] [seed]
# example: sp_random.sh build/windows-clang-release/bin build/collision/sp/random 100000 1
set -e
BIN=$1
OUT=$2
CALLS=${3:-100000}
SEED=${4:-1}
mkdir -p "$OUT"
: > "$OUT/summary.txt"
for game in ja jo; do
	tool=collision_replay_sp
	[ $game = jo ] && tool=collision_replay_jo
	while read -r map; do
		name=$(basename "$map" .bsp)
		"$BIN/$tool.exe" "$map" --random "$CALLS" "$SEED" "$OUT/${game}_$name.trc" > /dev/null
		"$BIN/collision_replay.exe" "$map" "$OUT/${game}_$name.trc" --oracle > "$OUT/${game}_$name.txt" 2>&1 || echo "$game $name: collision_replay failed" >> "$OUT/summary.txt"
		grep -E "^the single player against|^part 2:|^part 6's fixes|^oracle:" "$OUT/${game}_$name.txt" | sed "s|^|$game $name: |" >> "$OUT/summary.txt"
		rm -f "$OUT/${game}_$name.trc"
	done < "build/collision/$game-maps.txt"
done
echo "unexplained:"
grep -E "[1-9][0-9]* unexplained|failed" "$OUT/summary.txt" || echo "none"
