// Temporary, measurement only (plan step 24 prototype): every collision call of the server recorded with its result,
// replayed against the engine's collision and against a bounding volume hierarchy over the same brushes and patches.
// Included at the end of cm_trace.cpp in a scratch worktree; never part of the engine.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <x86intrin.h>

#include "cm_patch.h"
#include "tmptrace.h"

bool tmp_recording = false;
int tmp_walkMode = 0;
#include <cstdlib>

int CM_PointLeafnum_r(const vec3_t p, int num, clipMap_t* local);

namespace tmp {

struct Rec {
    uint8_t kind; // 0 box trace, 1 transformed box trace, 2 point contents, 3 transformed point contents, 4 temp box model
    uint8_t capsule;
    uint8_t flags; // 1: mins given, 2: maxs given, 4: origin given, 8: angles given
    uint8_t pad;
    int32_t model;
    uint32_t mask;
    float start[3], end[3], mins[3], maxs[3], origin[3], angles[3];
    trace_t result; // kinds 2 and 3: result.contents
};
static_assert(sizeof(trace_t) == 48);
static_assert(sizeof(Rec) == 132);

struct Header {
    char magic[4];
    int32_t version;
    char map[64];
    int32_t numBrushes, numPlanes, numLeafs, numNodes;
};

static std::FILE* recFile = nullptr;
static std::vector<Rec> buffer;
static int recIndex = 0;

static void Flush()
{
    if (recFile && !buffer.empty()) {
        std::fwrite(buffer.data(), sizeof(Rec), buffer.size(), recFile);
        std::fflush(recFile);
        buffer.clear();
    }
}

static void Push(const Rec& r)
{
    buffer.push_back(r);
    if (buffer.size() >= 65536) {
        Flush();
    }
}

static void Copy3(float* d, const float* s, uint8_t& flags, uint8_t bit)
{
    if (s) {
        d[0] = s[0];
        d[1] = s[1];
        d[2] = s[2];
        flags |= bit;
    }
    else {
        d[0] = d[1] = d[2] = 0;
    }
}

// ------------------------------------------------------------------------------------------------------------------
// the world traced through a bounding volume hierarchy over the world's brushes and patches

struct BNode {
    float lo[3];
    int32_t first; // interior: the left child (the right one follows it); leaf: the first index into bidx
    float hi[3];
    int32_t count; // 0 for an interior node
};
struct BPrim {
    float lo[3], hi[3], c[3];
    int32_t ref; // >= 0: a brush; < 0: -1 - the surface of a patch
};

static std::vector<BNode> bnodes;
static std::vector<int32_t> bidx;
static std::vector<BPrim> bprims;
static std::string bvhMap;
static int leafMax = 2;
static float margin = 1.0f;
static double buildMs = 0;
static uint64_t cBvhNodes, cBvhPrims, cBvhTraces;

static float Area(const float lo[3], const float hi[3])
{
    const float dx = hi[0] - lo[0], dy = hi[1] - lo[1], dz = hi[2] - lo[2];
    return dx * dy + dy * dz + dz * dx;
}

static void BuildNode(int nodeIdx, int first, int count)
{
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    float clo[3] = {1e30f, 1e30f, 1e30f}, chi[3] = {-1e30f, -1e30f, -1e30f};
    for (int k = first; k < first + count; k++) {
        const BPrim& p = bprims[bidx[k]];
        for (int i = 0; i < 3; i++) {
            lo[i] = std::min(lo[i], p.lo[i]);
            hi[i] = std::max(hi[i], p.hi[i]);
            clo[i] = std::min(clo[i], p.c[i]);
            chi[i] = std::max(chi[i], p.c[i]);
        }
    }
    {
        BNode& n = bnodes[nodeIdx];
        std::memcpy(n.lo, lo, sizeof(lo));
        std::memcpy(n.hi, hi, sizeof(hi));
        n.first = first;
        n.count = count;
    }
    if (count <= leafMax) {
        return;
    }
    // binned surface area heuristic over the centroids
    constexpr int BINS = 16;
    int bestAxis = -1, bestSplit = 0;
    float bestCost = 1e30f;
    for (int axis = 0; axis < 3; axis++) {
        const float extent = chi[axis] - clo[axis];
        if (extent <= 0) {
            continue;
        }
        int cnt[BINS] = {};
        float blo[BINS][3], bhi[BINS][3];
        for (int b = 0; b < BINS; b++) {
            for (int i = 0; i < 3; i++) {
                blo[b][i] = 1e30f;
                bhi[b][i] = -1e30f;
            }
        }
        const float scale = BINS / extent;
        for (int k = first; k < first + count; k++) {
            const BPrim& p = bprims[bidx[k]];
            int b = std::min(BINS - 1, static_cast<int>((p.c[axis] - clo[axis]) * scale));
            cnt[b]++;
            for (int i = 0; i < 3; i++) {
                blo[b][i] = std::min(blo[b][i], p.lo[i]);
                bhi[b][i] = std::max(bhi[b][i], p.hi[i]);
            }
        }
        float leftArea[BINS - 1], rightArea[BINS - 1];
        int leftCount[BINS - 1], rightCount[BINS - 1];
        float llo[3] = {1e30f, 1e30f, 1e30f}, lhi[3] = {-1e30f, -1e30f, -1e30f};
        float rlo[3] = {1e30f, 1e30f, 1e30f}, rhi[3] = {-1e30f, -1e30f, -1e30f};
        int lsum = 0, rsum = 0;
        for (int b = 0; b < BINS - 1; b++) {
            lsum += cnt[b];
            leftCount[b] = lsum;
            for (int i = 0; i < 3; i++) {
                llo[i] = std::min(llo[i], blo[b][i]);
                lhi[i] = std::max(lhi[i], bhi[b][i]);
            }
            leftArea[b] = lsum ? Area(llo, lhi) : 0;
            const int rb = BINS - 1 - b;
            rsum += cnt[rb];
            rightCount[rb - 1] = rsum;
            for (int i = 0; i < 3; i++) {
                rlo[i] = std::min(rlo[i], blo[rb][i]);
                rhi[i] = std::max(rhi[i], bhi[rb][i]);
            }
            rightArea[rb - 1] = rsum ? Area(rlo, rhi) : 0;
        }
        for (int b = 0; b < BINS - 1; b++) {
            if (!leftCount[b] || !rightCount[b]) {
                continue;
            }
            const float cost = leftCount[b] * leftArea[b] + rightCount[b] * rightArea[b];
            if (cost < bestCost) {
                bestCost = cost;
                bestAxis = axis;
                bestSplit = b;
            }
        }
    }
    int mid;
    if (bestAxis < 0) {
        // every centroid at one point: split in the middle of the list
        mid = first + count / 2;
    }
    else {
        const float extent = chi[bestAxis] - clo[bestAxis];
        const float scale = BINS / extent;
        auto it = std::partition(bidx.begin() + first, bidx.begin() + first + count, [&](int32_t pi) {
            const BPrim& p = bprims[pi];
            return std::min(BINS - 1, static_cast<int>((p.c[bestAxis] - clo[bestAxis]) * scale)) <= bestSplit;
        });
        mid = static_cast<int>(it - bidx.begin());
        if (mid == first || mid == first + count) {
            mid = first + count / 2;
        }
    }
    const int left = static_cast<int>(bnodes.size());
    bnodes.push_back({});
    bnodes.push_back({});
    bnodes[nodeIdx].first = left;
    bnodes[nodeIdx].count = 0;
    BuildNode(left, first, mid - first);
    BuildNode(left + 1, mid, first + count - mid);
}

static void BuildBvh4();
static void BuildBvh()
{
    const auto t0 = std::chrono::steady_clock::now();
    bnodes.clear();
    bidx.clear();
    bprims.clear();
    std::vector<uint8_t> seenBrush(cmg.numBrushes, 0), seenSurf(cmg.numSurfaces, 0);
    // only the leaves of the world's tree: the map's file also holds a leaf for each brush model (doors, movers)
    std::vector<uint8_t> worldLeaf(cmg.numLeafs, 0);
    {
        std::vector<int> st{0};
        while (!st.empty()) {
            const int nn = st.back();
            st.pop_back();
            if (nn < 0) {
                worldLeaf[-1 - nn] = 1;
                continue;
            }
            st.push_back(cmg.nodes[nn].children[0]);
            st.push_back(cmg.nodes[nn].children[1]);
        }
    }
    for (int l = 0; l < cmg.numLeafs; l++) {
        if (!worldLeaf[l]) {
            continue;
        }
        const cLeaf_t& leaf = cmg.leafs[l];
        for (int k = 0; k < leaf.numLeafBrushes; k++) {
            const int bn = cmg.leafbrushes[leaf.firstLeafBrush + k];
            if (seenBrush[bn]) {
                continue;
            }
            seenBrush[bn] = 1;
            const cbrush_t& b = cmg.brushes[bn];
            BPrim p;
            for (int i = 0; i < 3; i++) {
                p.lo[i] = b.bounds[0][i];
                p.hi[i] = b.bounds[1][i];
                p.c[i] = 0.5f * (p.lo[i] + p.hi[i]);
            }
            p.ref = bn;
            bprims.push_back(p);
        }
        for (int k = 0; k < leaf.numLeafSurfaces; k++) {
            const int sn = cmg.leafsurfaces[leaf.firstLeafSurface + k];
            if (!cmg.surfaces[sn] || seenSurf[sn]) {
                continue;
            }
            seenSurf[sn] = 1;
            const patchCollide_t* pc = cmg.surfaces[sn]->pc;
            BPrim p;
            for (int i = 0; i < 3; i++) {
                p.lo[i] = pc->bounds[0][i];
                p.hi[i] = pc->bounds[1][i];
                p.c[i] = 0.5f * (p.lo[i] + p.hi[i]);
            }
            p.ref = -1 - sn;
            bprims.push_back(p);
        }
    }
    bidx.resize(bprims.size());
    for (size_t i = 0; i < bidx.size(); i++) {
        bidx[i] = static_cast<int32_t>(i);
    }
    bnodes.reserve(bprims.size() * 2 + 1);
    bnodes.push_back({});
    if (!bprims.empty()) {
        BuildNode(0, 0, static_cast<int>(bprims.size()));
    }
    // the primitives in the order of the leaves, so that a leaf reads them in sequence
    std::vector<BPrim> ordered(bprims.size());
    for (size_t i = 0; i < bidx.size(); i++) {
        ordered[i] = bprims[bidx[i]];
        bidx[i] = static_cast<int32_t>(i);
    }
    bprims.swap(ordered);
    buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    bvhMap = cmg.name;
    BuildBvh4();
    Q_Println("bvh: {} primitives, {} nodes, leaf size {}, margin {}, built in {:.2f} ms, {} bytes", bprims.size(), bnodes.size(), leafMax, margin, buildMs,
              bnodes.size() * sizeof(BNode) + bprims.size() * sizeof(BPrim) + bidx.size() * 4);
}

static void BuildLeafBoxes();
static std::string leafMap;
static std::vector<int32_t> visitedLeafs;
static void EnsureBvh()
{
    if (bvhMap != cmg.name) {
        BuildBvh();
    }
    if (leafMap != cmg.name) {
        BuildLeafBoxes();
    }
}

struct Ray {
    float p[3], inv[3], e[3];
    bool par[3];
};

static void MakeRay(const traceWork_t* tw, Ray& r)
{
    for (int i = 0; i < 3; i++) {
        r.p[i] = tw->start[i];
        const float d = tw->end[i] - tw->start[i];
        r.par[i] = (d == 0.0f);
        r.inv[i] = r.par[i] ? 0.0f : 1.0f / d;
        float e = tw->size[1][i];
        if (tw->sphere.use) {
            e = std::max(e, static_cast<float>(Q_fabs(tw->sphere.offset[i]) + tw->sphere.radius));
        }
        r.e[i] = e + margin;
    }
}

// the entry fraction of the segment into the node's box widened by the swept shape and the margin, or a value above 1
static inline float Entry(const Ray& r, const float* lo, const float* hi)
{
    float tmin = -1e30f, tmax = 1e30f;
    for (int i = 0; i < 3; i++) {
        const float a = lo[i] - r.e[i], b = hi[i] + r.e[i];
        if (r.par[i]) {
            if (r.p[i] < a || r.p[i] > b) {
                return 2.0f;
            }
            continue;
        }
        float t0 = (a - r.p[i]) * r.inv[i], t1 = (b - r.p[i]) * r.inv[i];
        if (t0 > t1) {
            std::swap(t0, t1);
        }
        tmin = std::max(tmin, t0);
        tmax = std::min(tmax, t1);
    }
    if (tmin > tmax || tmax < 0.0f) {
        return 2.0f;
    }
    return tmin;
}

static void BvhTrace(traceWork_t* tw, trace_t& trace)
{
    cBvhTraces++;
    Ray r;
    MakeRay(tw, r);
    struct Item {
        int node;
        float t;
    };
    Item stack[128];
    int sp = 0;
    const float t0 = Entry(r, bnodes[0].lo, bnodes[0].hi);
    if (t0 > 1.0f) {
        return;
    }
    stack[sp++] = {0, t0};
    while (sp) {
        const Item it = stack[--sp];
        if (it.t > trace.fraction) {
            continue;
        }
        const BNode& n = bnodes[it.node];
        cBvhNodes++;
        if (n.count) {
            for (int k = n.first; k < n.first + n.count; k++) {
                const BPrim& p = bprims[k];
                cBvhPrims++;
                if (p.ref >= 0) {
                    cbrush_t* b = &cmg.brushes[p.ref];
                    if (!Any(b->contents & tw->contents)) {
                        continue;
                    }
                    CM_TraceThroughBrush(tw, trace, b, false);
                }
                else {
                    if (cm_noCurves->integer) {
                        continue;
                    }
                    cPatch_t* patch = cmg.surfaces[-1 - p.ref];
                    if (!Any(patch->contents & tw->contents)) {
                        continue;
                    }
                    CM_TraceThroughPatch(tw, trace, patch);
                }
                if (!trace.fraction) {
                    return;
                }
            }
            continue;
        }
        const int a = n.first, b = n.first + 1;
        const float ta = Entry(r, bnodes[a].lo, bnodes[a].hi);
        const float tb = Entry(r, bnodes[b].lo, bnodes[b].hi);
        // the nearer child on top of the stack
        if (ta <= tb) {
            if (tb <= 1.0f) {
                stack[sp++] = {b, tb};
            }
            if (ta <= 1.0f) {
                stack[sp++] = {a, ta};
            }
        }
        else {
            if (ta <= 1.0f) {
                stack[sp++] = {a, ta};
            }
            if (tb <= 1.0f) {
                stack[sp++] = {b, tb};
            }
        }
    }
}

// a 4-wide hierarchy collapsed from the binary one: each node holds its up to four children's boxes as four lanes,
// tested at once with SSE2; the primitives are the binary hierarchy's, in the same order
struct alignas(16) Node4 {
    float lox[4], loy[4], loz[4], hix[4], hiy[4], hiz[4];
    int32_t child[4]; // a node, or the first primitive of a leaf
    int32_t count[4]; // 0: a node; above 0: a leaf's primitives; -1: an empty lane
};
static std::vector<Node4> nodes4;
static uint64_t cBvh4Nodes;

static int Collapse(int n2)
{
    // the node's children, opened until four: the largest interior one first
    int kids[4];
    int nk = 0;
    kids[nk++] = bnodes[n2].first;
    kids[nk++] = bnodes[n2].first + 1;
    while (nk < 4) {
        int best = -1;
        float bestArea = -1;
        for (int k = 0; k < nk; k++) {
            const BNode& c = bnodes[kids[k]];
            if (c.count == 0) {
                const float a = Area(c.lo, c.hi);
                if (a > bestArea) {
                    bestArea = a;
                    best = k;
                }
            }
        }
        if (best < 0) {
            break;
        }
        const int open = kids[best];
        kids[best] = bnodes[open].first;
        kids[nk++] = bnodes[open].first + 1;
    }
    const int idx = static_cast<int>(nodes4.size());
    nodes4.push_back({});
    for (int k = 0; k < 4; k++) {
        Node4& n = nodes4[idx];
        if (k >= nk) {
            n.lox[k] = n.loy[k] = n.loz[k] = 1e30f;
            n.hix[k] = n.hiy[k] = n.hiz[k] = -1e30f;
            n.child[k] = 0;
            n.count[k] = -1;
            continue;
        }
        const BNode& c = bnodes[kids[k]];
        n.lox[k] = c.lo[0];
        n.loy[k] = c.lo[1];
        n.loz[k] = c.lo[2];
        n.hix[k] = c.hi[0];
        n.hiy[k] = c.hi[1];
        n.hiz[k] = c.hi[2];
        if (c.count) {
            n.child[k] = c.first;
            n.count[k] = c.count;
        }
        else {
            const int sub = Collapse(kids[k]);
            nodes4[idx].child[k] = sub;
            nodes4[idx].count[k] = 0;
        }
    }
    return idx;
}

static void BuildBvh4()
{
    nodes4.clear();
    if (bnodes.empty() || bnodes[0].count) {
        return; // a map whose whole hierarchy is one leaf: not handled by the prototype
    }
    nodes4.reserve(bnodes.size() / 2 + 1);
    Collapse(0);
    Q_Println("bvh4: {} nodes, {} bytes", nodes4.size(), nodes4.size() * sizeof(Node4));
}

static void Bvh4Trace(traceWork_t* tw, trace_t& trace)
{
    Ray r;
    MakeRay(tw, r);
    // per axis: the segment's start and inverse direction; a parallel axis keeps its start inside or outside the slab
    const __m128 px = _mm_set1_ps(r.p[0]), py = _mm_set1_ps(r.p[1]), pz = _mm_set1_ps(r.p[2]);
    const __m128 ix = _mm_set1_ps(r.inv[0]), iy = _mm_set1_ps(r.inv[1]), iz = _mm_set1_ps(r.inv[2]);
    const __m128 ex = _mm_set1_ps(r.e[0]), ey = _mm_set1_ps(r.e[1]), ez = _mm_set1_ps(r.e[2]);
    const __m128 ninf = _mm_set1_ps(-1e30f), pinf = _mm_set1_ps(1e30f), zero = _mm_setzero_ps(), one = _mm_set1_ps(1.0f);
    struct Item {
        int node;
        float t;
    };
    Item stack[256];
    int sp = 0;
    stack[sp++] = {0, -1e30f};
    auto axis = [&](const float* lo, const float* hi, __m128 p, __m128 inv, __m128 e, bool par, __m128& tmin, __m128& tmax) {
        const __m128 a = _mm_sub_ps(_mm_load_ps(lo), e), b = _mm_add_ps(_mm_load_ps(hi), e);
        if (par) {
            const __m128 inside = _mm_and_ps(_mm_cmpge_ps(p, a), _mm_cmple_ps(p, b));
            tmin = _mm_or_ps(_mm_and_ps(inside, tmin), _mm_andnot_ps(inside, pinf));
            tmax = _mm_or_ps(_mm_and_ps(inside, tmax), _mm_andnot_ps(inside, ninf));
            return;
        }
        const __m128 t0 = _mm_mul_ps(_mm_sub_ps(a, p), inv), t1 = _mm_mul_ps(_mm_sub_ps(b, p), inv);
        tmin = _mm_max_ps(tmin, _mm_min_ps(t0, t1));
        tmax = _mm_min_ps(tmax, _mm_max_ps(t0, t1));
    };
    // a leaf lane: its primitives in order; false once the trace stops at fraction 0
    auto leafLane = [&](int code) {
        const Node4& owner = nodes4[code / 4];
        const int lane = code % 4;
        for (int k = owner.child[lane]; k < owner.child[lane] + owner.count[lane]; k++) {
            const BPrim& p = bprims[k];
            if (p.ref >= 0) {
                cbrush_t* b = &cmg.brushes[p.ref];
                if (!Any(b->contents & tw->contents)) {
                    continue;
                }
                CM_TraceThroughBrush(tw, trace, b, false);
            }
            else {
                if (cm_noCurves->integer) {
                    continue;
                }
                cPatch_t* patch = cmg.surfaces[-1 - p.ref];
                if (!Any(patch->contents & tw->contents)) {
                    continue;
                }
                CM_TraceThroughPatch(tw, trace, patch);
            }
            if (!trace.fraction) {
                return false;
            }
        }
        return true;
    };
    while (sp) {
        const Item it = stack[--sp];
        if (it.t > trace.fraction) {
            continue;
        }
        if (it.node < 0) {
            if (!leafLane(-1 - it.node)) {
                return;
            }
            continue;
        }
        const Node4& n = nodes4[it.node];
        cBvh4Nodes++;
        __m128 tmin = ninf, tmax = pinf;
        axis(n.lox, n.hix, px, ix, ex, r.par[0], tmin, tmax);
        axis(n.loy, n.hiy, py, iy, ey, r.par[1], tmin, tmax);
        axis(n.loz, n.hiz, pz, iz, ez, r.par[2], tmin, tmax);
        const __m128 lim = _mm_min_ps(one, _mm_set1_ps(trace.fraction));
        const __m128 ok = _mm_and_ps(_mm_and_ps(_mm_cmple_ps(tmin, tmax), _mm_cmpge_ps(tmax, zero)), _mm_cmple_ps(tmin, lim));
        int mask = _mm_movemask_ps(ok);
        if (!mask) {
            continue;
        }
        alignas(16) float tm[4];
        _mm_store_ps(tm, tmin);
        // the leaves at once, nearest first; the nodes pushed farthest first so that the nearest is popped first
        Item hits[4];
        int nh = 0;
        while (mask) {
            const int k = __builtin_ctz(mask);
            mask &= mask - 1;
            if (n.count[k] < 0) {
                continue;
            }
            hits[nh++] = {k, tm[k]};
        }
        for (int a = 1; a < nh; a++) {
            const Item x = hits[a];
            int b = a - 1;
            while (b >= 0 && hits[b].t > x.t) {
                hits[b + 1] = hits[b];
                b--;
            }
            hits[b + 1] = x;
        }
        for (int h = nh - 1; h >= 0; h--) {
            const int k = hits[h].node;
            if (n.count[k] == 0) {
                stack[sp++] = {n.child[k], hits[h].t};
            }
            else {
                stack[sp++] = {-1 - k - 4 * it.node, hits[h].t}; // a leaf lane: decoded below when popped
            }
        }
    }
}

// every primitive whose widened box the segment crosses, without stopping at a hit
static contentsFlags_t BvhPointContents(const float* p)
{
    contentsFlags_t contents = contentsFlags_t::CONTENTS_NONE;
    int stack[128];
    int sp = 0;
    stack[sp++] = 0;
    while (sp) {
        const BNode& n = bnodes[stack[--sp]];
        if (p[0] < n.lo[0] || p[1] < n.lo[1] || p[2] < n.lo[2] || p[0] > n.hi[0] || p[1] > n.hi[1] || p[2] > n.hi[2]) {
            continue;
        }
        if (!n.count) {
            stack[sp++] = n.first;
            stack[sp++] = n.first + 1;
            continue;
        }
        for (int k = n.first; k < n.first + n.count; k++) {
            const BPrim& pr = bprims[k];
            if (pr.ref < 0 || p[0] < pr.lo[0] || p[1] < pr.lo[1] || p[2] < pr.lo[2] || p[0] > pr.hi[0] || p[1] > pr.hi[1] || p[2] > pr.hi[2]) {
                continue;
            }
            const cbrush_t* b = &cmg.brushes[pr.ref];
            int i;
            for (i = 0; i < b->numsides; i++) {
                const float d = DotProduct(p, b->sides[i].plane->normal);
                if (d > b->sides[i].plane->dist) {
                    break;
                }
            }
            if (i == b->numsides) {
                contents |= b->contents;
            }
        }
    }
    return contents;
}

static void BvhCollect(traceWork_t* tw, std::vector<int32_t>& out)
{
    out.clear();
    Ray r;
    MakeRay(tw, r);
    int stack[128];
    int sp = 0;
    stack[sp++] = 0;
    while (sp) {
        const BNode& n = bnodes[stack[--sp]];
        if (Entry(r, n.lo, n.hi) > 1.0f) {
            continue;
        }
        if (n.count) {
            for (int k = n.first; k < n.first + n.count; k++) {
                out.push_back(k);
            }
            continue;
        }
        stack[sp++] = n.first;
        stack[sp++] = n.first + 1;
    }
}

// ------------------------------------------------------------------------------------------------------------------
// the engine's tree walk again, with counters

static uint64_t cNodes, cLeafs, cBrushes, cBrushBox, cPatches, cCountTraces;

static void CountLeaf(traceWork_t* tw, trace_t& trace, clipMap_t* local, cLeaf_t* leaf)
{
    cLeafs++;
    visitedLeafs.push_back(static_cast<int32_t>(leaf - local->leafs));
    for (int k = 0; k < leaf->numLeafBrushes; k++) {
        const int brushnum = local->leafbrushes[leaf->firstLeafBrush + k];
        cbrush_t* b = &local->brushes[brushnum];
        if (b->checkcount == local->checkcount) {
            continue;
        }
        b->checkcount = local->checkcount;
        if (!Any(b->contents & tw->contents)) {
            continue;
        }
        cBrushes++;
        if (!(tw->bounds[0][0] > b->bounds[1][0] || tw->bounds[0][1] > b->bounds[1][1] || tw->bounds[0][2] > b->bounds[1][2] ||
              tw->bounds[1][0] < b->bounds[0][0] || tw->bounds[1][1] < b->bounds[0][1] || tw->bounds[1][2] < b->bounds[0][2])) {
            cBrushBox++;
        }
        CM_TraceThroughBrush(tw, trace, b, false);
        if (!trace.fraction) {
            return;
        }
    }
    if (!cm_noCurves->integer) {
        for (int k = 0; k < leaf->numLeafSurfaces; k++) {
            cPatch_t* patch = local->surfaces[local->leafsurfaces[leaf->firstLeafSurface + k]];
            if (!patch) {
                continue;
            }
            if (patch->checkcount == local->checkcount) {
                continue;
            }
            patch->checkcount = local->checkcount;
            if (!Any(patch->contents & tw->contents)) {
                continue;
            }
            cPatches++;
            CM_TraceThroughPatch(tw, trace, patch);
            if (!trace.fraction) {
                return;
            }
        }
    }
}

// the engine's leaves with each brush's and patch's box and contents copied in the leaf's order, so that the brushes
// whose box the sweep misses are rejected without reading the brush itself; the brushes left are tested in the same
// order with the same marks, so the results are the engine's
struct LBox {
    float lo[3], hi[3];
    uint32_t contents;
    int32_t num;
};
static std::vector<LBox> lbrush, lpatch;
static std::vector<int32_t> lbFirst, lpFirst;
static std::vector<std::array<float, 3>> nodeLo, nodeHi, leafLo, leafHi;
static Ray walkRay;

static void BuildLeafBoxes()
{
    lbrush.clear();
    lpatch.clear();
    lbFirst.assign(cmg.numLeafs, 0);
    lpFirst.assign(cmg.numLeafs, 0);
    for (int l = 0; l < cmg.numLeafs; l++) {
        const cLeaf_t& leaf = cmg.leafs[l];
        lbFirst[l] = static_cast<int32_t>(lbrush.size());
        for (int k = 0; k < leaf.numLeafBrushes; k++) {
            const int bn = cmg.leafbrushes[leaf.firstLeafBrush + k];
            const cbrush_t& b = cmg.brushes[bn];
            lbrush.push_back({{b.bounds[0][0], b.bounds[0][1], b.bounds[0][2]}, {b.bounds[1][0], b.bounds[1][1], b.bounds[1][2]}, std::to_underlying(b.contents), bn});
        }
        lpFirst[l] = static_cast<int32_t>(lpatch.size());
        for (int k = 0; k < leaf.numLeafSurfaces; k++) {
            const int sn = cmg.leafsurfaces[leaf.firstLeafSurface + k];
            const cPatch_t* patch = cmg.surfaces[sn];
            if (!patch) {
                lpatch.push_back({{0, 0, 0}, {0, 0, 0}, 0, -1});
                continue;
            }
            const patchCollide_t* pc = patch->pc;
            lpatch.push_back({{pc->bounds[0][0], pc->bounds[0][1], pc->bounds[0][2]}, {pc->bounds[1][0], pc->bounds[1][1], pc->bounds[1][2]},
                              std::to_underlying(patch->contents), sn});
        }
    }
    // each node's and leaf's bounds: the union of the boxes of the brushes and patches listed below it
    nodeLo.assign(cmg.numNodes, {1e30f, 1e30f, 1e30f});
    nodeHi.assign(cmg.numNodes, {-1e30f, -1e30f, -1e30f});
    leafLo.assign(cmg.numLeafs, {1e30f, 1e30f, 1e30f});
    leafHi.assign(cmg.numLeafs, {-1e30f, -1e30f, -1e30f});
    for (int l = 0; l < cmg.numLeafs; l++) {
        const cLeaf_t& leaf = cmg.leafs[l];
        for (int k = 0; k < leaf.numLeafBrushes; k++) {
            const LBox& x = lbrush[lbFirst[l] + k];
            for (int a = 0; a < 3; a++) {
                leafLo[l][a] = std::min(leafLo[l][a], x.lo[a]);
                leafHi[l][a] = std::max(leafHi[l][a], x.hi[a]);
            }
        }
        for (int k = 0; k < leaf.numLeafSurfaces; k++) {
            const LBox& x = lpatch[lpFirst[l] + k];
            if (x.num < 0) {
                continue;
            }
            for (int a = 0; a < 3; a++) {
                leafLo[l][a] = std::min(leafLo[l][a], x.lo[a]);
                leafHi[l][a] = std::max(leafHi[l][a], x.hi[a]);
            }
        }
    }
    // children before parents: a node's children have higher numbers in a Quake 3 map, but do not rely on it
    std::vector<int> order;
    {
        std::vector<std::pair<int, bool>> st{{0, false}};
        while (!st.empty()) {
            auto [nn, done] = st.back();
            st.pop_back();
            if (nn < 0) {
                continue;
            }
            if (done) {
                order.push_back(nn);
                continue;
            }
            st.push_back({nn, true});
            st.push_back({cmg.nodes[nn].children[0], false});
            st.push_back({cmg.nodes[nn].children[1], false});
        }
    }
    for (int nn : order) {
        for (int c = 0; c < 2; c++) {
            const int ch = cmg.nodes[nn].children[c];
            const auto& lo = ch < 0 ? leafLo[-1 - ch] : nodeLo[ch];
            const auto& hi = ch < 0 ? leafHi[-1 - ch] : nodeHi[ch];
            for (int a = 0; a < 3; a++) {
                nodeLo[nn][a] = std::min(nodeLo[nn][a], lo[a]);
                nodeHi[nn][a] = std::max(nodeHi[nn][a], hi[a]);
            }
        }
    }
    leafMap = cmg.name;
    Q_Println("leaf boxes: {} brush entries, {} patch entries, {} bytes", lbrush.size(), lpatch.size(), (lbrush.size() + lpatch.size()) * sizeof(LBox));
    {
        int maxBorders = 0, over = 0, facets = 0;
        for (int s = 0; s < cmg.numSurfaces; s++) {
            if (!cmg.surfaces[s]) {
                continue;
            }
            const patchCollide_t* pc = cmg.surfaces[s]->pc;
            for (int f = 0; f < pc->numFacets; f++) {
                facets++;
                maxBorders = std::max(maxBorders, pc->facets[f].numBorders);
                over += pc->facets[f].numBorders > 4 + 6 + 16;
            }
        }
        Q_Println("patch facets: {}, the most border planes of a facet {} (the array holds {}), facets over it {}", facets, maxBorders, 4 + 6 + 16, over);
    }
}

static std::vector<int> brushStamp;

static void FastLeaf(traceWork_t* tw, trace_t& trace, clipMap_t* local, cLeaf_t* leaf)
{
    if (brushStamp.size() != static_cast<size_t>(local->numBrushes)) {
        brushStamp.assign(local->numBrushes, -1);
    }
    const int l = static_cast<int>(leaf - local->leafs);
    const uint32_t mask = std::to_underlying(tw->contents);
    const float b0x = tw->bounds[0][0], b0y = tw->bounds[0][1], b0z = tw->bounds[0][2];
    const float b1x = tw->bounds[1][0], b1y = tw->bounds[1][1], b1z = tw->bounds[1][2];
    const LBox* bb = lbrush.data() + lbFirst[l];
    for (int k = 0; k < leaf->numLeafBrushes; k++) {
        const LBox& x = bb[k];
        if (!(x.contents & mask) || b0x > x.hi[0] || b0y > x.hi[1] || b0z > x.hi[2] || b1x < x.lo[0] || b1y < x.lo[1] || b1z < x.lo[2]) {
            continue;
        }
        cbrush_t* b = &local->brushes[x.num];
        // an int stamp: the brush's own is an unsigned short, which never equals the counter after 65,535 traces
        if (brushStamp[x.num] == local->checkcount) {
            continue;
        }
        brushStamp[x.num] = local->checkcount;
        CM_TraceThroughBrush(tw, trace, b, false);
        if (!trace.fraction) {
            return;
        }
    }
    if (!cm_noCurves->integer) {
        const LBox* pp = lpatch.data() + lpFirst[l];
        for (int k = 0; k < leaf->numLeafSurfaces; k++) {
            const LBox& x = pp[k];
            if (!(x.contents & mask) || b0x > x.hi[0] || b0y > x.hi[1] || b0z > x.hi[2] || b1x < x.lo[0] || b1y < x.lo[1] || b1z < x.lo[2]) {
                continue;
            }
            cPatch_t* patch = local->surfaces[x.num];
            if (patch->checkcount == local->checkcount) {
                continue;
            }
            patch->checkcount = local->checkcount;
            CM_TraceThroughPatch(tw, trace, patch);
            if (!trace.fraction) {
                return;
            }
        }
    }
}

template <int M>
static void WalkTree(traceWork_t* tw, trace_t& trace, clipMap_t* local, int num, float p1f, float p2f, vec3_t p1, vec3_t p2)
{
    cNode_t* node;
    cplane_t* plane;
    float t1, t2, offset;
    float frac, frac2;
    float idist;
    vec3_t mid;
    int side;
    float midf;

    if (trace.fraction <= p1f) {
        return;
    }
    if constexpr (M == 2) {
        const float* lo = num < 0 ? leafLo[-1 - num].data() : nodeLo[num].data();
        const float* hi = num < 0 ? leafHi[-1 - num].data() : nodeHi[num].data();
        if (Entry(walkRay, lo, hi) > trace.fraction) {
            return;
        }
    }
    if (num < 0) {
        if constexpr (M == 0) {
            CountLeaf(tw, trace, local, &local->leafs[-1 - num]);
        }
        else {
            FastLeaf(tw, trace, local, &local->leafs[-1 - num]);
        }
        return;
    }
    if constexpr (M == 0) {
        cNodes++;
    }
    node = local->nodes + num;
    plane = node->plane;
    if (plane->type < planeType_t::PLANE_NON_AXIAL) {
        t1 = p1[PlaneAxis(plane->type)] - plane->dist;
        t2 = p2[PlaneAxis(plane->type)] - plane->dist;
        offset = tw->extents[PlaneAxis(plane->type)];
    }
    else {
        t1 = DotProduct(plane->normal, p1) - plane->dist;
        t2 = DotProduct(plane->normal, p2) - plane->dist;
        if (tw->isPoint) {
            offset = 0;
        }
        else {
            offset = 2048;
        }
    }
    if (t1 >= offset + 1 && t2 >= offset + 1) {
        WalkTree<M>(tw, trace, local, node->children[0], p1f, p2f, p1, p2);
        return;
    }
    if (t1 < -offset - 1 && t2 < -offset - 1) {
        WalkTree<M>(tw, trace, local, node->children[1], p1f, p2f, p1, p2);
        return;
    }
    if (t1 < t2) {
        idist = 1.0 / (t1 - t2);
        side = 1;
        frac2 = (t1 + offset + SURFACE_CLIP_EPSILON) * idist;
        frac = (t1 - offset + SURFACE_CLIP_EPSILON) * idist;
    }
    else if (t1 > t2) {
        idist = 1.0 / (t1 - t2);
        side = 0;
        frac2 = (t1 - offset - SURFACE_CLIP_EPSILON) * idist;
        frac = (t1 + offset + SURFACE_CLIP_EPSILON) * idist;
    }
    else {
        side = 0;
        frac = 1;
        frac2 = 0;
    }
    if (frac < 0) {
        frac = 0;
    }
    if (frac > 1) {
        frac = 1;
    }
    midf = p1f + (p2f - p1f) * frac;
    mid[0] = p1[0] + frac * (p2[0] - p1[0]);
    mid[1] = p1[1] + frac * (p2[1] - p1[1]);
    mid[2] = p1[2] + frac * (p2[2] - p1[2]);
    WalkTree<M>(tw, trace, local, node->children[side], p1f, midf, p1, mid);
    if (frac2 < 0) {
        frac2 = 0;
    }
    if (frac2 > 1) {
        frac2 = 1;
    }
    midf = p1f + (p2f - p1f) * frac2;
    mid[0] = p1[0] + frac2 * (p2[0] - p1[0]);
    mid[1] = p1[1] + frac2 * (p2[1] - p1[1]);
    mid[2] = p1[2] + frac2 * (p2[2] - p1[2]);
    WalkTree<M>(tw, trace, local, node->children[side ^ 1], midf, p2f, mid, p2);
}

// ------------------------------------------------------------------------------------------------------------------
// CM_Trace for the world model, with the walk given: a copy of its set up and of its end

enum class Walk { Tree, Count, Bvh, Setup, Fast, Nodes, Bvh4 };

static void TraceWorld(Walk walk, trace_t* trace, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, contentsFlags_t brushmask,
                       int capsule, traceWork_t* twOut = nullptr)
{
    int i;
    traceWork_t tw;
    vec3_t offset;
    clipMap_t* local = &cmg;
    cmodel_t* cmod = &cmg.cmodels[0];

    local->checkcount++;
    c_traces++;
    Com_Memset(&tw, 0, sizeof(tw));
    memset(trace, 0, sizeof(*trace));
    trace->fraction = 1;
    VectorCopy(vec3_origin, tw.modelOrigin);
    if (!local->numNodes) {
        return;
    }
    if (!mins) {
        mins = vec3_origin;
    }
    if (!maxs) {
        maxs = vec3_origin;
    }
    tw.contents = brushmask;
    for (i = 0; i < 3; i++) {
        offset[i] = (mins[i] + maxs[i]) * 0.5;
        tw.size[0][i] = mins[i] - offset[i];
        tw.size[1][i] = maxs[i] - offset[i];
        tw.start[i] = start[i] + offset[i];
        tw.end[i] = end[i] + offset[i];
    }
    tw.sphere.use = capsule;
    tw.sphere.radius = (tw.size[1][0] > tw.size[1][2]) ? tw.size[1][2] : tw.size[1][0];
    tw.sphere.halfheight = tw.size[1][2];
    VectorSet(tw.sphere.offset, 0, 0, tw.size[1][2] - tw.sphere.radius);
    tw.maxOffset = tw.size[1][0] + tw.size[1][1] + tw.size[1][2];
    for (int s = 0; s < 8; s++) {
        tw.offsets[s][0] = tw.size[s & 1][0];
        tw.offsets[s][1] = tw.size[(s >> 1) & 1][1];
        tw.offsets[s][2] = tw.size[(s >> 2) & 1][2];
    }
    if (tw.sphere.use) {
        for (i = 0; i < 3; i++) {
            if (tw.start[i] < tw.end[i]) {
                tw.bounds[0][i] = tw.start[i] - Q_fabs(tw.sphere.offset[i]) - tw.sphere.radius;
                tw.bounds[1][i] = tw.end[i] + Q_fabs(tw.sphere.offset[i]) + tw.sphere.radius;
            }
            else {
                tw.bounds[0][i] = tw.end[i] - Q_fabs(tw.sphere.offset[i]) - tw.sphere.radius;
                tw.bounds[1][i] = tw.start[i] + Q_fabs(tw.sphere.offset[i]) + tw.sphere.radius;
            }
        }
    }
    else {
        for (i = 0; i < 3; i++) {
            if (tw.start[i] < tw.end[i]) {
                tw.bounds[0][i] = tw.start[i] + tw.size[0][i];
                tw.bounds[1][i] = tw.end[i] + tw.size[1][i];
            }
            else {
                tw.bounds[0][i] = tw.end[i] + tw.size[0][i];
                tw.bounds[1][i] = tw.start[i] + tw.size[1][i];
            }
        }
    }
    const bool positionTest = start[0] == end[0] && start[1] == end[1] && start[2] == end[2] && tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0;
    if (!positionTest) {
        if (tw.size[0][0] == 0 && tw.size[0][1] == 0 && tw.size[0][2] == 0) {
            tw.isPoint = true;
            VectorClear(tw.extents);
        }
        else {
            tw.isPoint = false;
            tw.extents[0] = tw.size[1][0];
            tw.extents[1] = tw.size[1][1];
            tw.extents[2] = tw.size[1][2];
        }
    }
    switch (walk) {
    case Walk::Tree:
        CM_TraceThroughTree(&tw, *trace, local, cmod->firstNode, 0, 1, tw.start, tw.end);
        break;
    case Walk::Count:
        cCountTraces++;
        visitedLeafs.clear();
        WalkTree<0>(&tw, *trace, local, cmod->firstNode, 0, 1, tw.start, tw.end);
        break;
    case Walk::Bvh4:
        Bvh4Trace(&tw, *trace);
        break;
    case Walk::Nodes:
        MakeRay(&tw, walkRay);
        WalkTree<2>(&tw, *trace, local, cmod->firstNode, 0, 1, tw.start, tw.end);
        break;
    case Walk::Fast:
        WalkTree<1>(&tw, *trace, local, cmod->firstNode, 0, 1, tw.start, tw.end);
        break;
    case Walk::Bvh:
        BvhTrace(&tw, *trace);
        break;
    case Walk::Setup:
        *twOut = tw;
        return;
    }
    if (trace->fraction == 1) {
        VectorCopy(end, trace->endpos);
    }
    else {
        for (i = 0; i < 3; i++) {
            trace->endpos[i] = start[i] + trace->fraction * (end[i] - start[i]);
        }
    }
}

// ------------------------------------------------------------------------------------------------------------------
// replay

enum Cls { WPOINT, WBOX, WCAPS, WPOS, TINLINE, TBOX, TCAPS, TOTHER, PCWORLD, PCMODEL, TEMPBOX, NCLS };
static const char* clsName[NCLS] = {"world point", "world box", "world capsule", "world position", "inline model", "temp box",
                                    "capsule model", "other trace", "contents world", "contents model", "temp box model"};

static bool IsZero(const float* v) { return v[0] == 0 && v[1] == 0 && v[2] == 0; }

static Cls Classify(const Rec& r)
{
    switch (r.kind) {
    case 0:
    case 1: {
        if (r.model == 0 && r.kind == 0) {
            const bool point = IsZero(r.mins) && IsZero(r.maxs);
            const bool still = r.start[0] == r.end[0] && r.start[1] == r.end[1] && r.start[2] == r.end[2];
            if (point && still) {
                return WPOS;
            }
            if (r.capsule) {
                return WCAPS;
            }
            return point ? WPOINT : WBOX;
        }
        if (r.model == BOX_MODEL_HANDLE) {
            return TBOX;
        }
        if (r.model == CAPSULE_MODEL_HANDLE) {
            return TCAPS;
        }
        if (r.model > 0 && r.model < cmg.numSubModels) {
            return TINLINE;
        }
        return TOTHER;
    }
    case 2:
    case 3:
        return r.model == 0 ? PCWORLD : PCMODEL;
    default:
        return TEMPBOX;
    }
}

static bool IsWorldTrace(const Rec& r) { return r.kind == 0 && r.model == 0; }

static inline void Exec(const Rec& r, Walk walk, trace_t& out, contentsFlags_t& pc)
{
    const float* mins = (r.flags & 1) ? r.mins : nullptr;
    const float* maxs = (r.flags & 2) ? r.maxs : nullptr;
    switch (r.kind) {
    case 0:
        if (r.model == 0 && walk != Walk::Tree) {
            TraceWorld(walk, &out, r.start, r.end, mins, maxs, static_cast<contentsFlags_t>(r.mask), r.capsule);
        }
        else {
            CM_BoxTrace(&out, r.start, r.end, mins, maxs, r.model, static_cast<contentsFlags_t>(r.mask), r.capsule);
        }
        break;
    case 1:
        CM_TransformedBoxTrace(&out, r.start, r.end, mins, maxs, r.model, static_cast<contentsFlags_t>(r.mask), r.origin, r.angles, r.capsule);
        break;
    case 2:
        pc = CM_PointContents(r.start, r.model);
        break;
    case 3:
        pc = CM_TransformedPointContents(r.start, r.model, r.origin, r.angles);
        break;
    default:
        CM_TempBoxModel(r.mins, r.maxs, r.capsule);
        break;
    }
}

static bool Same(const Rec& r, const trace_t& out, contentsFlags_t pc)
{
    if (r.kind == 2 || r.kind == 3) {
        return pc == r.result.contents;
    }
    if (r.kind == 4) {
        return true;
    }
    return std::memcmp(&out, &r.result, sizeof(trace_t)) == 0;
}

static bool Load(const char* path, std::vector<Rec>& recs)
{
    std::FILE* f = std::fopen(path, "rb");
    if (!f) {
        Q_Println("cannot open {}", path);
        return false;
    }
    Header h;
    if (std::fread(&h, sizeof(h), 1, f) != 1 || std::memcmp(h.magic, "TRC1", 4)) {
        Q_Println("{}: not a trace record", path);
        std::fclose(f);
        return false;
    }
    if (std::strcmp(h.map, cmg.name) || h.numBrushes != cmg.numBrushes) {
        Q_Println("{}: recorded on {} ({} brushes), loaded {} ({} brushes)", path, h.map, h.numBrushes, cmg.name, cmg.numBrushes);
        std::fclose(f);
        return false;
    }
    recs.clear();
    Rec r;
    while (std::fread(&r, sizeof(r), 1, f) == 1) {
        recs.push_back(r);
    }
    std::fclose(f);
    return true;
}

static double CyclesPerNs()
{
    static double cpn = 0;
    if (cpn == 0) {
        const auto t0 = std::chrono::steady_clock::now();
        const uint64_t c0 = __rdtsc();
        while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(200)) {
        }
        const uint64_t c1 = __rdtsc();
        const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
        cpn = (c1 - c0) / ns;
    }
    return cpn;
}

