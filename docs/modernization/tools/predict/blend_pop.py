"""The blade's jump at each change of a player's torso animation, in a posetruth.txt or a posedrawn.txt: the tip's move
over the 10 ms across the change against the mean of its moves over the 10 ms before and after (the excess, in units;
a model that starts its blend where it was shows none). Drawn frames are taken on a 10 ms grid (the first frame at or
after each multiple of 10 ms); a change with a move of the origin above 20 units (a teleport, a respawn) is left out.

Usage: blend_pop.py <posetruth.txt or posedrawn.txt> [rows of the largest, 6]
"""
import math
import sys

import pose_cmp as pc


def tip(blade):
    base, d = blade
    d = pc.norm(d)
    return tuple(p + 40.0 * q for p, q in zip(base, d))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    poses, blades = pc.read(sys.argv[1])
    rows = []
    for (ent, saber, blade), series in blades.items():
        if (saber, blade) != (0, 0):
            continue
        ps = poses.get(ent, {})
        grid = {}
        for t in sorted(series):
            grid.setdefault((t + 9) // 10 * 10, t)
        keys = sorted(grid)
        for i in range(2, len(keys) - 1):
            g = keys[i - 2:i + 2]
            if g[3] - g[0] != 30:
                continue
            p = [ps.get(grid[k]) for k in g]
            if not all(p) or p[2][1] == p[1][1] or p[1][1] != p[0][1] or p[3][1] != p[2][1]:
                continue  # exactly one change of the torso's animation, between the second and the third
            if math.dist(p[1][4], p[2][4]) > 20:
                continue
            t0, t1, t2, t3 = (tip(series[grid[k]]) for k in g)
            before, across, after = math.dist(t0, t1), math.dist(t1, t2), math.dist(t2, t3)
            rows.append((across - (before + after) / 2, ent, grid[g[2]], p[1][1], p[2][1], before, across, after))
    if not rows:
        sys.exit('no change of animation found')
    v = sorted(r[0] for r in rows)
    n = len(v)
    print(f'{n} changes: excess mean {sum(v) / n:.2f}, median {v[n // 2]:.2f}, p90 {v[int(n * 0.9)]:.2f}, '
          f'p99 {v[min(n - 1, int(n * 0.99))]:.2f}, max {v[-1]:.2f}')
    for e, ent, t, old, new, before, across, after in sorted(rows, reverse=True)[:int(sys.argv[2]) if len(sys.argv) > 2 else 6]:
        print(f'  entity {ent} at {t}: torso {old} to {new}, moves {before:.1f}, {across:.1f}, {after:.1f} (excess {e:.1f})')


if __name__ == '__main__':
    main()
