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

// The entities' sectors (src/shared/collision/sectors.h): the order of a query's list, the boxes that meet, a full list,
// and links, unlinks and queries drawn at random against Quake 3's lists (each node's entities in a list, the newest at
// its head, the boxes tested one by one), the same entities in the same order.
#include "collision.h"

#include <check.h>

#include <shared/collision/sectors.h>
#include <shared/qcommon/q_rand.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace {

using collision::Bounds;

// the world of the tests: longer in x, so that the root splits x at 0, its children y at 0
constexpr Bounds WORLD{.mins = {-1024, -512, -256}, .maxs = {1024, 512, 256}};

Bounds Cube(float x, float y, float z, float half)
{
    return {.mins = {x - half, y - half, z - half}, .maxs = {x + half, y + half, z + half}};
}

std::vector<int> Query(const collision::EntitySectors& sectors, const Bounds& box)
{
    std::array<int, 64> list{};
    const collision::SectorQuery found = sectors.Query(box, list);
    CHECK(!found.full);
    return {list.begin(), list.begin() + found.count};
}

// Quake 3's world sectors as SV_CreateworldSector, SV_LinkEntity, SV_UnlinkEntity and SV_AreaEntities_r write them
class Reference {
public:
    Reference(const Bounds& world, int depth, int entities) : nodeOf_(static_cast<std::size_t>(entities), NONE) { Create(depth, world); }

    void Link(int entity, const Bounds& box)
    {
        Unlink(entity);
        std::size_t at = 0;
        while (nodes_[at].axis != NONE) {
            const Node& node = nodes_[at];
            if (box.mins[node.axis] > node.dist)
                at = node.children[0];
            else if (box.maxs[node.axis] < node.dist)
                at = node.children[1];
            else
                break;
        }
        nodes_[at].entities.insert(nodes_[at].entities.begin(), entity);
        boxes_[static_cast<std::size_t>(entity)] = box;
        nodeOf_[static_cast<std::size_t>(entity)] = at;
    }
    void Unlink(int entity)
    {
        std::size_t& of = nodeOf_[static_cast<std::size_t>(entity)];
        if (of == NONE) {
            return;
        }
        std::vector<int>& list = nodes_[of].entities;
        std::erase(list, entity);
        of = NONE;
    }
    std::vector<int> Query(const Bounds& box) const
    {
        std::vector<int> list;
        Walk(0, box, list);
        return list;
    }

private:
    static constexpr std::size_t NONE = std::numeric_limits<std::size_t>::max();
    struct Node {
        std::size_t axis = NONE;
        float dist = 0;
        std::array<std::size_t, 2> children{};
        std::vector<int> entities;
    };
    std::size_t Create(int depth, const Bounds& box)
    {
        const std::size_t index = nodes_.size();
        nodes_.emplace_back();
        if (depth == 0) {
            return index;
        }
        const std::size_t axis = box.maxs[0] - box.mins[0] > box.maxs[1] - box.mins[1] ? 0 : 1;
        const auto dist = static_cast<float>(0.5 * (box.maxs[axis] + box.mins[axis]));
        Bounds above = box;
        Bounds below = box;
        above.mins[axis] = dist;
        below.maxs[axis] = dist;
        const std::size_t first = Create(depth - 1, above);
        const std::size_t second = Create(depth - 1, below);
        nodes_[index] = {.axis = axis, .dist = dist, .children = {first, second}, .entities = {}};
        return index;
    }
    void Walk(std::size_t at, const Bounds& box, std::vector<int>& list) const
    {
        const Node& node = nodes_[at];
        for (const int entity : node.entities) {
            const Bounds& e = boxes_[static_cast<std::size_t>(entity)];
            if (e.mins[0] > box.maxs[0] || e.mins[1] > box.maxs[1] || e.mins[2] > box.maxs[2] || e.maxs[0] < box.mins[0] || e.maxs[1] < box.mins[1] ||
                e.maxs[2] < box.mins[2]) {
                continue;
            }
            list.push_back(entity);
        }
        if (node.axis == NONE) {
            return;
        }
        if (box.maxs[node.axis] > node.dist)
            Walk(node.children[0], box, list);
        if (box.mins[node.axis] < node.dist)
            Walk(node.children[1], box, list);
    }

    std::vector<Node> nodes_;
    std::vector<std::size_t> nodeOf_;
    std::array<Bounds, 256> boxes_{};
};

// the tree's order: a node's entities from the newest, then the half above its split, then the half below; an entity
// across a split kept at the node that splits it
void TestOrder()
{
    collision::EntitySectors sectors;
    sectors.Clear(WORLD, {.depth = 2, .entities = 16});
    CHECK(sectors.NumNodes() == 7);
    sectors.Link(1, Cube(-500, -200, 0, 8)); // below x = 0, below y = 0: the last leaf
    sectors.Link(2, Cube(500, 200, 0, 8));   // above both: the first leaf
    sectors.Link(3, Cube(0, 300, 0, 8));     // across x = 0: the root
    sectors.Link(4, Cube(500, -200, 0, 8));  // above x, below y
    sectors.Link(5, Cube(-10, -100, 0, 20)); // across x = 0: the root, after 3
    sectors.Link(6, Cube(500, 0, 0, 8));     // across y = 0 above x: the root's first child
    CHECK(Query(sectors, WORLD) == std::vector<int>({5, 3, 6, 2, 4, 1}));
    CHECK(sectors.CountAt(0) == 2);
    CHECK(sectors.CountAt(1) == 1);

    // unlinked, the others' order kept; linked again, the newest of its node
    sectors.Unlink(5);
    CHECK(!sectors.IsLinked(5));
    CHECK(Query(sectors, WORLD) == std::vector<int>({3, 6, 2, 4, 1}));
    sectors.Link(5, Cube(-10, -100, 0, 20));
    sectors.Link(3, Cube(0, 300, 0, 8));
    CHECK(Query(sectors, WORLD) == std::vector<int>({3, 5, 6, 2, 4, 1}));
    // an entity moved to another node
    sectors.Link(3, Cube(-500, -200, 40, 8));
    CHECK(Query(sectors, WORLD) == std::vector<int>({5, 6, 2, 4, 3, 1}));
    sectors.Unlink(3);
    sectors.Unlink(3); // not linked: nothing
    CHECK(Query(sectors, WORLD) == std::vector<int>({5, 6, 2, 4, 1}));
}

