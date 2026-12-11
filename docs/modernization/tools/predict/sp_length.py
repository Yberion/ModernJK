#!/usr/bin/env python3
"""Reads the u lines of spdrawn.txt (TMP73), each blade's length at the server's traces:

  u <level.time> <trace time> <entity> <saber> <blade> <length> <length max> <active> <in water>

Prints the blades' growth and shrink rates between two traces (against a tenth of the full length every 100 ms), the
length at the first trace after a blade is turned on, and how often a lit blade was traced shorter than its full length
(a wall, a growth).

Usage: sp_length.py <spdrawn.txt>

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys
from collections import defaultdict


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100.0 * len(v)))]


def row(name, v):
    if not v:
        print(f'{name:58} none')
        return
    print(f'{name:58} n {len(v):5}  mean {sum(v) / len(v):7.3f}  p5 {pct(v, 5):7.3f}  p50 {pct(v, 50):7.3f}  p95 {pct(v, 95):7.3f}')


rows = defaultdict(list)
water = 0
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if not w or w[0] != 'u' or len(w) != 10:
            continue
        rows[(int(w[3]), int(w[4]), int(w[5]))].append((int(w[2]), float(w[6]), float(w[7]), int(w[8])))
        water += int(w[9])
grow, shrink, first = [], [], []
full = short = 0
for key, r in rows.items():
    for (t0, l0, m0, a0), (t1, l1, m1, a1) in zip(r, r[1:]):
        if t1 <= t0:
            continue
        rate = (l1 - l0) / (t1 - t0) / (m1 / 1000.0)  # 1.0: a tenth of the full length every 100 ms
        if a0 and a1 and 0.01 < l1 < m1 - 0.01 and l1 > l0:
            grow.append(rate)
        if not a0 and not a1 and l0 > 0.01 and l1 > 0.01 and l1 < l0:
            shrink.append(-rate)
        if a1 and not a0:
            first.append(l1)
    for t, length, top, active in r:
        if active:
            if length >= top - 0.01:
                full += 1
            else:
                short += 1
print(f'traces {sum(len(r) for r in rows.values())}: lit at full length {full}, lit shorter {short}; in water {water}')
row('growth rate between traces (1 = a tenth a 100 ms)', grow)
row('shrink rate between traces, unclipped and clipped', shrink)
row('length at the first trace after it is turned on', first)
