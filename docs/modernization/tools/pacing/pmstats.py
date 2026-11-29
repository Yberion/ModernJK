# Per session of a bench (its label and process id in <tag>.csv), the presents PresentMon recorded for that process
# between 5 s and 25 s after its first one: the frame rate, the time between presents (mean, median, 99th
# percentile, max), the present modes, the share of frames never shown, the time from present to display.
# usage: python -I pmstats.py <tag.csv> <tag-presentmon.csv>
import csv
import statistics
import sys
from collections import Counter

runs = []
for line in open(sys.argv[1], encoding="utf-8-sig").read().splitlines()[1:]:
    fields = line.split(",")
    if len(fields) < 3 or fields[2] in ("", "exited"):
        continue
    # the first runs wrote the CPU with a decimal comma: label, pid, whole, fraction, ...
    cpu = f"{fields[2]}.{fields[3]}" if len(fields) == 8 else fields[2]
    runs.append({"label": fields[0], "pid": fields[1], "cpu": cpu})
frames = {}
for row in csv.DictReader(open(sys.argv[2], encoding="utf-8-sig")):
    frames.setdefault(row["ProcessID"], []).append(row)


def pct(values, p):
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(round(p / 100 * (len(ordered) - 1))))]


print(f"{'session':24} {'cpu%':>6} {'fps':>7} {'mean':>6} {'p50':>6} {'p99':>6} {'max':>6} {'drop%':>6} {'disp':>6}  modes")
for run in runs:
    rows = frames.get(run["pid"], [])
    if not rows:
        print(f"{run['label']:24} {float(run['cpu']):6.1f}  no presents")
        continue
    start = float(rows[0]["TimeInSeconds"])
    window = [r for r in rows if start + 5 <= float(r["TimeInSeconds"]) < start + 25]
    gaps = [float(r["msBetweenPresents"]) for r in window]
    dropped = sum(1 for r in window if r["Dropped"] == "1")
    shown = [float(r["msUntilDisplayed"]) for r in window if r["Dropped"] != "1" and float(r["msUntilDisplayed"]) > 0]
    span = float(window[-1]["TimeInSeconds"]) - float(window[0]["TimeInSeconds"])
    modes = Counter(r["PresentMode"] for r in window)
    mode_text = ", ".join(f"{m} {100 * c / len(window):.0f}%" for m, c in modes.most_common())
    print(f"{run['label']:24} {float(run['cpu']):6.1f} {len(window) / span:7.1f} {statistics.mean(gaps):6.2f} {pct(gaps, 50):6.2f} {pct(gaps, 99):6.2f} "
          f"{max(gaps):6.2f} {100 * dropped / len(window):6.1f} {statistics.median(shown) if shown else 0:6.2f}  {mode_text}")
