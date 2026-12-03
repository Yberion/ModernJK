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

} // namespace

int main()
{
    TestTheSkinningIsTheEnginesToTheBit();
    TestTheCacheKeepsOnePose();
    TestTheSweepAgainstOneTriangle();
    TestTheNearestTriangleWins();
    fmt::println("{} failed check(s)", ::test::failures);
    return ::test::failures;
}
