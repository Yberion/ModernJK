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

// fuzz_skeleton.cpp -- libFuzzer target on Ghoul2's skeleton: each input an animation as its file gives it (frames of
// compressed bones, any 14 bytes each, the frame after the last one included), a hierarchy of bones with their rest
// poses, overrides with any animation, blend and angles flags (frames, times, speeds, blend frames and blend times
// within the animation or any value the input gives), then evaluations at times the input gives, as the engines' caches
// make them: each bone's frames carried down from its parent, the blends' states and the bones' last matrices kept from
// one evaluation to the next, an animation ended clearing its override's flags, a new animation started between two
// evaluations (an interrupted blend among them); and blends of two joints of any matrices. Example:
//   ghoul2_fuzz_skeleton <work folder>

#include "reader.h"

#include <shared/ghoul2/skeleton.h>
#include <shared/qcommon/q_bone.h>
#include <shared/qcommon/q_enum.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using ghoul2::OverrideFlags;
using ghoul2::fuzz::Reader;

constexpr OverrideFlags ANY_FLAGS =
    OverrideFlags::AnglesTotal | OverrideFlags::AnimOverride | OverrideFlags::AnimOverrideLoop | OverrideFlags::AnimOverrideFreeze | OverrideFlags::AnimBlend;

// a frame near the animation's, or anywhere an animation's file may put it
int Frame(Reader& in, int numFrames, bool far)
{
    return far ? in.IntWithin(-100000, 100000, false) : in.IntWithin(-2, numFrames + 2, false);
}

// a time near the evaluations', or anywhere within a day of them
int Time(Reader& in, int time, int before, int after, bool far)
{
    return far ? in.IntWithin(time - 86'400'000, time + 86'400'000, false) : in.IntWithin(time - before, time + after, false);
}

