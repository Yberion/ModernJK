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
#include <shared/ghoul2/engine/G2_calls.h>
#include <shared/ghoul2/file.h>
#include <shared/ghoul2/skeleton.h>
#include <shared/ghoul2/skin.h>
#include <shared/ghoul2/skin_cache.h>
#include <shared/ghoul2/trace.h>
#include <shared/qcommon/q_libm.h>
#include <shared/qcommon/q_rand.h>

#include <fmt/base.h>
#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <fstream>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// the tests' surfaces as flat lists, FLOATS_PER_VERTEX floats a vertex (its position, its texture coordinates) and three
// ints a triangle, read as the library's records
constexpr std::size_t FLOATS_PER_VERTEX = sizeof(ghoul2::SkinnedVertex) / sizeof(float);

std::span<const ghoul2::SkinnedVertex> AsVertices(std::span<const float> v)
{
    return {reinterpret_cast<const ghoul2::SkinnedVertex*>(v.data()), v.size() / FLOATS_PER_VERTEX};
}

std::span<const mdxmTriangle_t> AsTriangles(std::span<const int> t)
{
    return {reinterpret_cast<const mdxmTriangle_t*>(t.data()), t.size() / 3};
}

bool SweepTriangles(const ghoul2::Sweep& sweep, std::span<const float> v, std::span<const int> t, ghoul2::Contact& c)
{
    return ghoul2::SweepTriangles(sweep, AsVertices(v), AsTriangles(t), c);
}

bool SweepTrianglesFarthest(const ghoul2::Sweep& sweep, std::span<const float> v, std::span<const int> t, ghoul2::Contact& c)
{
    return ghoul2::SweepTrianglesFarthest(sweep, AsVertices(v), AsTriangles(t), c);
}

ghoul2::SurfacePose PoseOf(const ghoul2::TriangleTree& tree, std::span<const ghoul2::TreeBoxes> boxes, std::span<const float> v, std::span<const int> t)
{
    return {.nodes = tree.Nodes(), .order = tree.Order(), .boxes = boxes, .vertices = AsVertices(v), .triangles = AsTriangles(t)};
}

bool SweepTree(const ghoul2::Sweep& sweep, const ghoul2::TriangleTree& tree, std::span<const ghoul2::TreeBoxes> boxes, std::span<const float> v,
               std::span<const int> t, ghoul2::Contact& c)
{
    return ghoul2::SweepTree(sweep, PoseOf(tree, boxes, v, t), c);
}

bool SweepTreeFarthest(const ghoul2::Sweep& sweep, const ghoul2::TriangleTree& tree, std::span<const ghoul2::TreeBoxes> boxes, std::span<const float> v,
                       std::span<const int> t, ghoul2::Contact& c)
{
    return ghoul2::SweepTreeFarthest(sweep, PoseOf(tree, boxes, v, t), c);
}

void RefitTriangleTree(const ghoul2::TriangleTree& tree, std::span<const float> v, std::span<const int> t, std::span<ghoul2::TreeBoxes> boxes)
{
    ghoul2::RefitTriangleTree(tree, AsVertices(v), AsTriangles(t), boxes);
}

ghoul2::SurfaceBounds BoundVertices(std::span<const float> v)
{
    return ghoul2::BoundVertices(AsVertices(v));
}

ghoul2::TriangleTree BuildTriangleTree(std::span<const std::array<float, 3>> positions, std::span<const int> t)
{
    return ghoul2::BuildTriangleTree(positions, AsTriangles(t));
}

template <typename BoneOf> void SkinSurface(const ghoul2::SurfaceData& surface, std::array<float, 3> scale, const BoneOf& bone, std::span<float> out)
{
    ghoul2::SkinSurface(surface, scale, bone, std::span(reinterpret_cast<ghoul2::SkinnedVertex*>(out.data()), out.size() / FLOATS_PER_VERTEX));
}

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
        std::vector<float> expected(verts.size() * FLOATS_PER_VERTEX);
        std::vector<float> got(expected.size());
        ReferenceSkin(verts, st, refs, bones, scale.data(), expected.data());
        SkinSurface(surface, scale, bone, got);
        CHECK(std::memcmp(expected.data(), got.data(), expected.size() * sizeof(float)) == 0);
    }
    CHECK(asked > 0);
}

void TestTheBonesBoundTheSkinnedSurface()
{
    // random surfaces under random matrices (not rotations alone), scaled: every skinned vertex within the bound its
    // bones' boxes give before the surface is skinned
    qrand_t rng;
    Q_RandSeed(&rng, 27);
    int outside = 0;
    int vertices = 0;
    float slack = 0.0f; // how far the bound reaches past the vertices' own box, at most
    for (int n = 0; n < 200; n++) {
        std::vector<mdxaBone_t> bones(16);
        for (mdxaBone_t& b : bones) {
            for (auto& row : b.matrix) {
                for (float& x : row) {
                    x = Q_RandFloat(&rng, -2.0f, 2.0f);
                }
            }
        }
        std::vector<int> refs(static_cast<std::size_t>(Q_RandInt(&rng, 1, 6)));
        for (int& r : refs) {
            r = Q_RandInt(&rng, 0, static_cast<int>(bones.size()) - 1);
        }
        std::vector<mdxmVertex_t> verts;
        std::vector<mdxmVertexTexCoord_t> st;
        for (int i = Q_RandInt(&rng, 1, 60); i > 0; i--) {
            verts.push_back(RandomVertex(rng, static_cast<int>(refs.size())));
            st.push_back({{0.0f, 0.0f}});
        }
        const ghoul2::SurfaceData surface{.vertices = verts, .texCoords = st, .boneReferences = refs};
        const ghoul2::SurfaceBoneBoxes boxes = ghoul2::BoxVerticesByBone(surface);
        CHECK(boxes.convex);
        const std::array<float, 3> scale{Q_RandFloat(&rng, 0.5f, 1.5f), Q_RandFloat(&rng, 0.5f, 1.5f), Q_RandFloat(&rng, -1.5f, -0.5f)};
        const auto bone = [&](int b) -> const mdxaBone_t& { return bones[static_cast<std::size_t>(b)]; };
        const ghoul2::SurfaceBounds bound = ghoul2::BoundSurfaceByBones(boxes, refs, scale, bone);
        std::vector<ghoul2::SkinnedVertex> skinned(verts.size());
        ghoul2::SkinSurface(surface, scale, bone, skinned);
        const ghoul2::SurfaceBounds own = ghoul2::BoundVertices(skinned);
        for (const ghoul2::SkinnedVertex& v : skinned) {
            vertices++;
            for (std::size_t c = 0; c < 3; c++) {
                outside += v.position[c] < bound.min[c] || v.position[c] > bound.max[c] ? 1 : 0;
            }
        }
        for (std::size_t c = 0; c < 3; c++) {
            slack = std::max({slack, own.min[c] - bound.min[c], bound.max[c] - own.max[c]});
        }
    }
    fmt::println("the bones' bound of a surface: {} vertices, {} outside it, the bound at most {:.1f} units past their box", vertices, outside, slack);
    CHECK(vertices > 1000 && outside == 0);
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
    hit = SweepTriangles({.start = start, .end = end, .radius = radius}, t.vertices, t.triangles, c);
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
    CHECK(SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 0}, vertices, triangles, c));
    CHECK(c.triangle == 1 && c.fraction == 0.3);
    // a contact kept from before that is nearer stays
    ghoul2::Contact nearer{.fraction = 0.1, .triangle = 7, .held = true};
    CHECK(!SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 0}, vertices, triangles, nearer));
    CHECK(nearer.triangle == 7);
    // two triangles in the same place: the first kept
    std::vector<int> twice{0, 1, 2, 0, 1, 2};
    ghoul2::Contact first;
    CHECK(SweepTriangles({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 1}, vertices, twice, first));
    CHECK(first.triangle == 0);
}

void TestTheFarthestTriangle()
{
    // a slab: its bottom (z = 0) facing down, its top (z = 4, the second triangle) facing up, the sweep down enters it
    // by the top's front and leaves it by the bottom's back
    std::vector<float> vertices{0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 4, 0, 0, 10, 0, 4, 0, 0, 0, 10, 4, 0, 0};
    std::vector<int> triangles{0, 1, 2, 3, 5, 4};
    const ghoul2::Sweep down{.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 0};
    ghoul2::Contact entry;
    ghoul2::Contact exit;
    CHECK(SweepTriangles(down, vertices, triangles, entry) && SweepTrianglesFarthest(down, vertices, triangles, exit));
    CHECK(entry.triangle == 1 && entry.fraction == 0.3 && entry.frontFace);
    CHECK(exit.triangle == 0 && exit.fraction == 0.5 && !exit.frontFace && exit.point == (std::array<float, 3>{2, 2, 0}));
    // a sphere of 1: the bottom first touched when its centre is 1 above it
    ghoul2::Contact thick;
    CHECK(SweepTrianglesFarthest({.start = {2, 2, 10}, .end = {2, 2, -10}, .radius = 1}, vertices, triangles, thick));
    CHECK(thick.triangle == 0 && thick.fraction == 0.45);
    // a sweep that stops inside: the top is the farthest too
    ghoul2::Contact inside;
    CHECK(SweepTrianglesFarthest({.start = {2, 2, 10}, .end = {2, 2, 2}, .radius = 0}, vertices, triangles, inside) && inside.triangle == 1);
    // a contact kept from before that is farther stays; one as far stays too
    ghoul2::Contact farther{.fraction = 0.7, .triangle = 7, .held = true};
    CHECK(!SweepTrianglesFarthest(down, vertices, triangles, farther) && farther.triangle == 7);
    ghoul2::Contact asFar{.fraction = 0.5, .triangle = 7, .held = true};
    CHECK(!SweepTrianglesFarthest(down, vertices, triangles, asFar) && asFar.triangle == 7);
    // two triangles in the same place: the first kept
    std::vector<int> twice{3, 5, 4, 0, 1, 2, 0, 1, 2};
    ghoul2::Contact first;
    CHECK(SweepTrianglesFarthest(down, vertices, twice, first) && first.triangle == 1);
    // nothing touched
    ghoul2::Contact none;
    CHECK(!SweepTrianglesFarthest({.start = {20, 20, 10}, .end = {20, 20, -10}}, vertices, triangles, none) && !none.held);
}

