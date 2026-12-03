/*
===========================================================================
Copyright (C) 2026, ModernJK contributors

This file is part of the ModernJK source code.

ModernJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// The tests of src/shared/ghoul2

#include <check.h>
#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/skin_cache.h>
#include <shared/ghoul2/trace.h>
#include <shared/qcommon/q_rand.h>

#include <fmt/base.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

// the engines' R_TransformEachSurface before the library, its positions and texture coordinates, as it was written
void ReferenceSkin(const std::vector<mdxmVertex_t>& verts, const std::vector<mdxmVertexTexCoord_t>& st, const std::vector<int>& refs,
                   const std::vector<mdxaBone_t>& bones, const float scale[3], float* out)
{
    const auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const bool scaled = (scale[0] != 1.0) || (scale[1] != 1.0) || (scale[2] != 1.0);
    int pos = 0;
    for (std::size_t j = 0; j < verts.size(); j++) {
        const mdxmVertex_t* v = &verts[j];
        float tempVert[3] = {0, 0, 0};
        const int iNumWeights = G2_GetVertWeights(v);
        float fTotalWeight = 0.0f;
        for (int k = 0; k < iNumWeights; k++) {
            const int iBoneIndex = G2_GetVertBoneIndex(v, k);
            const float fBoneWeight = G2_GetVertBoneWeight(v, k, fTotalWeight, iNumWeights);
            const mdxaBone_t& bone = bones[static_cast<std::size_t>(refs[static_cast<std::size_t>(iBoneIndex)])];
            tempVert[0] += fBoneWeight * (dot(bone.matrix[0], v->vertCoords) + bone.matrix[0][3]);
            tempVert[1] += fBoneWeight * (dot(bone.matrix[1], v->vertCoords) + bone.matrix[1][3]);
            tempVert[2] += fBoneWeight * (dot(bone.matrix[2], v->vertCoords) + bone.matrix[2][3]);
        }
        out[pos++] = scaled ? tempVert[0] * scale[0] : tempVert[0];
        out[pos++] = scaled ? tempVert[1] * scale[1] : tempVert[1];
        out[pos++] = scaled ? tempVert[2] * scale[2] : tempVert[2];
        out[pos++] = st[j].texCoords[0];
        out[pos++] = st[j].texCoords[1];
    }
}

// a vertex of 1 to 4 weights drawn at random, packed as the file packs them
mdxmVertex_t RandomVertex(qrand_t& rng, int numReferences)
{
    mdxmVertex_t v{};
    for (float& c : v.vertCoords) {
        c = Q_RandFloat(&rng, -40.0f, 40.0f);
    }
    const int weights = Q_RandInt(&rng, 1, iMAX_G2_BONEWEIGHTS_PER_VERT);
    unsigned packed = static_cast<unsigned>(weights - 1) << 30U;
    for (int k = 0; k < weights; k++) {
        packed |= static_cast<unsigned>(Q_RandInt(&rng, 0, numReferences - 1)) << static_cast<unsigned>(iG2_BITS_PER_BONEREF * k);
        // the weight's 10 bits: 8 in the byte, 2 in the packed int's top bits
        const auto weight = static_cast<unsigned>(Q_RandInt(&rng, 0, 1023 / weights));
        v.BoneWeightings[k] = static_cast<byte>(weight & 0xFFU);
        packed |= ((weight >> 8U) & 3U) << static_cast<unsigned>(iG2_BONEWEIGHT_TOPBITS_SHIFT + (k * 2) + 8);
    }
    v.uiNmWeightsAndBoneIndexes = packed;
    return v;
}

void TestTheSkinningIsTheEnginesToTheBit()
{
    qrand_t rng;
    Q_RandSeed(&rng, 24);
    std::vector<mdxaBone_t> bones(72);
    for (mdxaBone_t& b : bones) {
        for (auto& row : b.matrix) {
            for (float& x : row) {
                x = Q_RandFloat(&rng, -2.0f, 2.0f);
            }
        }
    }
    std::vector<int> refs(20);
    for (int& r : refs) {
        r = Q_RandInt(&rng, 0, static_cast<int>(bones.size()) - 1);
    }
    std::vector<mdxmVertex_t> verts;
    std::vector<mdxmVertexTexCoord_t> st;
    for (int i = 0; i < 2000; i++) {
        verts.push_back(RandomVertex(rng, static_cast<int>(refs.size())));
        st.push_back({{Q_RandFloat(&rng, 0.0f, 1.0f), Q_RandFloat(&rng, 0.0f, 1.0f)}});
    }
    const ghoul2::SurfaceData surface{.vertices = verts, .texCoords = st, .boneReferences = refs};
    int asked = 0;
    const auto bone = [&](int b) -> const mdxaBone_t& {
        asked++;
        return bones[static_cast<std::size_t>(b)];
    };
    for (const std::array<float, 3> scale : {std::array{1.0f, 1.0f, 1.0f}, std::array{1.25f, 0.75f, 1.0f}}) {
        std::vector<float> expected(verts.size() * ghoul2::FLOATS_PER_VERTEX);
        std::vector<float> got(expected.size());
        ReferenceSkin(verts, st, refs, bones, scale.data(), expected.data());
        ghoul2::SkinSurface(surface, scale, bone, got);
        CHECK(std::memcmp(expected.data(), got.data(), expected.size() * sizeof(float)) == 0);
    }
    CHECK(asked > 0);
}

void TestTheCacheKeepsOnePose()
{
    ghoul2::SkinCache cache;
    const std::array keyA{std::byte{1}, std::byte{2}, std::byte{3}};
    const std::array keyB{std::byte{1}, std::byte{2}, std::byte{4}};
    CHECK(!cache.Holds(keyA));
    const std::span<std::byte> storage = cache.Keep(keyA, 64);
    CHECK(storage.size() == 64);
    storage[0] = std::byte{7};
    CHECK(cache.Holds(keyA));
    CHECK(!cache.Holds(keyB));
    CHECK(!cache.Holds(std::span(keyA).first(2)));
    CHECK(cache.Storage()[0] == std::byte{7});
    cache.Forget();
    CHECK(!cache.Holds(keyA));
    // a new pose: the old one is gone
    (void)cache.Keep(keyB, 8);
    CHECK(cache.Holds(keyB));
    CHECK(!cache.Holds(keyA));
}

// a surface of one triangle in the plane z = 0: (0 0 0), (10 0 0), (0 10 0), counter-clockwise from +z: its front, by
// the engines' winding, faces -z
struct OneTriangle {
    std::vector<float> vertices{0, 0, 0, 0, 0, 10, 0, 0, 1, 0, 0, 10, 0, 0, 1};
    std::vector<int> triangles{0, 1, 2};
};

ghoul2::Contact Sweep(const OneTriangle& t, std::array<float, 3> start, std::array<float, 3> end, float radius, bool& hit)
{
    ghoul2::Contact c;
    hit = ghoul2::SweepTriangles({.start = start, .end = end, .radius = radius}, t.vertices, t.triangles, c);
    return c;
}

void TestTheSweepAgainstOneTriangle()
{
    const OneTriangle t;
    bool hit = false;
    // a point down onto the face: the plane's crossing, the face's side it came from, the back
    ghoul2::Contact c = Sweep(t, {2, 2, 10}, {2, 2, -10}, 0, hit);
    CHECK(hit && c.fraction == 0.5 && !c.frontFace);
    CHECK(c.point == (std::array<float, 3>{2, 2, 0}) && c.normal == (std::array<float, 3>{0, 0, 1}));
    CHECK(c.barycentricI == 0.6f && c.barycentricJ == 0.2f);
    // from below: the front
    c = Sweep(t, {2, 2, -10}, {2, 2, 10}, 0, hit);
    CHECK(hit && c.fraction == 0.5 && c.frontFace && c.normal == (std::array<float, 3>{0, 0, -1}));
    // a point beside the triangle, and one that stops short
    (void)Sweep(t, {8, 8, 10}, {8, 8, -10}, 0, hit);
    CHECK(!hit);
    (void)Sweep(t, {2, 2, 10}, {2, 2, 1}, 0, hit);
    CHECK(!hit);
    // a sphere of 2 down onto the face: its centre 2 above it
    c = Sweep(t, {2, 2, 10}, {2, 2, -10}, 2, hit);
    CHECK(hit && c.fraction == 0.4 && c.point == (std::array<float, 3>{2, 2, 0}));
    // a sphere of 2 down beside the edge x = 0, its centre 1 unit outside: it touches the edge when its centre is
    // sqrt(3) above the plane
    c = Sweep(t, {-1, 5, 10}, {-1, 5, -10}, 2, hit);
    CHECK(hit && std::abs(c.fraction - ((10 - std::sqrt(3.0)) / 20)) < 1e-12);
    CHECK(c.point == (std::array<float, 3>{0, 5, 0}));
    CHECK(std::abs(c.normal[0] + 0.5f) < 1e-6f && std::abs(c.normal[2] - (std::sqrt(3.0f) / 2)) < 1e-6f);
    // past the corner (0 0 0), sideways: its sphere
    c = Sweep(t, {-1, -1, 10}, {-1, -1, -10}, 2, hit);
    CHECK(hit && std::abs(c.fraction - ((10 - std::sqrt(2.0)) / 20)) < 1e-12 && c.point == (std::array<float, 3>{0, 0, 0}));
    // a sphere passing beyond its reach, one starting across the face, one moving away from it
    (void)Sweep(t, {-3, 5, 10}, {-3, 5, -10}, 2, hit);
    CHECK(!hit);
    c = Sweep(t, {2, 2, 1}, {2, 2, 5}, 2, hit);
    CHECK(hit && c.fraction == 0.0);
    (void)Sweep(t, {2, 2, 3}, {2, 2, 10}, 2, hit);
    CHECK(!hit);
}

void TestTheNearestTriangleWins()
{
    // two triangles one above the other, the higher (z = 4) second: the sweep down meets it first
    std::vector<float> vertices{0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 4, 0, 0, 10, 0, 4, 0, 0, 0, 10, 4, 0, 0};
    std::vector<int> triangles{0, 1, 2, 3, 4, 5};
    ghoul2::Contact c;
    CHECK(ghoul2::SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 0}, vertices, triangles, c));
    CHECK(c.triangle == 1 && c.fraction == 0.3);
    // a contact kept from before that is nearer stays
    ghoul2::Contact nearer{.fraction = 0.1, .triangle = 7};
    CHECK(!ghoul2::SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 0}, vertices, triangles, nearer));
    CHECK(nearer.triangle == 7);
    // two triangles in the same place: the first kept
    std::vector<int> twice{0, 1, 2, 0, 1, 2};
    ghoul2::Contact first;
    CHECK(ghoul2::SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 1}, vertices, twice, first));
    CHECK(first.triangle == 0);
}

// whether two contacts are the same to the bit
bool SameContact(const ghoul2::Contact& a, const ghoul2::Contact& b)
{
    return std::bit_cast<std::uint64_t>(a.fraction) == std::bit_cast<std::uint64_t>(b.fraction) &&
           std::memcmp(a.point.data(), b.point.data(), sizeof(a.point)) == 0 && std::memcmp(a.normal.data(), b.normal.data(), sizeof(a.normal)) == 0 &&
           a.triangle == b.triangle && a.frontFace == b.frontFace &&
           std::bit_cast<std::uint32_t>(a.barycentricI) == std::bit_cast<std::uint32_t>(b.barycentricI) &&
           std::bit_cast<std::uint32_t>(a.barycentricJ) == std::bit_cast<std::uint32_t>(b.barycentricJ);
}

// a surface for the tree's tests: its rest positions, a pose's skinned vertices, its triangles
struct Surface {
    std::vector<std::array<float, 3>> rest;
    std::vector<float> posed; // FLOATS_PER_VERTEX floats each
    std::vector<int> triangles;
};

// a mesh like a body's part: a strip of triangles over a bent grid, some triangles twice (ties), some without area;
// the pose moves each vertex by up to bend units, the far end of the strip more (a limb turning)
Surface RandomSurface(qrand_t& rng, int columns, float bend)
{
    Surface s;
    const int rows = 4;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < columns; x++) {
            s.rest.push_back({static_cast<float>(x) * 1.5f, static_cast<float>(y) * 2.0f + Q_RandFloat(&rng, -0.3f, 0.3f), Q_RandFloat(&rng, -1.0f, 1.0f)});
        }
    }
    for (int y = 0; y + 1 < rows; y++) {
        for (int x = 0; x + 1 < columns; x++) {
            const int a = (y * columns) + x;
            s.triangles.insert(s.triangles.end(), {a, a + 1, a + columns, a + 1, a + columns + 1, a + columns});
            if (Q_RandInt(&rng, 0, 15) == 0) {
                s.triangles.insert(s.triangles.end(), {a, a + 1, a + columns}); // the same triangle again
            }
            if (Q_RandInt(&rng, 0, 31) == 0) {
                s.triangles.insert(s.triangles.end(), {a, a, a + 1}); // no area
            }
        }
    }
    for (const auto& p : s.rest) {
        const float along = p[0] / (static_cast<float>(columns) * 1.5f);
        s.posed.insert(s.posed.end(), {p[0] + Q_RandFloat(&rng, -bend, bend) * along, p[1] + Q_RandFloat(&rng, -bend, bend) * along,
                                       p[2] + (bend * along * along * 4.0f) + Q_RandFloat(&rng, -0.5f, 0.5f), 0.0f, 0.0f});
    }
    return s;
}

// the sweep through the tree against the sweep over all the triangles, from a contact kept before or none
void CheckTreeSweep(const Surface& s, const ghoul2::TriangleTree& tree, std::span<const ghoul2::TreeBoxes> boxes, const ghoul2::Sweep& sweep,
                    const ghoul2::Contact& before, std::size_t& tested, std::size_t& mismatches)
{
    ghoul2::Contact all = before;
    ghoul2::Contact viaTree = before;
    const bool hitAll = ghoul2::SweepTriangles(sweep, s.posed, s.triangles, all);
    const bool hitTree = ghoul2::SweepTree(sweep, tree, boxes, s.posed, s.triangles, viaTree);
    tested++;
    if (hitAll != hitTree || !SameContact(all, viaTree)) {
        mismatches++;
    }
    // a surface whose box the sweep cannot reach changes nothing
    if (hitAll && !ghoul2::SweepMayReach(sweep, ghoul2::BoundVertices(s.posed), before)) {
        mismatches++;
    }
}

void TestTheTreeGivesTheSweepsResult()
{
    qrand_t rng;
    Q_RandSeed(&rng, 95);
    std::size_t tested = 0;
    std::size_t mismatches = 0;
    for (const int columns : {2, 3, 4, 9, 30, 120, 400}) {
        for (const float bend : {0.0f, 4.0f, 20.0f}) {
            const Surface s = RandomSurface(rng, columns, bend);
            const ghoul2::TriangleTree tree = ghoul2::BuildTriangleTree(s.rest, s.triangles);
            std::vector<ghoul2::TreeBoxes> boxes(tree.nodes.size());
            ghoul2::RefitTriangleTree(tree, s.posed, s.triangles, boxes);
            const auto vertex = [&](std::size_t v) {
                return std::array{s.posed[v * ghoul2::FLOATS_PER_VERTEX], s.posed[(v * ghoul2::FLOATS_PER_VERTEX) + 1],
                                  s.posed[(v * ghoul2::FLOATS_PER_VERTEX) + 2]};
            };
            for (int n = 0; n < 2000; n++) {
                // a short sweep near a vertex (a blade's point), a long one across (a shot), one standing still
                const std::array<float, 3> near =
                    vertex(static_cast<std::size_t>(Q_RandInt(&rng, 0, static_cast<int>(s.posed.size() / ghoul2::FLOATS_PER_VERTEX) - 1)));
                std::array<float, 3> start{};
                std::array<float, 3> end{};
                const int kind = n % 3;
                for (std::size_t i = 0; i < 3; i++) {
                    start[i] = kind == 1 ? Q_RandFloat(&rng, -200.0f, 800.0f) : near[i] + Q_RandFloat(&rng, -6.0f, 6.0f);
                    end[i] = kind == 1 ? Q_RandFloat(&rng, -200.0f, 800.0f) : kind == 0 ? start[i] + Q_RandFloat(&rng, -8.0f, 8.0f) : start[i];
                }
                const float radius = std::array{0.0f, 1.0f, 3.0f, 10.0f}[static_cast<std::size_t>(Q_RandInt(&rng, 0, 3))];
                const ghoul2::Sweep sweep{.start = start, .end = end, .radius = radius};
                CheckTreeSweep(s, tree, boxes, sweep, {}, tested, mismatches);
                // a contact kept from an earlier surface: as near ties stay its, nearer ones win
                ghoul2::Contact all;
                (void)ghoul2::SweepTriangles(sweep, s.posed, s.triangles, all);
                if (all.triangle >= 0) {
                    CheckTreeSweep(s, tree, boxes, sweep, {.fraction = all.fraction, .triangle = 5}, tested, mismatches);
                }
            }
        }
    }
    fmt::println("the tree against all the triangles: {} sweeps, {} different", tested, mismatches);
    CHECK(tested > 40000 && mismatches == 0);
}

void TestTheTreesShape()
{
    qrand_t rng;
    Q_RandSeed(&rng, 91);
    const Surface s = RandomSurface(rng, 200, 0.0f);
    const ghoul2::TriangleTree tree = ghoul2::BuildTriangleTree(s.rest, s.triangles);
    // every triangle once in the leaves, each node before its children, one to four children each
    std::vector<int> seen(s.triangles.size() / 3);
    std::size_t leafTriangles = 0;
    bool ordered = true;
    bool sized = true;
    for (std::size_t n = 0; n < tree.nodes.size(); n++) {
        const ghoul2::TreeNode& node = tree.nodes[n];
        sized = sized && node.children >= 1 && node.children <= ghoul2::TREE_WIDTH;
        for (std::size_t c = 0; c < node.children; c++) {
            if (node.count[c] == 0) {
                ordered = ordered && node.first[c] > n;
            }
            else {
                sized = sized && node.count[c] <= ghoul2::TREE_LEAF_TRIANGLES;
                for (std::size_t j = node.first[c]; j < node.first[c] + node.count[c]; j++) {
                    seen[tree.order[j]]++;
                    leafTriangles++;
                }
            }
        }
    }
    CHECK(ordered && sized && leafTriangles == seen.size() && std::ranges::all_of(seen, [](int x) { return x == 1; }));
    // the same tree built again
    const ghoul2::TriangleTree again = ghoul2::BuildTriangleTree(s.rest, s.triangles);
    CHECK(again.order == tree.order && again.nodes.size() == tree.nodes.size());
    // 10,000 triangles in one place: no axis parts them, split by their number, the depth bounded
    const std::vector<std::array<float, 3>> point{{1, 2, 3}, {1, 2, 3}, {1, 2, 3}};
    std::vector<int> same;
    for (int k = 0; k < 10000; k++) {
        same.insert(same.end(), {0, 1, 2});
    }
    const ghoul2::TriangleTree pile = ghoul2::BuildTriangleTree(point, same);
    std::vector<std::size_t> depth(pile.nodes.size());
    std::size_t deepest = 0;
    for (std::size_t n = 0; n < pile.nodes.size(); n++) {
        for (std::size_t c = 0; c < pile.nodes[n].children; c++) {
            if (pile.nodes[n].count[c] == 0) {
                depth[pile.nodes[n].first[c]] = depth[n] + 1;
                deepest = std::max(deepest, depth[n] + 1);
            }
        }
    }
    CHECK(pile.order.size() == 10000 && deepest <= ghoul2::TREE_MAX_DEPTH);
    // the first of the 10,000 at the same fraction
    std::vector<float> posed;
    for (const auto& p : point) {
        posed.insert(posed.end(), {p[0], p[1], p[2], 0.0f, 0.0f});
    }
    std::vector<ghoul2::TreeBoxes> boxes(pile.nodes.size());
    ghoul2::RefitTriangleTree(pile, posed, same, boxes);
    ghoul2::Contact c;
    CHECK(ghoul2::SweepTree({.start = {1, 2, 13}, .end = {1, 2, -7}, .radius = 2}, pile, boxes, posed, same, c) && c.triangle == 0);
    // a surface without triangles has no node, and a sweep finds nothing
    const ghoul2::TriangleTree empty = ghoul2::BuildTriangleTree({}, {});
    ghoul2::Contact none;
    CHECK(empty.nodes.empty() && !ghoul2::SweepTree({.start = {0, 0, 1}, .end = {0, 0, -1}}, empty, {}, {}, {}, none));
}

} // namespace

int main()
{
    TestTheSkinningIsTheEnginesToTheBit();
    TestTheCacheKeepsOnePose();
    TestTheSweepAgainstOneTriangle();
    TestTheNearestTriangleWins();
    TestTheTreesShape();
    TestTheTreeGivesTheSweepsResult();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
