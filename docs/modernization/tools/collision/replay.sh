#!/bin/bash
# replay.sh <map> "<commands separated by ;>" [tag]: loads the map on the scratch worktree's dedicated server and runs the
# commands (tmptrace_replay, tmptrace_stats, tmptrace_leaf), then quits; prints the console lines of the commands.
set -u
MAP="$1"
CMDS="$2"
TAG="${3:-$(basename "$MAP")}"
S="${SCR:?set SCR to a work folder}"
BUILD="${BUILD:-E:/Git/jka/ModernJK_bsp/build/windows-clang-release/bin}"
GAME="E:/Jeux/Jedi Academy default - ModernJK"
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"
home="$S/rp_$TAG"
rm -rf "$home"
mkdir -p "$home/base"
: > "$home/base/modernjk_server.cfg"
{
	echo "set sv_maxclients 8"
	echo "set g_gametype 0"
	echo "set bot_minplayers 0"
	echo "devmap $MAP"
	echo "wait 10"
	IFS=';' read -ra cs <<< "$CMDS"
	for c in "${cs[@]}"; do echo "$c"; done
	echo "quit"
} > "$home/base/replay.cfg"
( cd "$BUILD" && lldb -b -o run -- "./modernjkded.x86_64.exe" +set fs_basepath "$GAME" +set fs_homepath "$home" +set net_enabled 0 +set logfile 2 \
	+set com_affinity "${AFF:-0}" +exec replay.cfg ) > "$home/lldb.txt" 2>&1
sed -n '/bvh: \|cannot open\|recorded on/,$p' "$home/base/qconsole_server.log" | grep -a -v "^Sys_\|^----\|Shutdown\|^]" | head -100
