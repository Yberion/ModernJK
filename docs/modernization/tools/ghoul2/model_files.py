"""A game's model files, read from its pk3 files (later files override earlier ones): the meshes' surfaces' shader
indexes as the file has them, the MD3 files' levels of detail and limits; then what the files' checks could refuse
(part 8 of plan step 34): an MD3's levels of detail with other frame counts than its first, its frames' and tags'
floats not finite, its offsets not multiples of 4, a mesh's levels of detail past MAX_LODS (8) and its surfaces of
fewer than 3 vertices (a surface bolt reads 3), an animation's bones without a name and its frames.
Usage: python -I model_files.py <game base folder>"""
import math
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
            if n.endswith((".glm", ".md3", ".gla")):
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


def finite(d, at, count):
    return all(math.isfinite(v) for v in struct.unpack_from(f"<{count}f", d, at))


# MD3 files: each level of detail's frames against its first's, the frames' (bounds, origin, radius) and tags' (origin,
# axes) floats, the offsets' alignment
md3 = {}
for n, e in sorted(files.items()):
    if n.endswith(".md3"):
        d = read(e)
        if d[:4] == b"IDP3":
            md3[n] = d
frames_off = []
not_finite = []
unaligned = []
for n, d in md3.items():
    numFrames, numTags, numSurfaces, numSkins, ofsFrames, ofsTags, ofsSurfaces, ofsEnd = struct.unpack_from("<8i", d, 76)
    m = re.match(r"(.*)_([12])\.md3$", n)
    if m and m.group(1) + ".md3" in md3:
        first = struct.unpack_from("<i", md3[m.group(1) + ".md3"], 76)[0]
        if first != numFrames:
            frames_off.append(f"{n}: {numFrames} frames, its first level {first}")
    for f in range(numFrames):
        if not finite(d, ofsFrames + f * 56, 10):
            not_finite.append(f"{n} frame {f}")
    for t in range(numFrames * numTags):
        if not finite(d, ofsTags + t * 112 + 64, 12):
            not_finite.append(f"{n} tag {t}")
    offsets = [ofsFrames, ofsTags, ofsSurfaces, ofsEnd]
    p = ofsSurfaces
    for _ in range(numSurfaces):
        sEnd = struct.unpack_from("<10i", d, p + 68)[9]
        offsets += [p] + list(struct.unpack_from("<5i", d, p + 68 + 20))
        p += sEnd
    if any(o % 4 for o in offsets):
        unaligned.append(n)
print(f"md3 checks: {len(md3)} files; levels with other frames than their first: {len(frames_off)}; floats not finite: "
      f"{len(not_finite)}; offsets not multiples of 4: {len(unaligned)}")
for line in frames_off[:10] + not_finite[:10] + unaligned[:10]:
    print("  ", line)

# meshes: their levels of detail, their surfaces of fewer than 3 vertices at each level
most_lods = 0
most_verts = 0
most_triangles = 0
small = Counter()
small_names = Counter()
for n, e in sorted(files.items()):
    if not n.endswith(".glm"):
        continue
    d = read(e)
    if d[:4] != b"2LGM":
        continue
    numLODs, ofsLODs, numSurfaces, ofsSurfHierarchy = struct.unpack_from("<4i", d, 144)
    most_lods = max(most_lods, numLODs)
    names = []
    p = ofsSurfHierarchy
    for _ in range(numSurfaces):
        names.append(cstr(d[p:p + 64]))
        p += 144 + 4 * struct.unpack_from("<i", d, p + 140)[0]
    lod = ofsLODs
    for level in range(numLODs):
        table = lod + 4
        for s in range(numSurfaces):
            surface = table + struct.unpack_from("<i", d, table + 4 * s)[0]
            numVerts, ofsVerts, numTriangles = struct.unpack_from("<3i", d, surface + 12)
            most_verts = max(most_verts, numVerts)
            most_triangles = max(most_triangles, numTriangles)
            if numVerts < 3:
                small[n] += 1
                small_names[names[s]] += 1
        lod += struct.unpack_from("<i", d, lod)[0]
print(f"glm checks: {sum(1 for n in files if n.endswith('.glm'))} files, at most {most_lods} levels of detail, "
      f"{most_verts} vertices and {most_triangles} triangles a surface; "
      f"surfaces of fewer than 3 vertices: {sum(small.values())} in {len(small)} files")
for name, c in small_names.most_common(10):
    print(f"   {c} {name}")

# animations: their bones' names, their frames
unnamed = []
most_frames = (0, "")
for n, e in sorted(files.items()):
    if not n.endswith(".gla"):
        continue
    d = read(e)
    if d[:4] != b"2LGA":
        continue
    numFrames, ofsFrames, numBones = struct.unpack_from("<3i", d, 76)
    most_frames = max(most_frames, (numFrames, n))
    for b in range(numBones):
        skel = 100 + struct.unpack_from("<i", d, 100 + 4 * b)[0]
        if not cstr(d[skel:skel + 64]):
            unnamed.append(f"{n} bone {b}")
print(f"gla checks: {sum(1 for n in files if n.endswith('.gla'))} files; bones without a name: {len(unnamed)}; "
      f"frames at most {most_frames[0]} ({most_frames[1]})")
for line in unnamed[:10]:
    print("  ", line)