// the boxes that meet: a face on a face does, the next float away does not; a point on a corner does
void TestMeets()
{
    collision::EntitySectors sectors;
    sectors.Clear(WORLD, {.depth = 4, .entities = 4});
    sectors.Link(0, {.mins = {10, 10, 10}, .maxs = {20, 20, 20}});
    CHECK(Query(sectors, {.mins = {20, 0, 0}, .maxs = {30, 30, 30}}) == std::vector<int>({0}));
    const float past = std::nextafter(20.0F, 30.0F);
    CHECK(Query(sectors, {.mins = {past, 0, 0}, .maxs = {30, 30, 30}}).empty());
    CHECK(Query(sectors, {.mins = {0, 0, 0}, .maxs = {10, 10, 10}}) == std::vector<int>({0}));
    CHECK(Query(sectors, {.mins = {20, 20, 20}, .maxs = {20, 20, 20}}) == std::vector<int>({0}));
    CHECK(Query(sectors, {.mins = {0, 0, 21}, .maxs = {30, 30, 30}}).empty());
}

// a list too short: the first entities in the tree's order, and the query says more met
void TestFull()
{
    collision::EntitySectors sectors;
    sectors.Clear(WORLD, {.depth = 4, .entities = 8});
    for (int i = 0; i < 6; i++) {
        sectors.Link(i, Cube(100, 100, 0, 8)); // the same leaf, more than a block of four
    }
    std::array<int, 5> list{};
    const collision::SectorQuery found = sectors.Query(WORLD, list);
    CHECK(found.full && found.count == 5);
    CHECK(list == (std::array<int, 5>{5, 4, 3, 2, 1}));
    std::array<int, 6> all{};
    const collision::SectorQuery every = sectors.Query(WORLD, all);
    CHECK(!every.full && every.count == 6);
    const collision::SectorQuery none = sectors.Query(WORLD, std::span<int>());
    CHECK(none.full && none.count == 0);
}

// links, unlinks and queries drawn at random, the lists the reference's: entities crowded in a corner of the world so
// that nodes hold several blocks, boxes small and large, some across the world, a coordinate not a number now and then
void TestAgainstReference()
{
    constexpr int ENTITIES = 256;
    constexpr int DEPTH = 4;
    collision::EntitySectors sectors;
    sectors.Clear(WORLD, {.depth = DEPTH, .entities = ENTITIES});
    Reference reference(WORLD, DEPTH, ENTITIES);
    qrand_t rng{};
    Q_RandSeed(&rng, 58);
    const auto randomBox = [&]() {
        const bool crowded = Q_RandInt(&rng, 0, 1) == 0;
        const float x = crowded ? Q_RandFloat(&rng, 0, 64) : Q_RandFloat(&rng, -1100, 1100);
        const float y = crowded ? Q_RandFloat(&rng, 0, 64) : Q_RandFloat(&rng, -600, 600);
        const float z = Q_RandFloat(&rng, -300, 300);
        const int size = Q_RandInt(&rng, 0, 9);
        const float half = size == 0 ? 0.0F : size < 7 ? Q_RandFloat(&rng, 1, 64) : Q_RandFloat(&rng, 64, 2048);
        Bounds box = Cube(x, y, z, half);
        if (Q_RandInt(&rng, 0, 999) == 0) {
            box.mins[static_cast<std::size_t>(Q_RandInt(&rng, 0, 2))] = std::numeric_limits<float>::quiet_NaN();
        }
        return box;
    };
    std::array<int, ENTITIES> list{};
    int differences = 0;
    for (int step = 0; step < 100000; step++) {
        const int kind = Q_RandInt(&rng, 0, 9);
        const int entity = Q_RandInt(&rng, 0, ENTITIES - 1);
        if (kind < 4) {
            const Bounds box = randomBox();
            sectors.Link(entity, box);
            reference.Link(entity, box);
        }
        else if (kind < 5) {
            sectors.Unlink(entity);
            reference.Unlink(entity);
        }
        else {
            const Bounds box = randomBox();
            const collision::SectorQuery found = sectors.Query(box, list);
            const std::vector<int> expected = reference.Query(box);
            if (found.full || std::vector<int>(list.begin(), list.begin() + found.count) != expected) {
                differences++;
            }
        }
    }
    CHECK(differences == 0);
}

} // namespace

void RunSectorTests()
{
    TestOrder();
    TestMeets();
    TestFull();
    TestAgainstReference();
}
