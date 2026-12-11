#!/usr/bin/env python3
"""The drawn turns of the single player's bodies in spdrawn.txt (TMP73 y lines): how the legs follow the view and the
movement, at a frame rate.

  y <cg.time> <entity> <view yaw> <legs yaw> <torso yaw> <torso pitch> <speed>

Printed for the player (entity 0) and the NPCs: the legs' turn rate against the view (degrees a second, frames where it
turns), each swing's time (the legs' offset from the view going from under 5 degrees to 90 % of the swing's largest
offset within 600 ms), and the offsets held while moving.

Usage: sp_yaw.py <spdrawn.txt>

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys
from collections import defaultdict


def delta(a, b):
    return (a - b + 180.0) % 360.0 - 180.0


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100.0 * len(v)))] if v else float('nan')


def row(name, v):
    if not v:
        print(f'  {name:40} none')
        return
    print(f'  {name:40} n {len(v):6}  mean {sum(v) / len(v):8.2f}  p50 {pct(v, 50):8.2f}  p95 {pct(v, 95):8.2f}  max {max(v):8.2f}')


series = defaultdict(list)
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if w and w[0] == 'y' and len(w) == 8:
            series[int(w[2])].append((int(w[1]), float(w[3]), float(w[4]), float(w[7])))

for who, name in ((lambda e: e == 0, 'player'), (lambda e: e != 0, 'NPCs')):
    rates, swings, held = [], [], []
    for e, rows in series.items():
        if not who(e):
            continue
        rows.sort()
        offs = [(t, delta(legs, view), speed) for t, view, legs, speed in rows]
        for (t0, d0, _), (t1, d1, s1) in zip(offs, offs[1:]):
            if t1 > t0 and abs(d1 - d0) > 0.01:
                rates.append(abs(d1 - d0) * 1000.0 / (t1 - t0))
            if s1 > 100:
                held.append(abs(d1))
        i = 0
        while i < len(offs) - 1:
            if abs(offs[i][1]) < 5 and abs(offs[i + 1][1]) >= 5:
                t0 = offs[i][0]
                window = [o for o in offs[i:] if o[0] - t0 <= 600]
                peak = max(abs(o[1]) for o in window)
                if peak >= 30:
                    t90 = next(o[0] for o in window if abs(o[1]) >= 0.9 * peak)
                    swings.append(t90 - t0)
                i += len(window) // 2 + 1
            else:
                i += 1
    print(name)
    row('legs turn rate against the view (deg/s)', rates)
    row('swing to 90 % (ms)', swings)
    row('legs offset from the view, moving (deg)', held)