// whether two contacts are the same to the bit
bool SameContact(const ghoul2::Contact& a, const ghoul2::Contact& b)
{
    return std::bit_cast<std::uint64_t>(a.fraction) == std::bit_cast<std::uint64_t>(b.fraction) &&
           std::memcmp(a.point.data(), b.point.data(), sizeof(a.point)) == 0 && std::memcmp(a.normal.data(), b.normal.data(), sizeof(a.normal)) == 0 &&
           a.triangle == b.triangle && a.frontFace == b.frontFace && a.held == b.held &&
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
    const bool hitAll = SweepTriangles(sweep, s.posed, s.triangles, all);
    const bool hitTree = SweepTree(sweep, tree, boxes, s.posed, s.triangles, viaTree);
    tested++;
    if (hitAll != hitTree || !SameContact(all, viaTree)) {
        mismatches++;
    }
    // a surface whose box the sweep cannot reach changes nothing
    if (hitAll && !ghoul2::SweepMayReach(sweep, BoundVertices(s.posed), before.fraction)) {
        mismatches++;
    }
    // the farthest contact, from none, then from a contact kept from an earlier surface (as far ties stay its)
    for (int kept = 0; kept < 2; kept++) {
        ghoul2::Contact farAll;
        ghoul2::Contact farTree;
        if (kept != 0) {
            (void)SweepTrianglesFarthest(sweep, s.posed, s.triangles, farAll);
            if (!farAll.held) {
                break;
            }
            farAll = {.fraction = farAll.fraction, .triangle = 5, .held = true};
            farTree = farAll;
        }
        const bool farHitAll = SweepTrianglesFarthest(sweep, s.posed, s.triangles, farAll);
        const bool farHitTree = SweepTreeFarthest(sweep, tree, boxes, s.posed, s.triangles, farTree);
        tested++;
        if (farHitAll != farHitTree || !SameContact(farAll, farTree)) {
            mismatches++;
        }
        if (farHitAll && !ghoul2::SweepMayReach(sweep, BoundVertices(s.posed), 1.0)) {
            mismatches++;
        }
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
            const ghoul2::TriangleTree tree = BuildTriangleTree(s.rest, s.triangles);
            std::vector<ghoul2::TreeBoxes> boxes(tree.Nodes().size());
            RefitTriangleTree(tree, s.posed, s.triangles, boxes);
            const auto vertex = [&](std::size_t v) {
                return std::array{s.posed[v * FLOATS_PER_VERTEX], s.posed[(v * FLOATS_PER_VERTEX) + 1], s.posed[(v * FLOATS_PER_VERTEX) + 2]};
            };
            for (int n = 0; n < 2000; n++) {
                // a short sweep near a vertex (a blade's point), a long one across (a shot), one standing still
                const std::array<float, 3> near =
                    vertex(static_cast<std::size_t>(Q_RandInt(&rng, 0, static_cast<int>(s.posed.size() / FLOATS_PER_VERTEX) - 1)));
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
                (void)SweepTriangles(sweep, s.posed, s.triangles, all);
                if (all.held) {
                    CheckTreeSweep(s, tree, boxes, sweep, {.fraction = all.fraction, .triangle = 5, .held = true}, tested, mismatches);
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
    const ghoul2::TriangleTree tree = BuildTriangleTree(s.rest, s.triangles);
    // every triangle once in the leaves, each node before its children, one to four children each
    std::vector<int> seen(s.triangles.size() / 3);
    std::size_t leafTriangles = 0;
    bool ordered = true;
    bool sized = true;
    for (std::size_t n = 0; n < tree.Nodes().size(); n++) {
        const ghoul2::TreeNode& node = tree.Nodes()[n];
        sized = sized && node.children >= 1 && node.children <= ghoul2::TREE_WIDTH;
        for (std::size_t c = 0; c < node.children; c++) {
            if (!node.IsLeaf(c)) {
                ordered = ordered && node.first[c] > n;
            }
            else {
                sized = sized && node.count[c] <= ghoul2::TREE_LEAF_TRIANGLES;
                for (std::size_t j = node.first[c]; j < node.first[c] + node.count[c]; j++) {
                    seen[tree.Order()[j]]++;
                    leafTriangles++;
                }
            }
        }
    }
    CHECK(ordered && sized && leafTriangles == seen.size() && std::ranges::all_of(seen, [](int x) { return x == 1; }));
    // the same tree built again
    const ghoul2::TriangleTree again = BuildTriangleTree(s.rest, s.triangles);
    CHECK(std::ranges::equal(again.Order(), tree.Order()) && again.Nodes().size() == tree.Nodes().size());
    // 10,000 triangles in one place: no axis parts them, split by their number, the depth bounded
    const std::vector<std::array<float, 3>> point{{1, 2, 3}, {1, 2, 3}, {1, 2, 3}};
    std::vector<int> same;
    for (int k = 0; k < 10000; k++) {
        same.insert(same.end(), {0, 1, 2});
    }
    const ghoul2::TriangleTree pile = BuildTriangleTree(point, same);
    std::vector<std::size_t> depth(pile.Nodes().size());
    std::size_t deepest = 0;
    for (std::size_t n = 0; n < pile.Nodes().size(); n++) {
        for (std::size_t c = 0; c < pile.Nodes()[n].children; c++) {
            if (!pile.Nodes()[n].IsLeaf(c)) {
                depth[pile.Nodes()[n].first[c]] = depth[n] + 1;
                deepest = std::max(deepest, depth[n] + 1);
            }
        }
    }
    CHECK(pile.Order().size() == 10000 && deepest <= ghoul2::TREE_MAX_DEPTH);
    // the first of the 10,000 at the same fraction
    std::vector<float> posed;
    for (const auto& p : point) {
        posed.insert(posed.end(), {p[0], p[1], p[2], 0.0f, 0.0f});
    }
    std::vector<ghoul2::TreeBoxes> boxes(pile.Nodes().size());
    RefitTriangleTree(pile, posed, same, boxes);
    ghoul2::Contact c;
    CHECK(SweepTree({.start = {1, 2, 13}, .end = {1, 2, -7}, .radius = 2}, pile, boxes, posed, same, c) && c.triangle == 0);
    // a surface without triangles has no node, and a sweep finds nothing
    const ghoul2::TriangleTree empty = BuildTriangleTree({}, {});
    ghoul2::Contact none;
    CHECK(empty.Nodes().empty() && !SweepTree({.start = {0, 0, 1}, .end = {0, 0, -1}}, empty, {}, {}, {}, none));
}

// the engines' former MC_UnCompressQuat (Raven's matcomp.cpp, which the library's DecompressBone replaced), written again
void ReferenceDecompress(float mat[3][4], const unsigned char* comp)
{
    float w, x, y, z, f;
    std::array<unsigned short, 7> pw{};
    std::memcpy(pw.data(), comp, sizeof(pw));
    const unsigned short* pwIn = pw.data();
    w = *pwIn++;
    w /= 16383.0f;
    w -= 2.0f;
    x = *pwIn++;
    x /= 16383.0f;
    x -= 2.0f;
    y = *pwIn++;
    y /= 16383.0f;
    y -= 2.0f;
    z = *pwIn++;
    z /= 16383.0f;
    z -= 2.0f;
    const float fTx = 2.0f * x;
    const float fTy = 2.0f * y;
    const float fTz = 2.0f * z;
    const float fTwx = fTx * w;
    const float fTwy = fTy * w;
    const float fTwz = fTz * w;
    const float fTxx = fTx * x;
    const float fTxy = fTy * x;
    const float fTxz = fTz * x;
    const float fTyy = fTy * y;
    const float fTyz = fTz * y;
    const float fTzz = fTz * z;
    mat[0][0] = 1.0f - (fTyy + fTzz);
    mat[0][1] = fTxy - fTwz;
    mat[0][2] = fTxz + fTwy;
    mat[1][0] = fTxy + fTwz;
    mat[1][1] = 1.0f - (fTxx + fTzz);
    mat[1][2] = fTyz - fTwx;
    mat[2][0] = fTxz - fTwy;
    mat[2][1] = fTyz + fTwx;
    mat[2][2] = 1.0f - (fTxx + fTyy);
    f = *pwIn++;
    f /= 64;
    f -= 512;
    mat[0][3] = f;
    f = *pwIn++;
    f /= 64;
    f -= 512;
    mat[1][3] = f;
    f = *pwIn++;
    f /= 64;
    f -= 512;
    mat[2][3] = f;
}

// the engines' Multiply_3x4Matrix (the renderers' tr_ghoul2.cpp), written again
void ReferenceMultiply(mdxaBone_t* out, const mdxaBone_t* in2, const mdxaBone_t* in)
{
    out->matrix[0][0] = (in2->matrix[0][0] * in->matrix[0][0]) + (in2->matrix[0][1] * in->matrix[1][0]) + (in2->matrix[0][2] * in->matrix[2][0]);
    out->matrix[0][1] = (in2->matrix[0][0] * in->matrix[0][1]) + (in2->matrix[0][1] * in->matrix[1][1]) + (in2->matrix[0][2] * in->matrix[2][1]);
    out->matrix[0][2] = (in2->matrix[0][0] * in->matrix[0][2]) + (in2->matrix[0][1] * in->matrix[1][2]) + (in2->matrix[0][2] * in->matrix[2][2]);
    out->matrix[0][3] =
        (in2->matrix[0][0] * in->matrix[0][3]) + (in2->matrix[0][1] * in->matrix[1][3]) + (in2->matrix[0][2] * in->matrix[2][3]) + in2->matrix[0][3];
    out->matrix[1][0] = (in2->matrix[1][0] * in->matrix[0][0]) + (in2->matrix[1][1] * in->matrix[1][0]) + (in2->matrix[1][2] * in->matrix[2][0]);
    out->matrix[1][1] = (in2->matrix[1][0] * in->matrix[0][1]) + (in2->matrix[1][1] * in->matrix[1][1]) + (in2->matrix[1][2] * in->matrix[2][1]);
    out->matrix[1][2] = (in2->matrix[1][0] * in->matrix[0][2]) + (in2->matrix[1][1] * in->matrix[1][2]) + (in2->matrix[1][2] * in->matrix[2][2]);
    out->matrix[1][3] =
        (in2->matrix[1][0] * in->matrix[0][3]) + (in2->matrix[1][1] * in->matrix[1][3]) + (in2->matrix[1][2] * in->matrix[2][3]) + in2->matrix[1][3];
    out->matrix[2][0] = (in2->matrix[2][0] * in->matrix[0][0]) + (in2->matrix[2][1] * in->matrix[1][0]) + (in2->matrix[2][2] * in->matrix[2][0]);
    out->matrix[2][1] = (in2->matrix[2][0] * in->matrix[0][1]) + (in2->matrix[2][1] * in->matrix[1][1]) + (in2->matrix[2][2] * in->matrix[2][1]);
    out->matrix[2][2] = (in2->matrix[2][0] * in->matrix[0][2]) + (in2->matrix[2][1] * in->matrix[1][2]) + (in2->matrix[2][2] * in->matrix[2][2]);
    out->matrix[2][3] =
        (in2->matrix[2][0] * in->matrix[0][3]) + (in2->matrix[2][1] * in->matrix[1][3]) + (in2->matrix[2][2] * in->matrix[2][3]) + in2->matrix[2][3];
}

// a float for the kernels' tests: often a signed zero, sometimes a subnormal or a large value, else a bone's range
float KernelFloat(qrand_t& rng)
{
    switch (Q_RandInt(&rng, 0, 9)) {
    case 0:
        return 0.0f;
    case 1:
        return -0.0f;
    case 2:
        return Q_RandFloat(&rng, -1.0f, 1.0f) * 1e-39f;
    case 3:
        return Q_RandFloat(&rng, -1.0f, 1.0f) * 1e30f;
    default:
        return Q_RandFloat(&rng, -600.0f, 600.0f);
    }
}

mdxaBone_t KernelBone(qrand_t& rng)
{
    mdxaBone_t b{};
    for (auto& row : b.matrix) {
        for (float& x : row) {
            x = KernelFloat(rng);
        }
    }
    return b;
}

bool SameBits(const mdxaBone_t& a, const mdxaBone_t& b)
{
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}

void TestTheBonesKernelsAreTheEnginesToTheBit()
{
    qrand_t rng;
    Q_RandSeed(&rng, 25);
    // the decompression: every edge of the 16-bit values, then values drawn at random
    int different = 0;
    const std::array<unsigned short, 6> edges{0, 1, 16383, 32766, 49149, 65535};
    for (int n = 0; n < 200000; n++) {
        mdxaCompQuatBone_t c{};
        std::array<unsigned short, 7> v{};
        for (std::size_t k = 0; k < v.size(); k++) {
            v[k] = n < 6 * 7 ? edges[(static_cast<std::size_t>(n) + k) % edges.size()] : static_cast<unsigned short>(Q_RandInt(&rng, 0, 65535));
        }
        std::memcpy(c.Comp, v.data(), sizeof(c.Comp));
        mdxaBone_t expected{};
        ReferenceDecompress(expected.matrix, c.Comp);
        different += SameBits(expected, ghoul2::DecompressBone(c.Comp)) ? 0 : 1;
    }
    CHECK(different == 0);
    // the product and the blend
    different = 0;
    for (int n = 0; n < 200000; n++) {
        const mdxaBone_t a = KernelBone(rng);
        const mdxaBone_t b = KernelBone(rng);
        mdxaBone_t expected{};
        ReferenceMultiply(&expected, &a, &b);
        different += SameBits(expected, ghoul2::MultiplyBones(a, b)) ? 0 : 1;
        // the engines' weights: one and one minus it, computed in double then stored in a float
        const float wa = Q_RandInt(&rng, 0, 3) == 0 ? static_cast<float>(Q_RandInt(&rng, 0, 1)) : Q_RandFloat(&rng, 0.0f, 1.0f);
        const float wb = 1.0 - wa;
        mdxaBone_t blended{};
        for (int j = 0; j < 12; j++) {
            (&blended.matrix[0][0])[j] = (wa * (&a.matrix[0][0])[j]) + (wb * (&b.matrix[0][0])[j]);
        }
        different += SameBits(blended, ghoul2::BlendBones(wa, a, wb, b)) ? 0 : 1;
    }
    CHECK(different == 0);
    // a product whose sums are negative zeros keeps their sign, as the engine's does
    mdxaBone_t a{};
    mdxaBone_t b{};
    a.matrix[0][0] = 1.0f;
    a.matrix[0][1] = 1.0f;
    a.matrix[0][2] = 1.0f;
    b.matrix[0][0] = -0.0f;
    b.matrix[1][0] = -0.0f;
    b.matrix[2][0] = -0.0f;
    mdxaBone_t expected{};
    ReferenceMultiply(&expected, &a, &b);
    const mdxaBone_t got = ghoul2::MultiplyBones(a, b);
    CHECK(std::signbit(expected.matrix[0][0]) && SameBits(expected, got));
}

// the engines' boneFlags_t bits the code before reads
constexpr unsigned REF_PREMULT = 0x0001;
constexpr unsigned REF_POSTMULT = 0x0002;
constexpr unsigned REF_REPLACE = 0x0004;
constexpr unsigned REF_ANGLES_TOTAL = REF_PREMULT | REF_POSTMULT | REF_REPLACE;
constexpr unsigned REF_OVERRIDE = 0x0008;
constexpr unsigned REF_LOOP = 0x0010;
constexpr unsigned REF_FREEZE = 0x0040 | REF_OVERRIDE;
constexpr unsigned REF_BLEND = 0x0080;
constexpr unsigned REF_ANIM_TOTAL = REF_OVERRIDE | REF_LOOP | REF_FREEZE | REF_BLEND;
constexpr unsigned REF_RAGDOLL = 0x2000;
constexpr unsigned REF_IK = 0x4000;

// the fields of the engines' boneInfo_t the evaluation reads
struct RefBone {
    int boneNumber = -1;
    unsigned flags = 0;
    int startFrame = 0;
    int endFrame = 0;
    int startTime = 0;
    int pauseTime = 0;
    float animSpeed = 0.0f;
    float blendFrame = 0.0f;
    int blendLerpFrame = 0;
    int blendTime = 0;
    int blendStart = 0;
    int boneBlendTime = 0;
    int boneBlendStart = 0;
    mdxaBone_t matrix{};
    mdxaBone_t newMatrix{};
};

// a skeleton and its animation for the evaluation's test
struct RefSkeleton {
    int numBones = 0;
    int numFrames = 0;
    std::vector<int> parents;
    std::vector<mdxaBone_t> basePose;
    std::vector<mdxaBone_t> basePoseInverse;
    std::vector<std::uint8_t> indices; // numFrames frames, as in the files
    std::vector<std::uint8_t> pool;
};

float RefVectorLength(const float* v)
{
    return (float)Q_sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
}

void RefUnCompressBone(float mat[3][4], int iBoneIndex, const RefSkeleton& k, int iFrame)
{
    const int iOffsetToIndex = (iFrame * k.numBones * 3) + (iBoneIndex * 3);
    const std::uint8_t* pIndex = &k.indices[static_cast<std::size_t>(iOffsetToIndex)];
    const int index = (pIndex[2] << 16) + (pIndex[1] << 8) + (pIndex[0]);
    ReferenceDecompress(mat, &k.pool[static_cast<std::size_t>(index) * 14]);
}

// the engines' G2_TimingModel, written again (its asserts left out)
void RefTimingModel(RefBone& bone, int currentTime, int& currentFrame, int& newFrame, float& lerp)
{
    float animSpeed = bone.animSpeed;
    float time;
    if (bone.pauseTime) {
        time = (bone.pauseTime - bone.startTime) / 50.0f;
    }
    else {
        time = (currentTime - bone.startTime) / 50.0f;
    }
    if (time < 0.0f) {
        time = 0.0f;
    }
    float newFrame_g = bone.startFrame + (time * animSpeed);
    int animSize = bone.endFrame - bone.startFrame;
    float endFrame = (float)bone.endFrame;
    if (animSize) {
        if (((animSpeed > 0.0f) && (newFrame_g > endFrame - 1)) || ((animSpeed < 0.0f) && (newFrame_g < endFrame + 1))) {
            if (bone.flags & REF_LOOP) {
                if (animSpeed < 0.0f) {
                    if ((newFrame_g < endFrame + 1) && (newFrame_g >= endFrame)) {
                        lerp = float(endFrame + 1) - newFrame_g;
                        currentFrame = endFrame;
                        newFrame = bone.startFrame;
                    }
                    else {
                        if (newFrame_g <= endFrame + 1) {
                            newFrame_g = endFrame + Q_fmod(newFrame_g - endFrame, animSize) - animSize;
                        }
                        lerp = (Q_ceil(newFrame_g) - newFrame_g);
                        currentFrame = Q_ceil(newFrame_g);
                        if (currentFrame <= endFrame + 1) {
                            newFrame = bone.startFrame;
                        }
                        else {
                            newFrame = currentFrame - 1;
                        }
                    }
                }
                else {
                    if ((newFrame_g > endFrame - 1) && (newFrame_g < endFrame)) {
                        lerp = (newFrame_g - (int)newFrame_g);
                        currentFrame = (int)newFrame_g;
                        newFrame = bone.startFrame;
                    }
                    else {
                        if (newFrame_g >= endFrame) {
                            newFrame_g = endFrame + Q_fmod(newFrame_g - endFrame, animSize) - animSize;
                        }
                        lerp = (newFrame_g - (int)newFrame_g);
                        currentFrame = (int)newFrame_g;
                        if (newFrame_g >= endFrame - 1) {
                            newFrame = bone.startFrame;
                        }
                        else {
                            newFrame = currentFrame + 1;
                        }
                    }
                }
            }
            else {
                if (((bone.flags & (REF_FREEZE)) == (REF_FREEZE))) {
                    if (animSpeed > 0.0f) {
                        currentFrame = bone.endFrame - 1;
                    }
                    else {
                        currentFrame = bone.endFrame + 1;
                    }
                    newFrame = currentFrame;
                    lerp = 0;
                }
                else {
                    bone.flags &= ~(REF_ANIM_TOTAL);
                }
            }
        }
        else {
            if (animSpeed > 0.0) {
                currentFrame = (int)newFrame_g;
                lerp = (newFrame_g - currentFrame);
                newFrame = currentFrame + 1;
                if (newFrame >= (int)endFrame) {
                    if (bone.flags & REF_LOOP) {
                        newFrame = bone.startFrame;
                    }
                    else {
                        newFrame = bone.endFrame - 1;
                    }
                }
            }
            else {
                lerp = (Q_ceil(newFrame_g) - newFrame_g);
                currentFrame = Q_ceil(newFrame_g);
                if (currentFrame > bone.startFrame) {
                    currentFrame = bone.startFrame;
                    newFrame = currentFrame;
                    lerp = 0.0f;
                }
                else {
                    newFrame = currentFrame - 1;
                    if (newFrame < endFrame + 1) {
                        if (bone.flags & REF_LOOP) {
                            newFrame = bone.startFrame;
                        }
                        else {
                            newFrame = bone.endFrame + 1;
                        }
                    }
                }
            }
        }
    }
    else {
        if (animSpeed < 0.0) {
            currentFrame = bone.endFrame + 1;
        }
        else {
            currentFrame = bone.endFrame - 1;
        }
        if (currentFrame < 0) {
            currentFrame = 0;
        }
        newFrame = currentFrame;
        lerp = 0;
    }
}

// the engines' G2_TransformBone, written again (its asserts and debug prints left out), on the test's skeleton; the
// root's replaced angles, which read the matrix before the array there, are not drawn
void RefTransformBone(int child, ghoul2::BoneFrames& TB, std::vector<RefBone>& boneList, const RefSkeleton& k, int incomingTime, const mdxaBone_t& rootMatrix,
                      std::vector<mdxaBone_t>& finalBones, bool hackadelicOnClient)
{
    mdxaBone_t tbone[6]{};
    int j = 0;
    int boneListIndex = -1;
    for (std::size_t i = 0; i < boneList.size(); i++) {
        if (boneList[i].boneNumber == child) {
            boneListIndex = static_cast<int>(i);
            break;
        }
    }
    unsigned angleOverride = 0;
    if (boneListIndex != -1) {
        RefBone& b = boneList[static_cast<std::size_t>(boneListIndex)];
        if (b.flags & REF_ANGLES_TOTAL) {
            angleOverride = b.flags & REF_ANGLES_TOTAL;
        }
        if (b.flags & REF_BLEND) {
            float blendTime = incomingTime - b.blendStart;
            if (blendTime >= 0.0f && blendTime < b.blendTime) {
                TB.blendFrame = b.blendFrame;
                TB.blendOldFrame = b.blendLerpFrame;
                TB.blendLerp = (blendTime / b.blendTime);
                TB.blendMode = true;
            }
            else {
                TB.blendMode = false;
            }
        }
        else if (b.flags & (REF_LOOP | REF_OVERRIDE)) {
            TB.blendMode = false;
        }
        if (b.flags & (REF_LOOP | REF_OVERRIDE)) {
            RefTimingModel(b, incomingTime, TB.currentFrame, TB.newFrame, TB.backlerp);
        }
    }
    if (!(TB.newFrame >= 0 && TB.newFrame < k.numFrames)) {
        TB.newFrame = 0;
    }
    if (!(TB.currentFrame >= 0 && TB.currentFrame < k.numFrames)) {
        TB.currentFrame = 0;
    }
    // the frames the files hold: none past their last, which the engines' rule (below numFrames + 1) read
    if (TB.blendFrame < 0.0 || TB.blendFrame >= k.numFrames) {
        TB.blendFrame = 0.0;
    }
    if (!(TB.blendOldFrame >= 0 && TB.blendOldFrame < k.numFrames)) {
        TB.blendOldFrame = 0;
    }
    if (TB.blendMode) { // the frame left weighed the wrong way round, which the library puts right (a blend's frames compared, not its matrices)
        float backlerp = TB.blendFrame - (int)TB.blendFrame;
        float frontlerp = 1.0 - backlerp;
        RefUnCompressBone(tbone[3].matrix, child, k, (int)TB.blendFrame);
        RefUnCompressBone(tbone[4].matrix, child, k, TB.blendOldFrame);
        for (j = 0; j < 12; j++) {
            (&tbone[5].matrix[0][0])[j] = (backlerp * (&tbone[3].matrix[0][0])[j]) + (frontlerp * (&tbone[4].matrix[0][0])[j]);
        }
    }
    if (!TB.backlerp) {
        RefUnCompressBone(tbone[2].matrix, child, k, TB.currentFrame);
        if (TB.blendMode) {
            float blendFrontlerp = 1.0 - TB.blendLerp;
            for (j = 0; j < 12; j++) {
                (&tbone[2].matrix[0][0])[j] = (TB.blendLerp * (&tbone[2].matrix[0][0])[j]) + (blendFrontlerp * (&tbone[5].matrix[0][0])[j]);
            }
        }
        if (!child) {
            ReferenceMultiply(&finalBones[0], &rootMatrix, &tbone[2]);
        }
    }
    else {
        float frontlerp = 1.0 - TB.backlerp;
        RefUnCompressBone(tbone[0].matrix, child, k, TB.newFrame);
        RefUnCompressBone(tbone[1].matrix, child, k, TB.currentFrame);
        for (j = 0; j < 12; j++) {
            (&tbone[2].matrix[0][0])[j] = (TB.backlerp * (&tbone[0].matrix[0][0])[j]) + (frontlerp * (&tbone[1].matrix[0][0])[j]);
        }
        if (TB.blendMode) {
            float blendFrontlerp = 1.0 - TB.blendLerp;
            for (j = 0; j < 12; j++) {
                (&tbone[2].matrix[0][0])[j] = (TB.blendLerp * (&tbone[2].matrix[0][0])[j]) + (blendFrontlerp * (&tbone[5].matrix[0][0])[j]);
            }
        }
        if (!child) {
            ReferenceMultiply(&finalBones[0], &rootMatrix, &tbone[2]);
        }
    }
    const int parent = k.parents[static_cast<std::size_t>(child)];
    const mdxaBone_t* const basePose = &k.basePose[static_cast<std::size_t>(child)];
    const mdxaBone_t* const basePoseInv = &k.basePoseInverse[static_cast<std::size_t>(child)];
    mdxaBone_t& bone = finalBones[static_cast<std::size_t>(child)];
    if (angleOverride & REF_REPLACE) {
        RefBone& boneOverride = boneList[static_cast<std::size_t>(boneListIndex)];
        const bool isRag = (angleOverride & REF_RAGDOLL) || (angleOverride & REF_IK);
        CHECK(!isRag); // the mask holds neither bit
        mdxaBone_t temp, firstPass;
        ReferenceMultiply(&firstPass, &finalBones[static_cast<std::size_t>(parent)], &tbone[2]);
        const mdxaBone_t& angles = hackadelicOnClient ? boneOverride.newMatrix : boneOverride.matrix;
        if (boneOverride.boneBlendTime && (((boneOverride.boneBlendTime + boneOverride.boneBlendStart) < incomingTime))) {
            float blendTime = incomingTime - boneOverride.boneBlendStart;
            float blendLerp = (blendTime / boneOverride.boneBlendTime);
            if (blendLerp <= 1) {
                ReferenceMultiply(&temp, &firstPass, basePose);
                float matrixScale = RefVectorLength(&temp.matrix[0][0]);
                mdxaBone_t newMatrixTemp;
                for (int i = 0; i < 3; i++) {
                    for (int x = 0; x < 3; x++) {
                        newMatrixTemp.matrix[i][x] = angles.matrix[i][x] * matrixScale;
                    }
                }
                newMatrixTemp.matrix[0][3] = temp.matrix[0][3];
                newMatrixTemp.matrix[1][3] = temp.matrix[1][3];
                newMatrixTemp.matrix[2][3] = temp.matrix[2][3];
                ReferenceMultiply(&temp, &newMatrixTemp, basePoseInv);
                float blendFrontlerp = 1.0 - blendLerp;
                for (j = 0; j < 12; j++) {
                    (&bone.matrix[0][0])[j] = (blendLerp * (&temp.matrix[0][0])[j]) + (blendFrontlerp * (&firstPass.matrix[0][0])[j]);
                }
            }
            else {
                bone = firstPass;
            }
        }
        else {
            ReferenceMultiply(&temp, &firstPass, basePose);
            float matrixScale = RefVectorLength(&temp.matrix[0][0]);
            mdxaBone_t newMatrixTemp;
            for (int i = 0; i < 3; i++) {
                for (int x = 0; x < 3; x++) {
                    newMatrixTemp.matrix[i][x] = angles.matrix[i][x] * matrixScale;
                }
            }
            newMatrixTemp.matrix[0][3] = temp.matrix[0][3];
            newMatrixTemp.matrix[1][3] = temp.matrix[1][3];
            newMatrixTemp.matrix[2][3] = temp.matrix[2][3];
            ReferenceMultiply(&bone, &newMatrixTemp, basePoseInv);
        }
    }
    else if (angleOverride & REF_PREMULT) {
        const RefBone& b = boneList[static_cast<std::size_t>(boneListIndex)];
        const mdxaBone_t& angles = hackadelicOnClient ? b.newMatrix : b.matrix;
        if (!child) {
            ReferenceMultiply(&bone, &rootMatrix, &angles);
        }
        else {
            ReferenceMultiply(&bone, &finalBones[static_cast<std::size_t>(parent)], &angles);
        }
    }
    else if (child) {
        ReferenceMultiply(&bone, &finalBones[static_cast<std::size_t>(parent)], &tbone[2]);
    }
    if (angleOverride & REF_POSTMULT) {
        const RefBone& b = boneList[static_cast<std::size_t>(boneListIndex)];
        const mdxaBone_t tempMatrix = bone;
        ReferenceMultiply(&bone, &tempMatrix, hackadelicOnClient ? &b.newMatrix : &b.matrix);
    }
}

RefSkeleton RandomSkeleton(qrand_t& rng)
{
    RefSkeleton k;
    k.numBones = Q_RandInt(&rng, 1, 16);
    k.numFrames = Q_RandInt(&rng, 1, 24);
    for (int b = 0; b < k.numBones; b++) {
        k.parents.push_back(b == 0 ? -1 : Q_RandInt(&rng, 0, b - 1));
        k.basePose.push_back(KernelBone(rng));
        k.basePoseInverse.push_back(KernelBone(rng));
    }
    const int poolSize = Q_RandInt(&rng, 1, 64);
    for (int i = 0; i < poolSize * 14; i++) {
        k.pool.push_back(static_cast<std::uint8_t>(Q_RandInt(&rng, 0, 255)));
    }
    for (int i = 0; i < k.numFrames * k.numBones; i++) {
        const int index = Q_RandInt(&rng, 0, poolSize - 1);
        k.indices.push_back(static_cast<std::uint8_t>(index & 0xff));
        k.indices.push_back(static_cast<std::uint8_t>((index >> 8) & 0xff));
        k.indices.push_back(static_cast<std::uint8_t>((index >> 16) & 0xff));
    }
    return k;
}

RefBone RandomOverride(qrand_t& rng, const RefSkeleton& k, int bone, int time)
{
    static constexpr std::array<unsigned, 8> anim{
        0, REF_OVERRIDE, REF_LOOP, REF_OVERRIDE | REF_LOOP, REF_FREEZE, REF_BLEND | REF_OVERRIDE, REF_BLEND | REF_LOOP, REF_BLEND};
    static constexpr std::array<unsigned, 6> angles{0, REF_PREMULT, REF_POSTMULT, REF_REPLACE, REF_REPLACE | REF_POSTMULT, REF_PREMULT | REF_POSTMULT};
    RefBone b;
    b.boneNumber = bone;
    b.flags = anim[static_cast<std::size_t>(Q_RandInt(&rng, 0, 7))] | angles[static_cast<std::size_t>(Q_RandInt(&rng, 0, 5))];
    if (bone == 0) {
        b.flags &= ~REF_REPLACE; // the code before read the matrix before its array there
    }
    if (Q_RandInt(&rng, 0, 4) == 0) {
        b.flags |= Q_RandInt(&rng, 0, 1) ? REF_RAGDOLL : REF_IK;
    }
    b.startFrame = Q_RandInt(&rng, 0, k.numFrames - 1);
    b.endFrame = Q_RandInt(&rng, 0, 3) == 0 ? b.startFrame : Q_RandInt(&rng, 0, k.numFrames - 1);
    ghoul2::BoundFrames(b.startFrame, b.endFrame); // within FRAMES_LIMIT, TimeAnimation's precondition
    b.startTime = time - Q_RandInt(&rng, -200, 3000);
    b.pauseTime = Q_RandInt(&rng, 0, 4) == 0 ? time - Q_RandInt(&rng, -100, 2000) : 0;
    b.animSpeed = Q_RandInt(&rng, 0, 5) == 0 ? 0.0f : Q_RandFloat(&rng, -2.0f, 2.0f);
    b.blendFrame = Q_RandInt(&rng, 0, 9) == 0 ? Q_RandFloat(&rng, -2.0f, k.numFrames + 2.0f) : Q_RandFloat(&rng, 0.0f, static_cast<float>(k.numFrames));
    b.blendLerpFrame = Q_RandInt(&rng, -2, k.numFrames + 1);
    b.blendTime = Q_RandInt(&rng, 0, 600);
    b.blendStart = time - Q_RandInt(&rng, -100, 700);
    b.boneBlendTime = Q_RandInt(&rng, 0, 2) == 0 ? 0 : Q_RandInt(&rng, 1, 400);
    b.boneBlendStart = time - Q_RandInt(&rng, -100, 900);
    b.matrix = KernelBone(rng);
    b.newMatrix = KernelBone(rng);
    return b;
}

ghoul2::BoneOverride ViewOf(const RefBone& b, bool hackadelicOnClient)
{
    ghoul2::BoneOverride v;
    v.flags = static_cast<ghoul2::OverrideFlags>(b.flags & (REF_ANGLES_TOTAL | REF_ANIM_TOTAL));
    v.startFrame = b.startFrame;
    v.endFrame = b.endFrame;
    v.startTime = b.startTime;
    v.pauseTime = b.pauseTime;
    if (b.pauseTime != 0) {
        v.flags = v.flags | ghoul2::OverrideFlags::AnimPaused;
    }
    v.animSpeed = b.animSpeed;
    v.blendFrame = b.blendFrame;
    v.blendLerpFrame = b.blendLerpFrame;
    v.blendTime = b.blendTime;
    v.blendStart = b.blendStart;
    v.angles = hackadelicOnClient ? &b.newMatrix : &b.matrix;
    v.anglesBlendTime = b.boneBlendTime;
    v.anglesBlendStart = b.boneBlendStart;
    return v;
}

bool SameFrames(const ghoul2::BoneFrames& a, const ghoul2::BoneFrames& b)
{
    return a.newFrame == b.newFrame && a.currentFrame == b.currentFrame &&
           std::bit_cast<std::uint32_t>(a.backlerp) == std::bit_cast<std::uint32_t>(b.backlerp) &&
           std::bit_cast<std::uint32_t>(a.blendFrame) == std::bit_cast<std::uint32_t>(b.blendFrame) && a.blendOldFrame == b.blendOldFrame &&
           a.blendMode == b.blendMode && std::bit_cast<std::uint32_t>(a.blendLerp) == std::bit_cast<std::uint32_t>(b.blendLerp);
}

// the evaluation against the engines' code before outside blends and on whole frames: during a blend, the bones' joints
// are blended in the space of the bone whose override blends (TestTheBlendFollowsTheJoints), and between two frames their
// quaternions are mixed (TestTheFramesMixAsQuaternions), where the code before mixed their matrices linearly
void TestTheEvaluationIsTheEnginesToTheBit()
{
    qrand_t rng;
    Q_RandSeed(&rng, 26);
    int bones = 0;
    int blended = 0;
    int mixed = 0;
    int different = 0;
    for (int n = 0; n < 4000; n++) {
        const RefSkeleton k = RandomSkeleton(rng);
        const int time = Q_RandInt(&rng, 1000, 100000);
        std::vector<RefBone> list;
        for (int b = 0; b < k.numBones; b++) {
            if (Q_RandInt(&rng, 0, 9) < 6) {
                list.push_back(RandomOverride(rng, k, b, time));
            }
            if (Q_RandInt(&rng, 0, 9) == 0) {
                list.push_back(RefBone{}); // a free entry
            }
        }
        if (!list.empty() && Q_RandInt(&rng, 0, 4) == 0) {
            list.push_back(list[static_cast<std::size_t>(Q_RandInt(&rng, 0, static_cast<int>(list.size()) - 1))]); // a bone twice: the first counts
        }
        const bool hackadelicOnClient = Q_RandInt(&rng, 0, 1) == 1;
        const mdxaBone_t root = KernelBone(rng);
        std::vector<RefBone> refList = list;
        std::vector<RefBone> libList = list;
        const ghoul2::Animation animation{.indices = k.indices, .pool = k.pool, .numBones = k.numBones, .numFrames = k.numFrames};
        ghoul2::OverrideIndex index;
        index.Build(libList.size(), [&](std::size_t i) { return libList[i].boneNumber; });
        std::vector<ghoul2::BlendPoses> blends(static_cast<std::size_t>(k.numBones));
        std::vector<mdxaBone_t> libShown(static_cast<std::size_t>(k.numBones)); // the bones' matrices at the last instant, as the cache keeps them
        // three instants a few ticks apart
        for (int instant = 0, now = time; instant < 3; instant++, now += 10 * Q_RandInt(&rng, 0, 12)) {
            std::vector<mdxaBone_t> refFinal(static_cast<std::size_t>(k.numBones));
            std::vector<mdxaBone_t> libFinal(static_cast<std::size_t>(k.numBones));
            std::vector<ghoul2::BoneFrames> refFrames(static_cast<std::size_t>(k.numBones));
            std::vector<ghoul2::BoneFrames> libFrames(static_cast<std::size_t>(k.numBones));
            std::vector<char> inBlend(static_cast<std::size_t>(k.numBones)); // the bone or a bone above it blends
            std::vector<char> inMix(static_cast<std::size_t>(k.numBones));   // the bone or a bone above it lies between two frames
            for (int b = 0; b < k.numBones; b++) {
                const auto ub = static_cast<std::size_t>(b);
                const int parent = k.parents[ub];
                // a bone starts from its parent's frames (CBoneCache::EvalLow), the root from none
                if (parent >= 0) {
                    refFrames[ub] = refFrames[static_cast<std::size_t>(parent)];
                    libFrames[ub] = libFrames[static_cast<std::size_t>(parent)];
                }
                RefTransformBone(b, refFrames[ub], refList, k, now, root, refFinal, hackadelicOnClient);
                const std::optional<int> place = index.Find(b);
                ghoul2::BoneOverride view;
                ghoul2::BoneInputs in{
                    .bone = b, .time = now, .root = &root, .basePose = &k.basePose[ub], .basePoseInverse = &k.basePoseInverse[ub], .blend = &blends[ub]};
                if (place) {
                    view = ViewOf(libList[static_cast<std::size_t>(*place)], hackadelicOnClient);
                    in.override = &view;
                }
                in.parent = parent >= 0 ? &libFinal[static_cast<std::size_t>(parent)] : nullptr;
                in.parentBlend = parent >= 0 ? &blends[static_cast<std::size_t>(parent)] : nullptr;
                in.previous = &libShown[ub];
                const ghoul2::BoneResult result = ghoul2::EvaluateBone(in, animation, libFrames[ub]);
                libFinal[ub] = result.matrix;
                libShown[ub] = result.matrix;
                if (result.animationEnded) {
                    libList[static_cast<std::size_t>(*place)].flags &= ~REF_ANIM_TOTAL;
                }
                bones++;
                inBlend[ub] = static_cast<char>(libFrames[ub].blendMode || (parent >= 0 && inBlend[static_cast<std::size_t>(parent)] != 0));
                inMix[ub] = static_cast<char>(libFrames[ub].backlerp != 0.0f || (parent >= 0 && inMix[static_cast<std::size_t>(parent)] != 0));
                blended += inBlend[ub] != 0 ? 1 : 0;
                mixed += inBlend[ub] == 0 && inMix[ub] != 0 ? 1 : 0;
                const bool same = (inBlend[ub] != 0 || inMix[ub] != 0 || SameBits(refFinal[ub], libFinal[ub])) && SameFrames(refFrames[ub], libFrames[ub]);
                different += same ? 0 : 1;
            }
        }
        for (std::size_t i = 0; i < list.size(); i++) {
            different += refList[i].flags == libList[i].flags ? 0 : 1;
        }
    }
    fmt::println("the evaluation against the code before: {} bones ({} in a blend, {} between two frames: their frames only), {} different", bones, blended,
                 mixed, different);
    CHECK(bones > 10000 && blended > 1000 && mixed > 1000 && bones - blended - mixed > 5000 && different == 0);
}

// a rotation of d degrees about z, its rows scaled, at a translation
mdxaBone_t TurnedAboutZ(float degrees, float scale, float tx)
{
    const float c = Q_cospif(degrees / 180.0f);
    const float sn = Q_sinpif(degrees / 180.0f);
    return {{{c * scale, -sn * scale, 0.0f, tx}, {sn * scale, c * scale, 0.0f, 0.0f}, {0.0f, 0.0f, scale, 0.0f}}};
}

// the angle about z of a matrix whose rows turn about z, in degrees
float AngleAboutZ(const mdxaBone_t& m)
{
    return static_cast<float>(Q_atan2(static_cast<double>(m.matrix[1][0]), static_cast<double>(m.matrix[0][0])) * 180.0 / Q_PI);
}

bool Near(const mdxaBone_t& a, const mdxaBone_t& b, float tolerance)
{
    for (std::size_t r = 0; r < 3; r++) {
        for (std::size_t c = 0; c < 4; c++) {
            if (std::fabs(a.matrix[r][c] - b.matrix[r][c]) > tolerance) {
                return false;
            }
        }
    }
    return true;
}

void TestTheBlendFollowsTheJoints()
{
    // its ends: the joint before, the new one, the rows' scale and the translation with them
    ghoul2::BlendPoses poses;
    const mdxaBone_t before = TurnedAboutZ(30.0f, 2.0f, 4.0f);
    const mdxaBone_t now = TurnedAboutZ(100.0f, 2.0f, 8.0f);
    CHECK(Near(ghoul2::BlendJoints(0.0f, now, before, poses.turn, true), before, 1e-5f));
    CHECK(Near(ghoul2::BlendJoints(1.0f, now, before, poses.turn, true), now, 1e-5f));
    const mdxaBone_t half = ghoul2::BlendJoints(0.5f, now, before, poses.turn, true);
    CHECK(std::fabs(AngleAboutZ(half) - 65.0f) < 1e-3f && std::fabs(half.matrix[0][3] - 6.0f) < 1e-5f);

    // joints 170 degrees apart: the linear blend of their matrices nearly cancels their rows half way, the joints' keep their length
    const mdxaBone_t far = TurnedAboutZ(170.0f, 1.0f, 0.0f);
    const mdxaBone_t rest = TurnedAboutZ(0.0f, 1.0f, 0.0f);
    const mdxaBone_t linear = ghoul2::BlendBones(0.5f, far, 0.5f, rest);
    const mdxaBone_t joints = ghoul2::BlendJoints(0.5f, far, rest, poses.turn, true);
    const auto rowLength = [](const mdxaBone_t& m) { return std::sqrt((m.matrix[0][0] * m.matrix[0][0]) + (m.matrix[0][1] * m.matrix[0][1])); };
    CHECK(rowLength(linear) < 0.1f && std::fabs(rowLength(joints) - 1.0f) < 1e-5f && std::fabs(AngleAboutZ(joints) - 85.0f) < 1e-3f);

    // the way round kept during a blend: the new joint going from 175 to 185 degrees from the one before, the blend goes
    // on the same way (47 degrees at 0.3), where the shorter way would jump to the other side (-46)
    const mdxaBone_t early = ghoul2::BlendJoints(0.2f, TurnedAboutZ(175.0f, 1.0f, 0.0f), rest, poses.turn, true);
    const mdxaBone_t later = ghoul2::BlendJoints(0.3f, TurnedAboutZ(185.0f, 1.0f, 0.0f), rest, poses.turn, false);
    CHECK(AngleAboutZ(early) > 0.0f && AngleAboutZ(later) > 40.0f);
    ghoul2::BlendPoses fresh;
    CHECK(AngleAboutZ(ghoul2::BlendJoints(0.3f, TurnedAboutZ(185.0f, 1.0f, 0.0f), rest, fresh.turn, true)) < -40.0f);
    // a new blend chooses again
    CHECK(AngleAboutZ(ghoul2::BlendJoints(0.3f, TurnedAboutZ(185.0f, 1.0f, 0.0f), rest, poses.turn, true)) < -40.0f);

    // a joint without a rotation (its rows of length 0, or not a number): the matrices mixed linearly
    const mdxaBone_t zero{};
    const mdxaBone_t undefined{{{std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 2.0f}, {0.0f, 0.0f, 1.0f, 3.0f}}};
    CHECK(SameBits(ghoul2::BlendJoints(0.25f, zero, rest, poses.turn, true), ghoul2::BlendBones(0.25f, zero, 0.75f, rest)));
    CHECK(SameBits(ghoul2::BlendJoints(0.25f, rest, undefined, poses.turn, false), ghoul2::BlendBones(0.25f, rest, 0.75f, undefined)));
}

// a bone's compressed matrix (mdxaCompQuatBone_t) turned d degrees about z at a translation
void PushTurnAboutZ(std::vector<std::uint8_t>& pool, float degrees, float tx, float ty = 0.0f)
{
    const float half = degrees / 360.0f;
    const std::array<float, 4> q{Q_cospif(half), 0.0f, 0.0f, Q_sinpif(half)};
    std::array<std::uint16_t, 7> in{};
    for (std::size_t i = 0; i < 4; i++) {
        in[i] = static_cast<std::uint16_t>(Q_lrintf((q[i] + 2.0f) * 16383.0f));
    }
    in[4] = static_cast<std::uint16_t>(Q_lrintf((tx + 512.0f) * 64.0f));
    in[5] = static_cast<std::uint16_t>(Q_lrintf((ty + 512.0f) * 64.0f));
    in[6] = static_cast<std::uint16_t>(512 * 64);
    std::array<std::uint8_t, 14> bytes{};
    std::memcpy(bytes.data(), in.data(), bytes.size());
    pool.insert(pool.end(), bytes.begin(), bytes.end());
}

void TestTheFramesMixAsQuaternions()
{
    // one bone, its frames at 0, 170 and 350 degrees about z, 4, 8 and 0 units along x; a fourth whose quaternion is 0
    std::vector<std::uint8_t> pool;
    PushTurnAboutZ(pool, 0.0f, 4.0f);
    PushTurnAboutZ(pool, 170.0f, 8.0f);
    PushTurnAboutZ(pool, 350.0f, 0.0f);
    const std::array<std::uint16_t, 7> zero{32766, 32766, 32766, 32766, 512 * 64, 512 * 64, 512 * 64};
    pool.insert(pool.end(), reinterpret_cast<const std::uint8_t*>(zero.data()), reinterpret_cast<const std::uint8_t*>(zero.data()) + 14);
    const std::vector<std::uint8_t> indices{0, 0, 0, 1, 0, 0, 2, 0, 0, 3, 0, 0};
    const ghoul2::Animation animation{.indices = indices, .pool = pool, .numBones = 1, .numFrames = 4};
    const mdxaBone_t origin = TurnedAboutZ(0.0f, 1.0f, 0.0f); // the rest pose at the model's origin

    // its ends: each frame's own matrix
    CHECK(SameBits(ghoul2::AnimationBetween(animation, 1, 0.0f, 0, 0, origin), ghoul2::AnimationBone(animation, 0, 0)));
    CHECK(SameBits(ghoul2::AnimationBetween(animation, 1, 1.0f, 0, 0, origin), ghoul2::AnimationBone(animation, 1, 0)));

    // 170 degrees apart: the linear mix nearly cancels the rows half way, the quaternions' keeps their length; the
    // translation in a straight line, the code before's
    const auto rowLength = [](const mdxaBone_t& m) { return std::sqrt((m.matrix[0][0] * m.matrix[0][0]) + (m.matrix[0][1] * m.matrix[0][1])); };
    const mdxaBone_t linear = ghoul2::BlendBones(0.5f, ghoul2::AnimationBone(animation, 1, 0), 0.5f, ghoul2::AnimationBone(animation, 0, 0));
    const mdxaBone_t half = ghoul2::AnimationBetween(animation, 1, 0.5f, 0, 0, origin);
    CHECK(rowLength(linear) < 0.1f && std::fabs(rowLength(half) - 1.0f) < 1e-3f && std::fabs(AngleAboutZ(half) - 85.0f) < 0.02f);
    CHECK(std::bit_cast<std::uint32_t>(half.matrix[0][3]) == std::bit_cast<std::uint32_t>(linear.matrix[0][3]) && half.matrix[0][3] == 6.0f);

    // a quarter of the way: the normalized mix of the quaternions, 2 atan2(w sin(theta / 2), 1 - w + w cos(theta / 2))
    const double quarter = 2.0 * Q_atan2(0.25 * Q_sin(85.0 * Q_PI / 180.0), 0.75 + (0.25 * Q_cos(85.0 * Q_PI / 180.0))) * 180.0 / Q_PI;
    CHECK(std::fabs(AngleAboutZ(ghoul2::AnimationBetween(animation, 1, 0.25f, 0, 0, origin)) - quarter) < 0.02);

    // the shorter way round: from 0 to 350 degrees through -5, not through 175
    CHECK(std::fabs(AngleAboutZ(ghoul2::AnimationBetween(animation, 2, 0.5f, 0, 0, origin)) + 5.0f) < 0.02f);

    // the turn about the bone's joint: a bone whose joint lies 10 units along x from the model's origin turned 170 degrees
    // about it between two frames keeps its joint where it is half way (the translation mixed in a straight line would
    // swing it 9.1 units off), its far end on the arc about it
    {
        std::vector<std::uint8_t> turns;
        PushTurnAboutZ(turns, 0.0f, 0.0f);
        const float c = Q_cospif(170.0f / 180.0f);
        const float sn = Q_sinpif(170.0f / 180.0f);
        PushTurnAboutZ(turns, 170.0f, 10.0f - (10.0f * c), -10.0f * sn); // the joint at 10 0 0 in both frames
        const std::vector<std::uint8_t> frames{0, 0, 0, 1, 0, 0};
        const ghoul2::Animation about{.indices = frames, .pool = turns, .numBones = 1, .numFrames = 2};
        const mdxaBone_t joint = TurnedAboutZ(0.0f, 1.0f, 10.0f);
        const mdxaBone_t mid = ghoul2::AnimationBetween(about, 1, 0.5f, 0, 0, joint);
        const auto place = [&mid](float x) {
            return std::array<float, 2>{(mid.matrix[0][0] * x) + mid.matrix[0][3], (mid.matrix[1][0] * x) + mid.matrix[1][3]};
        };
        const std::array<float, 2> at = place(10.0f);
        const std::array<float, 2> end = place(20.0f); // 10 units beyond the joint, half way round: at 85 degrees
        const float ex = 10.0f + (10.0f * Q_cospif(85.0f / 180.0f));
        const float ey = 10.0f * Q_sinpif(85.0f / 180.0f);
        CHECK(std::fabs(at[0] - 10.0f) < 0.05f && std::fabs(at[1]) < 0.05f && std::fabs(end[0] - ex) < 0.05f && std::fabs(end[1] - ey) < 0.05f);
    }

    // quaternions of length 0: the matrices mixed linearly
    CHECK(SameBits(ghoul2::AnimationBetween(animation, 3, 0.25f, 3, 0, origin),
                   ghoul2::BlendBones(0.25f, ghoul2::AnimationBone(animation, 3, 0), 0.75f, ghoul2::AnimationBone(animation, 3, 0))));
    fmt::println("the frames' mix: the ends, 170 degrees apart, a quarter, the shorter way, the turn about the joint, quaternions of length 0");
}

void TestABlendInterruptedStartsFromTheShownPose()
{
    // a chain of three bones; animation A (frames 0 to 3) at rest, B (4 to 7) turning bone 1 by 160 degrees and bone 2 by
    // -150, C (8 to 11, and the frame after) bone 1 by 40; every bone 8 units from its parent
    constexpr int numBones = 3;
    constexpr int numFrames = 12;
    std::vector<std::uint8_t> pool;
    PushTurnAboutZ(pool, 0.0f, 8.0f);    // 0: rest
    PushTurnAboutZ(pool, 160.0f, 8.0f);  // 1
    PushTurnAboutZ(pool, -150.0f, 8.0f); // 2
    PushTurnAboutZ(pool, 40.0f, 8.0f);   // 3
    std::vector<std::uint8_t> indices;
    for (int frame = 0; frame <= numFrames; frame++) {
        for (int bone = 0; bone < numBones; bone++) {
            int entry = 0;
            if (frame >= 4 && frame < 8) {
                entry = bone == 1 ? 1 : (bone == 2 ? 2 : 0);
            }
            else if (frame >= 8) {
                entry = bone == 1 ? 3 : 0;
            }
            indices.push_back(static_cast<std::uint8_t>(entry));
            indices.push_back(0);
            indices.push_back(0);
        }
    }
    const ghoul2::Animation animation{.indices = indices, .pool = pool, .numBones = numBones, .numFrames = numFrames};
    const mdxaBone_t identity{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    std::vector<ghoul2::BlendPoses> blends(numBones);
    std::vector<mdxaBone_t> shown(numBones);
    // the chain at a time, its root's override the one given, the cache's matrices and poses kept as the engine keeps them
    const auto evaluate = [&](int time, const ghoul2::BoneOverride& rootOverride) {
        std::vector<ghoul2::BoneFrames> frames(numBones);
        std::vector<mdxaBone_t> final(numBones);
        for (int b = 0; b < numBones; b++) {
            const auto ub = static_cast<std::size_t>(b);
            if (b > 0) {
                frames[ub] = frames[ub - 1];
            }
            ghoul2::BoneInputs in{.bone = b,
                                  .time = time,
                                  .root = &identity,
                                  .basePose = &identity,
                                  .basePoseInverse = &identity,
                                  .parent = b > 0 ? &final[ub - 1] : nullptr,
                                  .override = b == 0 ? &rootOverride : nullptr,
                                  .blend = &blends[ub],
                                  .parentBlend = b > 0 ? &blends[ub - 1] : nullptr,
                                  .previous = &shown[ub]};
            final[ub] = ghoul2::EvaluateBone(in, animation, frames[ub]).matrix;
            shown[ub] = final[ub];
        }
        return final;
    };
    const auto farthest = [](const std::vector<mdxaBone_t>& a, const std::vector<mdxaBone_t>& b) {
        float d = 0.0f;
        for (std::size_t i = 0; i < a.size(); i++) {
            for (std::size_t r = 0; r < 3; r++) {
                for (std::size_t c = 0; c < 4; c++) {
                    d = std::max(d, std::fabs(a[i].matrix[r][c] - b[i].matrix[r][c]));
                }
            }
        }
        return d;
    };

    // B started at 1000 from A's frame 2 over 100 ms, the chain shown half way at 1050
    ghoul2::BoneOverride toB;
    toB.flags = ghoul2::OverrideFlags::AnimOverrideFreeze | ghoul2::OverrideFlags::AnimBlend;
    toB.startFrame = 4;
    toB.endFrame = 8;
    toB.startTime = 1000;
    toB.animSpeed = 1.0f;
    toB.blendFrame = 2.0f;
    toB.blendLerpFrame = 3;
    toB.blendTime = 100;
    toB.blendStart = 1000;
    static_cast<void>(evaluate(1000, toB));
    const std::vector<mdxaBone_t> half = evaluate(1050, toB);
    // C started at 1050 during B's blend, from B's frame then as the engine sets it: the chain starts where it was shown
    ghoul2::BoneOverride toC = toB;
    toC.startFrame = 8;
    toC.endFrame = 12;
    toC.startTime = 1050;
    toC.blendFrame = 5.0f;
    toC.blendLerpFrame = 6;
    toC.blendStart = 1050;
    const std::vector<mdxaBone_t> start = evaluate(1050, toC);
    // the engine's blend started from B's frame 5: bone 1 turned 160 degrees where half way it was near 80
    ghoul2::BoneOverride onB = toB;
    onB.flags = ghoul2::OverrideFlags::AnimOverrideFreeze;
    onB.startTime = 1050;
    onB.startFrame = 5;
    std::vector<ghoul2::BlendPoses> unused(numBones);
    std::swap(unused, blends);
    const std::vector<mdxaBone_t> frameOfB = evaluate(1050, onB);
    std::swap(unused, blends);
    fmt::println("a blend interrupted: {:.6f} from the pose shown, {:.3f} from the interrupted animation's frame", farthest(start, half),
                 farthest(frameOfB, half));
    CHECK(farthest(start, half) < 1e-4f && farthest(frameOfB, half) > 1.0f);
    // and then on to C
    const std::vector<mdxaBone_t> later = evaluate(1060, toC);
    CHECK(farthest(later, start) < 3.0f);
}

void TestABlendStartsFromThePoseLeft()
{
    // one bone, its frames turned 0, 40, 80 and 120 degrees about z
    std::vector<std::uint8_t> pool;
    for (int frame = 0; frame < 4; frame++) {
        PushTurnAboutZ(pool, 40.0f * static_cast<float>(frame), 8.0f);
    }
    const std::vector<std::uint8_t> indices{0, 0, 0, 1, 0, 0, 2, 0, 0, 3, 0, 0};
    const ghoul2::Animation animation{.indices = indices, .pool = pool, .numBones = 1, .numFrames = 4};
    const mdxaBone_t identity{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    const auto evaluate = [&](int time, const ghoul2::BoneOverride& o) {
        ghoul2::BlendPoses blend;
        mdxaBone_t shown{};
        ghoul2::BoneFrames frames;
        const ghoul2::BoneInputs in{.bone = 0,
                                    .time = time,
                                    .root = &identity,
                                    .basePose = &identity,
                                    .basePoseInverse = &identity,
                                    .override = &o,
                                    .blend = &blend,
                                    .previous = &shown};
        return ghoul2::EvaluateBone(in, animation, frames).matrix;
    };
    // A from frame 0 at 1000, one frame per 50 ms; B set at a time with a blend from A's frame there, as the engines set it
    ghoul2::BoneOverride a;
    a.flags = ghoul2::OverrideFlags::AnimOverrideFreeze;
    a.startFrame = 0;
    a.endFrame = 4;
    a.startTime = 1000;
    a.animSpeed = 1.0f;
    const auto blendAt = [&](int time, float frame) {
        ghoul2::BoneOverride b = a;
        b.flags = ghoul2::OverrideFlags::AnimOverrideFreeze | ghoul2::OverrideFlags::AnimBlend;
        b.startFrame = 3;
        b.startTime = time;
        b.blendFrame = frame;
        b.blendLerpFrame = static_cast<int>(frame) + 1;
        b.blendTime = 100;
        b.blendStart = time;
        return evaluate(time, b);
    };
    // between two frames (1.3: 52 degrees, where the engines started from 1.7, 68) and on a whole frame (2: 80, not 3's 120)
    const mdxaBone_t between = blendAt(1065, 1.3f);
    const mdxaBone_t whole = blendAt(1100, 2.0f);
    fmt::println("a blend's first pose: {:.3f} degrees from A's at 1.3, {:.3f} at 2", AngleAboutZ(between) - AngleAboutZ(evaluate(1065, a)),
                 AngleAboutZ(whole) - AngleAboutZ(evaluate(1100, a)));
    CHECK(Near(between, evaluate(1065, a), 1e-4f) && std::fabs(AngleAboutZ(between) - 52.0f) < 0.1f);
    CHECK(Near(whole, evaluate(1100, a), 1e-4f) && std::fabs(AngleAboutZ(whole) - 80.0f) < 0.1f);
}

void TestTheIndexIsTheSearch()
{
    qrand_t rng;
    Q_RandSeed(&rng, 27);
    int different = 0;
    for (int n = 0; n < 20000; n++) {
        std::vector<int> list(static_cast<std::size_t>(Q_RandInt(&rng, 0, 30)));
        for (int& bone : list) {
            bone = Q_RandInt(&rng, 0, 4) == 0 ? -1 : Q_RandInt(&rng, 0, 40);
        }
        ghoul2::OverrideIndex index;
        index.Build(list.size(), [&](std::size_t i) { return list[i]; });
        for (int bone = -5; bone < 50; bone++) {
            int search = -1;
            for (std::size_t i = 0; i < list.size(); i++) {
                if (list[i] == bone) {
                    search = static_cast<int>(i);
                    break;
                }
            }
            different += index.Find(bone).value_or(-1) == search || bone < 0 ? 0 : 1;
        }
        CHECK(!index.Find(-1)); // a free entry is no bone's
    }
    CHECK(different == 0);
}

// a model's file as the format lays it out, little-endian, built for the checks' tests
struct FileBuilder {
    std::vector<std::byte> bytes;

    std::size_t Int(std::int64_t value)
    {
        const std::size_t at = bytes.size();
        bytes.resize(at + 4);
        SetInt(at, value);
        return at;
    }
    void Float(float value) { Int(std::bit_cast<std::int32_t>(value)); }
    void Name(std::string_view name)
    {
        const std::size_t at = bytes.size();
        bytes.resize(at + MDX_NAME_LENGTH);
        std::memcpy(&bytes[at], name.data(), name.size());
    }
    void SetInt(std::size_t at, std::int64_t value)
    {
        const auto v = static_cast<std::int32_t>(value);
        std::memcpy(&bytes[at], &v, sizeof(v));
    }
    [[nodiscard]] std::int64_t GetInt(std::size_t at) const
    {
        std::int32_t v = 0;
        std::memcpy(&v, &bytes[at], sizeof(v));
        return v;
    }
    // a name's bytes without an end
    void Unterminate(std::size_t at) { std::fill_n(&bytes[at], MDX_NAME_LENGTH, std::byte{'a'}); }
};

struct AnimationFile {
    FileBuilder f;
    std::vector<std::size_t> bones; // each bone's byte
    std::size_t frames = 0;
    std::size_t pool = 0;
};

// an animation of 2 frames whose bones have the parents and the children given (by default 3: bone 0 the root, the
// parent of bone 2, which is the parent of bone 1, after it, as the humanoids' bones 16 to 23 are bone 52's), 4
// compressed bones
AnimationFile SmallAnimation(const std::vector<int>& parents = {-1, 2, 0}, const std::vector<std::vector<int>>& children = {{2}, {}, {1}})
{
    AnimationFile a;
    FileBuilder& f = a.f;
    const auto numBones = static_cast<int>(parents.size());
    constexpr int numFrames = 2;
    constexpr int compressed = 4;
    f.Int(MDXA_IDENT);
    f.Int(MDXA_VERSION);
    f.Name("test/skeleton");
    f.Float(1.0f);
    f.Int(numFrames);
    const std::size_t ofsFrames = f.Int(0);
    f.Int(numBones);
    const std::size_t ofsPool = f.Int(0);
    const std::size_t ofsSkel = f.Int(0);
    const std::size_t ofsEnd = f.Int(0);
    const std::size_t table = f.bytes.size();
    for (int b = 0; b < numBones; b++) {
        f.Int(0);
    }
    f.SetInt(ofsSkel, static_cast<std::int64_t>(f.bytes.size()));
    for (int b = 0; b < numBones; b++) {
        a.bones.push_back(f.bytes.size());
        f.SetInt(table + (4 * static_cast<std::size_t>(b)), static_cast<std::int64_t>(f.bytes.size() - table));
        f.Name(fmt::format("bone{}", b));
        f.Int(0); // flags
        f.Int(parents[static_cast<std::size_t>(b)]);
        for (int m = 0; m < 2; m++) { // the base pose and its inverse
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 4; c++) {
                    f.Float(r == c ? 1.0f : 0.0f);
                }
            }
        }
        const std::vector<int>& list = children[static_cast<std::size_t>(b)];
        f.Int(static_cast<std::int64_t>(list.size()));
        for (const int c : list) {
            f.Int(c);
        }
    }
    a.frames = f.bytes.size();
    f.SetInt(ofsFrames, static_cast<std::int64_t>(a.frames));
    for (int k = 0; k < numFrames * numBones; k++) {
        f.bytes.push_back(static_cast<std::byte>(k % compressed));
        f.bytes.push_back(std::byte{0});
        f.bytes.push_back(std::byte{0});
    }
    while (f.bytes.size() % 4 != 0) {
        f.bytes.push_back(std::byte{0});
    }
    a.pool = f.bytes.size();
    f.SetInt(ofsPool, static_cast<std::int64_t>(a.pool));
    f.bytes.resize(a.pool + (compressed * 14));
    f.SetInt(ofsEnd, static_cast<std::int64_t>(f.bytes.size()));
    return a;
}

struct MeshFile {
    FileBuilder f;
    std::vector<std::size_t> infos;                 // each surface's record in the hierarchy
    std::vector<std::size_t> lods;                  // each level of detail's byte
    std::vector<std::vector<std::size_t>> surfaces; // per level of detail, each surface's byte
};

// a mesh of numLODs levels of detail whose surfaces have the parents given (their children those whose parent they
// are), each surface 3 vertices of 2 weights, a triangle and 2 bone references (bones 0 and 2 of the file's 3)
MeshFile SmallMesh(const std::vector<int>& parents = {-1, 0}, int numLODs = 2)
{
    MeshFile m;
    FileBuilder& f = m.f;
    const auto numSurfaces = static_cast<int>(parents.size());
    f.Int(MDXM_IDENT);
    f.Int(MDXM_VERSION);
    f.Name("test/model.glm");
    f.Name("test/skeleton");
    f.Int(0); // animIndex
    f.Int(3); // numBones
    f.Int(numLODs);
    const std::size_t ofsLODs = f.Int(0);
    f.Int(numSurfaces);
    const std::size_t ofsHierarchy = f.Int(0);
    const std::size_t ofsEnd = f.Int(0);
    const std::size_t table = f.bytes.size();
    for (int s = 0; s < numSurfaces; s++) {
        f.Int(0);
    }
    f.SetInt(ofsHierarchy, static_cast<std::int64_t>(f.bytes.size()));
    for (int s = 0; s < numSurfaces; s++) {
        m.infos.push_back(f.bytes.size());
        f.SetInt(table + (4 * static_cast<std::size_t>(s)), static_cast<std::int64_t>(f.bytes.size() - table));
        f.Name(fmt::format("surface{}", s));
        f.Int(0); // flags
        f.Name("textures/test");
        f.Int(0); // shaderIndex
        f.Int(parents[static_cast<std::size_t>(s)]);
        std::vector<int> children;
        for (int c = 0; c < numSurfaces; c++) {
            if (parents[static_cast<std::size_t>(c)] == s) {
                children.push_back(c);
            }
        }
        f.Int(static_cast<std::int64_t>(children.size()));
        for (const int c : children) {
            f.Int(c);
        }
    }
    f.SetInt(ofsLODs, static_cast<std::int64_t>(f.bytes.size()));
    for (int lod = 0; lod < numLODs; lod++) {
        const std::size_t lodAt = f.bytes.size();
        m.lods.push_back(lodAt);
        f.Int(0); // its end
        const std::size_t lodTable = f.bytes.size();
        for (int s = 0; s < numSurfaces; s++) {
            f.Int(0);
        }
        m.surfaces.emplace_back();
        for (int s = 0; s < numSurfaces; s++) {
            const std::size_t at = f.bytes.size();
            m.surfaces.back().push_back(at);
            f.SetInt(lodTable + (4 * static_cast<std::size_t>(s)), static_cast<std::int64_t>(at - lodTable));
            f.Int(0); // ident
            f.Int(s);
            f.Int(-static_cast<std::int64_t>(at));
            f.Int(3);   // numVerts
            f.Int(52);  // ofsVerts: after the header and the triangle
            f.Int(1);   // numTriangles
            f.Int(40);  // ofsTriangles: after the header
            f.Int(2);   // numBoneReferences
            f.Int(172); // ofsBoneReferences: after the vertices and their texture coordinates
            f.Int(180); // ofsEnd
            for (int corner = 0; corner < 3; corner++) {
                f.Int(corner);
            }
            for (int v = 0; v < 3; v++) {
                f.Float(0.0f);
                f.Float(0.0f);
                f.Float(1.0f);
                f.Float(static_cast<float>(v));
                f.Float(0.0f);
                f.Float(0.0f);
                f.Int((1 << 30) | (1 << iG2_BITS_PER_BONEREF)); // 2 weights, bone references 0 and 1
                f.Int(128);
            }
            for (int v = 0; v < 3; v++) {
                f.Float(0.0f);
                f.Float(0.0f);
            }
            f.Int(0);
            f.Int(2);
        }
        f.SetInt(lodAt, static_cast<std::int64_t>(f.bytes.size() - lodAt));
    }
    f.SetInt(ofsEnd, static_cast<std::int64_t>(f.bytes.size()));
    return m;
}

// a check's refusal, or nothing for a file accepted
std::string Why(const std::expected<void, std::string>& checked)
{
    return checked ? std::string{} : checked.error();
}

void TestTheAnimationFilesAreChecked()
{
    const auto check = [](const FileBuilder& f) { return Why(ghoul2::CheckAnimationFile(f.bytes)); };
    const AnimationFile good = SmallAnimation();
    const auto changed = [&](std::size_t at, std::int64_t value) {
        FileBuilder f = good.f;
        f.SetInt(at, value);
        return check(f);
    };
    const std::size_t size = good.f.bytes.size();
    CHECK_EQUAL(check(good.f), "");

    FileBuilder shorter = good.f;
    shorter.bytes.pop_back();
    CHECK_EQUAL(check(shorter), fmt::format("it ends at byte {} by its header, not at its size {}", size, size - 1));
    CHECK_EQUAL(check(FileBuilder{.bytes = {good.f.bytes.begin(), good.f.bytes.begin() + 99}}), "its 99 bytes are fewer than its header's 100");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ident), 0), "its identifier 0x0 is not an animation's");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, version), 5), "its version 5 is not 6");
    FileBuilder unnamed = good.f;
    unnamed.Unterminate(offsetof(mdxaHeader_t, name));
    CHECK_EQUAL(check(unnamed), "its name has no end within its 64 bytes");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, numBones), 0), "its 0 bones are out of 1 to 256");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, numBones), 257), "its 257 bones are out of 1 to 256");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, numFrames), 0), "its 0 frames are fewer than 1");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, numFrames), ghoul2::FRAMES_LIMIT), "its 100000 frames are more than 99999");
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ofsSkel), 116), "its bones start at byte 116, not at 112 after their offsets");

    // the bones: one after the other, a tree
    CHECK_EQUAL(changed(104, good.f.GetInt(104) + 4),
                fmt::format("bone 1 lies at byte {}, not at {} after the one before it", good.bones[1] + 4, good.bones[1]));
    CHECK_EQUAL(changed(good.bones[1] + offsetof(mdxaSkel_t, parent), 3), "bone 1 names parent 3, out of the file's 3");
    CHECK_EQUAL(changed(good.bones[2] + offsetof(mdxaSkel_t, name), 0), "bone 2 has no name");
    CHECK_EQUAL(changed(good.bones[1] + offsetof(mdxaSkel_t, parent), 1), "bone 1 names itself as its parent");
    CHECK_EQUAL(changed(good.bones[0] + offsetof(mdxaSkel_t, numChildren), 3), "bone 0 lists 3 children, out of the file's 3");
    CHECK_EQUAL(changed(good.bones[2] + offsetof(mdxaSkel_t, children), 5), "bone 2 lists child 5, out of the file's 3");
    CHECK_EQUAL(changed(good.bones[0] + offsetof(mdxaSkel_t, children), 1), "bone 0 lists child 1, whose parent is 2");
    CHECK_EQUAL(check(SmallAnimation({-1, 2, 0}, {{2}, {}, {1, 1}}).f), "bone 2 lists child 1 twice");
    CHECK_EQUAL(check(SmallAnimation({-1, 2, 0}, {{2}, {}, {}}).f), "bone 1 has parent 2, which does not list it");
    CHECK_EQUAL(check(SmallAnimation({-1, 2, 1}, {{}, {2}, {1}}).f), "bone 1 lies more than 3 deep, or its parents loop");

    // the frames, then the compressed bones they name
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ofsFrames), static_cast<std::int64_t>(good.frames + 4)),
                fmt::format("its frames start at byte {}, not at {} after the bones", good.frames + 4, good.frames));
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, numFrames), 1000), fmt::format("its 1000 frames end at byte {}, past the file's {}", good.frames + 9000, size));
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ofsCompBonePool), static_cast<std::int64_t>(good.pool + 4)),
                fmt::format("its compressed bones from byte {} to its end, byte {}, are not a whole number of 14 bytes", good.pool + 4, size));
    const std::size_t framesEnd = good.frames + std::size_t{2 * 3 * 3};
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ofsCompBonePool), static_cast<std::int64_t>(framesEnd - 1)),
                fmt::format("its compressed bones start at byte {}, out of the frames' end {} to its size {}", framesEnd - 1, framesEnd, size));
    CHECK_EQUAL(changed(offsetof(mdxaHeader_t, ofsCompBonePool), static_cast<std::int64_t>(size + 14)),
                fmt::format("its compressed bones start at byte {}, out of the frames' end {} to its size {}", size + 14, framesEnd, size));
    // the compressed bones right after the frames, as in some mods' files: no padding to 4 bytes
    CHECK(good.pool > framesEnd);
    FileBuilder unpadded = good.f;
    unpadded.bytes.erase(unpadded.bytes.begin() + static_cast<std::ptrdiff_t>(framesEnd), unpadded.bytes.begin() + static_cast<std::ptrdiff_t>(good.pool));
    unpadded.SetInt(offsetof(mdxaHeader_t, ofsCompBonePool), static_cast<std::int64_t>(framesEnd));
    unpadded.SetInt(offsetof(mdxaHeader_t, ofsEnd), static_cast<std::int64_t>(unpadded.bytes.size()));
    CHECK_EQUAL(check(unpadded), "");
    FileBuilder longer = good.f;
    longer.bytes.push_back(std::byte{0});
    longer.SetInt(offsetof(mdxaHeader_t, ofsEnd), static_cast<std::int64_t>(size + 1));
    CHECK_EQUAL(check(longer), fmt::format("its compressed bones from byte {} to its end, byte {}, are not a whole number of 14 bytes", good.pool, size + 1));
    FileBuilder beyond = good.f;
    beyond.bytes[good.frames + ((3 + 2) * 3)] = std::byte{4};
    CHECK_EQUAL(check(beyond), "frame 1 bone 2 names compressed bone 4, out of the file's 4");
}

