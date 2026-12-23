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

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace collision {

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
    // Jedi Outcast's: a brush whose shader is slick is not solid, its other contents kept (the swamp's water of
    // yavin_swamp, which cuts the visible sets and lets the player through)
    bool slickBrushesNotSolid = false;
};

enum class MessageLevel {
    DEVELOPER, // printed with developer only
    WARNING,
    SEVERE, // an error that stops nothing (not ERROR, which <wingdi.h> defines as a macro)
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

// clusters, a bit each over the bytes from the lowest one's to the highest one's: the clusters of an entity linked
// across more than a server keeps one by one, tested against a row of the visible set (ClipMap::ClusterVisibility)
class ClusterSet {
public:
    // the set's clusters, each at least 0, repeated or not; its memory kept from one assignment to the next
    void Assign(std::span<const int> clusters);
    // whether a cluster of the set is visible in the row (a bit per cluster of the map)
    [[nodiscard]] bool Meets(std::span<const std::uint8_t> row) const noexcept;

private:
    std::size_t first_ = 0;          // the row's byte that holds the lowest cluster
    std::vector<std::uint8_t> bits_; // the row's bytes from first_ on
};

struct Loaded;
class TurnedModels;

namespace detail {
struct ModelShape;
} // namespace detail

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
    // box starts in solid if it starts in any of them: the result never depends on the order they are tested in. The
    // trace's contents are those of what it hits and of everything the box starts in; details, when given, the latter
    // alone, the hit's face test and how deep the box starts, for a caller that merges several traces (traceDetails_t)
    void Trace(traceResult_t& trace, int model, const Sweep& sweep, traceDetails_t* details = nullptr) const noexcept;
    // the same, with the contents of everything the box starts in alone, without the hit's face test: what a caller
    // that merges several traces reads of the world's
    void Trace(traceResult_t& trace, int model, const Sweep& sweep, contentsFlags_t& startContents) const noexcept;
    // the same through a model placed at an origin and turned by angles: a turned model through its copy turned to the
    // world's axes, which turned keeps (TurnedModel), the box not turned; the plane hit written in the world's frame
    void TransformedTrace(traceResult_t& trace, int model, const Sweep& sweep, const Placement& placement, TurnedModels& turned,
                          traceDetails_t* details = nullptr) const;

    // the contents of every brush of a model that holds the point
    [[nodiscard]] contentsFlags_t PointContents(const Vec3& point, int model) const noexcept;
    // a turned model's through its copy, as the traces
    [[nodiscard]] contentsFlags_t TransformedPointContents(const Vec3& point, int model, const Placement& placement, TurnedModels& turned) const;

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
    // how many doors are open between each two areas, NumAreas() by NumAreas(), for a saved game
    [[nodiscard]] std::span<const int> AreaPortals() const noexcept { return areaPortals_; }
    // the doors' counts a saved game kept, as many as AreaPortals() gives, and the areas joined again by them
    void SetAreaPortals(std::span<const int> counts) noexcept;
    // every door closed, as after the map's load (the same map loaded again)
    void CloseAreaPortals() noexcept;
    // the contents of every brush and patch of the file, the brush models' included
    [[nodiscard]] contentsFlags_t AllContents() const noexcept;
    // a bit for each area connected to area ORed into buffer; returns the bytes the bits take
    [[nodiscard]] int WriteAreaBits(std::span<std::uint8_t> buffer, int area) const noexcept;
    // a bit for every area, for a point in none (a solid leaf); returns the bytes the bits take
    [[nodiscard]] int WriteAllAreaBits(std::span<std::uint8_t> buffer) const noexcept;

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

    // an area flooded into, and the number its region's areas take
    struct AreaFlood {
        int area = 0;
        int number = 0;
    };
    void FloodArea(AreaFlood flood) noexcept;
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
    // the surface flags of noshader, the shader the map's compiler gives its bevels; none in a map without it
    surfaceFlags_t bevelSurfaceFlags_ = surfaceFlags_t::SURF_NONE;

    ClipMap() = default; // made by Load alone: a clip map is a map loaded

    friend class Loader;
    friend class DebugMesh;
    friend struct Oracle;
    friend class TurnedModel;
};

// a model of a clip map turned to the world's axes by angles (pitch, yaw, roll in degrees), about its origin, so that a
// box aligned with the axes is swept through it exactly (turning the segment instead, as Quake 3 did, sweeps a box
// turned the other way, and the brushes' bevels, made for the model's axes, no longer close it): each brush's sides
// turned and every bevel the separating axes ask for made again from its corners, the compiler's own left out, so that
// the brush moved out by the box is exactly their Minkowski sum; each patch's facets turned and their bevels made again
// by the engine's rules; a sub-BSP's architecture through a hierarchy of its own. The planes are kept in double, never
// rounded to floats. A caller keeps its copies in TurnedModels. For example:
//
//     collision::TurnedModels turned;
//     map.TransformedTrace(trace, door, sweep, {.origin = doorOrigin, .angles = {0, 45, 0}}, turned);
class TurnedModel {
public:
    // the key of the constructor that takes a model's shape built already, which TurnedModels alone makes
    class Key {
        Key() = default;
        friend class TurnedModel;
        friend class TurnedModels;
    };

