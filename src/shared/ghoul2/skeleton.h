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

// A Ghoul2 skeleton's evaluation, written once for the engines: each result the engines' code before to the bit but
// between two frames and during a blend (AnimationBetween, BlendJoints), the same operations in the same order, without a
// fused multiply-add (the project compiles with -ffp-contract=off and /fp:precise), the vector units doing four of them at
// once
#pragma once

#include <shared/qcommon/q_bone.h>
#include <shared/qcommon/q_enum.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ghoul2 {

// a GLA's compressed bone (mdxaCompQuatBone_t), and a frame's index of a bone into the compressed bones, in bytes
inline constexpr std::size_t COMPRESSED_BONE_BYTES = 14;
inline constexpr std::size_t BONE_INDEX_BYTES = 3;

// a bone's 3 by 4 matrix, its last row (0 0 0 1) implied: the engines' own type, so that a matrix is read where it lies
using Bone = mdxaBone_t;

// a bone's matrix from its compressed quaternion and translation (mdxaCompQuatBone_t: seven 16-bit values), as
// MC_UnCompressQuat computed it
[[nodiscard]] Bone DecompressBone(std::span<const std::uint8_t, COMPRESSED_BONE_BYTES> compressed) noexcept;

// wa * a + wb * b, element by element, as the engines' loops over the matrices' twelve floats
[[nodiscard]] Bone BlendBones(float wa, const Bone& a, float wb, const Bone& b) noexcept;

// a * b, as Multiply_3x4Matrix computed it
[[nodiscard]] Bone MultiplyBones(const Bone& a, const Bone& b) noexcept;

// a skeleton's animation as its file stores it (mdxaHeader_t): for each frame and bone a 3-byte index into a pool of
// compressed bones of 14 bytes each, every index within the pool (CheckAnimationFile, file.h)
struct Animation {
    std::span<const std::uint8_t> indices; // numFrames * numBones indices from the frames' offset (ofsFrames)
    std::span<const std::uint8_t> pool;    // the compressed bones, from their offset (ofsCompBonePool) to the file's end
    int numBones = 0;
    int numFrames = 0;
};

// a bone's matrix at a frame of the animation, as the engines' UnCompressBone gave it
[[nodiscard]] Bone AnimationBone(const Animation& animation, int frame, int bone) noexcept;

// a bone's matrix between two frames of the animation, at weight w of frame a and 1 - w of frame b (frame b's own matrix
// at w = 0): their quaternions mixed the shorter way round and given the length the two have between them (the files'
// rounding), the turn about the bone's joint (the origin of its rest pose, basePose) whose place each frame gives is mixed
// in a straight line; the bone keeps its size, where the engines' twelve floats mixed linearly shortened it to
// cos(theta / 2) half way between two frames theta apart
[[nodiscard]] Bone AnimationBetween(const Animation& animation, int a, float w, int b, int bone, const Bone& basePose) noexcept;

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
    AnimPaused = 0x0100, // the library's own: the animation held at pauseTime
};

} // namespace ghoul2

template <> inline constexpr bool enableEnumFlags<ghoul2::OverrideFlags> = true;

namespace ghoul2 {

// a bone's override as the evaluation reads it (the engines' boneInfo_t), filled when the bone is evaluated
struct BoneOverride {
    OverrideFlags flags = OverrideFlags::None;
    // its own animation
    int startFrame = 0;
    int endFrame = 0; // the animation ends on endFrame + 1
    int startTime = 0;
    int pauseTime = 0; // with AnimPaused
    float animSpeed = 0.0f;
    // the blend from the animation before
    float blendFrame = 0.0f; // its frame and fraction
    int blendLerpFrame = 0;  // the frame it lerps with
    int blendTime = 0;
    int blendStart = 0;
    // its angles: the matrix (the override's own, or the one the client draws with; never null with an angles flag), and
    // their blend with the animation
    const Bone* angles = nullptr;
    int anglesBlendTime = 0;
    int anglesBlendStart = 0;
};

// an override's frames lie below this: the engines bound a call's frames by the animation's file (BoundFramesToFile),
// whose frames the files' check keeps below it (CheckAnimationFile)
inline constexpr int FRAMES_LIMIT = 100000;

// the lowest end an animation's frames may have: the end is not shown, so that an animation played backwards (its start
// above its end) ends at -1 to show its frame 0
[[nodiscard]] constexpr int LowestEndFrame(int startFrame, int endFrame) noexcept
{
    return startFrame > endFrame ? -1 : 1;
}

// an animation's frames as an override holds them, any int a call gives (the game's, the ragdoll's, the inverse
// kinematics'): a start out of [0, FRAMES_LIMIT) is 0, then an end out of [LowestEndFrame, FRAMES_LIMIT) is 1
constexpr void BoundFrames(int& startFrame, int& endFrame) noexcept
{
    if (startFrame < 0 || startFrame >= FRAMES_LIMIT) {
        startFrame = 0;
    }
    if (endFrame < LowestEndFrame(startFrame, endFrame) || endFrame >= FRAMES_LIMIT) {
        endFrame = 1;
    }
}

// an animation's frames bounded by its file of numFrames frames (any int a call gives: the game's, the ragdoll's, the
// inverse kinematics'): a start out of [0, numFrames) is 0, then an end below LowestEndFrame is 1 and an end past
// numFrames is numFrames, the end not being shown (the file's last frame the last shown)
constexpr void BoundFramesToFile(int& startFrame, int& endFrame, int numFrames) noexcept
{
    if (startFrame < 0 || startFrame >= numFrames) {
        startFrame = 0;
    }
    if (endFrame < LowestEndFrame(startFrame, endFrame)) {
        endFrame = 1;
    }
    else if (endFrame > numFrames) {
        endFrame = numFrames;
    }
}

// each bone's override: the place of its first entry in the engines' list of overrides, as a search from the list's start
// found it, in place of that search; built again when the list changes
class OverrideIndex {
public:
    // entries: the list's size; boneOf(i): the bone of entry i (-1 for a free entry)
    template <std::invocable<std::size_t> BoneOf> void Build(std::size_t entries, const BoneOf& boneOf)
    {
        int bones = 0;
        for (std::size_t i = 0; i < entries; i++) {
            bones = std::max(bones, boneOf(i) + 1);
        }
        places_.assign(static_cast<std::size_t>(bones), std::nullopt);
        // from the end, so that a bone's first entry is the one kept
        for (std::size_t i = entries; i-- > 0;) {
            const int bone = boneOf(i);
            if (bone >= 0) {
                places_[static_cast<std::size_t>(bone)] = static_cast<int>(i);
            }
        }
    }

