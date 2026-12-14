# The report of renderbench.ps1's series: per run, the frames after the level's load (from the 50th frame after the last
# longer than 100 ms in the run's first half) to the 6th before the quit, from PresentMon's 2.x metrics: the frame rate,
# the frame time, the processor's busy time, the graphics card's busy time and its time from the frame's start to its
# end, the delay from the present to the screen, the share of frames presented directly to the screen; the process's
# processor time over the same span (% of one core); the graphics clock over the run; then per scene, feature set and
# mode, across the rounds, the median of the runs' medians and the runs' spread.
# usage: python -I report.py <series folder> [--runs]   (--runs: one line a run too)
import csv
import statistics
import sys
from datetime import datetime, timedelta
from pathlib import Path


def pct(values, p):
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(round(p / 100 * (len(ordered) - 1))))]


def number(text):
    try:
        return float(text)
    except ValueError:
        return None


def local(text):
    # runs.csv's times carry their offset (2026-12-14T14:14:50.3055632+01:00): kept as the local clock, without it
    return datetime.fromisoformat(text[:26])


def main():
    folder = Path(sys.argv[1])
    runs = list(csv.DictReader(open(folder / "runs.csv", encoding="utf-8-sig")))
    frames = {}
    for row in csv.DictReader(open(folder / "presentmon.csv", encoding="utf-8-sig")):
        frames.setdefault(row["ProcessID"], []).append(row)
    clocks = []
    for row in csv.reader(open(folder / "gpu.csv", encoding="utf-8-sig")):
        # nvidia-smi's time without its fraction at times; the last line cut when its log was stopped
        if len(row) > 1 and row[0][:1].isdigit() and row[1].strip()[:1].isdigit():
            stamp = row[0].strip()
            clocks.append((datetime.strptime(stamp, "%Y/%m/%d %H:%M:%S.%f" if "." in stamp else "%Y/%m/%d %H:%M:%S"),
                           int(row[1].split()[0])))

    results = []
    for run in runs:
        rows = frames.get(run["pid"], [])
        if len(rows) < 100:
            print(f"{run['label']}: {len(rows)} frames, left out")
            continue
        times = [datetime.strptime(r["CPUStartDateTime"][:26], "%Y-%m-%d %H:%M:%S.%f") for r in rows]
        # PresentMon's clock against the runs' (it wrote one hour ahead on 14 December 2026): whole hours removed
        hours = round((times[0] - local(run["start"])).total_seconds() / 3600)
        times = [t - timedelta(hours=hours) for t in times]
        frame_ms = [number(r["FrameTime"]) for r in rows]
        half = len(rows) // 2
        # by frames, not seconds: a session of the single player without a cap draws its game in less than a second
        loaded = max((i for i in range(half) if frame_ms[i] and frame_ms[i] > 100), default=0)
        first = loaded + 50
        last = len(rows) - 6
        window = rows[first:last + 1]
        span = (times[last] - times[first]).total_seconds()
        if len(window) < 100:
            print(f"{run['label']}: {len(window)} frames after the load (from frame {first} to {last} of {len(rows)}), left out")
            continue

        def column(name):
            return [v for v in (number(r[name]) for r in window) if v is not None]

        ft, cpu, gpu, gputime, shown = column("FrameTime"), column("CPUBusy"), column("GPUBusy"), column("GPUTime"), column("DisplayLatency")
        direct = sum(1 for r in window if r["PresentMode"].startswith("Hardware")) / len(window)
        # the process's processor time over the same span, from its log of every second
        samples = [line.split(",") for line in open(folder / f"cpu-{run['label']}.csv", encoding="utf-8-sig").read().split()]
        samples = [(datetime.fromisoformat(s[0][:26]), float(s[1])) for s in samples]
        inside = [s for s in samples if times[first] <= s[0] <= times[last]]
        core = 100 * (inside[-1][1] - inside[0][1]) / (inside[-1][0] - inside[0][0]).total_seconds() if len(inside) >= 2 else None
        gr = [c for t, c in clocks if times[first] <= t <= times[last]]
        results.append({
            "run": run, "frames": len(window), "fps": len(window) / span if span else 0,
            "ft50": statistics.median(ft), "ft99": pct(ft, 99), "ftmax": max(ft),
            "cpu50": statistics.median(cpu), "cpu99": pct(cpu, 99),
            "gpu50": statistics.median(gpu) if gpu else None, "gpu99": pct(gpu, 99) if gpu else None,
            "gputime50": statistics.median(gputime) if gputime else None,
            "disp50": statistics.median(shown) if shown else None,
            "direct": direct, "core": core, "clock": (min(gr), max(gr)) if gr else None,
            "vram": int(run["vram_peak"] or 0), "private": int(run["peak_private"] or 0),
        })

    def show(v, f="{:.3f}"):
        return f.format(v) if v is not None else "-"

    if "--runs" in sys.argv:
        print("run,frames,fps,frame_ms_p50,frame_ms_p99,frame_ms_max,cpu_busy_p50,cpu_busy_p99,gpu_busy_p50,gpu_busy_p99,"
              "gpu_time_p50,display_ms_p50,direct,core_pct,clock_mhz")
        for r in results:
            print(",".join([r["run"]["label"], str(r["frames"]), f"{r['fps']:.1f}", show(r["ft50"]), show(r["ft99"]), show(r["ftmax"]),
                            show(r["cpu50"]), show(r["cpu99"]), show(r["gpu50"]), show(r["gpu99"]), show(r["gputime50"]),
                            show(r["disp50"]), f"{r['direct']:.3f}", show(r["core"], "{:.1f}"),
                            f"{r['clock'][0]}-{r['clock'][1]}" if r["clock"] else "-"]))
        print()

    groups = {}
    for r in results:
        groups.setdefault((r["run"]["scene"], r["run"]["set"], r["run"]["mode"], r["run"].get("clock") or "locked"), []).append(r)
    print("scene,set,mode,clock,runs,fps_median,fps_min,fps_max,frame_ms_p50,frame_ms_p99,cpu_busy_p50,cpu_busy_p99,gpu_busy_p50,"
          "gpu_busy_p99,display_ms_p50,core_pct,direct_min,vram_mb,private_mb")
    for (scene, fset, mode, clock), rs in groups.items():
        def med(key):
            values = [r[key] for r in rs if r[key] is not None]
            return statistics.median(values) if values else None
        fps = [r["fps"] for r in rs]
        vram = max(r["vram"] for r in rs)
        print(",".join([scene, fset, mode, clock, str(len(rs)), f"{statistics.median(fps):.1f}", f"{min(fps):.1f}", f"{max(fps):.1f}",
                        show(med("ft50")), show(med("ft99")), show(med("cpu50")), show(med("cpu99")), show(med("gpu50")),
                        show(med("gpu99")), show(med("disp50")), show(med("core"), "{:.1f}"),
                        f"{min(r['direct'] for r in rs):.3f}", f"{vram / 2**20:.0f}" if vram else "-",
                        f"{max(r['private'] for r in rs) / 2**20:.0f}"]))


main()
