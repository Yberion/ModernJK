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

// A Ghoul2 skeleton's evaluation, written once for the engines: each result the engines' code before to the bit, the
// same operations in the same order, without a fused multiply-add (the project compiles with -ffp-contract=off and
// /fp:precise), the vector units doing four of them at once
#pragma once

#include <shared/qcommon/q_bone.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ghoul2 {

// a bone's 3 by 4 matrix, its last row (0 0 0 1) implied: the engines' own type, so that a matrix is read where it lies
using Bone = mdxaBone_t;

// a bone's matrix from its compressed quaternion and translation (mdxaCompQuatBone_t: seven 16-bit values), as
// MC_UnCompressQuat computed it
[[nodiscard]] Bone DecompressBone(std::span<const std::uint8_t, 14> compressed) noexcept;

// wa * a + wb * b, element by element, as the engines' loops over the matrices' twelve floats
[[nodiscard]] Bone BlendBones(float wa, const Bone& a, float wb, const Bone& b) noexcept;

// a * b, as Multiply_3x4Matrix computed it
[[nodiscard]] Bone MultiplyBones(const Bone& a, const Bone& b) noexcept;

// a skeleton's animation as its file stores it (mdxaHeader_t): for each frame and bone a 3-byte index into a pool of
// compressed bones of 14 bytes each
struct Animation {
    std::span<const std::uint8_t> indices; // from the frames' offset (ofsFrames) to the file's end
    std::span<const std::uint8_t> pool;    // from the compressed bones' offset (ofsCompBonePool) to the file's end
    int numBones = 0;
    int numFrames = 0;
};

// a bone's matrix at a frame of the animation, as the engines' UnCompressBone gave it
[[nodiscard]] Bone AnimationBone(const Animation& animation, int frame, int bone) noexcept;

// what a bone's override does: the engines' boneFlags_t bits the evaluation reads, with their values (the engines check
// them), on an unsigned type for the bitwise operations (ES.101 of the C++ Core Guidelines)
enum class OverrideFlags : std::uint32_t {
    None = 0,
    AnglesPreMultiply = 0x0001,
    AnglesPostMultiply = 0x0002,
    AnglesReplace = 0x0004,
    AnglesTotal = AnglesPreMultiply | AnglesPostMultiply | AnglesReplace,
    AnimOverride = 0x0008,
    AnimOverrideLoop = 0x0010,
    AnimOverrideFreeze = 0x0048, // its own bit with AnimOverride's
    AnimBlend = 0x0080,
};

[[nodiscard]] constexpr OverrideFlags operator&(OverrideFlags a, OverrideFlags b) noexcept
{
    return static_cast<OverrideFlags>(std::to_underlying(a) & std::to_underlying(b));
}

[[nodiscard]] constexpr OverrideFlags operator|(OverrideFlags a, OverrideFlags b) noexcept
{
    return static_cast<OverrideFlags>(std::to_underlying(a) | std::to_underlying(b));
}

[[nodiscard]] constexpr bool Any(OverrideFlags f) noexcept
{
    return f != OverrideFlags::None;
}

// a bone's override as the evaluation reads it (the engines' boneInfo_t), filled when the bone is evaluated
struct BoneOverride {
    OverrideFlags flags = OverrideFlags::None;
    // its own animation
    int startFrame = 0;
    int endFrame = 0; // the animation ends on endFrame + 1
    int startTime = 0;
    int pauseTime = 0; // 0 when it runs
    float animSpeed = 0.0f;
    // the blend from the animation before
    float blendFrame = 0.0f; // its frame and fraction
    int blendLerpFrame = 0;  // the frame it lerps with
    int blendTime = 0;
    int blendStart = 0;
    // its angles: the matrix (the override's own, or the one the client draws with; never null), and their blend with
    // the animation
    const Bone* angles = nullptr;
    int anglesBlendTime = 0;
    int anglesBlendStart = 0;
};

// each bone's override: the place of its first entry in the engines' list of overrides, as a search from the list's start
// found it, in place of that search; built again when the list changes
class OverrideIndex {
public:
    // entries: the list's size; boneOf(i): the bone of entry i (-1 for a free entry)
    template <typename BoneOf> void Build(std::size_t entries, const BoneOf& boneOf)
    {
        int bones = 0;
        for (std::size_t i = 0; i < entries; i++) {
            bones = std::max(bones, boneOf(i) + 1);
        }
        places_.assign(static_cast<std::size_t>(bones), -1);
        // from the end, so that a bone's first entry is the one kept
        for (std::size_t i = entries; i-- > 0;) {
            const int bone = boneOf(i);
            if (bone >= 0) {
                places_[static_cast<std::size_t>(bone)] = static_cast<int>(i);
            }
        }
    }

    // the place of bone's override, -1 for none
    [[nodiscard]] int Find(int bone) const noexcept
    {
        return bone >= 0 && static_cast<std::size_t>(bone) < places_.size() ? places_[static_cast<std::size_t>(bone)] : -1;
    }

private:
    std::vector<int> places_;
};

// a bone's frames of animation and blend (the engines' SBoneCalc): its parent's, changed by its own override
struct BoneFrames {
    int newFrame = 0;
    int currentFrame = 0;
    float backlerp = 0.0f;
    float blendFrame = 0.0f;
    int blendOldFrame = 0;
    bool blendMode = false;
    float blendLerp = 0.0f;
};

// the frames an override's animation gives at a time (the engines' currentFrame, newFrame and backlerp)
struct AnimationFrames {
    int current = 0;
    int next = 0;
    float lerp = 0.0f;
};

// an override's animation at a time, as G2_TimingModel computed it; none when the animation has ended, neither looping
// nor frozen: the engine then clears the bone's animation flags, and the bone keeps its parent's frames
[[nodiscard]] std::optional<AnimationFrames> TimeAnimation(const BoneOverride& bone, int currentTime) noexcept;

// what a bone's evaluation reads besides its frames
struct BoneInputs {
    int bone = 0;                   // its number in the skeleton, 0 the root
    int time = 0;                   // the instant the skeleton is evaluated at
    const Bone* root = nullptr;     // the model's root matrix (never null)
    const Bone* basePose = nullptr; // the bone's rest pose and its inverse, read only when its angles are replaced
    const Bone* basePoseInverse = nullptr;
    const Bone* parent = nullptr;           // the parent's evaluated matrix; none for the root
    const BoneOverride* override = nullptr; // none when the bone has no override
};

struct BoneResult {
    Bone matrix{};
    bool animationEnded = false; // TimeAnimation gave none
};

// a bone's matrix, as G2_TransformBone computed it: its frames changed by its override's animation and blend, its
// animation's matrix at them, then its angles replaced, premultiplied or postmultiplied
[[nodiscard]] BoneResult EvaluateBone(const BoneInputs& in, const Animation& animation, BoneFrames& frames) noexcept;

} // namespace ghoul2
