/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// world.cpp -- what a clip map tells besides the traces (collision.h): the leaf of a point and the leaves of a box,
// the contents of a point, the potentially visible sets of the clusters, and the areas the doors connect, which decide
// what a snapshot carries and what a sound reaches.

#include "collision.h"

#include <shared/qcommon/q_enum.h>

#include <algorithm>
#include <cassert>
#include <cstddef>

namespace collision {

namespace detail {

namespace {

[[nodiscard]] int PointLeaf(const Geometry& g, const Vec3& p) noexcept
{
    int num = 0;
    while (num >= 0) {
        const Node& node = g.nodes[static_cast<std::size_t>(num)];
        const cplane_t& plane = node.plane;

        float d = 0;
        if (plane.type < planeType_t::PLANE_NON_AXIAL) {
            d = p[static_cast<std::size_t>(PlaneAxis(plane.type))] - plane.dist;
        }
        else {
            d = Dot(plane.normal, p) - plane.dist;
        }
        num = d < 0 ? node.children[1] : node.children[0];
    }

    return -1 - num;
}

[[nodiscard]] contentsFlags_t PointContents(const Geometry& g, const Model& model, const Vec3& p) noexcept
{
    const Leaf& leaf = model.usesTree ? g.leafs[static_cast<std::size_t>(PointLeaf(g, p))] : model.leaf;

    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (int k = 0; k < leaf.numBrushes; k++) {
        const Brush& b = g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(leaf.firstBrush, k)])];

        // see if the point is in the brush
        int i = 0;
        for (; i < b.numSides; i++) {
            const cplane_t& plane = g.sides[Index(b.firstSide, i)].plane;
            const float d = Dot(p, plane.normal);
            if (d > plane.dist) {
                break;
            }
        }

        if (i == b.numSides) {
            contents |= b.contents;
        }
    }

    return contents;
}

// the point moved by the model's origin and turned into its frame, as the traces turn their segment
[[nodiscard]] Vec3 ToModelFrame(const Vec3& p, const Placement& placement, bool mayRotate) noexcept
{
    Vec3 local = Subtract(p, placement.origin);

    const Vec3& angles = placement.angles;
    if (mayRotate && (angles[0] != 0 || angles[1] != 0 || angles[2] != 0)) {
        const auto [forward, right, up] = AngleVectors(angles);

        const Vec3 temp = local;
        local[0] = Dot(temp, forward);
        local[1] = -Dot(temp, right);
        local[2] = Dot(temp, up);
    }
    return local;
}

struct LeafList {
    std::span<int> list;
    int count = 0;
    Bounds bounds;
    int lastLeaf = 0; // the last leaf in a cluster, kept when the list is full
};

void StoreLeaf(const Geometry& g, LeafList& ll, int nodenum) noexcept
{
    const int leafNum = -1 - nodenum;

    // store the lastLeaf even if the list is overflowed
    if (g.leafs[static_cast<std::size_t>(leafNum)].cluster != -1) {
        ll.lastLeaf = leafNum;
    }

    if (static_cast<std::size_t>(ll.count) >= ll.list.size()) {
        return;
    }
    ll.list[static_cast<std::size_t>(ll.count++)] = leafNum;
}

void BoxLeafs(const Geometry& g, LeafList& ll, int nodenum) noexcept
{
    while (true) {
        if (nodenum < 0) {
            StoreLeaf(g, ll, nodenum);
            return;
        }

        const Node& node = g.nodes[static_cast<std::size_t>(nodenum)];
        const BoxSide s = BoxOnPlaneSide(ll.bounds, node.plane);
        if (s == BoxSide::FRONT) {
            nodenum = node.children[0];
        }
        else if (s == BoxSide::BACK) {
            nodenum = node.children[1];
        }
        else {
            // go down both
            BoxLeafs(g, ll, node.children[0]);
            nodenum = node.children[1];
        }
    }
}

[[nodiscard]] contentsFlags_t ModelContents(const Geometry& g, const Model& model) noexcept
{
    auto contents = contentsFlags_t::CONTENTS_NONE;
    for (int i = 0; i < model.leaf.numBrushes; i++) {
        contents |= g.brushes[static_cast<std::size_t>(g.leafBrushes[Index(model.leaf.firstBrush, i)])].contents;
    }
    for (int i = 0; i < model.leaf.numPatches; i++) {
        contents |= g.patches[static_cast<std::size_t>(g.leafPatches[Index(model.leaf.firstPatch, i)])].contents;
    }
    return contents;
}

} // namespace

} // namespace detail

Bounds ClipMap::ModelBounds(int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return geometry_.models[static_cast<std::size_t>(model)].bounds;
}

contentsFlags_t ClipMap::ModelContents(int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return detail::ModelContents(geometry_, geometry_.models[static_cast<std::size_t>(model)]);
}

contentsFlags_t ClipMap::PointContents(const Vec3& point, int model) const noexcept
{
    assert(model >= 0 && model < NumModels());
    return detail::PointContents(geometry_, geometry_.models[static_cast<std::size_t>(model)], point);
}