static void PrintTrace(std::FILE* f, const char* what, const trace_t& t)
{
    std::fprintf(f, "  %s: frac %.9g solid %d/%d n (%g %g %g) d %g type %d sb %d surf %08x cont %08x end (%.9g %.9g %.9g)\n", what, t.fraction, t.startsolid,
                 t.allsolid, t.plane.normal[0], t.plane.normal[1], t.plane.normal[2], t.plane.dist, std::to_underlying(t.plane.type), t.plane.signbits,
                 std::to_underlying(t.surfaceFlags), std::to_underlying(t.contents), t.endpos[0], t.endpos[1], t.endpos[2]);
}

static void PrintRec(std::FILE* f, size_t i, const Rec& r)
{
    std::fprintf(f, "#%zu %s kind %d model %d mask %08x caps %d start (%.9g %.9g %.9g) end (%.9g %.9g %.9g) mins (%g %g %g) maxs (%g %g %g)\n", i,
                 clsName[Classify(r)], r.kind, r.model, r.mask, r.capsule, r.start[0], r.start[1], r.start[2], r.end[0], r.end[1], r.end[2], r.mins[0],
                 r.mins[1], r.mins[2], r.maxs[0], r.maxs[1], r.maxs[2]);
    PrintTrace(f, "recorded", r.result);
}

