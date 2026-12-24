"""The main memory and the video memory of a client, r_ext_compress_textures at 1 then at 0 (plan step 39), on Windows.

The sessions are load_times.py's (three maps, then the three again). Ten times a second, the process's memory
(GetProcessMemoryInfo) and what Windows counts for it on the graphics card (the counters "GPU Process Memory") are read.

usage: python -I texture_memory.py <bin folder> <work folder> <mp|ja|jo>
prints the highest value of each, in MB, for each setting. One call per game, at the same time: each process has its own
counters. The loads' times are load_times.py's to measure, one program at a time.
"""
import ctypes
import os
import subprocess
import sys
import threading
import time
from ctypes import wintypes

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # python -I leaves the script's folder out
import load_times

COUNTERS = ("Dedicated Usage", "Shared Usage")
PDH_FMT_LARGE = 0x400


class CounterItem(ctypes.Structure):  # PDH_FMT_COUNTERVALUE_ITEM_W, its union read as a large integer
    _fields_ = [("name", ctypes.c_wchar_p), ("status", wintypes.DWORD), ("value", ctypes.c_longlong)]


def gpu_memory(pdh, query, counters, pid):
    """The process's bytes for each of COUNTERS, on every graphics card; zeros before it uses one."""
    pdh.PdhCollectQueryData(query)
    totals = []
    for counter in counters:
        size, count = wintypes.DWORD(0), wintypes.DWORD(0)
        pdh.PdhGetFormattedCounterArrayW(counter, PDH_FMT_LARGE, ctypes.byref(size), ctypes.byref(count), None)
        buffer = ctypes.create_string_buffer(size.value + 4096)  # a process may start between the two calls
        size.value += 4096
        if pdh.PdhGetFormattedCounterArrayW(counter, PDH_FMT_LARGE, ctypes.byref(size), ctypes.byref(count), buffer):
            return [0] * len(COUNTERS)
        items = ctypes.cast(buffer, ctypes.POINTER(CounterItem))
        totals.append(sum(items[i].value for i in range(count.value) if items[i].name.startswith(f"pid_{pid}_")))
    return totals


def sample(started, highest):
    """Reads the process that `started` receives until it ends; keeps the highest values in `highest`."""
    pdh, query = ctypes.WinDLL("pdh"), ctypes.c_void_p()
    counters = [ctypes.c_void_p() for _ in COUNTERS]
    if pdh.PdhOpenQueryW(None, None, ctypes.byref(query)) or any(
            pdh.PdhAddEnglishCounterW(query, f"\\GPU Process Memory(*)\\{name}", None, ctypes.byref(counter))
            for name, counter in zip(COUNTERS, counters)):
        return
    while not started:
        time.sleep(0.01)
    while started[0].poll() is None:
        highest[:] = map(max, highest, gpu_memory(pdh, query, counters, started[0].pid))
        time.sleep(0.1)


def main():
    bin_dir, out, game = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
    options, popen = list(load_times.OPTIONS), subprocess.Popen
    for value in ("1", "0"):
        started, highest = [], [0] * len(COUNTERS)

        def start(*args, **kwargs):
            started.append(popen(*args, **kwargs))
            return started[0]

        subprocess.Popen = start  # session() keeps its process to itself
        load_times.OPTIONS = options + ["r_ext_compress_textures", value]
        thread = threading.Thread(target=sample, args=(started, highest), daemon=True)
        thread.start()
        _, (private, working_set) = load_times.session(bin_dir, f"{out}/{game}_{value}", game)
        thread.join()
        if not highest[0]:
            sys.exit(f"{game}: its video memory could not be read")
        dedicated, shared, private, working_set = (f"{bytes_ / 1048576:.0f}" for bytes_ in (*highest, private, working_set))
        print(f"| {game} | {value} | {dedicated} | {shared} | {working_set} | {private} |", flush=True)


main()