contentsFlags_t ClipMap::TransformedPointContents(const Vec3& point, int model, const Placement& placement) const noexcept
{
    return PointContents(detail::ToModelFrame(point, placement, true), model);
}

int ClipMap::PointLeaf(const Vec3& point) const noexcept
{
    return detail::PointLeaf(geometry_, point);
}

BoxLeafsResult ClipMap::BoxLeafs(const Bounds& box, std::span<int> list) const noexcept
{
    detail::LeafList ll{.list = list, .count = 0, .bounds = box, .lastLeaf = 0};
    detail::BoxLeafs(geometry_, ll, 0);
    return {.count = ll.count, .lastLeaf = ll.lastLeaf};
}

int ClipMap::LeafCluster(int leaf) const noexcept
{
    assert(leaf >= 0 && leaf < NumLeafs());
    return geometry_.leafs[static_cast<std::size_t>(leaf)].cluster;
}

int ClipMap::LeafArea(int leaf) const noexcept
{
    assert(leaf >= 0 && leaf < NumLeafs());
    return geometry_.leafs[static_cast<std::size_t>(leaf)].area;
}

std::span<const std::uint8_t> ClipMap::ClusterVisibility(int cluster) const noexcept
{
    if (cluster < 0 || cluster >= numClusters_ || !vised_) {
        return visibility_;
    }

    const auto offset = static_cast<std::size_t>(cluster) * static_cast<std::size_t>(clusterBytes_);
    return std::span(visibility_).subspan(std::min(offset, visibility_.size()));
}

void ClipMap::FloodArea(int areaNum, int floodnum) noexcept
{
    Area& area = areas_[static_cast<std::size_t>(areaNum)];

    if (area.floodvalid == floodvalid_) {
        // the doors are counted between two areas both ways, so a flood reaches each area of its region once
        assert(area.floodnum == floodnum);
        return;
    }

    area.floodnum = floodnum;
    area.floodvalid = floodvalid_;
    const int numAreas = NumAreas();
    for (int i = 0; i < numAreas; i++) {
        if (areaPortals_[(static_cast<std::size_t>(areaNum) * static_cast<std::size_t>(numAreas)) + static_cast<std::size_t>(i)] > 0) {
            FloodArea(i, floodnum);
        }
    }
}

void ClipMap::FloodAreaConnections() noexcept
{
    // all current floods are now invalid
    floodvalid_++;
    int floodnum = 0;

    const int numAreas = NumAreas();
    for (int i = 0; i < numAreas; i++) {
        if (areas_[static_cast<std::size_t>(i)].floodvalid == floodvalid_) {
            continue; // already flooded into
        }
        floodnum++;
        FloodArea(i, floodnum);
    }
}

bool ClipMap::AdjustAreaPortalState(int area1, int area2, bool open) noexcept
{
    assert(area1 >= 0 && area2 >= 0 && area1 < NumAreas() && area2 < NumAreas());
    const auto n = static_cast<std::size_t>(NumAreas());
    int& forward = areaPortals_[(static_cast<std::size_t>(area1) * n) + static_cast<std::size_t>(area2)];
    int& backward = areaPortals_[(static_cast<std::size_t>(area2) * n) + static_cast<std::size_t>(area1)];

    if (open) {
        forward++;
        backward++;
    }
    else {
        forward--;
        backward--;
        if (backward < 0) {
            return false;
        }
    }

    FloodAreaConnections();
    return true;
}

bool ClipMap::AreasConnected(int area1, int area2) const noexcept
{
    assert(area1 >= 0 && area2 >= 0 && area1 < NumAreas() && area2 < NumAreas());
    return areas_[static_cast<std::size_t>(area1)].floodnum == areas_[static_cast<std::size_t>(area2)].floodnum;
}

int ClipMap::WriteAreaBits(std::span<std::uint8_t> buffer, int area) const noexcept
{
    const int numAreas = NumAreas();
    const int bytes = (numAreas + 7) / 8;
    assert(buffer.size() >= static_cast<std::size_t>(bytes));

    if (area == -1) {
        // for debugging, send everything
        std::fill_n(buffer.begin(), bytes, std::uint8_t{255});
    }
    else {
        const int floodnum = areas_[static_cast<std::size_t>(area)].floodnum;
        for (int i = 0; i < numAreas; i++) {
            if (areas_[static_cast<std::size_t>(i)].floodnum == floodnum) {
                buffer[static_cast<std::size_t>(i / 8)] |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(i % 8));
            }
        }
    }

    return bytes;
}

contentsFlags_t BoxModel::PointContents(const Vec3& point) const noexcept
{
    return detail::PointContents(geometry_, geometry_.models[0], point);
}

contentsFlags_t BoxModel::TransformedPointContents(const Vec3& point, const Placement& placement) const noexcept
{
    return PointContents(detail::ToModelFrame(point, placement, false));
}

} // namespace collision