void TestTheMeshFilesAreChecked()
{
    const auto check = [](const FileBuilder& f) { return Why(ghoul2::CheckMeshFile(f.bytes)); };
    const MeshFile good = SmallMesh();
    const auto changed = [&](std::size_t at, std::int64_t value) {
        FileBuilder f = good.f;
        f.SetInt(at, value);
        return check(f);
    };
    const std::size_t size = good.f.bytes.size();
    CHECK_EQUAL(check(good.f), "");

    FileBuilder shorter = good.f;
    shorter.bytes.pop_back();
    CHECK_EQUAL(check(shorter), fmt::format("it ends at byte {} by its header, not at its size {}", size, size - 1));
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, ident), MDXA_IDENT), fmt::format("its identifier {:#x} is not a mesh's", MDXA_IDENT));
    FileBuilder unnamed = good.f;
    unnamed.Unterminate(offsetof(mdxmHeader_t, animName));
    CHECK_EQUAL(check(unnamed), "its animation's name has no end within its 64 bytes");
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, numSurfaces), 0), "its 0 surfaces are fewer than 1");
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, numLODs), 0), "its 0 levels of detail are out of 1 to 8");
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, numLODs), 9), "its 9 levels of detail are out of 1 to 8");
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, ofsSurfHierarchy), 176), "its surfaces' hierarchy starts at byte 176, not at 172 after their offsets");

    // the hierarchy: one after the other, a tree at most 256 deep
    CHECK_EQUAL(changed(good.infos[1] + offsetof(mdxmSurfHierarchy_t, parentIndex), 7), "surface 1 names parent 7, out of the file's 2");
    FileBuilder unshaded = good.f;
    unshaded.Unterminate(good.infos[0] + offsetof(mdxmSurfHierarchy_t, shader));
    CHECK_EQUAL(check(unshaded), "surface 0's shader has no end within its 64 bytes");
    std::vector<int> chain(ghoul2::MAX_SURFACE_DEPTH);
    for (std::size_t s = 0; s < chain.size(); s++) {
        chain[s] = static_cast<int>(s) - 1;
    }
    CHECK_EQUAL(check(SmallMesh(chain, 1).f), "");
    chain.push_back(static_cast<int>(chain.size()) - 1);
    CHECK_EQUAL(check(SmallMesh(chain, 1).f), "surface 256 lies more than 256 deep, or its parents loop");

    // the levels of detail and their surfaces: one after the other, each index within its array
    CHECK_EQUAL(changed(offsetof(mdxmHeader_t, ofsLODs), static_cast<std::int64_t>(good.lods[0] + 4)),
                fmt::format("its levels of detail start at byte {}, not at {} after the surfaces' hierarchy", good.lods[0] + 4, good.lods[0]));
    CHECK_EQUAL(changed(good.lods[1] + 8, good.f.GetInt(good.lods[1] + 8) + 4),
                fmt::format("LOD 1 surface 1 lies at byte {}, not at {} after the one before it", good.surfaces[1][1] + 4, good.surfaces[1][1]));
    CHECK_EQUAL(changed(good.surfaces[1][0] + offsetof(mdxmSurface_t, thisSurfaceIndex), 1), "LOD 1 surface 0 is numbered 1");
    CHECK_EQUAL(changed(good.surfaces[0][1] + offsetof(mdxmSurface_t, ofsHeader), -4),
                fmt::format("LOD 0 surface 1 names its header -4 bytes away, not {}", -static_cast<std::int64_t>(good.surfaces[0][1])));
    CHECK_EQUAL(changed(good.surfaces[0][0] + offsetof(mdxmSurface_t, numVerts), 1000), "LOD 0 surface 0 has 1000 vertices, out of 0 to 999");
    CHECK_EQUAL(changed(good.surfaces[0][0] + offsetof(mdxmSurface_t, numTriangles), 2000), "LOD 0 surface 0 has 2000 triangles, out of 0 to 1999");
    CHECK_EQUAL(changed(good.surfaces[0][0] + offsetof(mdxmSurface_t, ofsVerts), 56),
                "LOD 0 surface 0's vertices start at its byte 56, not at 52 after its triangles");
    CHECK_EQUAL(changed(good.surfaces[0][1] + 40 + 8, 3), "LOD 0 surface 1 triangle 0 names vertex 3, out of its 3");
    CHECK_EQUAL(changed(good.surfaces[1][0] + 52 + (2 * 32) + 24, (1 << 30) | (2 << iG2_BITS_PER_BONEREF)),
                "LOD 1 surface 0 vertex 2 names bone reference 2, out of its 2");
    CHECK_EQUAL(changed(good.surfaces[0][0] + 172 + 4, 3), "LOD 0 surface 0 bone reference 1 names bone 3, out of the file's 3");
    CHECK_EQUAL(changed(good.lods[0], good.f.GetInt(good.lods[0]) + 4),
                fmt::format("LOD 0 ends at byte {}, not at {} after its surfaces", good.lods[1] + 4, good.lods[1]));
    FileBuilder longer = good.f;
    longer.Int(0);
    longer.SetInt(offsetof(mdxmHeader_t, ofsEnd), static_cast<std::int64_t>(size + 4));
    CHECK_EQUAL(check(longer), fmt::format("its levels of detail end at byte {}, not at its end, byte {}", size, size + 4));
}

