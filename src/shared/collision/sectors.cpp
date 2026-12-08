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

// sectors.cpp -- the server's entities by where their boxes are (sectors.h): Quake 3's world sectors
// (SV_CreateworldSector, SV_LinkEntity, SV_UnlinkEntity, SV_AreaEntities_r), their tree, their order and their test of
// two boxes kept, each node's boxes copied four to a block in place of a list through the game's entities.

#include "sectors.h"
#include "vector.h"

#include <bit>
#include <cassert>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

#if defined(__x86_64__) || defined(_M_X64)
#include <emmintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#error "the entities' sectors need SSE2 or NEON"
#endif

namespace collision {

namespace {

#if defined(__x86_64__) || defined(_M_X64)
using Lanes = __m128;
#else
using Lanes = float32x4_t;
#endif

constexpr std::size_t LANES = 4;

[[nodiscard]] Lanes Broadcast(float value) noexcept
{
#if defined(__x86_64__) || defined(_M_X64)
    return _mm_set1_ps(value);
#else
    return vdupq_n_f32(value);
#endif
}

} // namespace

// a query's box, each coordinate also in the four lanes, and its list
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wignored-attributes" // the vector types' alignment, kept by std::array's member
#endif
struct EntitySectors::QueryState {
    Bounds box;
    std::array<Lanes, 3> mins{};
    std::array<Lanes, 3> maxs{};
    std::span<int> list;
    std::size_t count = 0;
    bool full = false;
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace {

// the lanes of a block whose box meets the query's, a bit each: none of its absmin above the query's maxs and none of
// its absmax below the query's mins, the test of two boxes Quake 3's SV_AreaEntities_r makes on each entity
template <typename Block, typename State> [[nodiscard]] unsigned BlockMeets(const Block& block, const State& state) noexcept
{
#if defined(__x86_64__) || defined(_M_X64)
    __m128 out = _mm_cmpgt_ps(_mm_load_ps(block.bounds[0].data()), state.maxs[0]);
    out = _mm_or_ps(out, _mm_cmpgt_ps(_mm_load_ps(block.bounds[1].data()), state.maxs[1]));
    out = _mm_or_ps(out, _mm_cmpgt_ps(_mm_load_ps(block.bounds[2].data()), state.maxs[2]));
    out = _mm_or_ps(out, _mm_cmplt_ps(_mm_load_ps(block.bounds[3].data()), state.mins[0]));
    out = _mm_or_ps(out, _mm_cmplt_ps(_mm_load_ps(block.bounds[4].data()), state.mins[1]));
    out = _mm_or_ps(out, _mm_cmplt_ps(_mm_load_ps(block.bounds[5].data()), state.mins[2]));
    return ~static_cast<unsigned>(_mm_movemask_ps(out)) & 15U;
#else
    static constexpr std::array<std::uint32_t, 4> bits{1, 2, 4, 8};
    uint32x4_t out = vcgtq_f32(vld1q_f32(block.bounds[0].data()), state.maxs[0]);
    out = vorrq_u32(out, vcgtq_f32(vld1q_f32(block.bounds[1].data()), state.maxs[1]));
    out = vorrq_u32(out, vcgtq_f32(vld1q_f32(block.bounds[2].data()), state.maxs[2]));
    out = vorrq_u32(out, vcltq_f32(vld1q_f32(block.bounds[3].data()), state.mins[0]));
    out = vorrq_u32(out, vcltq_f32(vld1q_f32(block.bounds[4].data()), state.mins[1]));
    out = vorrq_u32(out, vcltq_f32(vld1q_f32(block.bounds[5].data()), state.mins[2]));
    return ~vaddvq_u32(vandq_u32(out, vld1q_u32(bits.data()))) & 15U;
#endif
}

} // namespace

std::size_t EntitySectors::Create(int depth, const Bounds& box)
{
    const std::size_t index = nodes_.size();
    nodes_.emplace_back();
    if (depth == 0) {
        return index;
    }
    // split across the longer side, at its middle: the sum in floats halved exactly, as Quake 3 computes it
    const std::size_t axis = box.maxs[0] - box.mins[0] > box.maxs[1] - box.mins[1] ? 0 : 1;
    const float dist = 0.5F * (box.maxs[axis] + box.mins[axis]);
    Bounds above = box;
    Bounds below = box;
    above.mins[axis] = dist;
    below.maxs[axis] = dist;
    const std::size_t first = Create(depth - 1, above);
    const std::size_t second = Create(depth - 1, below);
    Node& node = nodes_[index];
    node.leaf = false;
    node.axis = axis;
    node.dist = dist;
    node.children = {first, second};
    return index;
}

void EntitySectors::Clear(const Bounds& world, Size size)
{
    const int depth = size.depth;
    const int entities = size.entities;
    assert(depth >= 0 && entities >= 0);
    nodes_.clear();
    Create(depth, world);
    nodeOf_.assign(static_cast<std::size_t>(entities), std::nullopt);
}

void EntitySectors::Link(int entity, const Bounds& box)
{
    assert(entity >= 0 && static_cast<std::size_t>(entity) < nodeOf_.size() && !nodes_.empty());
    Unlink(entity);
    std::size_t at = 0;
    for (;;) {
        const Node& node = nodes_[at];
        if (node.leaf) {
            break;
        }
        if (box.mins[node.axis] > node.dist) {
            at = node.children[0];
        }
        else if (box.maxs[node.axis] < node.dist) {
            at = node.children[1];
        }
        else {
            break; // crosses the split
        }
    }
    Node& node = nodes_[at];
    if (node.count % LANES == 0) {
        node.blocks.emplace_back();
    }
    Block& block = node.blocks[node.count / LANES];
    const std::size_t lane = node.count % LANES;
    for (std::size_t i = 0; i < 3; i++) {
        block.bounds[i][lane] = box.mins[i];
        block.bounds[i + 3][lane] = box.maxs[i];
    }
    block.entities[lane] = entity;
    node.count++;
    nodeOf_[static_cast<std::size_t>(entity)] = at;
}

void EntitySectors::Unlink(int entity) noexcept
{
    if (entity < 0 || static_cast<std::size_t>(entity) >= nodeOf_.size()) {
        return;
    }
    std::optional<std::size_t>& of = nodeOf_[static_cast<std::size_t>(entity)];
    if (!of) {
        return;
    }
    Node& node = nodes_[*of];
    of.reset();
    // the entities linked after it each moved one lane back
    std::size_t i = 0;
    while (node.blocks[i / LANES].entities[i % LANES] != entity) {
        i++;
    }
    for (; i + 1 < node.count; i++) {
        Block& to = node.blocks[i / LANES];
        const Block& from = node.blocks[(i + 1) / LANES];
        for (std::size_t k = 0; k < 6; k++) {
            to.bounds[k][i % LANES] = from.bounds[k][(i + 1) % LANES];
        }
        to.entities[i % LANES] = from.entities[(i + 1) % LANES];
    }
    node.count--;
    if (node.count % LANES == 0) {
        node.blocks.pop_back();
    }
}

bool EntitySectors::IsLinked(int entity) const noexcept
{
    return entity >= 0 && static_cast<std::size_t>(entity) < nodeOf_.size() && nodeOf_[static_cast<std::size_t>(entity)].has_value();
}

bool EntitySectors::Walk(std::size_t at, QueryState& state) const noexcept
{
    const Node& node = nodes_[at];
    // the newest first: the last block from its last lane in use, then each block before it from its fourth
    for (std::size_t b = node.blocks.size(); b-- > 0;) {
        const Block& block = node.blocks[b];
        unsigned meets = BlockMeets(block, state);
        if (b + 1 == node.blocks.size()) {
            meets &= (1U << (node.count - (b * LANES))) - 1;
        }
        while (meets != 0) {
            const auto lane = static_cast<unsigned>(std::bit_width(meets) - 1);
            meets &= ~(1U << lane);
            if (state.count == state.list.size()) {
                state.full = true;
                return false;
            }
            state.list[state.count++] = block.entities[static_cast<std::size_t>(lane)];
        }
    }
    if (node.leaf) {
        return true;
    }
    if (state.box.maxs[node.axis] > node.dist && !Walk(node.children[0], state)) {
        return false;
    }
    if (state.box.mins[node.axis] < node.dist && !Walk(node.children[1], state)) {
        return false;
    }
    return true;
}

SectorQuery EntitySectors::Query(const Bounds& box, std::span<int> list) const noexcept
{
    QueryState state{.box = box, .mins = {}, .maxs = {}, .list = list, .count = 0, .full = false};
    for (std::size_t i = 0; i < 3; i++) {
        state.mins[i] = Broadcast(box.mins[i]);
        state.maxs[i] = Broadcast(box.maxs[i]);
    }
    if (!nodes_.empty()) {
        Walk(0, state);
    }
    return {.count = static_cast<int>(state.count), .full = state.full};
}

} // namespace collision
