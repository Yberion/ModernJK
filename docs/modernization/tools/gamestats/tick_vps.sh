#!/bin/bash
# The server's tick of two Linux builds on the VPS, each with its own game module: one server at a time, 16 bots, fast
# mode, 3 minutes, seed 5, on mp/ffa3, mp/ctf5 and mp/ffa2, the builds alternated, two rounds (keep the lower of the
# two per game: the VPS's host steals time). Prints "<map> <build> round <r> <us a tick> <hash>"; the hash of the
# game's statistics is the same for a build's two rounds when the game replays.
# Usage: [REF_DED=<server>] [REF_MOD=<game module>] [NEW_DED=<server>] [NEW_MOD=<game module>] bash tick_vps.sh
#   the defaults: the reference in /home/debian/tick/pre, the build of the day where the scenarios take it
#   (/home/debian/server/modernjkded.x86_64, /home/debian/gamestats/jampgamex86_64.so); gamestats.sh and
#   gamestats_cfg.sh beside this script, the game's pk3 in /home/debian/server/base
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
BASE=/home/debian/server
declare -A DED=([ref]=${REF_DED:-/home/debian/tick/pre/modernjkded.x86_64} [new]=${NEW_DED:-$BASE/modernjkded.x86_64})
declare -A MOD=([ref]=${REF_MOD:-/home/debian/tick/pre/jampgamex86_64.so} [new]=${NEW_MOD:-$HERE/jampgamex86_64.so})
OUT=${GAMESTATS_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/gamestats}
for round in 1 2; do
	for map in ffa3 ctf5 ffa2; do
		for b in ref new; do
			t="tkv_${b}_${map}_$round"
			SEED=5 FAST=1 MAP=mp/$map bash "$HERE/gamestats.sh" "${DED[$b]}" "$BASE" "${MOD[$b]}" 3 "$t" > /dev/null
			log="$OUT/$t/base/qconsole_server.log"
			us=$(grep -a -o 'server frames [0-9]*, [0-9.]* us each' "$log" | tail -1 | awk '{print $4}')
			h=$(grep -a "game statistics" "$log" | tail -1 | cut -d' ' -f3- | md5sum | cut -c1-8)
			echo "$map $b round $round $us $h"
		done
	done
done
