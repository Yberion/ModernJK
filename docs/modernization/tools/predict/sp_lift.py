#!/usr/bin/env python3
"""The player standing on a moving mover in spdrawn.txt (TMP73): the drawn height above the drawn mover against the
standing height (the server's player above the server's mover), at the frames where the drawn mover moves and the
server's player stands on it; and the drawn player's height steps against the drawn mover's (a rider moving by jumps).

Usage: sp_lift.py <spdrawn.txt> [mover entity]

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys
from collections import Counter, defaultdict

frames = {}
movers = defaultdict(dict)  # entity -> cg.time -> (drawn z, server z)
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if w and w[0] == 'f' and len(w) >= 19:
            frames[int(w[2])] = (float(w[9]), float(w[12]))  # drawn z, server z
        elif w and w[0] == 'e' and len(w) == 10 and w[3] == '0':
            movers[int(w[2])][int(w[1])] = (float(w[6]), float(w[9]))
ent = int(sys.argv[2]) if len(sys.argv) > 2 else max(movers, key=lambda e: max(v[1] for v in movers[e].values()) - min(v[1] for v in movers[e].values()))
m = movers[ent]
times = sorted(t for t in m if t in frames)
standing = Counter(round(frames[t][1] - m[t][1], 1) for t in times)
h, _ = standing.most_common(1)[0]
gaps, steps = [], []
for a, b in zip(times, times[1:]):
    if m[b][0] == m[a][0]:
        continue  # the drawn mover still
    if abs(frames[b][1] - m[b][1] - h) < 0.6 and abs(frames[a][1] - m[a][1] - h) < 0.6:
        gaps.append((frames[b][0] - m[b][0]) - h)
        steps.append((frames[b][0] - frames[a][0]) - (m[b][0] - m[a][0]))  # the rider's step against the mover's


def show(name, v):
    v = sorted(v)
    n = len(v)
    if not n:
        print(f'{name}: none')
        return
    print(f'{name}: {n} frames, mean {sum(v) / n:.2f} min {v[0]:.2f} p5 {v[n // 20]:.2f} p50 {v[n // 2]:.2f} p95 {v[n * 19 // 20]:.2f} max {v[-1]:.2f}')


print(f'mover {ent}, standing height {h}')
show('drawn height above the drawn mover - standing height', gaps)
show('drawn rider step - drawn mover step', steps)