// an override with any animation, blend and angles: its frames and times near the animation's and the evaluations' or
// far from them, its speed and blend frame any float
ghoul2::BoneOverride AnyOverride(Reader& in, const ghoul2::Animation& animation, int time, const mdxaBone_t* angles)
{
    const int numFrames = animation.numFrames;
    const std::uint8_t mode = in.Byte();
    const bool farFrames = (mode & 1U) != 0;
    const bool farTimes = (mode & 2U) != 0;
    ghoul2::BoneOverride o;
    o.flags = static_cast<OverrideFlags>(in.Word()) & ANY_FLAGS;
    o.startFrame = Frame(in, numFrames, farFrames);
    o.endFrame = Frame(in, numFrames, farFrames);
    ghoul2::BoundFrames(o.startFrame, o.endFrame); // within FRAMES_LIMIT, as the engines' bound by a file leaves them
    o.startTime = Time(in, time, 3000, 200, farTimes);
    if ((mode & 4U) != 0) {
        o.pauseTime = Time(in, time, 2000, 100, farTimes);
        o.flags = o.flags | OverrideFlags::AnimPaused;
    }
    o.animSpeed = in.Within(-3.0f, 3.0f, (mode & 8U) != 0);
    o.blendFrame = in.Within(-2.0f, static_cast<float>(numFrames) + 2.0f, (mode & 16U) != 0);
    o.blendLerpFrame = Frame(in, numFrames, farFrames);
    o.blendTime = farTimes ? in.IntWithin(0, 86'400'000, false) : in.IntWithin(0, 600, false);
    o.blendStart = Time(in, time, 700, 100, farTimes);
    o.angles = angles;
    o.anglesBlendTime = farTimes ? in.IntWithin(0, 86'400'000, false) : in.IntWithin(0, 400, false);
    o.anglesBlendStart = Time(in, time, 900, 100, farTimes);
    return o;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    Reader in(std::span(data, size));
    const std::uint8_t mode = in.Byte();
    const bool anyMatrices = (mode & 1U) != 0;
    const int numBones = 1 + (in.Byte() % 24);
    const int numFrames = 1 + (in.Byte() % 16);
    const int poolSize = 1 + (in.Byte() % 32);
    const auto bones = static_cast<std::size_t>(numBones);

    // the animation as its file gives it: any compressed bones, each frame's bones naming one of them
    std::vector<std::uint8_t> pool(static_cast<std::size_t>(poolSize) * 14);
    for (std::uint8_t& b : pool) {
        b = in.Byte();
    }
    std::vector<std::uint8_t> indices;
    for (int i = 0; i < numFrames * numBones; i++) {
        const int index = in.Byte() % poolSize;
        indices.push_back(static_cast<std::uint8_t>(static_cast<unsigned>(index) & 0xFFU));
        indices.push_back(0);
        indices.push_back(0);
    }
    const ghoul2::Animation animation{.indices = indices, .pool = pool, .numBones = numBones, .numFrames = numFrames};

    // the hierarchy, each bone after its parent, the rest poses, the root matrix
    std::vector<int> parents(bones);
    std::vector<mdxaBone_t> basePose(bones);
    std::vector<mdxaBone_t> basePoseInverse(bones);
    for (int b = 0; b < numBones; b++) {
        const auto ub = static_cast<std::size_t>(b);
        parents[ub] = b == 0 ? -1 : in.Byte() % b;
        basePose[ub] = in.Matrix(4.0f, anyMatrices);
        basePoseInverse[ub] = in.Matrix(4.0f, anyMatrices);
    }
    const mdxaBone_t root = in.Matrix(64.0f, anyMatrices);

    int time = 1000 + static_cast<int>(in.Word() % 100000);
    std::vector<mdxaBone_t> angles(bones);
    std::vector<ghoul2::BoneOverride> overrides(bones);
    std::vector<char> overridden(bones);
    for (std::size_t b = 0; b < bones; b++) {
        angles[b] = in.Matrix(1.0f, anyMatrices);
        overridden[b] = static_cast<char>(in.Byte() & 1U);
        overrides[b] = AnyOverride(in, animation, time, &angles[b]);
    }

    // the evaluations, as a model's cache makes them
    std::vector<ghoul2::BlendPoses> blends(bones);
    std::vector<mdxaBone_t> shown(bones);
    const int evaluations = 1 + (in.Byte() % 8);
    for (int e = 0; e < evaluations; e++) {
        std::vector<ghoul2::BoneFrames> frames(bones);
        std::vector<mdxaBone_t> evaluated(bones);
        for (int b = 0; b < numBones; b++) {
            const auto ub = static_cast<std::size_t>(b);
            const int parent = parents[ub];
            if (parent >= 0) {
                frames[ub] = frames[static_cast<std::size_t>(parent)];
            }
            const ghoul2::BoneInputs inputs{.bone = b,
                                            .time = time,
                                            .root = &root,
                                            .basePose = &basePose[ub],
                                            .basePoseInverse = &basePoseInverse[ub],
                                            .parent = parent >= 0 ? &evaluated[static_cast<std::size_t>(parent)] : nullptr,
                                            .override = overridden[ub] != 0 ? &overrides[ub] : nullptr,
                                            .blend = &blends[ub],
                                            .parentBlend = parent >= 0 ? &blends[static_cast<std::size_t>(parent)] : nullptr,
                                            .previous = &shown[ub]};
            const ghoul2::BoneResult result = ghoul2::EvaluateBone(inputs, animation, frames[ub]);
            evaluated[ub] = result.matrix;
            shown[ub] = result.matrix;
            if (result.animationEnded && overridden[ub] != 0) {
                overrides[ub].flags = overrides[ub].flags & OverrideFlags::AnglesTotal; // the engine clears BONE_ANIM_TOTAL
            }
        }
        // the next evaluation's time, and a new animation on a bone: its blend from where the old one was
        time += in.IntWithin(-50, 200, false); // a clock gone back too
        if ((in.Byte() & 1U) != 0) {
            const auto b = static_cast<std::size_t>(in.Byte() % numBones);
            overridden[b] = 1;
            overrides[b] = AnyOverride(in, animation, time, &angles[b]);
            overrides[b].blendStart = time;
            overrides[b].flags = overrides[b].flags | OverrideFlags::AnimBlend;
        }
    }

    // two joints of any matrices blended, the way round kept from one blend to the next
    std::array<float, 4> turn{};
    while (!in.Done()) {
        const mdxaBone_t now = in.Matrix(8.0f, (in.Byte() & 1U) != 0);
        const mdxaBone_t before = in.Matrix(8.0f, (in.Byte() & 1U) != 0);
        // the bytes read in clang's order of the arguments before: the weight's kind, the weight, a new blend
        const bool anyWeight = (in.Byte() & 1U) != 0;
        const float w = in.Within(0.0f, 1.0f, anyWeight);
        const bool newBlend = (in.Byte() & 1U) != 0;
        static_cast<void>(ghoul2::BlendJoints(w, now, before, turn, newBlend));
    }
    return 0;
}