    TurnedModel(const ClipMap& map, int model, const Vec3& angles);
    // the copy of a model whose shape, the part that does not depend on the angles, is built already
    TurnedModel(Key key, const ClipMap& map, int model, const Vec3& angles, const detail::ModelShape& shape);

    [[nodiscard]] const Vec3& Angles() const noexcept { return angles_; }
    // what the copy's build said (a patch whose facets could not be turned keeps its old bevels)
    [[nodiscard]] const std::vector<Message>& Messages() const noexcept { return messages_; }

    // the sweep through the copy placed at origin, details as ClipMap's
    void Trace(traceResult_t& trace, const Sweep& sweep, const Vec3& origin, traceDetails_t* details = nullptr) const noexcept;
    [[nodiscard]] contentsFlags_t PointContents(const Vec3& point, const Vec3& origin) const noexcept;

private:
    // the copy with a shape built for it alone, whose messages come first
    TurnedModel(const ClipMap& map, int model, const Vec3& angles, detail::ModelShape shape);
    // the part of a model's copies that does not depend on their angles
    [[nodiscard]] static detail::ModelShape ShapeOf(const ClipMap& map, int model);
    // a primitive of the copy by its number in the map
    [[nodiscard]] Primitive Original(Primitive copied) const noexcept;

    detail::Geometry geometry_;
    // each brush's and patch's number in the map, the copy's in the same order (the tie rule's)
    std::vector<int> brushes_;
    std::vector<int> patches_;
    Vec3 angles_{};
    std::vector<Message> messages_;

    friend struct Oracle;
    friend class TurnedModels;
};

// the copies a caller keeps of the models it traces turned: a few per model (a listen server's client and server each
// trace a moving model at its own angles), the least recently used built again when angles none of them has are asked
// for; the clip maps stay const. Cleared when a map it was given is freed or moved
class TurnedModels {
public:
    // defined where a model's shape is a complete type, which its unique_ptr deletes
    TurnedModels() noexcept;
    ~TurnedModels();
    TurnedModels(TurnedModels&&) noexcept;
    TurnedModels& operator=(TurnedModels&&) noexcept;
    TurnedModels(const TurnedModels&) = delete;
    TurnedModels& operator=(const TurnedModels&) = delete;

    [[nodiscard]] const TurnedModel& Get(const ClipMap& map, int model, const Vec3& angles);
    // whether a sweep, or a point (its start and its end), comes near the model placed there, whatever its angles: one that does not misses it, and asks for no
    // copy (a fan turns at every frame, and most traces are far from it)
    [[nodiscard]] bool MayReach(const ClipMap& map, int model, const Sweep& sweep, const Placement& placement);
    void Clear() noexcept;
    // what the copies built since the last call said
    [[nodiscard]] std::vector<Message> TakeMessages() noexcept { return std::exchange(messages_, {}); }

private:
    static constexpr std::size_t COPIES = 4;

    struct Copy {
        std::unique_ptr<TurnedModel> model;
        std::uint64_t used = 0; // when it was last asked for
    };
    struct Copies {
        const ClipMap* map = nullptr;
        int model = 0;
        std::unique_ptr<const detail::ModelShape> shape;
        std::array<Copy, COPIES> copies;
    };

    // a model's copies, its shape built the first time it is asked for
    [[nodiscard]] Copies& Of(const ClipMap& map, int model);

    std::vector<Copies> models_;
    std::uint64_t clock_ = 0;
    std::vector<Message> messages_;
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

    // its corners, and its contents: CONTENTS_BODY, as Quake 3 gave every box, or the entity's it stands for
    void SetBounds(const Vec3& mins, const Vec3& maxs, contentsFlags_t contents = contentsFlags_t::CONTENTS_BODY) noexcept;
    [[nodiscard]] Bounds GetBounds() const noexcept { return geometry_.models[0].bounds; }
    [[nodiscard]] contentsFlags_t Contents() const noexcept { return geometry_.brushes[0].contents; }

    // details as ClipMap's
    void Trace(traceResult_t& trace, const Sweep& sweep, traceDetails_t* details = nullptr) const noexcept;
    // the box is never turned: only its origin counts
    void TransformedTrace(traceResult_t& trace, const Sweep& sweep, const Placement& placement, traceDetails_t* details = nullptr) const noexcept;
    [[nodiscard]] contentsFlags_t PointContents(const Vec3& point) const noexcept;
    [[nodiscard]] contentsFlags_t TransformedPointContents(const Vec3& point, const Placement& placement) const noexcept;

private:
    detail::Geometry geometry_;

    friend struct Oracle;
};

} // namespace collision
