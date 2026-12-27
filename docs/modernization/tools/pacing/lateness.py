# The TMPDBG pacing lines of each session's log of a bench: per session, the frame rate, the wake's mean lateness, its
# 99th percentile and its maximum, as the median over the session's 2 s windows (the first two left out: the start).
# usage: python -I lateness.py <bench folder> <tag>
import pathlib
import re
import statistics
import sys

LINE = re.compile(r"TMPDBG pacing ([\d.]+) fps, (\d+) waits, late mean ([\d.]+) us p99 ([\d.]+) us max ([\d.]+) us")
folder = pathlib.Path(sys.argv[1])
print(f"{'session':28} {'fps':>8} {'mean us':>8} {'p99 us':>8} {'max us':>8} {'windows':>8}")
for home in sorted(folder.glob(f"home-{sys.argv[2]}-*")):
    log = home / "base" / "qconsole.log"
    if not log.exists():
        log = home / "base" / "qconsole_server.log"  # a dedicated server's
    if not log.exists():
        continue
    rows = [tuple(float(x) for x in m.groups()) for m in map(LINE.search, log.read_text(errors="replace").splitlines()) if m]
    rows = rows[2:]
    if not rows:
        print(f"{home.name[len('home-') + len(sys.argv[2]) + 1:]:28} no lines")
        continue
    med = lambda i: statistics.median(r[i] for r in rows)
    print(f"{home.name[len('home-') + len(sys.argv[2]) + 1:]:28} {med(0):8.2f} {med(2):8.1f} {med(3):8.1f} {med(4):8.1f} {len(rows):8}")
