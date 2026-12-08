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

// debug.cpp -- the debug drawing's polygons on the test map: the floor's and the door's six faces with their shaders,
// the flat patch's face, none of the shaders' names without the file; the primitives of a box, by contents and by
// model; what a point trace hit (the floor's top, the patch, the door's side), and nothing for a trace that hit nothing.

#include "collision.h"

#include <check.h>

#include <shared/collision/debug.h>

#include <algorithm>
#include <optional>
#include <vector>

namespace {

using collision::Primitive;

constexpr Primitive FLOOR{.kind = Primitive::Kind::BRUSH, .index = 0};
constexpr Primitive DOOR{.kind = Primitive::Kind::BRUSH, .index = 1};
constexpr Primitive PATCH{.kind = Primitive::Kind::PATCH, .index = 0};

// every point of the face on its plane, and within the box
bool FaceFits(const collision::DebugMesh& mesh, const collision::DebugMesh::Face& face, const collision::Bounds& box)
{
    for (const collision::Vec3& p : mesh.Points(face)) {
        const float d = (p[0] * face.normal[0]) + (p[1] * face.normal[1]) + (p[2] * face.normal[2]) - face.dist;
        if (d < -0.01f || d > 0.01f) {
            return false;
        }
        for (std::size_t i = 0; i < 3; i++) {
            if (p[i] < box.mins[i] - 0.01f || p[i] > box.maxs[i] + 0.01f) {
                return false;
            }
        }
    }
    return true;
}

void TestMesh(const collision::ClipMap& map, const std::vector<std::byte>& file)
{
    const collision::DebugMesh mesh = collision::DebugMesh::Build(map, file);
    CHECK_EQUAL(mesh.Faces(FLOOR).size(), 6U);
    CHECK_EQUAL(mesh.Faces(DOOR).size(), 6U);
    CHECK_EQUAL(mesh.Faces(PATCH).size(), 1U); // flat: one facet
    CHECK(mesh.Bytes() > 0);

    for (const collision::DebugMesh::Face& face : mesh.Faces(FLOOR)) {
        CHECK_EQUAL(face.numPoints, 4U);
        CHECK(FaceFits(mesh, face, {.mins = {-512, -512, -64}, .maxs = {512, 512, 0}}));
        CHECK(mesh.ShaderName(face.shader) == "textures/floor");
    }
    for (const collision::DebugMesh::Face& face : mesh.Faces(DOOR)) {
        CHECK(FaceFits(mesh, face, {.mins = {100, -16, 0}, .maxs = {132, 16, 64}}));
        CHECK(mesh.ShaderName(face.shader) == "textures/door");
    }
    const collision::DebugMesh::Face& patch = mesh.Faces(PATCH).front();
    CHECK(FaceFits(mesh, patch, {.mins = {0, 0, 200}, .maxs = {64, 64, 200}}));
    CHECK(mesh.ShaderName(patch.shader) == "textures/floor"); // the surface's shader 0

    // without the file, the same faces and no names
    const collision::DebugMesh unnamed = collision::DebugMesh::Build(map, {});
    CHECK_EQUAL(unnamed.NumFaces(), mesh.NumFaces());
    CHECK(!unnamed.Faces(FLOOR).front().shader);
    CHECK(unnamed.ShaderName(std::nullopt).empty());
}

bool Holds(const std::vector<Primitive>& list, Primitive p)
{
    return std::ranges::find(list, p) != list.end();
}

void TestPrimitives(const collision::ClipMap& map)
{
    std::vector<Primitive> list;
    map.Primitives(0, {.mins = {-16, -16, -16}, .maxs = {16, 16, 16}}, contentsFlags_t::CONTENTS_ALL, list);
    CHECK_EQUAL(list.size(), 1U);
    CHECK(Holds(list, FLOOR));

    list.clear();
    map.Primitives(0, {.mins = {16, 16, 190}, .maxs = {48, 48, 210}}, contentsFlags_t::CONTENTS_ALL, list);
    CHECK_EQUAL(list.size(), 1U);
    CHECK(Holds(list, PATCH));
    CHECK(map.PrimitiveContents(FLOOR) == contentsFlags_t::CONTENTS_SOLID);

    // the mask leaves out what it does not hold
    list.clear();
    map.Primitives(0, {.mins = {-600, -600, -100}, .maxs = {600, 600, 300}}, contentsFlags_t::CONTENTS_WATER, list);
    CHECK(list.empty());

    // a brush model's own primitives: the door, never in the world's tree
    list.clear();
    map.Primitives(1, map.ModelBounds(1), contentsFlags_t::CONTENTS_ALL, list);
    CHECK_EQUAL(list.size(), 1U);
    CHECK(Holds(list, DOOR));
    list.clear();
    map.Primitives(0, {.mins = {90, -20, 10}, .maxs = {140, 20, 60}}, contentsFlags_t::CONTENTS_ALL, list);
    CHECK(list.empty());
}

// the world's hierarchy around a box: the floor's and the patch's leaves, the root's children (depth 1); none far away
void TestHierarchyBoxes(const collision::ClipMap& map)
{
    std::vector<collision::HierarchyBox> boxes;
    map.HierarchyBoxes({.mins = {-600, -600, -100}, .maxs = {600, 600, 300}}, boxes);
    CHECK(!boxes.empty());
    CHECK(std::ranges::all_of(boxes, [](const collision::HierarchyBox& box) { return box.depth >= 1; }));
    CHECK(std::ranges::any_of(boxes, [](const collision::HierarchyBox& box) { return box.leaf && box.depth == 1; }));
    // the floor's box among them, as its leaf's
    CHECK(std::ranges::any_of(boxes, [](const collision::HierarchyBox& box) {
        return box.leaf && box.bounds.mins[0] <= -512 && box.bounds.maxs[0] >= 512 && box.bounds.mins[2] <= -64;
    }));

    boxes.clear();
    map.HierarchyBoxes({.mins = {5000, 5000, 5000}, .maxs = {5100, 5100, 5100}}, boxes);
    CHECK(boxes.empty());
}

void TestHits(collision::ClipMap& map, const std::vector<std::byte>& file)
{
    const collision::DebugMesh mesh = collision::DebugMesh::Build(map, file);
    const auto hit = [&](int model, collision::Vec3 start, collision::Vec3 end) {
        traceResult_t trace{};
        map.Trace(trace, model, {.start = start, .end = end, .mins = {}, .maxs = {}, .mask = contentsFlags_t::CONTENTS_ALL});
        return mesh.FindHit(map, model, trace, contentsFlags_t::CONTENTS_ALL);
    };

    // down onto the floor's top, its sixth side (+z)
    const auto floor = hit(0, {10, 20, 100}, {10, 20, -100});
    CHECK(floor.has_value() && floor->primitive.kind == Primitive::Kind::BRUSH && floor->primitive.index == 0);
    CHECK(floor.has_value() && floor->face->number == 5);

    // down onto the patch
    const auto patch = hit(0, {16, 16, 300}, {16, 16, 100});
    CHECK(patch.has_value() && patch->primitive.kind == Primitive::Kind::PATCH && patch->primitive.index == 0);

    // the door's first side (-x), in its model
    const auto door = hit(1, {90, 0, 32}, {140, 0, 32});
    CHECK(door.has_value() && door->primitive.index == 1 && door->face->number == 0);

    // nothing hit
    CHECK(!hit(0, {10, 20, 100}, {10, 20, 150}).has_value());
}

} // namespace

void RunDebugTests()
{
    const std::vector<std::byte> file = TestMap();
    collision::Loaded loaded = collision::ClipMap::Load(file, {});
    collision::ClipMap map = std::move(*loaded.map);
    TestMesh(map, file);
    TestPrimitives(map);
    TestHierarchyBoxes(map);
    TestHits(map, file);
}
