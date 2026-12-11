"""The Ghoul2 test of the hits against the server's pose (step 33 part 6, decision 75.4), from the spdrawn log's h lines.

h <level.time> <in drawing> <attacker> <victim> <last frame's time> <bones' setter: 0 pose, 1 drawing, 2 other, 3 the
  test (PoseForHitTest), 4 set back before the scene's render> <set time> <pose time> <pose's animation time>
  <bones' max diff, degrees> <legs' yaw - pose's yaw> <pose pitch> <pose roll>
  <distances, tested against posed, of: right hand, left hand, right foot, left foot, eye, torso, crotch> <scale>
  [<1 when the server's test took the body from PoseForHitTest in this trace>]
r <cg.time> <body>: a body a test posed while the frame was drawn, its drawn bones set back before the render

Usage: sp_hits.py <spdrawn.txt>...  Prints per log and per group (the player's hits on others, the others' hits;
drawing's traces apart): the count, the bones' setters, the tests that took the pose, the last frame's time against the
pose's animation time (the time the test took before decision 87), the bones' difference and the body points' largest
distance (mean, min, p50, p95, max); and the count of r lines.

Its lines were written by the temporary log of step 33's part 6 (spdrawn.txt, TMP73), removed by decision 79: to
measure again, the code of the commit that measured the number (progress/step-33-prediction.md, section 17).
"""
import sys


def pct(values, p):
    if not values:
        return float("nan")
    s = sorted(values)
    return s[min(len(s) - 1, int(p / 100 * len(s)))]


def summary(values, fmt="{:.2f}"):
    if not values:
        return "-"
    return ", ".join(fmt.format(x) for x in (sum(values) / len(values), min(values), pct(values, 50), pct(values, 95), max(values)))


for path in sys.argv[1:]:
    groups = {}
    restored = 0
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("r "):
                restored += 1
                continue
            if not line.startswith("h "):
                continue
            w = line.split()
            drawing, attacker, victim = int(w[2]), int(w[3]), int(w[4])
            test, kind, set_time, pose_time, anim_time = (int(x) for x in w[5:10])
            bone, yaw, pitch, roll = (float(x) for x in w[10:14])
            dist = [float(x) for x in w[14:21]]
            used = len(w) > 22 and w[22] == "1"
            if attacker == 0:
                who = "player hits"
            elif victim == 0:
                who = "others' hits on player"
            else:
                who = "others' hits"
            key = ("drawing " if drawing else "") + who
            g = groups.setdefault(key, {"n": 0, "kind": [0] * 5, "used": 0, "age": [], "bone": [], "dist": [], "tilt": 0, "yaw": 0, "victims": set()})
            g["n"] += 1
            g["kind"][kind] += 1
            g["used"] += used
            g["age"].append(test - anim_time)
            g["bone"].append(bone)
            g["dist"].append(max(dist))
            g["tilt"] += abs(pitch) > 0.01 or abs(roll) > 0.01
            g["yaw"] += abs(yaw) > 0.01
            g["victims"].add(victim)
    print(f"== {path}: {restored} drawn bodies' bones set back before the render")
    for key, g in sorted(groups.items()):
        print(f"  {key}: {g['n']} hits, {len(g['victims'])} victims, {g['used']} tested at the pose; setters pose/drawing/other/test/set back {g['kind']};"
              f" tilted poses {g['tilt']}, yaw differs {g['yaw']}")
        print(f"    last frame's time - pose's animation time (ms, mean min p50 p95 max): {summary(g['age'], '{:.1f}')}")
        print(f"    bones' max difference (degrees, mean min p50 p95 max): {summary(g['bone'])}")
        print(f"    body points' largest distance (units, mean min p50 p95 max): {summary(g['dist'])}")
