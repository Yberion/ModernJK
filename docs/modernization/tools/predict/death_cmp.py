#!/usr/bin/env python3
"""Compares, over each death of another player, what a client drew with the server's pose.

A death runs from the server's first tick whose legs' or torso's animation is a BOTH_DEATH* one to its first tick alive
again (the respawn). For each, printed: the server's blade samples inside it (posetruth writes none for a dead player:
it neither samples nor traces the blade), the drawn blade frames from the tick before it (posedrawn writes a blade when
it is drawn), those the server has a sample to compare with and their tip's distance, the drawn origin's and legs'
frame's largest difference to the server's (the ticks around the respawn left out), and the first drawn frame of the
death. Then the totals. The files are those of pose_cmp.py.

Usage: death_cmp.py <posetruth.txt> <posedrawn.txt> <anims.h>
"""
import math
import sys

import pose_cmp as pc
import pose_halves as ph


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    truth_p, truth_b = pc.read(sys.argv[1])
    drawn_p, drawn_b = pc.read(sys.argv[2])
    names = ph.anim_names(sys.argv[3])
    death = {a for a, n in names.items() if isinstance(n, str) and n.startswith('BOTH_DEATH')}

    def is_dead(p):
        return p[0] in death or p[1] in death

    deaths = server_samples = drawn_frames = most_drawn = 0
    tips, origin_max, frame_max = [], 0.0, 0.0
    for ent, series in sorted(truth_p.items()):
        if ent not in drawn_p:
            continue
        times = sorted(series)
        dp = drawn_p[ent]
        for i, t in enumerate(times):
            if not is_dead(series[t]) or (i and is_dead(series[times[i - 1]])):
                continue
            end = next((x for x in times[i:] if not is_dead(series[x])), times[-1] + pc.TICK)
            n_truth = sum(1 for k, v in truth_b.items() if k[0] == ent for x in v if t <= x < end)
            n_drawn, errs = 0, []
            for key, frames in drawn_b.items():
                if key[0] != ent:
                    continue
                for x, (base, d) in frames.items():
                    if not t - pc.TICK <= x < end:
                        continue
                    n_drawn += 1
                    tr = pc.blade_at(truth_b.get(key, {}), x, 40.0)
                    if tr:
                        tip = tuple(p + 40.0 * q for p, q in zip(base, pc.norm(d)))
                        errs.append(math.dist(tip, tr[1]))
            d_origin = d_frame = 0.0
            for x in dp:
                br = pc.bracket(series, x) if t <= x < end else None
                if not br or br[1] >= end:
                    continue
                a, b, f = br
                o = tuple(u + f * (v - u) for u, v in zip(series[a][4], series[b][4]))
                d_origin = max(d_origin, math.dist(o, dp[x][4]))
                if series[a][0] == series[b][0] == dp[x][0]:
                    d_frame = max(d_frame, abs(series[a][2] + f * (series[b][2] - series[a][2]) - dp[x][2]))
            first = next((x for x in sorted(dp) if t - 3 * pc.TICK <= x < end and is_dead(dp[x])), None)
            print(f'entity {ent} dead {t} to {end} ({names.get(series[t][0])}): server blade samples {n_truth}, drawn blade frames {n_drawn}, '
                  f'compared {len(errs)}' + (f' (tip mean {sum(errs) / len(errs):.1f}, largest {max(errs):.1f})' if errs else '') +
                  f'; origin {d_origin:.3f}, legs frame {d_frame:.3f}; drawn dead from {first}')
            deaths += 1
            server_samples += n_truth
            drawn_frames += n_drawn
            most_drawn = max(most_drawn, n_drawn)
            tips += errs
            origin_max, frame_max = max(origin_max, d_origin), max(frame_max, d_frame)
    print(f'{deaths} deaths: server blade samples {server_samples}; drawn blade frames {drawn_frames} (at most {most_drawn} in one), '
          f'compared {len(tips)}' + (f' (tip {min(tips):.1f} to {max(tips):.1f})' if tips else '') +
          f'; origin at most {origin_max:.3f}, legs frame at most {frame_max:.3f}')


if __name__ == '__main__':
    main()
