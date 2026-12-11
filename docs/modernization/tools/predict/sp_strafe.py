#!/usr/bin/env python3
"""The player's legs swung by a strafe (MOVES=strafe): from the frame its speed passes 50 units a second, the ms until
the legs' offset from the view reaches 30 and 54 degrees (of the 60 the move asks); from the frame its speed falls under
50, the ms until it is back under 30 and 6 degrees.

Usage: sp_strafe.py <spdrawn.txt>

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
            rows.append((int(w[1]), abs(delta(float(w[4]), float(w[3]))), float(w[7])))
rows.sort()
out, back = {30: [], 54: []}, {30: [], 6: []}
for i in range(1, len(rows)):
    t = rows[i][0]
    if rows[i - 1][2] <= 50 < rows[i][2]:
        for lim in out:
            hit = next((tt - t for tt, off, sp in rows[i:] if tt - t <= 600 and off >= lim), None)
            if hit is not None:
                out[lim].append(hit)
    if rows[i - 1][2] > 50 >= rows[i][2]:
        for lim in back:
            hit = next((tt - t for tt, off, sp in rows[i:] if tt - t <= 800 and off < lim), None)
            if hit is not None:
                back[lim].append(hit)
med = lambda v: sorted(v)[len(v) // 2] if v else None
print('swing out: ' + ', '.join(f'{lim} deg in {med(v)} ms (n {len(v)})' for lim, v in out.items()) +
      '; back: ' + ', '.join(f'under {lim} deg in {med(v)} ms (n {len(v)})' for lim, v in back.items()))
