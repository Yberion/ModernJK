#!/usr/bin/env python3
"""The drawn blades' tip errors sorted by what else differs in the same frame's pose, and split by the players' entries
into the snapshots.

For each drawn blade frame compared with the server's (as pose_cmp.py compares them), the first cause that applies, in
this order: an animation changing (drawn or server), a frame jumping between the two ticks, the torso's frame more than
0.3 off, the legs' frame, the legs' yaw more than 1 degree off, the torso's pitch more than 0.2 degree, the 150 ms after
an animation's start, none of these; for each cause the frames, their share, the tip's mean, p95, p99 and largest error
and the share of the squared error. Then the frames off by more than 0.3 in a half and the tip's error, for the
animations that started when the player came into the drawing (after a gap over 20 ms) and for the others.

Usage: pose_causes.py <posetruth.txt> <posedrawn.txt> [blade length, 40]
"""
import math
import os
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pose_cmp as pc  # noqa: E402


def starts(series, idx):
    """time -> the time the animation at index idx began in the series (the first time it was seen)"""
    out, cur, since = {}, None, None
    for t in sorted(series):
        a = series[t][idx]
        if a != cur:
            cur, since = a, t
        out[t] = since
    return out


def half_off(d, ta, tb, f, part):
    """the drawn half's frame distance to the server's, None when the server's frame jumps between the ticks"""
    loop = ta[10 + part] if len(ta) > 10 else 0
    if abs(pc.frame_step(ta[2 + part], tb[2 + part], loop)) >= 2:
        return None
    return pc.frame_diff(d[2 + part], ta[2 + part], tb[2 + part], f, loop)


def cause_of(d, ta, tb, f, a, st):
    if (d[0], d[1]) != (ta[0], ta[1]) or (ta[0], ta[1]) != (tb[0], tb[1]):
        return 'animation changing (drawn or server)'
    tf, lf = half_off(d, ta, tb, f, 1), half_off(d, ta, tb, f, 0)
    if tf is None or lf is None:
        return 'frame jumping between the ticks'
    if tf > 0.3:
        return 'torso frame off > 0.3'
    if lf > 0.3:
        return 'legs frame off > 0.3'
    if abs(pc.angle_diff(d[7], pc.lerp_angle(ta[7], tb[7], f))) > 1.0:
        return 'legs yaw off > 1 degree'
    if abs(pc.angle_diff(d[9], pc.lerp_angle(ta[9], tb[9], f))) > 0.2:
        return 'torso pitch off > 0.2 degree'
    if a - st[1][a] < 150 or a - st[0][a] < 150:
        return 'within 150 ms of an animation start'
    return 'none of these'


def entries(drawn_p):
    """(entity, time) of the frames whose animations began when the player came into the drawing"""
    keys = set()
    for ent, frames in drawn_p.items():
        prev, cur, at_entry = None, None, False
        for t in sorted(frames):
            d = frames[t]
            if prev is None or t - prev > 20:
                at_entry, cur = True, (d[0], d[1])
            elif (d[0], d[1]) != cur:
                at_entry, cur = False, (d[0], d[1])
            prev = t
            if at_entry:
                keys.add((ent, t))
    return keys


def summary(v):
    v = sorted(v)
    n = len(v)
    return n, sum(v) / n, v[int(n * 0.95)], v[int(n * 0.99)], v[-1]


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    truth_p, truth_b = pc.read(sys.argv[1])
    drawn_p, drawn_b = pc.read(sys.argv[2])
    length = float(sys.argv[3]) if len(sys.argv) > 3 else 40.0
    st = {ent: (starts(s, 0), starts(s, 1)) for ent, s in truth_p.items()}
    at_entry = entries(drawn_p)

    buckets = defaultdict(list)
    tips = {True: [], False: []}
    for (ent, sab, bl), frames in drawn_b.items():
        series_b, series_p = truth_b.get((ent, sab, bl)), truth_p.get(ent)
        if not series_b or not series_p:
            continue
        for t, (db, dd) in frames.items():
            at = pc.blade_at(series_b, t, length)
            d = drawn_p.get(ent, {}).get(t)
            br = pc.bracket(series_p, t)
            if not at or not d or not br:
                continue
            err = math.dist(tuple(p + length * q for p, q in zip(db, pc.norm(dd))), at[1])
            a, b, f = br
            buckets[cause_of(d, series_p[a], series_p[b], f, a, st[ent])].append(err)
            tips[(ent, t) in at_entry].append(err)

    total = sum(len(v) for v in buckets.values())
    total_sq = sum(x * x for v in buckets.values() for x in v)
    print('the tip by cause: frames, share of frames, mean, p95, p99, largest, share of the squared error')
    for cause, v in sorted(buckets.items(), key=lambda kv: -sum(x * x for x in kv[1])):
        n, mean, p95, p99, top = summary(v)
        print('  {:<38} {:>6} {:>5.1f}% {:>6.2f} {:>6.2f} {:>6.2f} {:>7.2f} {:>5.1f}%'.format(cause, n, 100 * n / total, mean, p95, p99, top,
                                                                                        100 * sum(x * x for x in v) / total_sq))

    off = {True: [0, 0], False: [0, 0]}
    for ent, frames in drawn_p.items():
        s = truth_p.get(ent)
        if not s:
            continue
        for t, d in frames.items():
            br = pc.bracket(s, t)
            if not br:
                continue
            a, b, f = br
            ta, tb = s[a], s[b]
            if (d[0], d[1]) != (ta[0], ta[1]) or (ta[0], ta[1]) != (tb[0], tb[1]):
                continue
            halves = [half_off(d, ta, tb, f, part) for part in (0, 1)]
            k = (ent, t) in at_entry
            off[k][0] += 1
            off[k][1] += any(h is not None and h > 0.3 for h in halves)
    for k, label in ((True, 'the animation began at an entry into the drawing'), (False, 'the animation began while drawn')):
        print('{}: {} frames, {} with a half off by more than 0.3'.format(label, off[k][0], off[k][1]))
        if tips[k]:
            n, mean, p95, p99, _ = summary(tips[k])
            print('  the tip: {} frames, mean {:.2f}, p95 {:.2f}, p99 {:.2f}'.format(n, mean, p95, p99))


if __name__ == '__main__':
    main()
