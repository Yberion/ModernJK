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

// The models of an entity skinned for a Ghoul2 test, kept for the pose they were skinned in (ghoul2::SkinCache): a
// test of an entity already tested in that pose (the saber's traces test the same target up to 5 times an instant)
// reads them instead of skinning its models again. The three games' renderers compile it.

#include <ghoul2/G2_trace.h>

#include <shared/ghoul2/skin_cache.h>

#include <cstddef>
#include <span>
#include <unordered_map>
#include <vector>

namespace {

// the skinned surfaces laid out in a cache's storage, as the mini heap lays them out in its own
class StorageHeap final : public IHeapAllocator {
public:
    explicit StorageHeap(std::span<std::byte> storage) : storage_(storage) {}

    void ResetHeap() override { used_ = 0; }

    char* MiniHeapAlloc(int size) override
    {
        // aligned for the tables of pointers the surfaces' vertices are reached through
        const std::size_t start = (used_ + alignof(std::max_align_t) - 1) & ~(alignof(std::max_align_t) - 1);
        if (size < 0 || start + static_cast<std::size_t>(size) > storage_.size()) {
            return nullptr;
        }
        used_ = start + static_cast<std::size_t>(size);
        return reinterpret_cast<char*>(storage_.data() + start);
    }

private:
    std::span<std::byte> storage_;
    std::size_t used_ = 0;
};

// a model's table of its surfaces' vertices, as the tree's CGhoul2Info holds it
using VertsTable = decltype(CGhoul2Info::mTransformedVertsArray);

struct EntityPose {
    ghoul2::SkinCache cache;
    std::vector<VertsTable> tables; // each model's table of its surfaces' vertices, in the cache's storage
};

// by the handle of the entity's models (CGhoul2Info_v::Handle)
std::unordered_map<int, EntityPose> s_poses;

template <typename T> void AppendBytes(std::vector<std::byte>& key, const T& value)
{
    const auto* bytes = reinterpret_cast<const std::byte*>(&value);
    key.insert(key.end(), bytes, bytes + sizeof(T));
}

template <typename T> void AppendList(std::vector<std::byte>& key, const std::vector<T>& list)
{
    AppendBytes(key, list.size());
    const auto* bytes = reinterpret_cast<const std::byte*>(list.data());
    key.insert(key.end(), bytes, bytes + (list.size() * sizeof(T)));
}

// everything the skinning of the models depends on: the instant, the scale asked, the models' files (their
// generation: a file freed and another read in its place), each model and its overrides of bones, surfaces and bolts
// (a model bolted to another follows its bolt). A copy of the lists' bytes, so that a change of any field gives another
// pose
void PoseKey(std::vector<std::byte>& key, CGhoul2Info_v& ghoul2, int frameNum, const vec3_t scale)
{
    key.clear();
    AppendBytes(key, frameNum);
    AppendBytes(key, R_ModelGeneration());
    AppendBytes(key, scale[0]);
    AppendBytes(key, scale[1]);
    AppendBytes(key, scale[2]);
    AppendBytes(key, ghoul2.size());
    for (int i = 0; i < ghoul2.size(); i++) {
        const CGhoul2Info& g = ghoul2[i];
        AppendBytes(key, g.mValid);
        AppendBytes(key, g.currentModel);
        AppendBytes(key, g.aHeader);
        AppendBytes(key, g.mModelindex);
        AppendBytes(key, g.mModelBoltLink);
        AppendBytes(key, g.mSurfaceRoot);
        AppendBytes(key, g.mLodBias);
        AppendBytes(key, g.mNewOrigin);
        AppendBytes(key, g.mFlags);
        AppendList(key, g.mBlist);
        AppendList(key, g.mSlist);
        AppendList(key, g.mBltlist);
    }
}

// the bytes the models' tables and skinned surfaces take at the levels of detail the test decides, alignment included
std::size_t StorageSize(CGhoul2Info_v& ghoul2)
{
    constexpr std::size_t ALIGN = alignof(std::max_align_t);
    std::size_t size = 0;
    for (int i = 0; i < ghoul2.size(); i++) {
        CGhoul2Info& g = ghoul2[i];
        if (!g.mValid) {
            continue;
        }
        const int lod = G2_DecideTraceLod(g, G2_TRACE_LOD);
        // the mesh's header, which each surface points back to
        const auto* first = static_cast<const mdxmSurface_t*>(G2_FindSurface(const_cast<model_s*>(g.currentModel), 0, lod));
        const auto* header = reinterpret_cast<const mdxmHeader_t*>(reinterpret_cast<const byte*>(first) + first->ofsHeader);
        const int numSurfaces = header->numSurfaces;
        size += (static_cast<std::size_t>(numSurfaces) * sizeof(*g.mTransformedVertsArray)) + ALIGN;
        // each surface's vertices, and its box and its tree's boxes at the traces' level of detail
        const std::vector<ghoul2::TriangleTree>* trees = lod == G2_TRACE_LOD ? G2_TriangleTrees(header) : nullptr;
        for (int s = 0; s < numSurfaces; s++) {
            const auto* surface = static_cast<const mdxmSurface_t*>(G2_FindSurface(const_cast<model_s*>(g.currentModel), s, lod));
            size += G2_SkinnedVerticesBytes(surface->numVerts) + ALIGN;
            if (trees) {
                size += G2_SURFACE_BOUNDS_BYTES + ((*trees)[static_cast<std::size_t>(surface->thisSurfaceIndex)].Nodes().size() * sizeof(ghoul2::TreeBoxes));
            }
        }
    }
    return size;
}

} // namespace

void G2_TransformModelForTrace(CGhoul2Info_v& ghoul2, const int frameNum, vec3_t scale)
{
    // a skeleton smoothed over the frames (the client's, the single player's) is skinned at every test, into storage of
    // its size: at the traces' level of detail a model with its trees' boxes may need more than the engine's mini heap
    bool cacheable = ghoul2.Handle() != 0;
    for (int i = 0; i < ghoul2.size() && cacheable; i++) {
        const CGhoul2Info& g = ghoul2[i];
        cacheable = !g.mValid || !G2_BoneCacheSmoothing(g);
    }
    if (!cacheable) {
        static std::vector<std::byte> scratch;
        scratch.resize(StorageSize(ghoul2));
        StorageHeap heap(scratch);
        G2_SkinModelForTrace(ghoul2, frameNum, scale, &heap);
        return;
    }

    static std::vector<std::byte> key;
    PoseKey(key, ghoul2, frameNum, scale);
    EntityPose& pose = s_poses[ghoul2.Handle()];
    if (pose.cache.Holds(key)) {
        for (int i = 0; i < ghoul2.size(); i++) {
            CGhoul2Info& g = ghoul2[i];
            if (g.mValid) {
                g.mMeshFrameNum = frameNum;
                g.mTransformedVertsArray = pose.tables[static_cast<std::size_t>(i)];
            }
        }
        return;
    }

    StorageHeap heap(pose.cache.Keep(key, StorageSize(ghoul2)));
    G2_SkinModelForTrace(ghoul2, frameNum, scale, &heap);
    pose.tables.assign(static_cast<std::size_t>(ghoul2.size()), nullptr);
    for (int i = 0; i < ghoul2.size(); i++) {
        pose.tables[static_cast<std::size_t>(i)] = ghoul2[i].mTransformedVertsArray;
    }
}

void G2_ForgetSkinnedModels(int handle)
{
    s_poses.erase(handle);
}
