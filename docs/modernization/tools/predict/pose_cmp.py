#!/usr/bin/env python3
"""Compares the poses a client drew with the server's.

The server's command posetruth writes posetruth.txt: at each tick, every player's and NPC's pose as the server poses it
for its saber's traces (WP_SaberPose); the cgame's command posedrawn writes posedrawn.txt: the same for every other player
and NPC at each drawn frame, at the frame's time (cg.time). Both are written in the game folder of the home path. Lines:

  p <time> <entity> <legs anim> <torso anim> <legs frame> <torso frame> <origin x y z> <pitch> <yaw> <legs yaw> <torso yaw> <torso pitch>
    [<legs loop> <torso loop>]
  b <time> <entity> <saber> <blade> <base x y z> <direction x y z>
  l <time> <entity> <yaw> <target>  (a player whose head turns to a look target: the yaw to it, its number)

The server's lines end with each part's loop length (0 when its animation does not loop): a looping animation's frames are
compared modulo it, so that a frame drawn just before the loop's end and the server's just after it count their true
distance. A drawn pose at a time between two ticks is compared with the server's poses at the two ticks interpolated
linearly (the server's own model of the blade between its samples, which its traces follow). Printed: for each quantity,
the frames compared and the distribution of the difference (mean, median, 95th and 99th percentiles, largest); for the
blades also the shift of the drawn times that fits the server's best (a drawn blade late or ahead of the server's); the
look targets' yaws when there are some.

The single player's logs (the game's command posetruth, the cgame's posedrawn: g_pose.cpp) take --tick 50: its server
poses the NPCs at each tick of 50 ms and the player at each of its commands, and draws the player too; a drawn pose is
compared with the two poses around its time that are at most a tick apart.
Usage: pose_cmp.py [--tick <ms>, default 10] <posetruth.txt> <posedrawn.txt> [blade length for the tip, default 40]
"""
import bisect
import math
import sys
from collections import defaultdict

TICK = 10  # the server's poses at most this far apart (ms): --tick


def angle_diff(a, b):
    return (a - b + 180.0) % 360.0 - 180.0


def lerp_angle(a, b, f):
    return a + f * angle_diff(b, a)


def read(path):
    poses = defaultdict(dict)   # entity -> time -> fields
    blades = defaultdict(dict)  # (entity, saber, blade) -> time -> (base, dir)
    with open(path, encoding='ascii', errors='replace') as f:
        for line in f:
            w = line.split()
            if not w:
                continue
            if w[0] == 'p' and len(w) in (15, 17):
                t, ent = int(w[1]), int(w[2])
                loops = (int(w[15]), int(w[16])) if len(w) == 17 else (0, 0)
                poses[ent][t] = (int(w[3]), int(w[4]), float(w[5]), float(w[6]), tuple(map(float, w[7:10])), float(w[10]), float(w[11]),
                                 float(w[12]), float(w[13]), float(w[14])) + loops
            elif w[0] == 'b' and len(w) == 11:
                t, ent, s, b = int(w[1]), int(w[2]), int(w[3]), int(w[4])
                blades[(ent, s, b)][t] = (tuple(map(float, w[5:8])), tuple(map(float, w[8:11])))
    return poses, blades


def read_looks(path):
    """entity -> time -> the yaw to its look target (the l lines)"""
    looks = defaultdict(dict)
    with open(path, encoding='ascii', errors='replace') as f:
        for line in f:
            w = line.split()
            if len(w) == 5 and w[0] == 'l':
                looks[int(w[2])][int(w[1])] = float(w[3])
    return looks