// tmptrace_replay <file> [passes]: the records checked against the engine and the hierarchy, then timed, the two
// alternated pass after pass
static void Cmd_Replay()
{
    if (Cmd_Argc() < 2) {
        Q_Println("tmptrace_replay <file> [passes]");
        return;
    }
    std::vector<Rec> recs;
    if (!Load(Cmd_Argv(1), recs)) {
        return;
    }
    const int savedWalk = tmp_walkMode;
    tmp_walkMode = 0;
    const int passes = Cmd_Argc() > 2 ? std::max(1, atoi(Cmd_Argv(2))) : 5;
    const int third = Cmd_Argc() > 3 ? atoi(Cmd_Argv(3)) : 1;
    const Walk thirdWalk = third == 2 ? Walk::Nodes : third == 4 ? Walk::Bvh4 : Walk::Fast;
    Q_Println("third walk: {}", thirdWalk == Walk::Nodes ? "the engine's walk with subtree bounds and leaf boxes" : "the engine's walk with leaf boxes");
    EnsureBvh();
    tmp_recording = false;
    const bool wasRec = recFile != nullptr;
    std::FILE* saved = recFile;
    recFile = nullptr;

    std::vector<uint8_t> cls(recs.size());
    size_t count[NCLS] = {};
    for (size_t i = 0; i < recs.size(); i++) {
        cls[i] = Classify(recs[i]);
        count[cls[i]]++;
    }
    // checks
    size_t badEngine[NCLS] = {}, badBvh[NCLS] = {}, badFast[NCLS] = {};
    const std::string diffPath = std::string(Cmd_Argv(1)) + ".bvhdiff.txt";
    std::FILE* df = std::fopen(diffPath.c_str(), "w");
    int dumped = 0;
    for (size_t i = 0; i < recs.size(); i++) {
        trace_t out;
        contentsFlags_t pc = contentsFlags_t::CONTENTS_NONE;
        Exec(recs[i], Walk::Tree, out, pc);
        if (!Same(recs[i], out, pc)) {
            badEngine[cls[i]]++;
        }
        if (IsWorldTrace(recs[i])) {
            trace_t outF;
            Exec(recs[i], thirdWalk, outF, pc);
            if (std::memcmp(&outF, &recs[i].result, sizeof(trace_t))) {
                badFast[cls[i]]++;
            }
            trace_t outB;
            Exec(recs[i], Walk::Bvh, outB, pc);
            if (std::memcmp(&outB, &recs[i].result, sizeof(trace_t))) {
                badBvh[cls[i]]++;
                if (df && dumped < 200) {
                    PrintRec(df, i, recs[i]);
                    PrintTrace(df, "bvh     ", outB);
                    dumped++;
                }
            }
        }
    }
    if (df) {
        std::fclose(df);
    }
    // the world's point contents through the hierarchy: checked, then timed against the engine's
    {
        std::vector<size_t> pcs;
        size_t bad = 0;
        for (size_t i = 0; i < recs.size(); i++) {
            if (recs[i].kind == 2 && recs[i].model == 0) {
                pcs.push_back(i);
                if (BvhPointContents(recs[i].start) != recs[i].result.contents) {
                    bad++;
                }
            }
        }
        uint64_t best[2] = {UINT64_MAX, UINT64_MAX};
        uint32_t sink = 0;
        for (int pass = 0; pass < 3; pass++) {
            for (int v = 0; v < 2; v++) {
                const uint64_t c0 = __rdtsc();
                for (size_t i : pcs) {
                    sink += std::to_underlying(v == 0 ? CM_PointContents(recs[i].start, 0) : BvhPointContents(recs[i].start));
                }
                best[v] = std::min(best[v], __rdtsc() - c0);
            }
        }
        const double n = pcs.empty() ? 1.0 : double(pcs.size());
        Q_Println("point contents of the world: {} calls, the hierarchy differs in {}; engine {:.1f} ns, hierarchy {:.1f} ns per call (ratio {:.3f}) {}", pcs.size(),
                  bad, best[0] / n / CyclesPerNs(), best[1] / n / CyclesPerNs(), double(best[1]) / double(best[0]), sink == 1 ? " " : "");
    }
    // timing: per call, the fastest of the passes (warm) and the mean of each pass
    std::vector<uint32_t> minTree(recs.size(), UINT32_MAX), minBvh(recs.size(), UINT32_MAX), minFast(recs.size(), UINT32_MAX);
    double sumTree[NCLS] = {}, sumBvh[NCLS] = {}, sumFast[NCLS] = {};
    for (int p = 0; p < passes; p++) {
        for (int v = 0; v < 3; v++) {
            const Walk walk = v == 0 ? Walk::Tree : v == 1 ? Walk::Bvh : thirdWalk;
            std::vector<uint32_t>& mins = v == 0 ? minTree : v == 1 ? minBvh : minFast;
            double* sums = v == 0 ? sumTree : v == 1 ? sumBvh : sumFast;
            for (size_t i = 0; i < recs.size(); i++) {
                trace_t out;
                contentsFlags_t pc;
                const uint64_t c0 = __rdtsc();
                Exec(recs[i], walk, out, pc);
                const uint64_t c1 = __rdtsc();
                const uint32_t c = static_cast<uint32_t>(std::min<uint64_t>(c1 - c0, UINT32_MAX));
                mins[i] = std::min(mins[i], c);
                sums[cls[i]] += c;
            }
        }
    }
    // the cost of the clock reads themselves
    uint32_t overhead = UINT32_MAX;
    for (int k = 0; k < 10000; k++) {
        const uint64_t c0 = __rdtsc();
        const uint64_t c1 = __rdtsc();
        overhead = std::min<uint32_t>(overhead, static_cast<uint32_t>(c1 - c0));
    }
    const double cpn = CyclesPerNs();
    Q_Println("{}: {} records, {} passes, clock {:.3f} cycles/ns, read overhead {} cycles; differences in {}", Cmd_Argv(1), recs.size(), passes, cpn,
              overhead, diffPath);
    Q_Println("{:>15} {:>9} {:>6} {:>6} {:>6} | {:>9} {:>9} {:>9} {:>9} | {:>9} {:>9} {:>9} {:>9} | {:>6} | {:>9} {:>9} {:>6}", "class", "count", "badE",
              "badB", "badF", "tree mean", "warm", "p50", "p99", "bvh mean", "warm", "p50", "p99", "ratio", "fast mean", "warm", "ratio");
    double totTree = 0, totBvh = 0, totFast = 0;
    for (int c = 0; c < NCLS; c++) {
        if (!count[c]) {
            continue;
        }
        std::vector<uint32_t> a, b;
        double wa = 0, wb = 0, wf = 0;
        for (size_t i = 0; i < recs.size(); i++) {
            if (cls[i] != c) {
                continue;
            }
            const uint32_t x = minTree[i] > overhead ? minTree[i] - overhead : 0;
            const uint32_t y = minBvh[i] > overhead ? minBvh[i] - overhead : 0;
            a.push_back(x);
            b.push_back(y);
            wa += x;
            wb += y;
            wf += minFast[i] > overhead ? minFast[i] - overhead : 0;
        }
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        const double n = static_cast<double>(count[c]);
        const double mt = (sumTree[c] / passes - n * overhead) / n / cpn;
        const double mb = (sumBvh[c] / passes - n * overhead) / n / cpn;
        totTree += mt * n;
        totBvh += mb * n;
        const double mf = (sumFast[c] / passes - n * overhead) / n / cpn;
        totFast += mf * n;
        Q_Println("{:>15} {:>9} {:>6} {:>6} {:>6} | {:>9.1f} {:>9.1f} {:>9.1f} {:>9.1f} | {:>9.1f} {:>9.1f} {:>9.1f} {:>9.1f} | {:>6.3f} | {:>9.1f} {:>9.1f} {:>6.3f}",
                  clsName[c], count[c], badEngine[c], badBvh[c], badFast[c], mt, wa / n / cpn, a[a.size() / 2] / cpn, a[a.size() * 99 / 100] / cpn, mb,
                  wb / n / cpn, b[b.size() / 2] / cpn, b[b.size() * 99 / 100] / cpn, mb / mt, mf, wf / n / cpn, mf / mt);
    }
    tmp_walkMode = savedWalk;
    Q_Println("total: tree {:.3f} ms, bvh {:.3f} ms (ratio {:.3f}), fast tree {:.3f} ms (ratio {:.3f}) per pass", totTree / 1e6, totBvh / 1e6,
              totBvh / totTree, totFast / 1e6, totFast / totTree);
    recFile = saved;
    tmp_recording = wasRec;
}