struct Md3File {
    FileBuilder f;
    std::size_t tags = 0;
    std::size_t surface = 0;
};

// an MD3 as Quake III's tools lay it out: its header, 2 frames, a tag each frame, then a surface of 1 shader, 1
// triangle and 3 vertices (its header, shaders, triangles, texture coordinates, then each frame's vertices)
Md3File SmallMd3()
{
    Md3File m;
    FileBuilder& f = m.f;
    f.Int(ghoul2::MD3_IDENT);
    f.Int(MD3_VERSION);
    f.Name("models/test.md3");
    f.Int(0); // flags
    f.Int(2); // numFrames
    f.Int(1); // numTags
    f.Int(1); // numSurfaces
    f.Int(0); // numSkins
    const std::size_t ofsFrames = f.Int(0);
    const std::size_t ofsTags = f.Int(0);
    const std::size_t ofsSurfaces = f.Int(0);
    const std::size_t ofsEnd = f.Int(0);
    f.SetInt(ofsFrames, static_cast<std::int64_t>(f.bytes.size()));
    for (int frame = 0; frame < 2; frame++) {
        for (int k = 0; k < 14; k++) { // bounds, origin, radius, then a name of 16 bytes
            f.Int(0);
        }
    }
    m.tags = f.bytes.size();
    f.SetInt(ofsTags, static_cast<std::int64_t>(m.tags));
    for (int frame = 0; frame < 2; frame++) {
        f.Name("tag_flash");
        for (int k = 0; k < 12; k++) { // origin, axes
            f.Float(0.0f);
        }
    }
    m.surface = f.bytes.size();
    f.SetInt(ofsSurfaces, static_cast<std::int64_t>(m.surface));
    f.Int(ghoul2::MD3_IDENT);
    f.Name("body");
    f.Int(0);   // flags
    f.Int(2);   // numFrames
    f.Int(1);   // numShaders
    f.Int(3);   // numVerts
    f.Int(1);   // numTriangles
    f.Int(176); // ofsTriangles: after the header and the shader
    f.Int(108); // ofsShaders: after the header
    f.Int(188); // ofsSt: after the triangle
    f.Int(212); // ofsXyzNormals: after the texture coordinates
    f.Int(260); // ofsEnd: after each frame's vertices
    f.Name("textures/test");
    f.Int(0); // shaderIndex
    for (int corner = 0; corner < 3; corner++) {
        f.Int(corner);
    }
    for (int k = 0; k < 6 + 12; k++) { // the texture coordinates, then each frame's vertices
        f.Int(0);
    }
    f.SetInt(ofsEnd, static_cast<std::int64_t>(f.bytes.size()));
    return m;
}

