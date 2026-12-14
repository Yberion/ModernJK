"""Plan step 34, part 7's probe, in the shared Ghoul2 code of a worktree at part 6's code (src/shared/ghoul2/engine;
part 7 changed the lines it patches), printed to the
games' consoles:
- G2STALELIST: the bone reads through a model's bone cache whose bone list is no longer the model's own (the instance's
  models moved by a model added to it, the cache still pointing at the list of before: a read of freed memory), among
  the bolts read (G2_GetBoltMatrixLow) and the models skinned for the traces and the gore (G2_TransformModel);
- G2BOLTLAG: in the drawing, each bolt of a bone a bolted model is placed on, against the same bolt with its bone smoothed
  at this drawing (the drawing's smoothing kept as it is: the bone's smoothed state saved and put back).
Usage: python -I bolt_probe.py <worktree> [--remove]"""
import sys
from pathlib import Path

root = Path(sys.argv[1])
files = {
    "skeleton": root / "src/shared/ghoul2/engine/G2_skeleton.cpp",
    "misc": root / "src/shared/ghoul2/engine/G2_misc.cpp",
}

if "--remove" in sys.argv:
    for f in files.values():
        backup = f.with_suffix(".cpp.probe7")
        f.write_bytes(backup.read_bytes())
        backup.unlink()
    print("removed")
    sys.exit(0)


def patch(f, old, new):
    src = f.read_text(encoding="utf-8")
    assert src.count(old) == 1, (f, old)
    backup = f.with_suffix(".cpp.probe7")
    if not backup.exists():
        backup.write_bytes(f.read_bytes())
    f.write_text(src.replace(old, new), encoding="utf-8", newline="")


STALE = r"""
void G2_ProbeStaleList(const CGhoul2Info& ghoul2)
{
    static long long reads, stale;
    reads++;
    if (ghoul2.mBoneCache && ghoul2.mBoneCache->rootBoneList != &ghoul2.mBlist) {
        stale++;
        Q_Println("G2STALELIST stale={} reads={} model={}", stale, reads, ghoul2.mFileName);
    }
    if (reads % 20000 == 0) {
        Q_Println("G2STALELIST stale={} reads={}", stale, reads);
    }
}
"""

skeleton = files["skeleton"]
patch(skeleton, "void G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix)\n{\n",
      STALE + "\nvoid G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix)\n{\n"
      "    G2_ProbeStaleList(ghoul2);\n")
patch(skeleton, "        Multiply_3x4Matrix(&retMatrix, &boneCache.EvalUnsmooth(boltList[boltNum].boneNumber), &skel->BasePoseMat);\n",
      "        Multiply_3x4Matrix(&retMatrix, &boneCache.EvalUnsmooth(boltList[boltNum].boneNumber), &skel->BasePoseMat);\n" + r"""        if (HackadelicOnClient && boneCache.mSmoothingActive) {
            static long long n, nDiff, hist[8];
            static double sum, maxd;
            n++;
            const int bone = boltList[boltNum].boneNumber;
            const CTransformBone saved = boneCache.mSmoothBones[bone];
            const int savedRender = boneCache.mFinalBones[bone].touchRender;
            mdxaBone_t now;
            Multiply_3x4Matrix(&now, &boneCache.EvalRender(bone), &skel->BasePoseMat);
            boneCache.mSmoothBones[bone] = saved;
            boneCache.mFinalBones[bone].touchRender = savedRender;
            const double dx = (double)now.matrix[0][3] - retMatrix.matrix[0][3];
            const double dy = (double)now.matrix[1][3] - retMatrix.matrix[1][3];
            const double dz = (double)now.matrix[2][3] - retMatrix.matrix[2][3];
            const double d = sqrt(dx * dx + dy * dy + dz * dz);
            if (memcmp(&now, &retMatrix, sizeof(now))) {
                nDiff++;
            }
            sum += d;
            maxd = d > maxd ? d : maxd;
            static const double edges[7] = {0.01, 0.1, 0.5, 1.0, 2.0, 5.0, 10.0};
            int b = 0;
            while (b < 7 && d >= edges[b]) {
                b++;
            }
            hist[b]++;
            if (n % 500 == 0) {
                Q_Println("G2BOLTLAG n={} other={} mean={:.3f} max={:.2f} hist <0.01={} <0.1={} <0.5={} <1={} <2={} <5={} <10={} >=10={}", n, nDiff,
                          sum / n, maxd, hist[0], hist[1], hist[2], hist[3], hist[4], hist[5], hist[6], hist[7]);
            }
        }
""")

misc = files["misc"]
patch(misc, "        assert(g.mBoneCache);\n        // stop us building this model more than once per frame\n",
      "        assert(g.mBoneCache);\n        G2_ProbeStaleList(g);\n        // stop us building this model more than once per frame\n")
patch(misc, "void G2_TransformModel(CGhoul2Info_v& ghoul2,", "void G2_ProbeStaleList(const CGhoul2Info& ghoul2);\nvoid G2_TransformModel(CGhoul2Info_v& ghoul2,")
print("probe written")
