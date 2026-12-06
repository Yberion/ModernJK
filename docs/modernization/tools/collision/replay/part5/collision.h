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

#pragma once

// collision.h -- the collision of the three games, without an engine: a map's clip map read from the bytes of its BSP
// file (its brushes, its curved patches, its BSP tree, its visible sets and areas), the boxes and points swept through
// it (the traces), the contents of a point, and the temporary box an entity is traced as. The engines reach it through
// their CM_* functions (engine/cm_engine.cpp), which own the maps and their handles. For example, a player's move:
//
//     traceResult_t trace;
//     world.Trace(trace, 0, {.start = from, .end = to, .mins = {-15, -15, -24}, .maxs = {15, 15, 40}, .mask = MASK_PLAYERSOLID});
//     // trace.fraction: how far the box went before a brush stopped it, trace.plane: what stopped it
//
// A trace's arithmetic is the one of Quake 3's and Jedi Academy's code, to the bit: the same operations, in the same
// order and the same types, the box kept 0.125 units (SURFACE_CLIP_EPSILON) from what it hits.

#include "geometry.h"
#include "vector.h"

#include <shared/qcommon/q_trace.h>

#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace collision_part5 {

// the models a map may have: the world and its brush models
inline constexpr int MAX_SUBMODELS = 512;

// a box swept from start to end, stopped by the brushes and patches whose contents are in mask; mins and maxs are
// the box's corners around start (both zero: a point)
struct Sweep {
    Vec3 start{};
    Vec3 end{};
    Vec3 mins{};
    Vec3 maxs{};
    contentsFlags_t mask = contentsFlags_t::CONTENTS_NONE;
};

// where a brush model is: its origin, and its angles in degrees (pitch, yaw, roll)
struct Placement {
    Vec3 origin{};
    Vec3 angles{};
};

// how a file's model 0 is read: the world, the brushes and patches of the BSP tree, or a sub-BSP's (a map placed in
// another by misc_bsp, whose model 0 is part of the architecture), those it lists; both traced through a hierarchy
enum class MapKind {
    WORLD,
    SUB_BSP,
};

struct LoadOptions {
    MapKind kind = MapKind::WORLD;
    HierarchyOptions hierarchy; // model 0's (geometry.h)
};

enum class MessageLevel {
    DEVELOPER, // printed with developer only
    WARNING,
    ERROR, // an error that stops nothing
};

struct Message {
    MessageLevel level = MessageLevel::DEVELOPER;
    std::string text;
};

// a box of model 0's hierarchy, for the debug drawing: a child of a node, its depth (1: the root's children), and
// whether it is a leaf of brushes and patches
struct HierarchyBox {
    Bounds bounds;
    int depth = 0;
    bool leaf = false;
};

struct BoxLeafsResult {
    int count = 0;    // the leaves written into the list
    int lastLeaf = 0; // the last one in a cluster, kept even when the list is full
};

struct Loaded;

class ClipMap {
public:
    // the file's bytes read; they are not kept
    [[nodiscard]] static Loaded Load(std::span<const std::byte> file, const LoadOptions& options);

    [[nodiscard]] int NumModels() const noexcept { return static_cast<int>(geometry_.models.size()); }
    [[nodiscard]] Bounds ModelBounds(int model) const noexcept;
    // the contents of every brush and patch of a brush model (the world's model 0: none)
    [[nodiscard]] contentsFlags_t ModelContents(int model) const noexcept;
    // the entities' text of the file, as it is written there
    [[nodiscard]] std::string_view EntityString() const noexcept { return entityString_; }

    // the box swept through a model: model 0 (the world, or a sub-BSP's architecture) through its hierarchy, the
    // others through their brushes;
    // a sweep that starts where it ends, as a point, tests whether the point is inside. Of the brushes and patches hit
    // at the same nearest fraction, the one whose face holds the box's centre there wins, then the lowest number; the
    // box starts in solid if it starts in any of them: the result never depends on the order they are tested in
    void Trace(traceResult_t& trace, int model, const Sweep& sweep) const noexcept;
    // the same through a model placed and turned: the segment is turned into the model's frame, the box is not
    // (turning it would make the brushes' bevels wrong), and the plane hit is turned back
    void TransformedTrace(traceResult_t& trace, int model, const Sweep& sweep, const Placement& placement) const noexcept;