// tmptrace_stats <file>: the engine's walk counted, the hierarchy's counted, and every world trace's candidates tested
// one by one: ties between primitives at the nearest fraction, a nearer hit the walk misses, the start in solid
static void Cmd_Stats()
{
    if (Cmd_Argc() < 2) {
        Q_Println("tmptrace_stats <file>");
        return;
    }
    std::vector<Rec> recs;
    if (!Load(Cmd_Argv(1), recs)) {
        return;
    }
    EnsureBvh();
    const bool wasRec = tmp_recording;
    tmp_recording = false;
    std::FILE* saved = recFile;
    recFile = nullptr;

    const std::string tiePath = std::string(Cmd_Argv(1)) + ".ties.txt";
    std::FILE* tf = std::fopen(tiePath.c_str(), "w");
    int dumped = 0;
    cNodes = cLeafs = cBrushes = cBrushBox = cPatches = cCountTraces = 0;
    cBvhNodes = cBvhPrims = cBvhTraces = 0;
    size_t world = 0, badCount = 0, ties = 0, tiesDiff = 0, tieFirstIdx = 0, tieLastIdx = 0, closerMissed = 0, culledHit = 0, solidDiff = 0;
    size_t perCls[NCLS] = {}, tiesDiffCls[NCLS] = {}, closerCls[NCLS] = {}, solidCls[NCLS] = {};
    size_t missKind[2][2][2] = {};
    size_t zeroBox = 0, zeroInPatch = 0, zeroInPatchNotSolid = 0;
    const std::string patchPath = std::string(Cmd_Argv(1)) + ".inpatch.txt";
    std::FILE* pf = std::fopen(patchPath.c_str(), "w");
    int patchDumped = 0;
    const std::string missPath = std::string(Cmd_Argv(1)) + ".missed.txt";
    std::FILE* mf = std::fopen(missPath.c_str(), "w");
    int missDumped = 0;
    std::vector<int32_t> cand;
    struct One {
        trace_t t;
        int32_t ref;
    };
    std::vector<One> ones;
    for (size_t i = 0; i < recs.size(); i++) {
        const Rec& r = recs[i];
        trace_t out;
        contentsFlags_t pc;
        // the walk with counters must give the engine's results
        if (r.kind == 4) {
            Exec(r, Walk::Tree, out, pc);
            continue;
        }
        if (!IsWorldTrace(r)) {
            continue;
        }
        world++;
        const Cls c = Classify(r);
        perCls[c]++;
        Exec(r, Walk::Count, out, pc);
        const std::vector<int32_t> walkLeafs = visitedLeafs;
        if (std::memcmp(&out, &r.result, sizeof(trace_t))) {
            badCount++;
        }
        Exec(r, Walk::Bvh, out, pc);
        // the candidates one by one
        const float* mins = (r.flags & 1) ? r.mins : nullptr;
        const float* maxs = (r.flags & 2) ? r.maxs : nullptr;
        traceWork_t tw;
        TraceWorld(Walk::Setup, &out, r.start, r.end, mins, maxs, static_cast<contentsFlags_t>(r.mask), r.capsule, &tw);
        BvhCollect(&tw, cand);
        ones.clear();
        float best = 1.0f;
        bool anyStart = false;
        for (int32_t k : cand) {
            const BPrim& p = bprims[k];
            trace_t t;
            std::memset(&t, 0, sizeof(t));
            t.fraction = 1;
            if (p.ref >= 0) {
                cbrush_t* b = &cmg.brushes[p.ref];
                if (!Any(b->contents & tw.contents)) {
                    continue;
                }
                CM_TraceThroughBrush(&tw, t, b, false);
            }
            else {
                cPatch_t* patch = cmg.surfaces[-1 - p.ref];
                if (cm_noCurves->integer || !Any(patch->contents & tw.contents)) {
                    continue;
                }
                CM_TraceThroughPatch(&tw, t, patch);
            }
            anyStart |= t.startsolid != 0;
            if (t.fraction < 1.0f || t.startsolid) {
                ones.push_back({t, p.ref});
                best = std::min(best, t.fraction);
            }
        }
        const trace_t& e = r.result;
        if (r.start[0] == r.end[0] && r.start[1] == r.end[1] && r.start[2] == r.end[2] && !IsZero(r.mins) + !IsZero(r.maxs)) {
            zeroBox++;
            bool inPatch = false;
            traceWork_t tp = tw;
            tp.isPoint = false;
            for (int32_t k : cand) {
                const BPrim& pp = bprims[k];
                if (pp.ref < 0) {
                    cPatch_t* patch = cmg.surfaces[-1 - pp.ref];
                    if (Any(patch->contents & tp.contents) && CM_PositionTestInPatchCollide(&tp, patch->pc)) {
                        inPatch = true;
                        break;
                    }
                }
            }
            if (inPatch) {
                zeroInPatch++;
                zeroInPatchNotSolid += !e.startsolid;
                if (pf && patchDumped < 100) {
                    PrintRec(pf, i, r);
                    patchDumped++;
                }
            }
        }
        if (e.fraction < best) {
            culledHit++; // the engine found a hit nearer than every candidate: the culling dropped a primitive
        }
        else if (e.fraction > best) {
            closerMissed++;
            closerCls[c]++;
            const One* nb = nullptr;
            for (const One& o : ones) {
                if (o.t.fraction == best) {
                    nb = &o;
                    break;
                }
            }
            const bool isPatch = nb->ref < 0;
            auto listed = [&](int l) {
                const cLeaf_t& lf = cmg.leafs[l];
                if (!isPatch) {
                    for (int k = 0; k < lf.numLeafBrushes; k++) {
                        if (cmg.leafbrushes[lf.firstLeafBrush + k] == nb->ref) {
                            return true;
                        }
                    }
                    return false;
                }
                for (int k = 0; k < lf.numLeafSurfaces; k++) {
                    if (cmg.leafsurfaces[lf.firstLeafSurface + k] == -1 - nb->ref) {
                        return true;
                    }
                }
                return false;
            };
            bool inVisited = false;
            for (int l : walkLeafs) {
                inVisited |= listed(l);
            }
            // the leaf a little past the hit along the trace, at the swept shape's centre
            vec3_t hit;
            float len = 0;
            for (int a = 0; a < 3; a++) {
                len += (tw.end[a] - tw.start[a]) * (tw.end[a] - tw.start[a]);
            }
            len = std::sqrt(len);
            const float past = len > 0 ? std::min(1.0f, best + 1.0f / len) : best;
            for (int a = 0; a < 3; a++) {
                hit[a] = tw.start[a] + past * (tw.end[a] - tw.start[a]);
            }
            const int hitLeaf = CM_PointLeafnum_r(hit, 0, &cmg);
            const bool atHit = listed(hitLeaf);
            missKind[isPatch][inVisited][atHit]++;
            if (mf && missDumped < 400) {
                PrintRec(mf, i, r);
                std::fprintf(mf, "  nearest %s %d at %.9g, in a visited leaf %d, listed in the leaf past the hit (%d, cluster %d) %d, walk leaves %zu\n",
                             isPatch ? "patch" : "brush", isPatch ? -1 - nb->ref : nb->ref, best, inVisited, hitLeaf, cmg.leafs[hitLeaf].cluster, atHit,
                             walkLeafs.size());
                PrintTrace(mf, "nearest ", nb->t);
                missDumped++;
            }
        }
        if ((e.startsolid != 0) != anyStart) {
            solidDiff++;
            solidCls[c]++;
        }
        // ties at the nearest fraction
        std::vector<const One*> tied;
        for (const One& o : ones) {
            if (o.t.fraction == best && best < 1.0f) {
                tied.push_back(&o);
            }
        }
        if (tied.size() > 1) {
            ties++;
            bool differ = false;
            for (const One* o : tied) {
                if (std::memcmp(&o->t.plane, &tied[0]->t.plane, sizeof(cplane_t)) || o->t.surfaceFlags != tied[0]->t.surfaceFlags ||
                    o->t.contents != tied[0]->t.contents) {
                    differ = true;
                }
            }
            if (differ) {
                tiesDiff++;
                tiesDiffCls[c]++;
                // which of the tied ones the engine kept: the lowest primitive number, or the highest
                std::vector<const One*> sorted = tied;
                std::sort(sorted.begin(), sorted.end(), [](const One* a, const One* b) {
                    const int ka = a->ref >= 0 ? a->ref : 1000000 - a->ref, kb = b->ref >= 0 ? b->ref : 1000000 - b->ref;
                    return ka < kb;
                });
                auto match = [&](const One* o) {
                    return !std::memcmp(&o->t.plane, &e.plane, sizeof(cplane_t)) && o->t.surfaceFlags == e.surfaceFlags && o->t.contents == e.contents;
                };
                if (match(sorted.front())) {
                    tieFirstIdx++;
                }
                if (match(sorted.back())) {
                    tieLastIdx++;
                }
                if (tf && dumped < 300) {
                    PrintRec(tf, i, r);
                    PrintTrace(tf, "bvh     ", out);
                    for (const One* o : sorted) {
                        std::fprintf(tf, "  tied ref %d:", o->ref);
                        PrintTrace(tf, "", o->t);
                    }
                    dumped++;
                }
            }
        }
    }
    if (tf) {
        std::fclose(tf);
    }
    Q_Println("{}: {} world traces; the counted walk differs from the record in {}", Cmd_Argv(1), world, badCount);
    Q_Println("engine walk per trace: {:.1f} nodes, {:.1f} leaves, {:.1f} brushes tested ({:.1f} past their box test), {:.2f} patches",
              double(cNodes) / cCountTraces, double(cLeafs) / cCountTraces, double(cBrushes) / cCountTraces, double(cBrushBox) / cCountTraces,
              double(cPatches) / cCountTraces);
    Q_Println("hierarchy per trace: {:.1f} nodes, {:.1f} primitives", double(cBvhNodes) / cBvhTraces, double(cBvhPrims) / cBvhTraces);
    Q_Println("ties at the nearest fraction: {}, of which with another plane, surface or contents: {} (the engine kept the lowest number in {}, the highest "
              "in {}); details in {}",
              ties, tiesDiff, tieFirstIdx, tieLastIdx, tiePath);
    Q_Println("a nearer hit the engine's walk missed: {}; a hit the culling dropped: {}; the start in solid differs: {}", closerMissed, culledHit, solidDiff);
    if (pf) {
        std::fclose(pf);
    }
    Q_Println("zero-length box tests: {}, overlapping a patch facet: {}, of which reported without the start in solid: {}", zeroBox, zeroInPatch, zeroInPatchNotSolid);
    if (mf) {
        std::fclose(mf);
    }
    for (int pt = 0; pt < 2; pt++) {
        for (int v = 0; v < 2; v++) {
            for (int h = 0; h < 2; h++) {
                if (missKind[pt][v][h]) {
                    Q_Println("  missed nearest {}: in a leaf the walk visited {}, listed in the leaf past the hit {}: {}", pt ? "patch" : "brush", v, h,
                              missKind[pt][v][h]);
                }
            }
        }
    }
    for (int c = 0; c < NCLS; c++) {
        if (perCls[c]) {
            Q_Println("  {:>15}: {} traces, ties differing {}, nearer missed {}, start in solid differs {}", clsName[c], perCls[c], tiesDiffCls[c], closerCls[c],
                      solidCls[c]);
        }
    }
    recFile = saved;
    tmp_recording = wasRec;
}

} // namespace tmp
extern unsigned long long tmp_g2Calls, tmp_g2Skel, tmp_g2Skin, tmp_g2Trace, tmp_g2Repeat;
namespace tmp {
static void Cmd_G2()
{
    const double cpn = CyclesPerNs();
    const double n = tmp_g2Calls ? double(tmp_g2Calls) : 1.0;
    Q_Println("tmpg2: {} Ghoul2 collisions, per call: skeleton {:.0f} ns, skinning {:.0f} ns, triangles {:.0f} ns, total {:.0f} ns; total {:.1f} ms", tmp_g2Calls,
              tmp_g2Skel / n / cpn, tmp_g2Skin / n / cpn, tmp_g2Trace / n / cpn, (tmp_g2Skel + tmp_g2Skin + tmp_g2Trace) / n / cpn,
              (tmp_g2Skel + tmp_g2Skin + tmp_g2Trace) / cpn / 1e6);
    Q_Println("tmpg2: {} of them on a model already tested in the same frame", tmp_g2Repeat);
    tmp_g2Calls = tmp_g2Skel = tmp_g2Skin = tmp_g2Trace = tmp_g2Repeat = 0;
}

static void Cmd_Leaf()
{
    if (Cmd_Argc() > 1) {
        leafMax = std::max(1, atoi(Cmd_Argv(1)));
    }
    if (Cmd_Argc() > 2) {
        margin = static_cast<float>(atof(Cmd_Argv(2)));
    }
    bvhMap.clear();
    EnsureBvh();
}

} // namespace tmp

