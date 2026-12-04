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

#include "skeleton.h"

#include <shared/qcommon/q_libm.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#error "Ghoul2's skeleton needs SSE2 or NEON"
#endif

namespace ghoul2 {

Bone DecompressBone(std::span<const std::uint8_t, 14> compressed) noexcept
{
    // seven unsigned 16-bit values: the quaternion's w, x, y and z, then the translation
    std::array<std::uint16_t, 7> in{};
    static_assert(sizeof(in) == compressed.size());
    std::memcpy(in.data(), compressed.data(), sizeof(in));

    // the quaternion's parts from 0 .. 65535 to -2 .. 2, the four divisions at once: the same IEEE division in each lane
    std::array<float, 4> q{};
#if defined(__x86_64__) || defined(_M_X64)
    const __m128 parts = _mm_cvtepi32_ps(_mm_set_epi32(in[3], in[2], in[1], in[0]));
    _mm_storeu_ps(q.data(), _mm_sub_ps(_mm_div_ps(parts, _mm_set1_ps(16383.0f)), _mm_set1_ps(2.0f)));
#else
    const std::array<std::uint32_t, 4> wide{in[0], in[1], in[2], in[3]};
    const float32x4_t parts = vcvtq_f32_u32(vld1q_u32(wide.data()));
    vst1q_f32(q.data(), vsubq_f32(vdivq_f32(parts, vdupq_n_f32(16383.0f)), vdupq_n_f32(2.0f)));
#endif
    const float w = q[0];
    const float x = q[1];
    const float y = q[2];
    const float z = q[3];

    const float tx = 2.0f * x;
    const float ty = 2.0f * y;
    const float tz = 2.0f * z;
    const float twx = tx * w;
    const float twy = ty * w;
    const float twz = tz * w;
    const float txx = tx * x;
    const float txy = ty * x;
    const float txz = tz * x;
    const float tyy = ty * y;
    const float tyz = tz * y;
    const float tzz = tz * z;

    // the translation: a division by 64, a power of two, is the multiplication by its inverse to the bit
    constexpr float ONE_64TH = 1.0f / 64.0f;
    return {{{1.0f - (tyy + tzz), txy - twz, txz + twy, (static_cast<float>(in[4]) * ONE_64TH) - 512.0f},
             {txy + twz, 1.0f - (txx + tzz), tyz - twx, (static_cast<float>(in[5]) * ONE_64TH) - 512.0f},
             {txz - twy, tyz + twx, 1.0f - (txx + tyy), (static_cast<float>(in[6]) * ONE_64TH) - 512.0f}}};
}

Bone BlendBones(float wa, const Bone& a, float wb, const Bone& b) noexcept
{
    Bone out{};
#if defined(__x86_64__) || defined(_M_X64)
    const __m128 va = _mm_set1_ps(wa);
    const __m128 vb = _mm_set1_ps(wb);
    for (std::size_t r = 0; r < 3; r++) {
        _mm_storeu_ps(&out.matrix[r][0], _mm_add_ps(_mm_mul_ps(va, _mm_loadu_ps(&a.matrix[r][0])), _mm_mul_ps(vb, _mm_loadu_ps(&b.matrix[r][0]))));
    }
#else
    const float32x4_t va = vdupq_n_f32(wa);
    const float32x4_t vb = vdupq_n_f32(wb);
    for (std::size_t r = 0; r < 3; r++) {
        vst1q_f32(&out.matrix[r][0], vaddq_f32(vmulq_f32(va, vld1q_f32(&a.matrix[r][0])), vmulq_f32(vb, vld1q_f32(&b.matrix[r][0]))));
    }
#endif
    return out;
}

Bone MultiplyBones(const Bone& a, const Bone& b) noexcept
{
    // each row of the product: a's row times b's three rows, the three products summed from the first, then a's
    // translation added to the fourth column; the other columns add -0, which changes no value, not even a zero's sign
    Bone out{};
#if defined(__x86_64__) || defined(_M_X64)
    const __m128 b0 = _mm_loadu_ps(&b.matrix[0][0]);
    const __m128 b1 = _mm_loadu_ps(&b.matrix[1][0]);
    const __m128 b2 = _mm_loadu_ps(&b.matrix[2][0]);
    const __m128 translationOnly = _mm_castsi128_ps(_mm_set_epi32(-1, 0, 0, 0));
    const __m128 negativeZeros = _mm_set_ps(0.0f, -0.0f, -0.0f, -0.0f);
    for (std::size_t r = 0; r < 3; r++) {
        const __m128 row = _mm_loadu_ps(&a.matrix[r][0]);
        const __m128 p0 = _mm_mul_ps(_mm_shuffle_ps(row, row, _MM_SHUFFLE(0, 0, 0, 0)), b0);
        const __m128 p1 = _mm_mul_ps(_mm_shuffle_ps(row, row, _MM_SHUFFLE(1, 1, 1, 1)), b1);
        const __m128 p2 = _mm_mul_ps(_mm_shuffle_ps(row, row, _MM_SHUFFLE(2, 2, 2, 2)), b2);
        const __m128 translation = _mm_or_ps(_mm_and_ps(row, translationOnly), negativeZeros);
        _mm_storeu_ps(&out.matrix[r][0], _mm_add_ps(_mm_add_ps(_mm_add_ps(p0, p1), p2), translation));
    }
#else
    const float32x4_t b0 = vld1q_f32(&b.matrix[0][0]);
    const float32x4_t b1 = vld1q_f32(&b.matrix[1][0]);
    const float32x4_t b2 = vld1q_f32(&b.matrix[2][0]);
    for (std::size_t r = 0; r < 3; r++) {
        const float32x4_t row = vld1q_f32(&a.matrix[r][0]);
        const float32x4_t p0 = vmulq_f32(vdupq_laneq_f32(row, 0), b0);
        const float32x4_t p1 = vmulq_f32(vdupq_laneq_f32(row, 1), b1);
        const float32x4_t p2 = vmulq_f32(vdupq_laneq_f32(row, 2), b2);
        const float32x4_t translation = vsetq_lane_f32(a.matrix[r][3], vdupq_n_f32(-0.0f), 3);
        vst1q_f32(&out.matrix[r][0], vaddq_f32(vaddq_f32(vaddq_f32(p0, p1), p2), translation));
    }
#endif
    return out;
}

Bone AnimationBone(const Animation& animation, int frame, int bone) noexcept
{
    const auto at = (static_cast<std::size_t>(frame) * static_cast<std::size_t>(animation.numBones) * 3) + (static_cast<std::size_t>(bone) * 3);
    const auto index = (static_cast<std::size_t>(animation.indices[at + 2]) << 16U) + (static_cast<std::size_t>(animation.indices[at + 1]) << 8U) +
                       static_cast<std::size_t>(animation.indices[at]);
    return DecompressBone(animation.pool.subspan(index * 14).first<14>());
}

namespace {

// the frame a looping animation has wrapped to, in double as the engines' Q_fmod gave it
[[nodiscard]] float Wrapped(float frame, float endFrame, int animSize) noexcept
{
    return static_cast<float>((static_cast<double>(endFrame) + Q_fmod(static_cast<double>(frame - endFrame), static_cast<double>(animSize))) -
                              static_cast<double>(animSize));
}

// one minus a weight, in double then stored in a float, as the engines' "1.0 - lerp"
[[nodiscard]] float Complement(float weight) noexcept
{
    return static_cast<float>(1.0 - static_cast<double>(weight));
}

// the length of a matrix's first row, in double, as the engines' VectorLength
[[nodiscard]] float FirstRowLength(const Bone& m) noexcept
{
    const auto x = static_cast<double>(m.matrix[0][0]);
    const auto y = static_cast<double>(m.matrix[0][1]);
    const auto z = static_cast<double>(m.matrix[0][2]);
    return static_cast<float>(Q_sqrt(((x * x) + (y * y)) + (z * z)));
}

// a bone whose angles are replaced: the override's angles scaled as the bone's posed matrix, at its translation
[[nodiscard]] Bone ReplacedAngles(const Bone& angles, const Bone& posed, const Bone& basePose, const Bone& basePoseInverse) noexcept
{
    const Bone temp = MultiplyBones(posed, basePose);
    const float scale = FirstRowLength(temp);
    Bone m{};
    for (std::size_t r = 0; r < 3; r++) {
        for (std::size_t x = 0; x < 3; x++) {
            m.matrix[r][x] = angles.matrix[r][x] * scale;
        }
        m.matrix[r][3] = temp.matrix[r][3];
    }
    return MultiplyBones(m, basePoseInverse);
}

} // namespace

std::optional<AnimationFrames> TimeAnimation(const BoneOverride& bone, int currentTime) noexcept
{
    const float animSpeed = bone.animSpeed;
    float time = static_cast<float>((bone.pauseTime != 0 ? bone.pauseTime : currentTime) - bone.startTime) / 50.0f;
    time = std::max(time, 0.0f); // -0 and a NaN stay, as the engines' test left them
    float newFrame = static_cast<float>(bone.startFrame) + (time * animSpeed);
    const int animSize = bone.endFrame - bone.startFrame;
    const auto endFrame = static_cast<float>(bone.endFrame);
    const bool loop = Any(bone.flags & OverrideFlags::AnimOverrideLoop);
    AnimationFrames frames;
    int& current = frames.current;
    int& next = frames.next;
    float& lerp = frames.lerp;
    if (animSize == 0) {
        current = animSpeed < 0.0f ? bone.endFrame + 1 : bone.endFrame - 1;
        current = std::max(current, 0);
        next = current;
        lerp = 0.0f;
        return frames;
    }
    // ran off the end
    if ((animSpeed > 0.0f && newFrame > endFrame - 1.0f) || (animSpeed < 0.0f && newFrame < endFrame + 1.0f)) {
        if (loop) {
            if (animSpeed < 0.0f) {
                if (newFrame < endFrame + 1.0f && newFrame >= endFrame) { // a virtual frame between the end and the start
                    lerp = (endFrame + 1.0f) - newFrame;
                    current = static_cast<int>(endFrame);
                    next = bone.startFrame;
                }
                else {
                    if (newFrame <= endFrame + 1.0f) {
                        newFrame = Wrapped(newFrame, endFrame, animSize);
                    }
                    lerp = static_cast<float>(Q_ceil(static_cast<double>(newFrame)) - static_cast<double>(newFrame));
                    current = static_cast<int>(Q_ceil(static_cast<double>(newFrame)));
                    next = static_cast<float>(current) <= endFrame + 1.0f ? bone.startFrame : current - 1;
                }
            }
            else {
                if (newFrame > endFrame - 1.0f && newFrame < endFrame) { // a virtual frame between the end and the start
                    lerp = newFrame - static_cast<float>(static_cast<int>(newFrame));
                    current = static_cast<int>(newFrame);
                    next = bone.startFrame;
                }
                else {
                    if (newFrame >= endFrame) {
                        newFrame = Wrapped(newFrame, endFrame, animSize);
                    }
                    lerp = newFrame - static_cast<float>(static_cast<int>(newFrame));
                    current = static_cast<int>(newFrame);
                    next = newFrame >= endFrame - 1.0f ? bone.startFrame : current + 1;
                }
            }
            return frames;
        }
        if ((bone.flags & OverrideFlags::AnimOverrideFreeze) == OverrideFlags::AnimOverrideFreeze) {
            current = animSpeed > 0.0f ? bone.endFrame - 1 : bone.endFrame + 1;
            next = current;
            lerp = 0.0f;
            return frames;
        }
        return std::nullopt;
    }
    if (animSpeed > 0.0f) {
        current = static_cast<int>(newFrame);
        lerp = newFrame - static_cast<float>(current);
        next = current + 1;
        if (next >= static_cast<int>(endFrame)) {
            // the first frame only for a loop; else the last one
            next = loop ? bone.startFrame : bone.endFrame - 1;
        }
        return frames;
    }
    lerp = static_cast<float>(Q_ceil(static_cast<double>(newFrame)) - static_cast<double>(newFrame));
    current = static_cast<int>(Q_ceil(static_cast<double>(newFrame)));
    if (current > bone.startFrame) {
        current = bone.startFrame;
        next = current;
        lerp = 0.0f;
    }
    else {
        next = current - 1;
        if (static_cast<float>(next) < endFrame + 1.0f) {
            next = loop ? bone.startFrame : bone.endFrame + 1;
        }
    }
    return frames;
}

BoneResult EvaluateBone(const BoneInputs& in, const Animation& animation, BoneFrames& frames) noexcept
{
    BoneResult result;
    const BoneOverride* const o = in.override;
    OverrideFlags angles = OverrideFlags::None;
    if (o != nullptr) {
        angles = o->flags & OverrideFlags::AnglesTotal;
        const OverrideFlags animated = OverrideFlags::AnimOverrideLoop | OverrideFlags::AnimOverride;
        if (Any(o->flags & OverrideFlags::AnimBlend)) {
            // only while some of the blend is left, so that a blend higher up the hierarchy is not corrupted
            const auto blendTime = static_cast<float>(in.time - o->blendStart);
            if (blendTime >= 0.0f && blendTime < static_cast<float>(o->blendTime)) {
                frames.blendFrame = o->blendFrame;
                frames.blendOldFrame = o->blendLerpFrame;
                frames.blendLerp = blendTime / static_cast<float>(o->blendTime);
                frames.blendMode = true;
            }
            else {
                frames.blendMode = false;
            }
        }
        else if (Any(o->flags & animated)) {
            frames.blendMode = false; // an animation of its own, without a blend
        }
        if (Any(o->flags & animated)) {
            if (const std::optional<AnimationFrames> timed = TimeAnimation(*o, in.time)) {
                frames.currentFrame = timed->current;
                frames.newFrame = timed->next;
                frames.backlerp = timed->lerp;
            }
            else {
                result.animationEnded = true;
            }
        }
    }
    // a frame out of the animation reads its first
    if (frames.newFrame < 0 || frames.newFrame >= animation.numFrames) {
        frames.newFrame = 0;
    }
    if (frames.currentFrame < 0 || frames.currentFrame >= animation.numFrames) {
        frames.currentFrame = 0;
    }
    if (static_cast<double>(frames.blendFrame) < 0.0 || static_cast<double>(frames.blendFrame) >= static_cast<double>(animation.numFrames + 1)) {
        frames.blendFrame = 0.0f;
    }
    if (frames.blendOldFrame < 0 || frames.blendOldFrame >= animation.numFrames) {
        frames.blendOldFrame = 0;
    }

    // the animation's matrix at the bone's frames, blended from the animation before
    Bone before{};
    if (frames.blendMode) {
        const float back = frames.blendFrame - static_cast<float>(static_cast<int>(frames.blendFrame));
        before = BlendBones(back, AnimationBone(animation, static_cast<int>(frames.blendFrame), in.bone), Complement(back),
                            AnimationBone(animation, frames.blendOldFrame, in.bone));
    }
    Bone local = frames.backlerp == 0.0f ? AnimationBone(animation, frames.currentFrame, in.bone)
                                         : BlendBones(frames.backlerp, AnimationBone(animation, frames.newFrame, in.bone), Complement(frames.backlerp),
                                                      AnimationBone(animation, frames.currentFrame, in.bone));
    if (frames.blendMode) {
        local = BlendBones(frames.blendLerp, local, Complement(frames.blendLerp), before);
    }

    Bone& out = result.matrix;
    if (in.bone == 0) {
        out = MultiplyBones(*in.root, local); // the root matrix offsets the model
    }
    // the root has no parent: its replaced angles are taken from the root matrix
    const Bone& parent = in.parent != nullptr ? *in.parent : *in.root;
    if (Any(angles & OverrideFlags::AnglesReplace)) {
        // the matrix the animation gives, for its scale and its translation
        const Bone posed = MultiplyBones(parent, local);
        if (o->anglesBlendTime != 0 && (o->anglesBlendTime + o->anglesBlendStart) < in.time) {
            const auto blendTime = static_cast<float>(in.time - o->anglesBlendStart);
            const float blendLerp = blendTime / static_cast<float>(o->anglesBlendTime);
            out = blendLerp <= 1.0f ? BlendBones(blendLerp, ReplacedAngles(*o->angles, posed, *in.basePose, *in.basePoseInverse), Complement(blendLerp), posed)
                                    : posed;
        }
        else {
            out = ReplacedAngles(*o->angles, posed, *in.basePose, *in.basePoseInverse);
        }
    }
    else if (Any(angles & OverrideFlags::AnglesPreMultiply)) {
        out = MultiplyBones(parent, *o->angles); // the angles in place of the animation's matrix
    }
    else if (in.bone != 0) {
        out = MultiplyBones(parent, local);
    }
    if (Any(angles & OverrideFlags::AnglesPostMultiply)) {
        out = MultiplyBones(out, *o->angles);
    }
    return result;
}

} // namespace ghoul2