void TestTheMd3FilesAreChecked()
{
    const auto check = [](const FileBuilder& f) { return Why(ghoul2::CheckMd3File(f.bytes)); };
    const Md3File good = SmallMd3();
    const auto changed = [&](std::size_t at, std::int64_t value) {
        FileBuilder f = good.f;
        f.SetInt(at, value);
        return check(f);
    };
    const std::size_t size = good.f.bytes.size();
    const std::size_t surface = good.surface;
    CHECK_EQUAL(check(good.f), "");

    FileBuilder shorter = good.f;
    shorter.bytes.pop_back();
    CHECK_EQUAL(check(shorter), fmt::format("it ends at byte {} by its header, not at its size {}", size, size - 1));
    CHECK_EQUAL(check(FileBuilder{.bytes = {good.f.bytes.begin(), good.f.bytes.begin() + 107}}), "its 107 bytes are fewer than its header's 108");
    // the file's own name, which nothing reads: an exporter's path longer than its 64 bytes
    FileBuilder longNamed = good.f;
    longNamed.Unterminate(8);
    CHECK_EQUAL(check(longNamed), "");
    CHECK_EQUAL(changed(0, MDXM_IDENT), fmt::format("its identifier {:#x} is not an MD3's", MDXM_IDENT));
    CHECK_EQUAL(changed(4, 14), "its version 14 is not 15");
    CHECK_EQUAL(changed(76, 0), "its 0 frames are fewer than 1");
    CHECK_EQUAL(changed(76, 13), fmt::format("its 13 frames hold more than its {} bytes", size));
    CHECK_EQUAL(changed(80, 0x7fffffff), fmt::format("its 2147483647 tags hold more than its {} bytes", size));
    // the frames, the tags and the surfaces within the file and apart
    CHECK_EQUAL(changed(80, 2),
                fmt::format("the file's tags and its surfaces overlap (bytes {} to {} and {} to {})", good.tags, good.tags + 448, surface, size));
    CHECK_EQUAL(changed(96, static_cast<std::int64_t>(size) - 100),
                fmt::format("the file's tags lie from byte {} to {}, out of 108 to {}", size - 100, size + 124, size));
    CHECK_EQUAL(changed(92, static_cast<std::int64_t>(good.tags) - 4), fmt::format("the file's frames and its tags overlap (bytes {} to {} and {} to {})",
                                                                                   good.tags - 4, good.tags + 108, good.tags, good.tags + 224));
    FileBuilder untagged = good.f;
    untagged.Unterminate(good.tags + 112);
    CHECK_EQUAL(check(untagged), "tag 1's name has no end within its 64 bytes");
    // the offsets aligned, the frames' and the tags' floats finite
    CHECK_EQUAL(changed(92, 110), "its frames start at byte 110, not a multiple of 4");
    CHECK_EQUAL(changed(108 + 56 + 36, 0x7f800000), "frame 1 has a float that is not finite");           // its radius, infinite
    CHECK_EQUAL(changed(good.tags + 112 + 64 + 44, 0x7fc00000), "tag 1 has a float that is not finite"); // its last axis', NaN
    // a surface's arrays within it and apart, its counts within the drawing's limits, its triangles within its vertices
    CHECK_EQUAL(changed(surface + 72, 1), "surface 0 has 1 frames, not the file's 2");
    CHECK_EQUAL(changed(surface + 96, 190), "surface 0's texture coordinates at its byte 190, not a multiple of 4");
    CHECK_EQUAL(changed(surface + 80, 1000), "surface 0 has 1000 vertices, out of 0 to 999");
    CHECK_EQUAL(changed(surface + 84, 2000), "surface 0 has 2000 triangles, out of 0 to 1999");
    CHECK_EQUAL(changed(surface + 104, 264), fmt::format("surface 0 ends at its byte 264, out of 108 to the surfaces' end {}", size - surface));
    CHECK_EQUAL(changed(surface + 88, 172), fmt::format("surface 0's shaders and its triangles overlap (bytes {} to {} and {} to {})", surface + 108,
                                                        surface + 176, surface + 172, surface + 184));
    CHECK_EQUAL(changed(surface + 100, 216),
                fmt::format("surface 0's vertices lie from byte {} to {}, out of {} to {}", surface + 216, surface + 264, surface + 108, surface + 260));
    FileBuilder unshaded = good.f;
    unshaded.Unterminate(surface + 108);
    CHECK_EQUAL(check(unshaded), "surface 0 shader 0's name has no end within its 64 bytes");
    CHECK_EQUAL(changed(surface + 176 + 8, 3), "surface 0 triangle 0 names vertex 3, out of its 3");
}

