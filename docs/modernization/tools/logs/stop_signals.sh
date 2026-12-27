#!/usr/bin/env bash
# The Linux dedicated server stopped by each signal that asks it to: it must quit in order (status 0, the players told, the
# games' log closed by its last line). Five servers at the same time, about 20 seconds.
# Run from anywhere: stop_signals.sh [bin folder, build/linux-gcc-release/bin] [Jedi Academy's game folder, build/gamedata/ja]
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
BIN=$(cd "${1:-$ROOT/build/linux-gcc-release/bin}" && pwd) || exit 1
GAME=${2:-$ROOT/build/gamedata/ja}
OUT=$(mktemp -d)

stop() { # signal, port, "nohup" for a server that must go on after it
	local home=$OUT/$1$3 log status=0
	mkdir -p "$home/base"
	cp "$BIN/jampgamex86_64.so" "$home/base"
	# a script starts its background programs with SIGINT and SIGQUIT ignored, which the server keeps: put back here
	( cd "$BIN" && exec env --default-signal=INT,QUIT $3 ./modernjkded.x86_64 +set fs_basepath "$GAME" +set fs_homepath "$home" +set logfile 1 +set net_port "$2" \
		+set sv_master1 "" +set sv_master2 "" +map mp/ffa3 ) < /dev/null > "$home/out.txt" 2>&1 &
	local pid=$!
	for (( i = 0; i < 300; i++ )); do
		grep -q InitGame "$home/base/games.log" 2> /dev/null && break
		sleep 0.2
	done
	sleep 3
	kill -s "$1" "$pid"
	if [ -n "$3" ]; then
		sleep 2
		kill -0 "$pid" 2> /dev/null && echo "ok    $1 with $3: goes on" || echo "FAIL  $1 with $3: stopped"
		kill -s TERM "$pid"
		wait "$pid" 2> /dev/null
		return
	fi
	( sleep 20; kill -s KILL "$pid" 2> /dev/null ) &
	local watchdog=$!
	wait "$pid" 2> /dev/null || status=$?
	kill "$watchdog" 2> /dev/null
	log=$(tail -2 "$home/base/games.log" 2> /dev/null | head -1)
	if [ "$status" = 0 ] && [[ "$log" == *ShutdownGame* ]]; then
		echo "ok    $1: status 0, games.log closed"
	else
		echo "FAIL  $1: status $status, games.log ends by '$log' ($home)"
	fi
}

stop INT 29171 &
stop TERM 29172 &
stop HUP 29173 &
stop QUIT 29174 &
stop HUP 29175 nohup &
wait
