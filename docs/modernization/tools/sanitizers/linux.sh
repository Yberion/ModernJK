#!/usr/bin/env bash
# One pass of the games under the sanitizers on Linux (plan step 28), in one command:
#   GCC's and Clang's AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer: every session of games.py, then the
#   297 scripted scenarios of the dedicated server, their results compared with the recorded ones
#   Clang's ThreadSanitizer: the server and a client that joins it, and a game the client hosts
# The builds are apart from the presets' (build/p28/linux-*): they go on after a report, so that one pass gives them all.
# The games' archives are read in build/gamedata/ja and build/gamedata/jo (their base folders). From a desktop session,
# for the clients; without a display, the dedicated server's sessions only. Not in the validations.
# Usage: [ONLY="mpmodes ..."] bash docs/modernization/tools/sanitizers/linux.sh [gcc] [clang] [thread]   (all three by
#        default; from anywhere). ONLY: these sessions of games.py with GCC and Clang, without the scenarios
# Output: the console and build/sanitizers-linux.log, the summary last; each session's full reports in build/p28/run-*.
set -u -o pipefail
cd "$(dirname "$0")/../../../.." || exit 1
mkdir -p build/p28
exec > >(tee build/sanitizers-linux.log) 2>&1

GAMES=$PWD/build/gamedata
for file in ja/base/assets0.pk3 jo/base/assets0.pk3; do
	if [ ! -f "$GAMES/$file" ]; then
		echo "missing: $GAMES/$file"
		exit 1
	fi
done
TARGETS=()
for name in modernjkded modernjk modernjk_sp openjo_sp; do TARGETS+=("bin/$name.x86_64"); done
for name in cgame jampgame ui jagame jospgame rd-vanilla_ rdsp-vanilla_ rdjosp-vanilla_; do TARGETS+=("bin/${name}x86_64.so"); done
SESSIONS=(ded modes)
THREADS=(ded)
if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
	SESSIONS=(ded mp ja jo net modes mpmodes maps)
	THREADS=(net mp)
else
	echo "no display: the dedicated server's sessions only"
fi
[ -n "${ONLY:-}" ] && read -ra SESSIONS <<< "$ONLY"
# as many sessions at once as the memory holds, two gigabytes each, at most one for two processors
memory=$(( $(awk '/MemAvailable/ { print $2 }' /proc/meminfo) / 2000000 ))
jobs=$(( $(nproc) / 2 ))
[ "$memory" -lt "$jobs" ] && jobs=$memory
[ "$jobs" -lt 1 ] && jobs=1
for symbolizer in llvm-symbolizer-23 llvm-symbolizer; do # clang's reports name the functions with it
	if command -v "$symbolizer" > /dev/null; then
		for tool in ASAN UBSAN LSAN TSAN; do export "${tool}_SYMBOLIZER_PATH=$(command -v "$symbolizer")"; done
		break
	fi
done

summary=()
failed=0
# run <name> <preset> <compiler's flags> <sessions at once> <session>...
run() {
	local name=$1 preset=$2 flags=$3 at_once=$4 start=$SECONDS build=build/p28/linux-$1
	shift 4
	echo
	echo "=== $name: build"
	if ! { cmake --preset "$preset" -B "$build" -DCMAKE_BUILD_TYPE=RelWithDebInfo -Dmodernjk_ENABLE_IPO=OFF \
		"-DCMAKE_C_FLAGS=$flags -fno-omit-frame-pointer" "-DCMAKE_CXX_FLAGS=$flags -fno-omit-frame-pointer" \
		"-DCMAKE_EXE_LINKER_FLAGS=$flags" "-DCMAKE_SHARED_LINKER_FLAGS=$flags" "-DCMAKE_MODULE_LINKER_FLAGS=$flags" \
		&& cmake --build "$build" -j "$(nproc)" --target "${TARGETS[@]}"; } 2>&1 | tee "build/p28/$name-build.log"; then
		grep -E "error|Error" "build/p28/$name-build.log" | head -20
		summary+=("FAIL  $name: build (build/p28/$name-build.log)")
		failed=1
		return
	fi
	echo "built in $(( SECONDS - start )) s"
	start=$SECONDS
	echo "=== $name: $* ($at_once at once)"
	rm -rf "build/p28/run-$name"
	if GAMES_JOBS=$at_once python3 docs/modernization/tools/sanitizers/games.py "$build/bin" "build/p28/run-$name" "$GAMES/ja" "$GAMES/jo" "$@"; then
		summary+=("ok    $name: the games ($(( SECONDS - start )) s)")
	else
		summary+=("FAIL  $name: the games ($(( SECONDS - start )) s), reports in build/p28/run-$name")
		failed=1
	fi
	if [ "$name" = thread ] || [ -n "${ONLY:-}" ]; then return; fi
	start=$SECONDS
	local out=$PWD/build/p28/run-$name/scenarios options
	mkdir -p "$out"
	options="log_path='$out/report':halt_on_error=0:symbolize=1"
	echo "=== $name: the scenarios"
	ASAN_OPTIONS=$options UBSAN_OPTIONS=$options:print_stacktrace=1 GAMESTATS_DIR=$out DED=$PWD/$build/bin/modernjkded.x86_64 BASE=$GAMES/ja \
		bash docs/modernization/tools/gamestats/scenarios.sh "$name" "$PWD/$build/bin/jampgamex86_64.so" "$at_once" | tee "$out/result.txt"
	if grep -q "golden: SAME" "$out/result.txt" && ! ls "$out"/report* > /dev/null 2>&1; then
		summary+=("ok    $name: the scenarios ($(( SECONDS - start )) s)")
	else
		summary+=("FAIL  $name: the scenarios ($(( SECONDS - start )) s), $out")
		failed=1
	fi
}

for tool in "${@:-all}"; do
	case $tool in
	all | gcc) run gcc linux-gcc-release "-fsanitize=address,undefined -fsanitize-recover=all" "$jobs" "${SESSIONS[@]}" ;;&
	all | clang) run clang linux-clang-release "-fsanitize=address,undefined -fno-sanitize=function -fsanitize-recover=all" "$jobs" "${SESSIONS[@]}" ;;&
	all | thread) run thread linux-clang-release "-fsanitize=thread" 1 "${THREADS[@]}" ;;
	esac
done

echo
echo "=== summary"
printf '%s\n' "${summary[@]}"
if [ "$failed" -eq 0 ]; then echo "ALL OK"; else echo "REPORTS TO READ"; fi
exit "$failed"
