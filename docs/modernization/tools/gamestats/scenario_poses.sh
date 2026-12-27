#!/bin/bash
# Explains a scenario's golden difference: runs one scenario's server alone with two game modules (the build of the day
# and a build with the change turned off), each writing the server's poses from the map's start (the command posetruth,
# chained after a setting since the cvar list takes settings only), prints each run's scenario line and the first poses
# that differ (tick, entity, legs' and torso's animations and frames, origin), the first build's beside the second's.
# Windows (Git Bash), with gamestats_windows.sh; the arguments as one line of scenarios.sh's cases; BUILD_A and BUILD_B
# the dedicated server's folder of each run (gamestats_windows.sh's BUILD), for a change in the engine.
# Usage: scenario_poses.sh <name> <map> <g_gametype> <bots> <cvars before the map> <scenario> <game dll A> <game dll B> [free play ticks]
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
RUNS="${GAMESTATS_DIR:-C:/Users/$USERNAME/AppData/Local/Temp/gamestats}"
name=$1
tags=("${name}_a" "${name}_b")
dlls=("$7" "$8")
builds=("${BUILD_A:-}" "${BUILD_B:-}")
for i in 0 1; do
	BUILD="${builds[i]:-${BUILD:-E:/Git/jka/ModernJK/build/windows-clang-release/bin}}" SEED=1 FAST=1 MAP="$2" GAMETYPE="$3" BOTS="$4" PREMAP="$5" SCENARIO="$6" FREEPLAY="${9:-}" \
		bash "$HERE/gamestats_windows.sh" 1 "poses_${tags[i]}|${dlls[i]}|x 0;posetruth" > /dev/null 2>&1
	echo "${dlls[i]}: $(grep 'scenario statistics' "$RUNS/gs_poses_${tags[i]}/base/qconsole_server.log" | tail -1 | sed 's/.*by role: //')"
done
a="$RUNS/gs_poses_${tags[0]}/base/posetruth.txt"
b="$RUNS/gs_poses_${tags[1]}/base/posetruth.txt"
line=$(diff <(grep '^p' "$a") <(grep '^p' "$b") | head -1 | sed 's/[acd,].*//')
if [ -z "$line" ]; then
	echo "the poses are the same"
	exit 0
fi
echo "tick entity legs torso legs-frame torso-frame x y | legs torso legs-frame torso-frame x y"
paste -d'|' <(grep '^p' "$a" | sed -n "$((line - 4)),$((line + 3))p" | awk '{print $2, $3, $4, $5, $6, $7, $8, $9}') \
	<(grep '^p' "$b" | sed -n "$((line - 4)),$((line + 3))p" | awk '{print " " $4, $5, $6, $7, $8, $9}')
