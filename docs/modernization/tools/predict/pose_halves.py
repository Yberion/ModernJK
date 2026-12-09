#!/usr/bin/env python3
"""A drawn half's frame errors by animation: for the torso (or the legs), each animation with the other half's, and
whether the half began it while the other half already played it (the case where one takes up the other's frame).

Usage: pose_halves.py <posetruth.txt> <posedrawn.txt> <anims.h> [torso|legs, torso] [rows, 14]
"""
import os
import re
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pose_cmp as pc  # noqa: E402


def anim_names(path):
    """number -> name, from the enum animNumber_t of anims.h (one name per line, numbered from 0)"""
    names, inside, n = {}, False, 0
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            code = line.split('//')[0].strip()
            if 'enum class animNumber_t' in code:
                inside = True
                continue
            if not inside:
                continue
            if code.startswith('}'):
                break
            m = re.match(r'([A-Z_0-9]+)\s*(=\s*(-?\d+))?\s*,', code)
            if m:
                if m.group(3) is not None:
                    n = int(m.group(3))
                names[n] = m.group(1)
                n += 1
    return names


def starts(series, idx):
    out, cur, since = {}, None, None
    for t in sorted(series):
        a = series[t][idx]
        if a != cur:
            cur, since = a, t
        out[t] = since
    return out


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    truth_p, _ = pc.read(sys.argv[1])
    drawn_p, _ = pc.read(sys.argv[2])
    names = anim_names(sys.argv[3])
    part = 0 if len(sys.argv) > 4 and sys.argv[4] == 'legs' else 1
    rows_shown = int(sys.argv[5]) if len(sys.argv) > 5 else 14
    rows = defaultdict(list)
    for ent, frames in drawn_p.items():
        series = truth_p.get(ent)
        if not series:
            continue
        st_self, st_other = starts(series, part), starts(series, 1 - part)
        for t, d in frames.items():
            br = pc.bracket(series, t)
            if not br:
                continue
            a, b, f = br
            ta, tb = series[a], series[b]
            loop = ta[10 + part] if len(ta) > 10 else 0
            if (d[0], d[1]) != (ta[0], ta[1]) or (ta[0], ta[1]) != (tb[0], tb[1]) or abs(pc.frame_step(ta[2 + part], tb[2 + part], loop)) >= 2:
                continue
            e = pc.frame_diff(d[2 + part], ta[2 + part], tb[2 + part], f, loop)
            began = st_self[a]
            joined = began in series and series[began][1 - part] == ta[part] and st_other[began] < began
            rows[(names.get(ta[part], ta[part]), names.get(ta[1 - part], ta[1 - part]), joined)].append(e)
    label = 'legs' if part == 0 else 'torso'
    print('{} animation, the other half\'s, began on the other half already in it, frames, off by more than 0.3, mean off'.format(label))
    for (mine, other, joined), v in sorted(rows.items(), key=lambda kv: -sum(x for x in kv[1] if x > 0.3))[:rows_shown]:
        print('  {:<26} {:<26} {:<5} {:>6} {:>6} {:>6.2f}'.format(mine, other, str(joined), len(v), sum(1 for x in v if x > 0.3), sum(v) / len(v)))


if __name__ == '__main__':
    main()