// the files given, each checked as the renderers check a Ghoul2 or MD3 file they read: the refused ones printed with
// why, and the longest check (the fastest of 5); the exit status is the count refused
int CheckFiles(std::span<char* const> paths)
{
    int refused = 0;
    double longest = 0.0;
    std::string longestName;
    for (const char* path : paths) {
        std::ifstream in(path, std::ios::binary);
        const std::vector<char> data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const std::span<const std::byte> file = std::as_bytes(std::span(data));
        std::int32_t ident = 0;
        if (file.size() >= sizeof(ident)) {
            std::memcpy(&ident, file.data(), sizeof(ident));
        }
        if (ident != MDXA_IDENT && ident != MDXM_IDENT && ident != ghoul2::MD3_IDENT) {
            fmt::println("{}: not a Ghoul2 or MD3 file", path);
            refused++;
            continue;
        }
        std::expected<void, std::string> checked;
        double fastest = std::numeric_limits<double>::max();
        for (int run = 0; run < 5; run++) {
            const auto start = std::chrono::steady_clock::now();
            checked = ident == MDXA_IDENT ? ghoul2::CheckAnimationFile(file) : ident == MDXM_IDENT ? ghoul2::CheckMeshFile(file) : ghoul2::CheckMd3File(file);
            fastest = std::min(fastest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
        if (fastest > longest) {
            longest = fastest;
            longestName = path;
        }
        if (!checked) {
            fmt::println("{}: {}", path, checked.error());
            refused++;
        }
    }
    fmt::println("{} files, {} refused; the longest check {:.3f} ms ({})", paths.size(), refused, longest, longestName);
    return refused;
}

// an animation played backwards from frame 14 down to its frame 0, its end -1 (the end is not shown; the X-wing's gears
// closing, 20 ms a frame): it runs through frame 1 towards frame 0 and, frozen at its end, shows frame 0, where an end of
// 1 stopped it at frame 2
void TestABackwardAnimationEndsOnItsFirstFrame()
{
    ghoul2::BoneOverride bone;
    bone.flags = ghoul2::OverrideFlags::AnimOverrideFreeze;
    bone.startFrame = 14;
    bone.endFrame = -1;
    bone.animSpeed = -2.5f;
    const std::optional<ghoul2::AnimationFrames> last = ghoul2::TimeAnimation(bone, 270); // frame 0.5
    CHECK(last && last->current == 1 && last->next == 0);
    const std::optional<ghoul2::AnimationFrames> ended = ghoul2::TimeAnimation(bone, 1000);
    CHECK(ended && ended->current == 0 && ended->next == 0);
    bone.endFrame = 1;
    const std::optional<ghoul2::AnimationFrames> before = ghoul2::TimeAnimation(bone, 1000);
    CHECK(before && before->current == 2);
    // the engines' bounds keep that end, and only for an animation played backwards
    std::array<std::array<int, 4>, 7> cases{
        {{14, -1, 14, -1}, {0, -1, 0, -1}, {14, -2, 14, 1}, {0, 0, 0, 1}, {3, 0, 3, 0}, {100001, 0, 0, 1}, {100001, -1, 0, -1}}};
    for (const auto& [start, end, boundStart, boundEnd] : cases) {
        int s = start;
        int e = end;
        ghoul2::BoundFrames(s, e);
        CHECK(s == boundStart && e == boundEnd);
    }
}

// an animation's frames bounded by its file of 50 frames (G2_Set_Bone_Anim_Index, the ragdoll's and the inverse
// kinematics' calls): a start out of it 0, an end past it 50, the file's last frame then shown; an end below the lowest 1;
// the frames within it, and a backward animation's end of -1, kept
void TestTheFramesAreBoundByTheFile()
{
    constexpr int numFrames = 50;
    std::array<std::array<int, 4>, 8> cases{
        {{10, 20, 10, 20}, {0, 50, 0, 50}, {10, 51, 10, 50}, {50, 60, 0, 50}, {-3, 5, 0, 5}, {14, -1, 14, -1}, {14, -2, 14, 1}, {0, 0, 0, 1}}};
    for (const auto& [start, end, boundStart, boundEnd] : cases) {
        int s = start;
        int e = end;
        ghoul2::BoundFramesToFile(s, e, numFrames);
        CHECK(s == boundStart && e == boundEnd);
    }
}

// a bolt's reading constructs the skeleton again when the model asked, or a model it is bolted to, changed since its last
// construction at that frame (G2_NeedsRecalcBolted): a change of the parent alone reaches its bolted model
void TestABoltedModelFollowsItsParentsChange()
{
    struct Model {
        int mModelBoltLink = -1;
        bool mValid = true;
        int constructedAt = 0; // the frame of its last construction, as G2_NeedsRecalc notes it in mSkelFrameNum
    };
    struct Instance {
        std::vector<Model> models;
        int size() const { return static_cast<int>(models.size()); }
        Model& operator[](int i) { return models[static_cast<std::size_t>(i)]; }
    };
    const auto needsRecalc = [](Model* model, int frame) {
        if (model->constructedAt == frame) {
            return false;
        }
        model->constructedAt = frame;
        return true;
    };
    const auto linkTo = [](int model, int bolt) { return (model << MODEL_SHIFT) | (bolt << BOLT_SHIFT); };

    // the saber (1) bolted to the body's (0) bolt 3, both constructed at frame 10
    Instance instance{{{}, {.mModelBoltLink = linkTo(0, 3)}}};
    instance[0].constructedAt = 10;
    instance[1].constructedAt = 10;
    CHECK(!G2_NeedsRecalcBolted(instance, 1, 10, needsRecalc));
    // the body changed (its frame cleared by the call that changed it): the saber's bolt constructs again, the body noted
    instance[0].constructedAt = 0;
    CHECK(G2_NeedsRecalcBolted(instance, 1, 10, needsRecalc));
    CHECK_EQUAL(instance[0].constructedAt, 10);
    CHECK(!G2_NeedsRecalcBolted(instance, 1, 10, needsRecalc));
    // the body's own reading does not walk to the saber
    instance[1].constructedAt = 0;
    CHECK(!G2_NeedsRecalcBolted(instance, 0, 10, needsRecalc));
    // a parent not valid is not followed
    instance[1].constructedAt = 10;
    instance[0].mValid = false;
    instance[0].constructedAt = 0;
    CHECK(!G2_NeedsRecalcBolted(instance, 1, 10, needsRecalc));
    // links that loop (1 to 2, 2 to 1) end the walk
    Instance loop{{{}, {.mModelBoltLink = linkTo(2, 0)}, {.mModelBoltLink = linkTo(1, 0)}}};
    for (Model& model : loop.models) {
        model.constructedAt = 10;
    }
    CHECK(!G2_NeedsRecalcBolted(loop, 1, 10, needsRecalc));
    loop[2].constructedAt = 0;
    CHECK(G2_NeedsRecalcBolted(loop, 1, 10, needsRecalc));
}

} // namespace

int main(int argc, char** argv)
{
    // modernjk_test_ghoul2 --check <files>: the files checked as the renderers check them
    const std::span<char* const> args(argv, static_cast<std::size_t>(argc));
    if (args.size() > 2 && std::string_view(args[1]) == "--check") {
        return CheckFiles(args.subspan(2));
    }
    TestTheAnimationFilesAreChecked();
    TestTheMeshFilesAreChecked();
    TestTheMd3FilesAreChecked();
    TestTheBonesKernelsAreTheEnginesToTheBit();
    TestTheEvaluationIsTheEnginesToTheBit();
    TestTheBlendFollowsTheJoints();
    TestTheFramesMixAsQuaternions();
    TestABackwardAnimationEndsOnItsFirstFrame();
    TestTheFramesAreBoundByTheFile();
    TestABlendInterruptedStartsFromTheShownPose();
    TestABlendStartsFromThePoseLeft();
    TestTheIndexIsTheSearch();
    TestTheSkinningIsTheEnginesToTheBit();
    TestTheBonesBoundTheSkinnedSurface();
    TestTheCacheKeepsOnePose();
    TestTheSweepAgainstOneTriangle();
    TestTheNearestTriangleWins();
    TestTheFarthestTriangle();
    TestTheTreesShape();
    TestTheTreeGivesTheSweepsResult();
    TestABoltedModelFollowsItsParentsChange();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
