"""What margin_sessions.py's sessions wrote, over their quiet seconds only (no frame of that second nor of the three before
worked LIMIT ms, the environment's, 16 by default: another program on the machine), and at 100 frames a second not the two
seconds after a frame of 9 ms (margin_sessions.py's, the clock settling): margin_read.py <file>.trace ...

work: a frame's, mean; margin: mean, 5th and 95th percentiles; moved: the seconds in which it moved by 3 ms or more; ahead,
late: the commands made a millisecond or more before, after the command clock entered their tick; no base: the client's
packets sent without one; bytes: a packet's; drawn: the frames of the player's flight that did not move him by his speed times
the time drawn (by more than half a unit), and those whose newest predicted tick is not the one being drawn."""
import collections
import os
import sys

LIMIT = float(os.environ.get("LIMIT", "16"))
print(f"{'session':>12} {'seconds':>7} {'work':>5} {'margin':>6} {'5-95 %':>7} {'moved':>7} {'ping':>5} {'ahead':>6} {'late':>6} {'no base':>10} {'bytes':>5}  drawn: jumps, other tick, frames")
for path in sys.argv[1:]:
    seconds = {kind: collections.defaultdict(list) for kind in "FCSB"}
    first = None
    with open(path, errors="replace") as file:
        for line in file.read().splitlines()[:-1]:  # the last one is cut
            kind, *values = line.split(",")
            values = [int(value) for value in values]
            first = first or (values[0] if kind == "S" else None)
            if first:
                seconds[kind][(values[0] - first) // 10**9].append(values)
    worst = {k: max(end - start for start, end in frames) / 1e6 for k, frames in seconds["F"].items()}
    quiet = [k for k in worst if k >= 8 and all(worst.get(k - i, 0) < LIMIT for i in range(4)) and len(seconds["S"][k]) > 0.9 * min(100, len(seconds["F"][k]))]
    starts = [frame[0] for k in sorted(seconds["F"]) for frame in seconds["F"][k]]
    lengths = [(b - a) / 1e6 for a, b in zip(starts, starts[1:])]
    if abs(sorted(lengths)[len(lengths) // 2] - 10) < 0.1:
        moved = [(start - first) // 10**9 for start, length in zip(starts, lengths) if 8.9 < length < 9.1]
        quiet = [k for k in quiet if not any(0 <= k - m <= 2 for m in moved)]
    if not quiet:
        print(path, "no quiet second")
        continue
    of = {kind: [values for k in quiet for values in seconds[kind][k]] for kind in seconds}
    by_second = [[s[1] for s in seconds["S"][k] if s[1] != -999] for k in quiet]
    margins = sorted(margin for second in by_second for margin in second)
    jumps = other = frames = 0
    last = None
    with open(path[:-5] + "draw", errors="replace") as file:
        for line in file.read().splitlines()[:-1]:  # the last one is cut
            clock, tick, *origin = map(float, line.split(","))
            now = (clock, origin)
            if last and 0 < clock - last[0] < 30:
                moved = sum((a - b) ** 2 for a, b in zip(origin, last[1])) ** 0.5
                speed = moved / (clock - last[0])
                if last[2:] and last[2] > 0.05:  # in flight: the same speed as the frame before
                    frames += 1
                    jumps += moved - last[2] * (clock - last[0]) > 0.5
                    other += not 0 < tick - clock <= 10
                now += (speed,)
            last = now
    n = len(of["C"])
    print(f"{os.path.basename(path)[:-6]:>12} {len(quiet):7d} {sum(e - s for s, e in of['F']) / len(of['F']) / 1e6:5.1f} {sum(margins) / len(margins):6.2f} "
          f"{margins[len(margins) // 20]:3d}-{margins[len(margins) * 19 // 20]:<3d} {sum(max(s) - min(s) >= 3 for s in by_second):3d}/{len(quiet):<3d} "
          f"{sum(s[2] for s in of['S']) / len(of['S']):5.1f} {100 * sum(c[1] < 0 for c in of['C']) / n:5.1f}% {100 * sum(c[1] > 0 for c in of['C']) / n:5.1f}% "
          f"{sum(1 - b[1] for b in of['B']):5d}/{len(of['B']):<4d} {sum(b[2] for b in of['B']) / len(of['B']):5.1f}  {jumps}, {other}, {frames}")