    // the place of bone's override, none for no override
    [[nodiscard]] std::optional<int> Find(int bone) const noexcept
    {
        return bone >= 0 && static_cast<std::size_t>(bone) < places_.size() ? places_[static_cast<std::size_t>(bone)] : std::nullopt;
    }

private:
    std::vector<std::optional<int>> places_;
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
    int blendStart = 0; // the blend's start, the instant its override's animation changed
};

// the frames an override's animation gives at a time (the engines' currentFrame, newFrame and backlerp)
struct AnimationFrames {
    int current = 0;
    int next = 0;
    float lerp = 0.0f;
};

// an override's animation at a time, as G2_TimingModel computed it, its frames bounded (BoundFramesToFile); none when
// the animation has ended, neither looping nor frozen: the engine then clears the bone's animation flags, and the bone
// keeps its parent's frames
[[nodiscard]] std::optional<AnimationFrames> TimeAnimation(const BoneOverride& bone, int currentTime) noexcept;

// a bone during its override's blend from the animation before to the new one: its matrix with each animation, composed
// down the blend's own bones from the one whose override blends (that bone from its parent's evaluated matrix), the way
// round chosen between the two, and the pose the blend starts from; kept from one evaluation to the next
struct BlendPoses {
    Bone before{};
    Bone now{};
    bool known = false;          // false before the bone's first blend
    int blend = 0;               // the blend the rest is for (BoneFrames::blendStart)
    std::array<float, 4> turn{}; // the rotation from the new joint to the joint before, as last chosen (w, x, y, z)
    // a blend started while the bone's last one was in progress starts from the pose shown then: the bone's matrix from
    // its parent's at its last evaluation, its angles taken off, in place of the animation before's frame (the engine's
    // blend keeps only the frame of the animation it interrupts, so that the pose jumped back to that animation's frame);
    // none: the animation before's frame
    std::optional<Bone> shownLocal;
    // whether the bone's last evaluation was in a blend, and then its parent's matrix (the root matrix for the root) and
    // its time
    bool shownInBlend = false;
    Bone shownParent{};
    int shownTime = 0;
};
static_assert(sizeof(BlendPoses) == 228);

// what a bone's evaluation reads besides its frames
struct BoneInputs {
    int bone = 0;                   // its number in the skeleton, 0 the root
    int time = 0;                   // the instant the skeleton is evaluated at
    const Bone* root = nullptr;     // the model's root matrix (never null)
    const Bone* basePose = nullptr; // the bone's rest pose and its inverse (never null)
    const Bone* basePoseInverse = nullptr;
    const Bone* parent = nullptr;            // the parent's evaluated matrix; none for the root
    const BoneOverride* override = nullptr;  // none when the bone has no override
    BlendPoses* blend = nullptr;             // the bone's poses during a blend, kept from one evaluation to the next (never null)
    const BlendPoses* parentBlend = nullptr; // the parent's; none for the root
    const Bone* previous = nullptr;          // the bone's matrix at its last evaluation (never null), read when a blend starts
};

struct BoneResult {
    Bone matrix{};
    bool animationEnded = false; // TimeAnimation gave none
};

// the blend of a bone's two joints (its matrices times its rest pose) at weight w of now: their rotations as quaternions,
// normalized, the way round kept in turn (the shorter at a new blend's first evaluation, then the one continuing the last,
// so that it never switches during the blend: Holden's dead blending keeps its direction likewise), their translations
// and the scale of their rows linearly
[[nodiscard]] Bone BlendJoints(float w, const Bone& now, const Bone& before, std::array<float, 4>& turn, bool newBlend) noexcept;

// a bone's matrix, as G2_TransformBone computed it: its frames changed by its override's animation and blend, its
// animation's matrix at them (between two frames, AnimationBetween's), then its angles replaced, premultiplied or
// postmultiplied; during a blend, its matrices with
// the animation before and the new one each composed down the blend's own bones, their joints blended (BlendJoints): in
// the space of the bone whose override blends, so that a bone turning far from its parent with each animation, as the
// strong saber attacks' arms, follows its own turn and is not squashed through the parent's space by a linear blend
[[nodiscard]] BoneResult EvaluateBone(const BoneInputs& in, const Animation& animation, BoneFrames& frames) noexcept;

} // namespace ghoul2