void TMP_TraceWorldSwitch(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, contentsFlags_t brushmask, int capsule)
{
    tmp::TraceWorld(tmp_walkMode == 1 ? tmp::Walk::Fast : tmp_walkMode == 2 ? tmp::Walk::Bvh : tmp_walkMode == 4 ? tmp::Walk::Bvh4 : tmp::Walk::Nodes, results, start, end, mins, maxs, brushmask, capsule);
}

void TMP_RecBox(int kind, const trace_t* tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                contentsFlags_t mask, int capsule, const vec3_t origin, const vec3_t angles)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = static_cast<uint8_t>(kind);
    r.capsule = static_cast<uint8_t>(capsule);
    r.model = model;
    r.mask = std::to_underlying(mask);
    uint8_t dummy = 0;
    tmp::Copy3(r.start, start, dummy, 0);
    tmp::Copy3(r.end, end, dummy, 0);
    tmp::Copy3(r.mins, mins, r.flags, 1);
    tmp::Copy3(r.maxs, maxs, r.flags, 2);
    tmp::Copy3(r.origin, origin, r.flags, 4);
    tmp::Copy3(r.angles, angles, r.flags, 8);
    r.result = *tr;
    tmp::Push(r);
}

void TMP_RecPC(int kind, contentsFlags_t result, const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = static_cast<uint8_t>(kind);
    r.model = model;
    uint8_t dummy = 0;
    tmp::Copy3(r.start, p, dummy, 0);
    tmp::Copy3(r.origin, origin, r.flags, 4);
    tmp::Copy3(r.angles, angles, r.flags, 8);
    r.result.contents = result;
    tmp::Push(r);
}

