#!/usr/bin/env python3
"""Reads spdrawn.txt (TMP73): the blades the server traces and the muzzles its shots leave, against the time they
were computed.

Lines:
  t <level.time> <trace time> <entity> <blade time (mPCalcTime)> <first blade's base x y z> <server origin x y z>
  S <level.time> <shot time> <entity> <muzzle time (mPCalcTime)>  (a shot, FireWeapon; the s line of its muzzle follows)
  s <cg.time> <level.time> <entity> <level.time - mPCalcTime> <muzzle x y z> <server origin x y z>  (CalcMuzzlePoint)
  p <level.time> <pose time> <entity> <saber> <blade> <base x y z> <dir x y z>
  b <cg.time> <entity> <saber> <blade> <base x y z> <dir x y z> <server origin x y z>

Usage: sp_blades.py <spdrawn.txt> [entity whose shots' muzzles are listed]

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import math
import sys


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100.0 * len(v)))]


def row(name, v):
    if not v:
        print(f'{name:52} none')
        return
    print(f'{name:52} n {len(v):6}  mean {sum(v) / len(v):7.2f}  p50 {pct(v, 50):7.2f}  p95 {pct(v, 95):7.2f}  max {max(v):7.2f}  min {min(v):7.2f}')


LIST = int(sys.argv[2]) if len(sys.argv) > 2 else None
posed = set()
lines = []
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if w and w[0] in 'tSspb':
            lines.append(w)
            if w[0] == 'p':
                posed.add(int(w[3]))
counts = {}
trace = {0: [], 1: []}
reach = {0: [], 1: []}
shots = {0: [], 1: []}
aims = {0: [], 1: []}
pending = None
for w in lines:
    counts[w[0]] = counts.get(w[0], 0) + 1
    if w[0] == 't' and len(w) == 11 and int(w[3]) in posed and tuple(map(float, w[5:8])) != (0.0, 0.0, 0.0):  # a saber off: nothing traced
        npc = 1 if int(w[3]) else 0
        trace[npc].append(int(w[2]) - int(w[4]))
        reach[npc].append(math.dist(tuple(map(float, w[5:8])), tuple(map(float, w[8:11]))))
    elif w[0] == 'S' and len(w) == 5:
        e = int(w[3])
        shots[1 if e else 0].append(int(w[2]) - int(w[4]))
        pending = e
    elif w[0] == 's' and len(w) == 11:
        e = int(w[3])
        if pending == e:
            if LIST is not None and e == LIST:
                print('shot', w[2], 'muzzle', ' '.join(w[5:8]), 'origin', ' '.join(w[8:11]))
        else:
            aims[1 if e else 0].append(int(w[4]))
        pending = None
print('lines', counts, 'posed entities', sorted(posed))
for npc, name in ((0, 'player'), (1, 'NPC')):
    row(f'{name}: trace time - its blades\' time (ms)', trace[npc])
    row(f'{name}: traced base to the server\'s body (units)', reach[npc])
    row(f'{name}: shot time - its muzzle\'s time (ms)', shots[npc])
    row(f'{name}: other muzzle reads, level.time - its time', aims[npc])
