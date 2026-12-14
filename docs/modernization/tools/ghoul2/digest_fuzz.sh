#!/bin/bash
# The Ghoul2 calls' fuzzers' inputs replayed through two builds with the digest (src/shared/ghoul2/engine/G2_digest.h,
# G2_digest_fuzz.h; plan step 34, decision 1): each fuzzer of each build runs its corpus once (-runs=0), in the corpus'
# order (-shuffle=0: an input's results may depend on the inputs before it, through the renderer's caches), and writes a
# line per run of an input (the input's hash, its calls' digest, their count; libFuzzer runs some inputs a second time,
# the same ones in both builds: 12 of 14 344 for the multiplayer's corpus, 360 of 8 988 for the single player's, on
# 12 December 2026); the two builds' files compared line by line. A fuzzer one build lacks (the multiplayer client's
# before part 7 of plan step 34) is told, not compared.
# Usage: digest_fuzz.sh <bin folder A> <bin folder B> [out folder]; the corpora in build/ghoul2/fuzz (calls, calls_cl,
# calls_sp, calls_jo). Both builds must have the digest (part 1 of plan step 34 onwards).
set -u
A=$1
B=$2
OUT=${3:-${TMP:-/tmp}/ghoul2_digest_fuzz}
ROOT=$(cd "$(dirname "$0")/../../../.." && pwd)
# the models both builds read: this tree's, a build of a worktree finding none in its own (GHOUL2_FUZZ_MODELS, Jedi
# Outcast's GHOUL2_FUZZ_MODELS_JO: its fuzzer reads its own game's files)
MODELS="${GHOUL2_FUZZ_MODELS:-$ROOT/build/ghoul2/models}"
MODELS_JO="${GHOUL2_FUZZ_MODELS_JO:-$ROOT/build/ghoul2/jo/models}"
mkdir -p "$OUT"
for game in mp cl sp jo; do
	exe=ghoul2_fuzz_calls
	corpus=calls
	if [ "$game" != mp ]; then
		exe=ghoul2_fuzz_calls_$game
		corpus=calls_$game
	fi
	absent=""
	[ -f "$A/$exe.exe" ] || absent="$absent A"
	[ -f "$B/$exe.exe" ] || absent="$absent B"
	if [ -n "$absent" ]; then
		echo "$exe: ABSENT (not in build${absent}; not compared)"
		continue
	fi
	stopped=""
	for side in a b; do
		bin=$A
		[ "$side" = b ] && bin=$B
		rm -f "${OUT:?}/${game:?}_${side:?}.txt"
		# a run that stops (a crash, a sanitizer's report) writes only the inputs before it: told, never compared
		models=$MODELS
		[ "$game" = jo ] && models=$MODELS_JO
		if ! GHOUL2_FUZZ_MODELS="$models" GHOUL2_FUZZ_DIGEST="$OUT/${game}_$side.txt" "$bin/$exe.exe" -runs=0 -shuffle=0 "$ROOT/build/ghoul2/fuzz/$corpus" > "$OUT/${game}_$side.log" 2>&1; then
			stopped="$stopped $side"
		fi
	done
	inputs=$(wc -l < "$OUT/${game}_a.txt")
	differ=$(diff "$OUT/${game}_a.txt" "$OUT/${game}_b.txt" | grep -c '^<')
	if [ -n "$stopped" ]; then
		echo "$exe: STOPPED (build${stopped} stopped before the corpus' end; see $OUT/${game}_*.log)"
	elif [ "$differ" = 0 ] && [ "$inputs" -gt 0 ]; then
		echo "$exe: SAME ($inputs inputs)"
	else
		echo "$exe: DIFF ($differ of $inputs inputs; diff $OUT/${game}_a.txt $OUT/${game}_b.txt, the first column the input's FNV-1a hash)"
	fi
done
