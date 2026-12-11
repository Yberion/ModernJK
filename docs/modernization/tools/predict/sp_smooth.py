#!/usr/bin/env python3
"""The drawn poses' smoothness in spdrawn.txt (TMP73 q lines): for each NPC, the model's yaw and its first two bones'
yaws as each frame draws them; the change at each frame against the frame time (degrees a second), and how much of the
total turn happens in the frames that cross a tick (a pose stepping at the ticks would put it all there).

Usage: sp_smooth.py <spdrawn.txt>

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys
from collections import defaultdict


def delta(a, b):
    return (a - b + 180.0) % 360.0 - 180.0


rows = defaultdict(list)
ticks = {}
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if w and w[0] == 'q' and len(w) == 7 and w[2] != '0':
            rows[int(w[2])].append((int(w[1]), float(w[4]), float(w[5]), float(w[6])))
        elif w and w[0] == 'f' and len(w) >= 6:
            ticks[int(w[2])] = int(w[3])  # cg.time -> level.time
for e, r in sorted(rows.items()):
    r.sort()
    tot = cross = 0.0
    jumps = 0
    for a, b in zip(r, r[1:]):
        if b[0] <= a[0]:
            continue
        d = sum(abs(delta(b[k], a[k])) for k in (1, 2, 3))
        tot += d
        crossing = ticks.get(b[0], 0) != ticks.get(a[0], 0)
        if crossing:
            cross += d
        if d > 5:
            jumps += 1
    share = cross / tot * 100 if tot else 0
    print(f'NPC {e}: {len(r)} frames, total turn {tot:.0f} deg, {share:.0f} % of it in the frames crossing a tick, frames turning over 5 deg: {jumps}')
