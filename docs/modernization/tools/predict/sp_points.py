#!/usr/bin/env python3
"""Reads the k lines of spdrawn.txt (TMP73), the bodies' points at the tick's end, against the server's body:

  k <level.time> <time> <entity> <origin x y z> <eye x y z> <right hand x y z> <left hand x y z> <legs' yaw> <speed> <viewheight>

For a moving body (speed over 100), the eye and the hands along its motion (their offset from the body's place projected
on its move since the last tick: a point computed from a place behind the body's lies behind it), and across it; for the
player, the eye against its place and view height.

Usage: sp_points.py <spdrawn.txt>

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
        print(f'{name:58} none')
        return
    print(f'{name:58} n {len(v):6}  mean {sum(v) / len(v):7.2f}  p5 {pct(v, 5):7.2f}  p50 {pct(v, 50):7.2f}  p95 {pct(v, 95):7.2f}')


last = {}
along = {0: [], 1: []}
hand = {0: [], 1: []}
eye_view = []
with open(sys.argv[1], encoding='ascii', errors='replace') as f:
    for line in f:
        w = line.split()
        if not w or w[0] != 'k' or len(w) != 19:
            continue
        e = int(w[3])
        o = list(map(float, w[4:7]))
        eye = list(map(float, w[7:10]))
        hr = list(map(float, w[10:13]))
        speed = float(w[17])
        vh = int(w[18])
        if e == 0:
            eye_view.append(math.dist(eye, [o[0], o[1], o[2] + vh]))
        p = last.get(e)
        last[e] = o
        if p is None or speed < 100:
            continue
        d = [o[0] - p[0], o[1] - p[1]]
        n = math.hypot(*d)
        if n < 1:
            continue
        u = [d[0] / n, d[1] / n]
        k = 1 if e else 0
        along[k].append((eye[0] - o[0]) * u[0] + (eye[1] - o[1]) * u[1])
        hand[k].append((hr[0] - o[0]) * u[0] + (hr[1] - o[1]) * u[1])
for k, name in ((0, 'player'), (1, 'NPC')):
    row(f'{name} moving: eye ahead of the body (units)', along[k])
    row(f'{name} moving: right hand ahead of the body (units)', hand[k])
row('player: eye - (place + view height) (units)', eye_view)
