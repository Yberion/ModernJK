#!/usr/bin/env python3
"""The player's legs catching up with the view after it stops turning (MOVES=turn, standing): from the frame the view
stops, the ms until the legs are within 5 and 1 degrees of it, and the legs' offset when the view stops.

Usage: sp_catchup.py <spdrawn.txt>

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys


def delta(a, b):
    return (a - b + 180.0) % 360.0 - 180.0


rows = []
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if w and w[0] == 'y' and len(w) == 8 and w[2] == '0':
            rows.append((int(w[1]), float(w[3]), float(w[4])))
rows.sort()
res = []
for i in range(1, len(rows) - 1):
    t, view, legs = rows[i]
    turning_before = abs(delta(view, rows[i - 1][1])) > 0.01
    still_after = abs(delta(rows[i + 1][1], view)) < 0.001
    if turning_before and still_after:
        off = abs(delta(legs, view))
        if off < 10:
            continue
        t5 = t1 = None
        for tt, vv, ll in rows[i:]:
            if tt - t > 1000:
                break
            d = abs(delta(ll, vv))
            if t5 is None and d <= 5:
                t5 = tt - t
            if t1 is None and d <= 1:
                t1 = tt - t
        res.append((off, t5, t1))
if not res:
    print('no stop found')
    sys.exit()
offs = sorted(r[0] for r in res)
t5s = sorted(r[1] for r in res if r[1] is not None)
t1s = sorted(r[2] for r in res if r[2] is not None)
med = lambda v: v[len(v) // 2] if v else float('nan')
print(f'{len(res)} stops: offset {med(offs):.1f} deg (median); within 5 deg after {med(t5s)} ms, within 1 deg after {med(t1s)} ms (medians; '
      f'{min(t5s) if t5s else "-"} to {max(t5s) if t5s else "-"}, {min(t1s) if t1s else "-"} to {max(t1s) if t1s else "-"})')
