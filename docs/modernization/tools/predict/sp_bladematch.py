#!/usr/bin/env python3
"""The player's blade as drawn (b) against the server's pose of it at the same time (p, its last pose of that time):
the player is drawn at its command's time, its animations on the same clock, so the two should be the same.

Usage: sp_bladematch.py <spdrawn.txt> [entity, 0]

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import math
import sys

ENT = int(sys.argv[2]) if len(sys.argv) > 2 else 0
posed = {}  # (time, saber, blade) -> (base, dir), the last one written
drawn = []
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if not w:
            continue
        if w[0] == 'p' and len(w) == 12 and int(w[3]) == ENT:
            posed[(int(w[2]), int(w[4]), int(w[5]))] = (tuple(map(float, w[6:9])), tuple(map(float, w[9:12])))
        elif w[0] == 'b' and len(w) == 14 and int(w[2]) == ENT:
            drawn.append(((int(w[1]), int(w[3]), int(w[4])), tuple(map(float, w[5:8])), tuple(map(float, w[8:11]))))
base, tip = [], []
for key, b, d in drawn:
    if key in posed:
        pb, pd = posed[key]
        base.append(math.dist(b, pb))
        tip.append(math.dist([x + 40 * y for x, y in zip(b, d)], [x + 40 * y for x, y in zip(pb, pd)]))
for name, v in (('base', base), ('tip at 40 units', tip)):
    v.sort()
    if v:
        print(f'drawn - posed {name}: n {len(v)} of {len(drawn)} drawn, mean {sum(v) / len(v):.3f}, p95 {v[int(0.95 * len(v))]:.3f}, max {v[-1]:.3f}')
