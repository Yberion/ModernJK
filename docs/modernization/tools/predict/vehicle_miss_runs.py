#!/usr/bin/env python3
"""The runs of consecutive ticks whose piloted vehicle's first prediction is off (predictmiss.txt's vtick lines), each with
its length, its largest distances, what the commands and the server had over it (the speed, the turbo flag, a brake), then
the runs by cause: after an impact (the server's speed multiplied by 0.01), a turbo's start, the turbo flag differing, a
brake, the others. The speeds of the swoop of t2_trip (900, the turbo 1,900) by default.

Usage: vehicle_miss_runs.py <predictmiss.txt>
"""
import sys
from collections import defaultdict

rows = []
for line in open(sys.argv[1], encoding='ascii', errors='replace'):
    w = line.split()
    if w and w[0] == 'vtick':
        t, frm = int(w[1]), int(w[2])
        rows.append((t, frm, float(w[3]), float(w[4]), float(w[5]), float(w[6]), int(w[7]), int(w[8]), int(w[9]), int(w[10], 16), int(w[11], 16),
                     int(w[12], 16)))
runs = []
for r in rows:
    if runs and r[0] - runs[-1][-1][0] <= 10:
        runs[-1].append(r)
    else:
        runs.append([r])
TURBO = 0x800  # EF_JETPACK_ACTIVE, a speeder's turbo
total = 0
for run in runs:
    big = max(x[2] for x in run)
    total += len(run)
    turbo_s = any(x[10] & TURBO for x in run)
    turbo_p = any(x[11] & TURBO for x in run)
    turbo_diff = sum(1 for x in run if (x[10] ^ x[11]) & TURBO)
    brake = any(x[6] < 0 for x in run)
    sp = [x[4] for x in run]
    alt = any(x[9] & 0x80 for x in run)  # BUTTON_ALT_ATTACK
    print(f'{run[0][0]:6}..{run[-1][0]:6} {len(run):3} ticks, first max {big:6.2f}, last max {max(x[3] for x in run):5.2f}; server speed {min(sp):6.1f}..{max(sp):6.1f}'
          f'; turbo server {int(turbo_s)} predicted {int(turbo_p)} differing {turbo_diff}; brake {int(brake)}; alt {int(alt)}; forward {run[0][6]}')
print(len(runs), 'runs,', total, 'ticks')


def kind(run, speed_max=900.0, turbo=1900.0):
    first = run[0]
    if any((x[10] ^ x[11]) & TURBO for x in run):
        return 'turbo, server and client differ'
    if first[4] == turbo:
        return 'turbo start'
    if any(x[6] < 0 for x in run):
        return 'brake'
    if first[4] < 0.1 * speed_max:
        return 'impact (speed x 0.01)'
    return 'other'


agg = defaultdict(lambda: [0, 0, 0.0, 0.0])
for run in runs:
    k = kind(run)
    a = agg[k]
    a[0] += 1
    a[1] += len(run)
    a[2] = max(a[2], max(x[2] for x in run))
    a[3] = max(a[3], max(x[3] for x in run))
for k, (n, t, f, l) in sorted(agg.items(), key=lambda kv: -kv[1][1]):
    print(f'{k:34} {n:3} runs {t:4} ticks, first max {f:6.2f}, last max {l:5.2f}')
