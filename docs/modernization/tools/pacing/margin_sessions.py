"""The input margin and the ping at a frame rate: clients of traced builds (margin_trace.py), each on a dedicated server of
its own on this machine with two bots, all at once, a minute. A frame of 9 ms every 5 s moves the frames by a millisecond
against the server's ticks, ten times: at 100 frames a second nothing else does, and what a session shows depends on where
they fall, so that only the ten places together compare with another session.
The player flies forward and back (a spectator, the menu to join closed). SWAP=1 in the environment: with the vertical
sync. Then margin_read.py on the work folder's traces.

usage: margin_sessions.py <Jedi Academy's game folder> <work folder> <name>=<bin folder>,<frames a second>[,<microseconds of work added to each>] ..."""
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sanitizers"))
sys.dont_write_bytecode = True
import games

game, work = sys.argv[1], sys.argv[2]
cases = []
for i, case in enumerate(sys.argv[3:]):
    name, rest = case.split("=")
    bin_dir, fps, *more = rest.rsplit(",", 2) if rest.count(",") == 2 else rest.rsplit(",", 1)
    cases.append((name, bin_dir, int(fps), more[0] if more else "0", str(29110 + i)))
SERVER = "sv_pure 0\ng_gametype 0\nfraglimit 0\ntimelimit 0\nbot_minplayers 0\nmap mp/ffa3\nwait 100\naddbot Jedi 4\naddbot Reborn 4\n"
running = [games.start(bin_dir, f"{work}/{name}-server", game, "ded", SERVER, [("net_port", port)]) for name, bin_dir, fps, us, port in cases]
time.sleep(4)
for name, bin_dir, fps, us, port in cases:
    second = f"wait {2 * fps}\n"  # the command buffer runs twice a frame
    text = f"connect 127.0.0.1:{port}\n" + second * 5 + "togglemenu\n" + second + "netstats\n"
    for _ in range(10):
        text += f"com_maxfps 111\nwait 2\ncom_maxfps {fps}\n" + f"+forward\n{second}-forward\n+back\n{second}-back\n" * 2 + second
    os.environ.update(TMPTRACE=f"{work}/{name}.trace", TMPDRAW=f"{work}/{name}.draw", TMPWORK=us)
    running.append(games.start(bin_dir, f"{work}/{name}", game, "mp", text + "netstats\n",
                               [("com_maxfps", str(fps)), ("s_initsound", "0"), ("r_swapInterval", os.environ.get("SWAP", "0")), ("name", name)]))
time.sleep(63)
print("ended before the end:", [p.args[0] for p in running if p.poll() is not None])
for p in running:
    p.kill()
