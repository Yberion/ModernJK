#!/bin/bash
# Maps loaded one after the other by the multiplayer's dedicated server, its game module from the same build: what the
# loader refuses or warns of is printed, with each map's load line. Extra map files (a map composed with
# compose_misc_bsp.py) are copied loose into the session's own home folder, the game's folder left as it is.
# usage: load_maps.sh <bin folder> <home folder> <map>... [-- <extra .bsp file>...]
# example: load_maps.sh /e/Git/jka/ModernJK/build/windows-clang-release/bin "$TEMP/load_maps" mp/ffa3 mp/ffa3_bsp \
#              -- /e/Git/jka/ModernJK/build/collision/maps/mp/ffa3_bsp.bsp
BIN=$1
HOME_DIR=$2
shift 2
GAME="E:/Jeux/Jedi Academy default - ModernJK"
export PATH="/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/x86_64-w64-mingw32/bin:/c/Logiciels/llvm-mingw-20261104-ucrt-x86_64/bin:$PATH"

rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/base/maps/mp"
cp "$BIN/jampgamex86_64.dll" "$HOME_DIR/base/"
maps=()
while [ $# -gt 0 ] && [ "$1" != "--" ]; do
	maps+=("$1")
	shift
done
[ "$1" = "--" ] && shift
for extra in "$@"; do
	cp "$extra" "$HOME_DIR/base/maps/mp/"
done

# each map in turn, then quit; a map refused drops the server to no map, and the next line goes on
{
	for m in "${maps[@]}"; do
		printf 'echo LOADING %s\nmap %s\n' "$m" "$m"
	done
	printf 'echo LOADED ALL\nquit\n'
} > "$HOME_DIR/base/load_maps.cfg"

# under lldb, as the game's scripts run it: started from a shell without a console, the server crashes on its own; a
# map refused while it loads stops the server (its exit status 3), the maps after it are not loaded; a LAN server
# (dedicated 1) announces itself to no master server
(cd "$BIN" && timeout 600 lldb -b -o run -- ./modernjkded.x86_64.exe +set fs_basepath "$GAME" +set fs_homepath "$HOME_DIR" +set net_enabled 0 \
	+set dedicated 1 +set logfile 2 +set developer 0 +exec load_maps.cfg > "$HOME_DIR/lldb.txt" 2>&1) || echo "the server did not end by itself"
grep -a -o -E "CM_Load[A-Za-z]*: [^[]*" "$HOME_DIR/lldb.txt"

grep -a -E "LOADING|LOADED ALL|ERROR|WARNING|CM_|refused|Couldn't" "$HOME_DIR/base/qconsole.log"
grep -a -E "stop reason|exited with status" "$HOME_DIR/lldb.txt"
