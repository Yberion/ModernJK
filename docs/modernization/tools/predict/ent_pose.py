#!/usr/bin/env python3
"""Per entity (a player, an NPC, a vehicle), its drawn place and yaw against the server's (posetruth.txt and posedrawn.txt,
pose_cmp.py's files): the frames compared, the distribution of the differences (mean, p99, largest), the frames whose
place is off by more than 1 unit. A vehicle's yaw is its orientation on both sides.

Usage: ent_pose.py <posetruth.txt> <posedrawn.txt> <entity>...
"""
import math
import sys

import pose_cmp as pc

truth, _ = pc.read(sys.argv[1])
drawn, _ = pc.read(sys.argv[2])


def st(v):
    if not v:
        return 'none'
    v = sorted(v)
    n = len(v)
    return f'mean {sum(v) / n:.3f}, p99 {v[min(n - 1, int(n * 0.99))]:.3f}, max {v[-1]:.3f}'


for ent in map(int, sys.argv[3:]):
    o, y = [], []
    big = []
    for t, d in sorted(drawn.get(ent, {}).items()):
        br = pc.bracket(truth.get(ent, {}), t)
        if not br:
            continue
        a, b, f = br
        ta, tb = truth[ent][a], truth[ent][b]
        org = tuple(u + f * (w - u) for u, w in zip(ta[4], tb[4]))
        e = math.dist(org, d[4])
        o.append(e)
        y.append(abs(pc.angle_diff(pc.lerp_angle(ta[6], tb[6], f), d[6])))
        if e > 1.0:
            big.append((t, round(e, 1)))
    print(f'entity {ent}: {len(o)} frames; origin {st(o)}; yaw {st(y)}; off > 1 unit: {len(big)} {big[:8]}')
