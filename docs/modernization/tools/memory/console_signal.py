"""Starts a dedicated server in a hidden console of its own, sends it Ctrl+C once its map runs, and tells how it ended
(Windows; plan step 38, decision 34): expected, "ended in" well under a second, exit code 0, the game's shutdown in its log.
A public server, as by default (dedicated 2), which also tells the masters at its end; the masters' names are empty here.
usage: python -I console_signal.py <bin folder> <home folder> <port>"""
import ctypes
import shutil
import subprocess
import sys
import time
from pathlib import Path

BIN, HOME = Path(sys.argv[1]), Path(sys.argv[2])
GAME = "E:/Jeux/Jedi Academy default - ModernJK"
kernel = ctypes.windll.kernel32

(HOME / "base").mkdir(parents=True, exist_ok=True)
shutil.copy(BIN / "jampgamex86_64.dll", HOME / "base")
log = HOME / "base/qconsole_server.log"
log.unlink(missing_ok=True)
kernel.SetConsoleCtrlHandler(None, False)  # a child inherits the order to ignore Ctrl+C a background shell gives
hidden = subprocess.STARTUPINFO()
hidden.dwFlags = subprocess.STARTF_USESHOWWINDOW
server = subprocess.Popen(
    [str(BIN / "modernjkded.x86_64.exe"), "+set", "fs_basepath", GAME, "+set", "fs_homepath", str(HOME), "+set", "net_port", sys.argv[3], "+set", "logfile", "2",
     "+set", "sv_master1", "", "+set", "sv_master2", "", "+devmap", "mp/ffa3"],
    cwd=BIN, startupinfo=hidden, creationflags=subprocess.CREATE_NEW_CONSOLE)
time.sleep(12)
print("running before the signal:", server.poll() is None)
kernel.FreeConsole()
print("attached:", bool(kernel.AttachConsole(server.pid)))
kernel.SetConsoleCtrlHandler(None, True)
start = time.monotonic()
print("sent:", bool(kernel.GenerateConsoleCtrlEvent(0, 0)))
try:
    code = server.wait(15)
    print(f"ended in {time.monotonic() - start:.2f} s, exit code {code}")
except subprocess.TimeoutExpired:
    server.kill()
    print("still running after 15 s: killed")
lines = log.read_text(encoding="latin-1").splitlines()
print("\n".join(lines[-4:]))
