"""Plan step 34, decision 12's probe: in the single player's renderer of a worktree at part 5's code (the skeleton's
readings in src/code/rd-vanilla/tr_ghoul2.cpp until part 6), every bolt's matrix read outside the drawing
compared with the exact pose's (the bones not smoothed). Usage: python -I smoothing_probe.py <worktree> [--remove]"""
import sys
from pathlib import Path

root = Path(sys.argv[1])
f = root / "src/code/rd-vanilla/tr_ghoul2.cpp"
backup = f.with_suffix(".cpp.probe12")

if "--remove" in sys.argv:
    f.write_bytes(backup.read_bytes())
    backup.unlink()
    print("removed")
    sys.exit(0)

src = f.read_text(encoding="utf-8")
old = "        Multiply_3x4Matrix(&retMatrix, &boneCache.EvalUnsmooth(boltList[boltNum].boneNumber), &skel->BasePoseMat);\n"
assert src.count(old) == 1, "anchor"
new = old + r"""        if (!HackadelicOnClient) {
            static long long n, nSmooth, nDiff, hist[8];
            static double sum, maxd, maxAxis;
            n++;
            if (boneCache.mSmoothingActive) {
                nSmooth++;
                mdxaBone_t exact;
                Multiply_3x4Matrix(&exact, &boneCache.Eval(boltList[boltNum].boneNumber), &skel->BasePoseMat);
                const double dx = exact.matrix[0][3] - retMatrix.matrix[0][3];
                const double dy = exact.matrix[1][3] - retMatrix.matrix[1][3];
                const double dz = exact.matrix[2][3] - retMatrix.matrix[2][3];
                const double d = sqrt(dx * dx + dy * dy + dz * dz);
                for (int r = 0; r < 3; r++) {
                    for (int c = 0; c < 3; c++) {
                        const double a = fabs((double)exact.matrix[r][c] - retMatrix.matrix[r][c]);
                        maxAxis = a > maxAxis ? a : maxAxis;
                    }
                }
                if (memcmp(&exact, &retMatrix, sizeof(exact))) {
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
                // the time since the model was last drawn, at the time the game asks
                static long long ageHist[2][5];
                const auto it = gProbeDrawTime.find(&boneCache);
                const int age = it != gProbeDrawTime.end() ? boneCache.incomingTime - it->second : -1;
                const int a = age < 0 ? 0 : age <= 20 ? 1 : age <= 50 ? 2 : age <= 200 ? 3 : 4;
                ageHist[d >= 10.0][a]++;
                if (n % 1000 == 0) {
                    Q_Println("G2SMOOTHAGE all: never={} <=20ms={} <=50ms={} <=200ms={} >200ms={} | >=10u: never={} <=20ms={} <=50ms={} <=200ms={} >200ms={}",
                              ageHist[0][0] + ageHist[1][0], ageHist[0][1] + ageHist[1][1], ageHist[0][2] + ageHist[1][2], ageHist[0][3] + ageHist[1][3],
                              ageHist[0][4] + ageHist[1][4], ageHist[1][0], ageHist[1][1], ageHist[1][2], ageHist[1][3], ageHist[1][4]);
                }
            }
            if (n % 1000 == 0) {
                Q_Println("G2SMOOTHSUM n={} smooth={} diff={} mean={:.4f} max={:.3f} maxAxis={:.4f} h<0.01={} <0.1={} <0.5={} <1={} <2={} <5={} <10={} >=10={}", n,
                          nSmooth, nDiff, nSmooth ? sum / nSmooth : 0.0, maxd, maxAxis, hist[0], hist[1], hist[2], hist[3], hist[4], hist[5], hist[6], hist[7]);
            }
        }
"""
decl = "void G2_GetBoltMatrixLow(CGhoul2Info& ghoul2, int boltNum, const vec3_t scale, mdxaBone_t& retMatrix)\n"
assert src.count(decl) == 1, "declaration"
src = src.replace(decl, "#include <unordered_map>\nstatic std::unordered_map<const CBoneCache*, int> gProbeDrawTime; // the time each cache was last drawn\n" + decl)
draw = "            RenderSurfaces(RS);\n        }\n    }\n    HackadelicOnClient = false;\n"
assert src.count(draw) == 1, "drawing"
src = src.replace(draw, "            RenderSurfaces(RS);\n            if (ghoul2[i].mBoneCache) {\n                gProbeDrawTime[ghoul2[i].mBoneCache] = currentTime;\n            }\n        }\n    }\n    HackadelicOnClient = false;\n")
backup.write_bytes(f.read_bytes())
f.write_text(src.replace(old, new), encoding="utf-8", newline="\n")
print("probe added")
