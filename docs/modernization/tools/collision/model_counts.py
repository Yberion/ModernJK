"""The largest number of models (the world and its brush models) in the maps of the given lists.
usage: python -I model_counts.py <map list>..."""
import struct
import sys

counts = []
for listing in sys.argv[1:]:
    for path in open(listing).read().split():
        data = open(path, "rb").read()
        ofs, length = struct.unpack_from("<ii", data, 8 + 8 * 7)
        counts.append((length // 40, path))
counts.sort(reverse=True)
for n, path in counts[:5]:
    print(n, path)
