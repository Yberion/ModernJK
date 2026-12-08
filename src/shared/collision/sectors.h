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

// sectors.h -- the server's entities by where their boxes are, for the question "which entities may this box touch"
// (SV_AreaEntities: the entities a trace or a point's contents test, the game's EntitiesInBox): Quake 3's world
// sectors, an evenly split tree over the world's box, each entity kept at the deepest node that holds its box; each
// node keeps a copy of its entities' boxes, four to a block with each coordinate's four values together, so that a
// query tests four entities at once (SSE2 on x86-64, NEON on arm64) without reading the game's entities. For example:
//
//     collision::EntitySectors sectors;
//     sectors.Clear(worldBounds, {.depth = 4, .entities = MAX_GENTITIES});
//     sectors.Link(7, {.mins = {-15, -15, -24}, .maxs = {15, 15, 40}});
//     std::array<int, MAX_GENTITIES> list;
//     const collision::SectorQuery found = sectors.Query(moveBounds, list); // list[0 .. found.count): 7 if it meets

#include "vector.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace collision {

// what a query found: the entities written into its list, and whether more met the box than the list holds
struct SectorQuery {
    int count = 0;
    bool full = false;
};

class EntitySectors {
public:
    // the tree over the world's box: depth levels of nodes below the root, each node split across x or y (the longer
    // side of its box) at its middle; no entity linked; entities numbered from 0 to entities - 1
    // the tree's depth and the entities it can hold
    struct Size {
        int depth = 0;
        int entities = 0;
    };
    void Clear(const Bounds& world, Size size);
    // the entity linked with its box, at the first node whose split the box crosses or else at the leaf that holds it,
    // after the entities linked there before; unlinked first if it was linked
    void Link(int entity, const Bounds& box);
    // the entity unlinked, the order of the others kept; nothing if it was not linked
    void Unlink(int entity) noexcept;
    [[nodiscard]] bool IsLinked(int entity) const noexcept;
    // the linked entities whose box meets this one (a face touching a face meets), written into list in the tree's
    // order: a node before its children, the child above its split before the one below, a node's entities from the
    // newest linked; as many as list holds
    [[nodiscard]] SectorQuery Query(const Bounds& box, std::span<int> list) const noexcept;
    // the nodes, the root first and then each child's nodes in the order above, and the entities linked at one
    [[nodiscard]] int NumNodes() const noexcept { return static_cast<int>(nodes_.size()); }
    [[nodiscard]] int CountAt(int node) const noexcept
    {
        assert(node >= 0 && static_cast<std::size_t>(node) < nodes_.size());
        return static_cast<int>(nodes_[static_cast<std::size_t>(node)].count);
    }

private:
    // four entities' boxes: absmin's x, y and z then absmax's, each coordinate's four lanes together, and their numbers
    struct Block {
        alignas(16) std::array<std::array<float, 4>, 6> bounds{};
        std::array<int, 4> entities{};
    };
    struct Node {
        bool leaf = true;
        std::size_t axis = 0; // a split's
        float dist = 0;
        std::array<std::size_t, 2> children{}; // the half above dist, the half below it
        std::vector<Block> blocks;             // its entities in the order they were linked
        std::size_t count = 0;                 // the lanes of blocks in use, the last block's from its first
    };
    struct QueryState;

    std::size_t Create(int depth, const Bounds& box);
    // false when the list is full (state.full set): the walk stops
    bool Walk(std::size_t at, QueryState& state) const noexcept;

    std::vector<Node> nodes_;
    std::vector<std::optional<std::size_t>> nodeOf_; // each linked entity's node
};

} // namespace collision