    // the contents of every brush of a model that holds the point
    [[nodiscard]] contentsFlags_t PointContents(const Vec3& point, int model) const noexcept;
    [[nodiscard]] contentsFlags_t TransformedPointContents(const Vec3& point, int model, const Placement& placement) const noexcept;

    // the world's leaf that holds a point
    [[nodiscard]] int PointLeaf(const Vec3& point) const noexcept;
    // the world's leaves a box touches, as many as list holds
    [[nodiscard]] BoxLeafsResult BoxLeafs(const Bounds& box, std::span<int> list) const noexcept;
    [[nodiscard]] int NumLeafs() const noexcept { return static_cast<int>(geometry_.leafs.size()); }
    [[nodiscard]] int LeafCluster(int leaf) const noexcept;
    [[nodiscard]] int LeafArea(int leaf) const noexcept;

    // the clusters a cluster sees, a bit each; a cluster out of the map, or a map without visibility: the first row
    [[nodiscard]] std::span<const std::uint8_t> ClusterVisibility(int cluster) const noexcept;

    [[nodiscard]] int NumAreas() const noexcept { return static_cast<int>(areas_.size()); }
    // a door between two areas opened or closed (doors count: two doors open between the same areas need both closed);
    // false when the areas were closed more often than opened
    [[nodiscard]] bool AdjustAreaPortalState(int area1, int area2, bool open) noexcept;
    [[nodiscard]] bool AreasConnected(int area1, int area2) const noexcept;
    // a bit for each area connected to area (-1: every area) ORed into buffer; returns the bytes the bits take
    int WriteAreaBits(std::span<std::uint8_t> buffer, int area) const noexcept;

    // for the debug drawing: the brushes and patches of a model whose bounds touch the box and whose contents are in
    // mask, each once (the world's through its BSP tree, the others from their own list), appended to out
    void Primitives(int model, const Bounds& box, contentsFlags_t mask, std::vector<Primitive>& out) const;
    [[nodiscard]] contentsFlags_t PrimitiveContents(Primitive primitive) const noexcept;
    // for the debug drawing: the boxes of model 0's hierarchy that touch the box, every node's children with their
    // depth, appended to out
    void HierarchyBoxes(const Bounds& box, std::vector<HierarchyBox>& out) const;

private:
    struct Area {
        int floodnum = 0;
        int floodvalid = 0;
    };

    void FloodArea(int areaNum, int floodnum) noexcept;
    void FloodAreaConnections() noexcept;

    detail::Geometry geometry_;
    int numClusters_ = 0;
    int clusterBytes_ = 0;
    std::vector<std::uint8_t> visibility_;
    bool vised_ = false; // false: one row of 255, every cluster sees every other
    std::string entityString_;
    std::vector<Area> areas_;
    std::vector<int> areaPortals_; // numAreas * numAreas: how many doors are open between two areas
    int floodvalid_ = 0;

    friend struct Loader;
    friend class DebugMesh;
    friend struct Oracle;
};

// a map read: the clip map or why the file was refused, and what was said on the way
struct Loaded {
    std::expected<ClipMap, std::string> map;
    std::vector<Message> messages;
};

// the box an entity without a brush model is traced as, its six sides on the box's faces
class BoxModel {
public:
    BoxModel();

    void SetBounds(const Vec3& mins, const Vec3& maxs) noexcept;
    [[nodiscard]] Bounds GetBounds() const noexcept { return geometry_.models[0].bounds; }
    [[nodiscard]] static contentsFlags_t Contents() noexcept { return contentsFlags_t::CONTENTS_BODY; }

    void Trace(traceResult_t& trace, const Sweep& sweep) const noexcept;
    // the box is never turned: only its origin counts
    void TransformedTrace(traceResult_t& trace, const Sweep& sweep, const Placement& placement) const noexcept;
    [[nodiscard]] contentsFlags_t PointContents(const Vec3& point) const noexcept;
    [[nodiscard]] contentsFlags_t TransformedPointContents(const Vec3& point, const Placement& placement) const noexcept;

private:
    detail::Geometry geometry_;

    friend struct Oracle;
};

} // namespace collision_part5