def stats(values):
    if not values:
        return 'none'
    v = sorted(values)
    n = len(v)
    return '{} frames: mean {:.3f}, median {:.3f}, p95 {:.3f}, p99 {:.3f}, max {:.3f}'.format(n, sum(v) / n, v[n // 2], v[min(n - 1, int(n * 0.95))],
                                                                                         v[min(n - 1, int(n * 0.99))], v[-1])


def frame_step(a, b, loop):
    """The server's frames from a to b over a tick, across the loop's end when it loops."""
    return (b - a + loop / 2) % loop - loop / 2 if loop else b - a


def frame_diff(drawn, a, b, f, loop):
    """The drawn frame's distance to the server's frames a and b interpolated, modulo the loop's length when it loops."""
    e = abs(drawn - (a + f * frame_step(a, b, loop)))
    return min(e % loop, loop - e % loop) if loop else e


_sorted = {}


def bracket(times, t):
    """The server's two poses around t, at most TICK apart (the same one twice when it is at t), and t's fraction between them."""
    if t in times:
        return t, t, 0.0
    keys = _sorted.get(id(times))
    if keys is None or len(keys) != len(times):
        keys = _sorted[id(times)] = sorted(times)
    i = bisect.bisect_right(keys, t)
    if i == 0 or i == len(keys):
        return None
    a, b = keys[i - 1], keys[i]
    if b - a > TICK:
        return None
    return a, b, (t - a) / (b - a)


def norm(v):
    length = math.sqrt(sum(c * c for c in v))
    return tuple(c / length for c in v) if length > 0 else v


def blade_at(series, t, length):
    br = bracket(series, t)
    if not br:
        return None
    a, b, f = br
    (ba, da), (bb, db) = series[a], series[b]
    base = tuple(x + f * (y - x) for x, y in zip(ba, bb))
    d = norm(tuple(x + f * (y - x) for x, y in zip(da, db)))
    return base, tuple(p + length * q for p, q in zip(base, d))


def main():
    global TICK
    if len(sys.argv) > 2 and sys.argv[1] == '--tick':
        TICK = int(sys.argv[2])
        del sys.argv[1:3]
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    length = float(sys.argv[3]) if len(sys.argv) > 3 else 40.0
    truth_p, truth_b = read(sys.argv[1])
    drawn_p, drawn_b = read(sys.argv[2])

    origin, yaw, pitch, legs_yaw, torso_yaw, torso_pitch, legs_frame, torso_frame = ([] for _ in range(8))
    anim_differs = anim_compared = 0
    for ent, frames in drawn_p.items():
        series = truth_p.get(ent)
        if not series:
            continue
        for t, d in frames.items():
            br = bracket(series, t)
            if not br:
                continue
            a, b, f = br
            ta, tb = series[a], series[b]
            o = tuple(x + f * (y - x) for x, y in zip(ta[4], tb[4]))
            origin.append(math.dist(o, d[4]))
            pitch.append(abs(angle_diff(d[5], lerp_angle(ta[5], tb[5], f))))
            yaw.append(abs(angle_diff(d[6], lerp_angle(ta[6], tb[6], f))))
            legs_yaw.append(abs(angle_diff(d[7], lerp_angle(ta[7], tb[7], f))))
            torso_yaw.append(abs(angle_diff(d[8], lerp_angle(ta[8], tb[8], f))))
            torso_pitch.append(abs(angle_diff(d[9], lerp_angle(ta[9], tb[9], f))))
            anim_compared += 1
            if (d[0], d[1]) != (ta[0], ta[1]):
                anim_differs += 1
            elif (ta[0], ta[1]) == (tb[0], tb[1]):  # the same animations at both ticks: the frames comparable
                if abs(frame_step(ta[2], tb[2], ta[10] if len(ta) > 10 else 0)) < 2.0:
                    legs_frame.append(frame_diff(d[2], ta[2], tb[2], f, ta[10] if len(ta) > 10 else 0))
                if abs(frame_step(ta[3], tb[3], ta[11] if len(ta) > 11 else 0)) < 2.0:
                    torso_frame.append(frame_diff(d[3], ta[3], tb[3], f, ta[11] if len(ta) > 11 else 0))

    print('poses compared (drawn frames with the server\'s two ticks around them):')
    print('  origin (units):         ' + stats(origin))
    print('  view pitch (degrees):   ' + stats(pitch))
    print('  view yaw (degrees):     ' + stats(yaw))
    print('  legs yaw (degrees):     ' + stats(legs_yaw))
    print('  torso yaw (degrees):    ' + stats(torso_yaw))
    print('  torso pitch (degrees):  ' + stats(torso_pitch))
    print('  animations: {} frames, {} with another legs or torso animation than the server\'s tick before'.format(anim_compared, anim_differs))
    print('  legs frame (frames):    ' + stats(legs_frame))
    print('  torso frame (frames):   ' + stats(torso_frame))

    def blade_errors(shift):
        base_err, tip_err = [], []
        for key, frames in drawn_b.items():
            series = truth_b.get(key)
            if not series:
                continue
            for t, (db, dd) in frames.items():
                at = blade_at(series, t + shift, length)
                if not at:
                    continue
                tip = tuple(p + length * q for p, q in zip(db, norm(dd)))
                base_err.append(math.dist(db, at[0]))
                tip_err.append(math.dist(tip, at[1]))
        return base_err, tip_err

    truth_l, drawn_l = read_looks(sys.argv[1]), read_looks(sys.argv[2])
    look = []
    for ent, frames in drawn_l.items():
        for t, y in frames.items():
            br = bracket(truth_l.get(ent, {}), t)
            if br:
                a, b, f = br
                look.append(abs(angle_diff(y, lerp_angle(truth_l[ent][a], truth_l[ent][b], f))))
    if look:
        print('  look target yaw (degrees): ' + stats(look))

    base_err, tip_err = blade_errors(0)
    print('blades compared ({} units for the tip):'.format(length))
    print('  base (units):           ' + stats(base_err))
    print('  tip (units):            ' + stats(tip_err))
    if tip_err:
        best = min(range(-60, 61), key=lambda s: (lambda e: sum(e) / len(e) if e else float('inf'))(blade_errors(s)[1]))
        e = blade_errors(best)[1]
        print('  the drawn times shifted by {} ms fit best: tip mean {:.3f} units'.format(best, sum(e) / len(e)))


if __name__ == '__main__':
    main()
