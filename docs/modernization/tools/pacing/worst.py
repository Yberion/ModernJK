# The TMPDBG pacing lines of each session's log: over the session's 2 s windows (the first two left out), the largest
# of the windows' latest wake, how many windows had a wake more than 100 us late, and the five latest.
# usage: python -I worst.py <bench folder> <tag>
import pathlib
import re
import sys

LINE = re.compile(r"TMPDBG pacing ([\d.]+) fps, (\d+) waits, late mean ([\d.]+) us p99 ([\d.]+) us max ([\d.]+) us")
folder = pathlib.Path(sys.argv[1])
print(f"{'session':24} {'windows':>7} {'waits':>8} {'worst us':>9} {'>100 us':>8}  five latest (us)")
for home in sorted(folder.glob(f"home-{sys.argv[2]}-*")):
    log = home / "base" / "qconsole.log"
    if not log.exists():
        log = home / "base" / "qconsole_server.log"  # a dedicated server's
    if not log.exists():
        continue
    rows = [tuple(float(x) for x in m.groups()) for m in map(LINE.search, log.read_text(errors="replace").splitlines()) if m][2:]
    if not rows:
        continue
    worst = sorted((r[4] for r in rows), reverse=True)
    name = home.name[len("home-") + len(sys.argv[2]) + 1:]
    print(f"{name:24} {len(rows):7} {int(sum(r[1] for r in rows)):8} {worst[0]:9.1f} {sum(w > 100 for w in worst):8}  {' '.join(f'{w:.0f}' for w in worst[:5])}")
