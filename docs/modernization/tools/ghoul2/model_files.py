"""A game's model files, read from its pk3 files (later files override earlier ones): the meshes' surfaces' shader
indexes as the file has them, and the MD3 files' levels of detail and limits."""
import re
import struct
import sys
import zipfile
from collections import Counter
from pathlib import Path

base = Path(sys.argv[1])
files = {}
for pk3 in sorted(base.glob("*.pk3"), key=lambda p: p.name.lower()):
    with zipfile.ZipFile(pk3) as z:
        for info in z.infolist():
            n = info.filename.lower().replace("\\", "/")
            if n.endswith((".glm", ".md3")):
                files[n] = (pk3, info.filename)


def read(entry):
    pk3, name = entry
    with zipfile.ZipFile(pk3) as z, z.open(name) as f:
        return f.read()


def cstr(b):
    return b.split(b"\0", 1)[0].decode("latin-1")


# meshes: every surface's shaderIndex as written in the file
surfs = 0
nonzero = Counter()
bracket = 0
for n, e in sorted(files.items()):
    if not n.endswith(".glm"):
        continue
    d = read(e)
    if d[:4] != b"2LGM":
        continue
    numSurfaces, ofsSurfHierarchy = struct.unpack_from("<2i", d, 8 + 128 + 4 + 4 + 4 + 4)
    p = ofsSurfHierarchy
    for _ in range(numSurfaces):
        name = cstr(d[p:p + 64])
        shader = cstr(d[p + 68:p + 132])
        shaderIndex, parentIndex, numChildren = struct.unpack_from("<3i", d, p + 132)
        surfs += 1
        if shaderIndex != 0:
            nonzero[n] += 1
        if shader.startswith("["):
            bracket += 1
        p += 144 + 4 * numChildren
print(f"meshes: {sum(1 for n in files if n.endswith('.glm'))} files, {surfs} surfaces, "
      f"{sum(nonzero.values())} with a shaderIndex other than 0 in the file ({len(nonzero)} files), {bracket} shaders '[...]'")
for n, c in nonzero.most_common(10):
    print(f"  {c} {n}")

# MD3 files: the levels of detail each model has, and the limits
lods = {}
for n in files:
    if not n.endswith(".md3"):
        continue
    m = re.match(r"(.*)_([12])\.md3$", n)
    stem, lod = (m.group(1), int(m.group(2))) if m else (n[:-4], 0)
    lods.setdefault(stem, set()).add(lod)
patterns = Counter(tuple(sorted(v)) for v in lods.values())
print(f"md3: {sum(1 for n in files if n.endswith('.md3'))} files, {len(lods)} models; levels present: "
      + ", ".join(f"{list(k)} {v}" for k, v in sorted(patterns.items())))
for stem, v in sorted(lods.items()):
    if v != set(range(max(v) + 1)):
        print(f"  gap: {stem} levels {sorted(v)}")
over = Counter()
bad = []
for n, e in sorted(files.items()):
    if not n.endswith(".md3"):
        continue
    d = read(e)
    ident, version = struct.unpack_from("<2i", d, 0)
    if d[:4] != b"IDP3" or version != 15:
        bad.append(f"{n} ident {d[:4]} version {version}")
        continue
    flags, numFrames, numTags, numSurfaces, numSkins, ofsFrames, ofsTags, ofsSurfaces, ofsEnd = struct.unpack_from("<9i", d, 72)
    if numFrames < 1:
        bad.append(f"{n} {numFrames} frames")
    p = ofsSurfaces
    for _ in range(numSurfaces):
        sident = d[p:p + 4]
        sname = cstr(d[p + 4:p + 68])
        sflags, sframes, nshaders, nverts, ntris, ofsTri, ofsSh, ofsSt, ofsXyz, sEnd = struct.unpack_from("<10i", d, p + 68)
        if nverts >= 1000:
            over["verts>=1000"] += 1
            print(f"  {n} {sname}: {nverts} verts")
        if nverts > 1000:
            over["verts>1000"] += 1
        if ntris * 3 >= 6000:
            over["tris>=2000"] += 1
            print(f"  {n} {sname}: {ntris} triangles")
        if ntris * 3 > 6000:
            over["tris>2000"] += 1
        over["surfaces"] += 1
        p += sEnd
print("md3 surfaces:", dict(over))
for b in bad:
    print("  refused by the loader:", b)