void TMP_RecTempBox(const vec3_t mins, const vec3_t maxs, int capsule)
{
    tmp::Rec r;
    std::memset(&r, 0, sizeof(r));
    r.kind = 4;
    r.capsule = static_cast<uint8_t>(capsule);
    tmp::Copy3(r.mins, mins, r.flags, 1);
    tmp::Copy3(r.maxs, maxs, r.flags, 2);
    tmp::Push(r);
}

void TMP_MapLoaded()
{
    {
        const char* w = std::getenv("TMP_WALK");
        tmp_walkMode = w ? std::atoi(w) : 0;
        if (tmp_walkMode) {
            tmp::bvhMap.clear();
            tmp::leafMap.clear();
            tmp::EnsureBvh();
            Q_Println("TMP_WALK {}: the world's traces through {}", tmp_walkMode, tmp_walkMode == 1 ? "the walk with leaf boxes" : tmp_walkMode == 2 ? "the hierarchy" : "the walk with subtree bounds");
        }
    }
    static bool registered = false;
    if (!registered) {
        Cmd_AddCommand("tmptrace_replay", tmp::Cmd_Replay);
        Cmd_AddCommand("tmptrace_stats", tmp::Cmd_Stats);
        Cmd_AddCommand("tmptrace_leaf", tmp::Cmd_Leaf);
        Cmd_AddCommand("tmpg2", tmp::Cmd_G2);
        registered = true;
    }
    TMP_MapCleared();
    const cvar_t* cv = Cvar_Get("tmp_tracerec", "", cvarFlags_t::CVAR_NONE);
    if (!cv->string[0]) {
        return;
    }
    std::string path = cv->string;
    if (tmp::recIndex++) {
        path += "." + std::to_string(tmp::recIndex);
    }
    tmp::recFile = std::fopen(path.c_str(), "wb");
    if (!tmp::recFile) {
        Q_Println("tmp_tracerec: cannot open {}", path);
        return;
    }
    tmp::Header h;
    std::memset(&h, 0, sizeof(h));
    std::memcpy(h.magic, "TRC1", 4);
    h.version = 1;
    Q_strncpyz(h.map, cmg.name, sizeof(h.map));
    h.numBrushes = cmg.numBrushes;
    h.numPlanes = cmg.numPlanes;
    h.numLeafs = cmg.numLeafs;
    h.numNodes = cmg.numNodes;
    std::fwrite(&h, sizeof(h), 1, tmp::recFile);
    tmp_recording = true;
    Q_Println("tmp_tracerec: recording {} into {}", cmg.name, path);
}

void TMP_MapCleared()
{
    if (tmp_g2Calls) {
        tmp::Cmd_G2();
    }
    if (tmp::recFile) {
        tmp::Flush();
        std::fclose(tmp::recFile);
        tmp::recFile = nullptr;
    }
    tmp_recording = false;
}
