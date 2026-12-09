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

#include <shared/qcommon/q_enum.h>
#include <shared/qcommon/q_libm.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <cassert>
#include <cstdint>
#include <optional>
#include <span>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#error "Ghoul2's skeleton needs SSE2 or NEON"
#endif

namespace ghoul2 {

namespace {

using Quaternion = std::array<float, 4>; // w, x, y, z

// a compressed bone's quaternion and translation
struct DecodedBone {
    Quaternion rotation{};
    std::array<float, 3> translation{};
};

[[nodiscard]] DecodedBone Decoded(std::span<const std::uint8_t, COMPRESSED_BONE_BYTES> compressed) noexcept
{
    // seven unsigned 16-bit values: the quaternion's w, x, y and z, then the translation
    std::array<std::uint16_t, 7> in{};
    static_assert(sizeof(in) == compressed.size());
    std::memcpy(in.data(), compressed.data(), sizeof(in));

    // the quaternion's parts from 0 .. 65535 to -2 .. 2, the four divisions at once: the same IEEE division in each lane
    DecodedBone out{};
#if defined(__x86_64__) || defined(_M_X64)
    const __m128 parts = _mm_cvtepi32_ps(_mm_set_epi32(in[3], in[2], in[1], in[0]));
    _mm_storeu_ps(out.rotation.data(), _mm_sub_ps(_mm_div_ps(parts, _mm_set1_ps(16383.0f)), _mm_set1_ps(2.0f)));
#else
    const std::array<std::uint32_t, 4> wide{in[0], in[1], in[2], in[3]};
    const float32x4_t parts = vcvtq_f32_u32(vld1q_u32(wide.data()));
    vst1q_f32(out.rotation.data(), vsubq_f32(vdivq_f32(parts, vdupq_n_f32(16383.0f)), vdupq_n_f32(2.0f)));
#endif
    // the translation: a division by 64, a power of two, is the multiplication by its inverse to the bit
    constexpr float ONE_64TH = 1.0f / 64.0f;
    for (std::size_t i = 0; i < 3; i++) {
        out.translation[i] = (static_cast<float>(in[4 + i]) * ONE_64TH) - 512.0f;
    }
    return out;
}

// a bone's matrix from its quaternion and translation, as MC_UnCompressQuat built it
[[nodiscard]] Bone FromQuaternion(Quaternion q, std::array<float, 3> t) noexcept
{
    const auto [w, x, y, z] = q;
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
    return {
        {{1.0f - (tyy + tzz), txy - twz, txz + twy, t[0]}, {txy + twz, 1.0f - (txx + tzz), tyz - twx, t[1]}, {txz - twy, tyz + twx, 1.0f - (txx + tyy), t[2]}}};
}

// a bone's compressed matrix at a frame of the animation
[[nodiscard]] std::span<const std::uint8_t, COMPRESSED_BONE_BYTES> CompressedBone(const Animation& animation, int frame, int bone) noexcept
{
    assert(frame >= 0 && frame < animation.numFrames && bone >= 0 && bone < animation.numBones);
    const auto at = (static_cast<std::size_t>(frame) * static_cast<std::size_t>(animation.numBones) * BONE_INDEX_BYTES) +
                    (static_cast<std::size_t>(bone) * BONE_INDEX_BYTES);
    const auto index = (static_cast<std::size_t>(animation.indices[at + 2]) << 16U) + (static_cast<std::size_t>(animation.indices[at + 1]) << 8U) +
                       static_cast<std::size_t>(animation.indices[at]);
    return animation.pool.subspan(index * COMPRESSED_BONE_BYTES).first<COMPRESSED_BONE_BYTES>();
}

} // namespace

Bone DecompressBone(std::span<const std::uint8_t, COMPRESSED_BONE_BYTES> compressed) noexcept
{
    const DecodedBone d = Decoded(compressed);
    return FromQuaternion(d.rotation, d.translation);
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
    return DecompressBone(CompressedBone(animation, frame, bone));
}

namespace {

// the frame a looping animation has wrapped to, in double as the engines' Q_fmod gave it
[[nodiscard]] float Wrapped(float frame, float endFrame, int animSize) noexcept
{
    return static_cast<float>((static_cast<double>(endFrame) + Q_fmod(static_cast<double>(frame - endFrame), static_cast<double>(animSize))) -
                              static_cast<double>(animSize));
}

// a frame's whole part toward zero, as the engines' conversion of a float to an int gave it; -1, a frame out of every
// animation, for a value beyond an int's range less one or not a number, whose conversion C++ leaves undefined (an
// animation's speed or time far beyond any file's), so that the frame before and after it stay ints too
[[nodiscard]] int Truncated(double frame) noexcept
{
    return frame > -2147483647.0 && frame < 2147483647.0 ? static_cast<int>(frame) : -1;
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
[[nodiscard]] Bone ReplacedAngles(const BoneInputs& in, const Bone& posed) noexcept
{
    const Bone& angles = *in.override->angles;
    const Bone temp = MultiplyBones(posed, *in.basePose);
    const float scale = FirstRowLength(temp);
    Bone m{};
    for (std::size_t r = 0; r < 3; r++) {
        for (std::size_t x = 0; x < 3; x++) {
            m.matrix[r][x] = angles.matrix[r][x] * scale;
        }
        m.matrix[r][3] = temp.matrix[r][3];
    }
    return MultiplyBones(m, *in.basePoseInverse);
}

// a bone's matrix from its parent's (the root's: the root matrix) and its animation's: its angles replaced, premultiplied
// or postmultiplied when its override has some
[[nodiscard]] Bone Composed(const BoneInputs& in, OverrideFlags angles, const Bone& parent, const Bone& local) noexcept
{
    const BoneOverride* const o = in.override;
    Bone out{};
    if (Any(angles & OverrideFlags::AnglesReplace)) {
        // the matrix the animation gives, for its scale and its translation
        const Bone posed = MultiplyBones(parent, local);
        // the times in 64 bits: a call's blend time may be any int (the same values where an int's sum is exact)
        if (o->anglesBlendTime != 0 && (std::int64_t{o->anglesBlendTime} + o->anglesBlendStart) < in.time) {
            const auto blendTime = static_cast<float>(std::int64_t{in.time} - o->anglesBlendStart);
            const float blendLerp = blendTime / static_cast<float>(o->anglesBlendTime);
            out = blendLerp <= 1.0f ? BlendBones(blendLerp, ReplacedAngles(in, posed), Complement(blendLerp), posed) : posed;
        }
        else {
            out = ReplacedAngles(in, posed);
        }
    }
    else if (Any(angles & OverrideFlags::AnglesPreMultiply)) {
        out = MultiplyBones(parent, *o->angles); // the angles in place of the animation's matrix
    }
    else {
        out = MultiplyBones(parent, local); // the root's parent, the root matrix, offsets the model
    }
    if (Any(angles & OverrideFlags::AnglesPostMultiply)) {
        out = MultiplyBones(out, *o->angles);
    }
    return out;
}

// a matrix's inverse, its 3 by 3 part by its cofactors; none when it has no inverse
[[nodiscard]] std::optional<Bone> Inverted(const Bone& m) noexcept
{
    const auto& a = m.matrix;
    const float c00 = (a[1][1] * a[2][2]) - (a[1][2] * a[2][1]);
    const float c01 = (a[1][2] * a[2][0]) - (a[1][0] * a[2][2]);
    const float c02 = (a[1][0] * a[2][1]) - (a[1][1] * a[2][0]);
    const float determinant = (a[0][0] * c00) + (a[0][1] * c01) + (a[0][2] * c02);
    if (Q_isnan(static_cast<double>(determinant)) != 0 || determinant == 0.0f) {
        return std::nullopt;
    }
    const float d = 1.0f / determinant;
    Bone out{};
    auto& r = out.matrix;
    r[0][0] = c00 * d;
    r[0][1] = ((a[0][2] * a[2][1]) - (a[0][1] * a[2][2])) * d;
    r[0][2] = ((a[0][1] * a[1][2]) - (a[0][2] * a[1][1])) * d;
    r[1][0] = c01 * d;
    r[1][1] = ((a[0][0] * a[2][2]) - (a[0][2] * a[2][0])) * d;
    r[1][2] = ((a[0][2] * a[1][0]) - (a[0][0] * a[1][2])) * d;
    r[2][0] = c02 * d;
    r[2][1] = ((a[0][1] * a[2][0]) - (a[0][0] * a[2][1])) * d;
    r[2][2] = ((a[0][0] * a[1][1]) - (a[0][1] * a[1][0])) * d;
    for (auto& row : r) {
        row[3] = -((row[0] * a[0][3]) + (row[1] * a[1][3]) + (row[2] * a[2][3]));
    }
    return out;
}

// the longest a bone's last evaluation may lie behind the start of a blend for that blend to start from its pose: older
// than the longest blend (a flip's), it is no longer the pose shown
constexpr int SHOWN_POSE_AGE = 200;

// for a blend starting on a bone whose last evaluation, a moment ago, was in a blend still in progress: its matrix from
// its parent's as shown then, the angles its override multiplies it by after taken off (none otherwise);
// the bones whose angles replace the animation's or take its place keep the animation before's frame, their matrix not
// coming from it
[[nodiscard]] std::optional<Bone> ShownLocal(const BoneInputs& in, OverrideFlags angles, const BlendPoses& poses) noexcept
{
    if (!poses.shownInBlend || std::int64_t{in.time} - poses.shownTime > SHOWN_POSE_AGE ||
        Any(angles & (OverrideFlags::AnglesReplace | OverrideFlags::AnglesPreMultiply))) {
        return std::nullopt;
    }
    const std::optional<Bone> parentInverse = Inverted(poses.shownParent);
    if (!parentInverse) {
        return std::nullopt;
    }
    Bone local = MultiplyBones(*parentInverse, *in.previous);
    if (Any(angles & OverrideFlags::AnglesPostMultiply)) {
        const std::optional<Bone> anglesInverse = Inverted(*in.override->angles);
        if (!anglesInverse) {
            return std::nullopt;
        }
        local = MultiplyBones(local, *anglesInverse);
    }
    return local;
}

[[nodiscard]] float Dot(Quaternion a, Quaternion b) noexcept
{
    return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]) + (a[3] * b[3]);
}

// a's conjugate times b: the rotation from a to b
[[nodiscard]] Quaternion Between(Quaternion a, Quaternion b) noexcept
{
    return {(a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]) + (a[3] * b[3]), (a[0] * b[1]) - (a[1] * b[0]) - (a[2] * b[3]) + (a[3] * b[2]),
            (a[0] * b[2]) + (a[1] * b[3]) - (a[2] * b[0]) - (a[3] * b[1]), (a[0] * b[3]) - (a[1] * b[2]) + (a[2] * b[1]) - (a[3] * b[0])};
}

// a joint's rotation and the scale of its rows (the rest pose's matrices have one, the root matrix may scale each axis:
// both scale whole rows)
struct Joint {
    Quaternion rotation{};
    std::array<float, 3> scale{};
};

// the joint of a matrix: its rows' lengths, and the rotation of its rows divided by them as a quaternion (Shepperd's
// method: from the largest of the trace and the diagonal, the most precise)
[[nodiscard]] Joint JointOf(const Bone& m) noexcept
{
    Joint j;
    std::array<std::array<float, 3>, 3> r{};
    for (std::size_t row = 0; row < 3; row++) {
        const float x = m.matrix[row][0];
        const float y = m.matrix[row][1];
        const float z = m.matrix[row][2];
        j.scale[row] = Q_sqrtf((x * x) + (y * y) + (z * z));
        for (std::size_t c = 0; c < 3; c++) {
            r[row][c] = m.matrix[row][c] / j.scale[row];
        }
    }
    Quaternion& q = j.rotation;
    const float trace = r[0][0] + r[1][1] + r[2][2];
    if (trace > 0.0f) {
        const float s = Q_sqrtf(trace + 1.0f) * 2.0f;
        q = {0.25f * s, (r[2][1] - r[1][2]) / s, (r[0][2] - r[2][0]) / s, (r[1][0] - r[0][1]) / s};
    }
    else if (r[0][0] > r[1][1] && r[0][0] > r[2][2]) {
        const float s = Q_sqrtf(1.0f + r[0][0] - r[1][1] - r[2][2]) * 2.0f;
        q = {(r[2][1] - r[1][2]) / s, 0.25f * s, (r[0][1] + r[1][0]) / s, (r[0][2] + r[2][0]) / s};
    }
    else if (r[1][1] > r[2][2]) {
        const float s = Q_sqrtf(1.0f + r[1][1] - r[0][0] - r[2][2]) * 2.0f;
        q = {(r[0][2] - r[2][0]) / s, (r[0][1] + r[1][0]) / s, 0.25f * s, (r[1][2] + r[2][1]) / s};
    }
    else {
        const float s = Q_sqrtf(1.0f + r[2][2] - r[0][0] - r[1][1]) * 2.0f;
        q = {(r[1][0] - r[0][1]) / s, (r[0][2] + r[2][0]) / s, (r[1][2] + r[2][1]) / s, 0.25f * s};
    }
    const float length = Q_sqrtf(Dot(q, q));
    for (float& v : q) {
        v /= length;
    }
    return j;
}

// w of a and the rest of b, normalized; none when the two cancel
[[nodiscard]] std::optional<Quaternion> Normalized(float w, Quaternion a, Quaternion b) noexcept
{
    Quaternion q{};
    for (std::size_t i = 0; i < 4; i++) {
        q[i] = (w * a[i]) + ((1.0f - w) * b[i]);
    }
    const float length = Q_sqrtf(Dot(q, q));
    if (!(length > 0.0f)) {
        return std::nullopt;
    }
    for (float& v : q) {
        v /= length;
    }
    return q;
}

} // namespace

Bone BlendJoints(float w, const Bone& now, const Bone& before, std::array<float, 4>& turn, bool newBlend) noexcept
{
    const Joint a = JointOf(now);
    Joint b = JointOf(before);
    // the way round: the shorter at the blend's first evaluation, then the one continuing the last evaluation's
    Quaternion between = Between(a.rotation, b.rotation);
    if ((newBlend ? between[0] : Dot(between, turn)) < 0.0f) {
        for (std::size_t i = 0; i < 4; i++) {
            b.rotation[i] = -b.rotation[i];
            between[i] = -between[i];
        }
    }
    std::optional<Quaternion> q = Normalized(w, a.rotation, b.rotation);
    if (!q) {
        // the way kept went round so far that the two joints cancel half way: the shorter way instead
        for (std::size_t i = 0; i < 4; i++) {
            b.rotation[i] = -b.rotation[i];
            between[i] = -between[i];
        }
        q = Normalized(w, a.rotation, b.rotation);
    }
    if (!q) {
        // a joint without a rotation (a row of length 0, or not a number): the two matrices mixed linearly, as the code
        // before mixed them
        return BlendBones(w, now, Complement(w), before);
    }
    turn = between;

    const float qw = (*q)[0];
    const float x = (*q)[1];
    const float y = (*q)[2];
    const float z = (*q)[3];
    const std::array<std::array<float, 3>, 3> rotation{{{1.0f - (2.0f * ((y * y) + (z * z))), 2.0f * ((x * y) - (qw * z)), 2.0f * ((x * z) + (qw * y))},
                                                        {2.0f * ((x * y) + (qw * z)), 1.0f - (2.0f * ((x * x) + (z * z))), 2.0f * ((y * z) - (qw * x))},
                                                        {2.0f * ((x * z) - (qw * y)), 2.0f * ((y * z) + (qw * x)), 1.0f - (2.0f * ((x * x) + (y * y)))}}};
    Bone out{};
    for (std::size_t row = 0; row < 3; row++) {
        const float scale = (w * a.scale[row]) + ((1.0f - w) * b.scale[row]);
        for (std::size_t c = 0; c < 3; c++) {
            out.matrix[row][c] = rotation[row][c] * scale;
        }
        out.matrix[row][3] = (w * now.matrix[row][3]) + ((1.0f - w) * before.matrix[row][3]);
    }
    return out;
}

Bone AnimationBetween(const Animation& animation, int a, float w, int b, int bone, const Bone& basePose) noexcept
{
    if (w == 0.0f) {
        return AnimationBone(animation, b, bone);
    }
    const DecodedBone da = Decoded(CompressedBone(animation, a, bone));
    DecodedBone db = Decoded(CompressedBone(animation, b, bone));
    // the shorter way round: q and -q are the same rotation
    if (Dot(da.rotation, db.rotation) < 0.0f) {
        for (float& v : db.rotation) {
            v = -v;
        }
    }
    const float c = Complement(w);
    Quaternion q{};
    for (std::size_t i = 0; i < 4; i++) {
        q[i] = (w * da.rotation[i]) + (c * db.rotation[i]);
    }
    const float mixed = Q_sqrtf(Dot(q, q));
    if (!(mixed > 0.0f)) {
        // quaternions of length 0 or not numbers: the matrices mixed linearly, as the code before mixed them
        return BlendBones(w, DecompressBone(CompressedBone(animation, a, bone)), c, DecompressBone(CompressedBone(animation, b, bone)));
    }
    // the length the files' rounding gives the two frames' quaternions, mixed as they are, so that the bone meets each
    // frame's own matrix at its ends
    const float length = (w * Q_sqrtf(Dot(da.rotation, da.rotation))) + (c * Q_sqrtf(Dot(db.rotation, db.rotation)));
    const float scale = length / mixed;
    // the turn about the bone's joint, its rest pose's origin, whose place each frame gives is mixed in a straight line: a
    // bone's matrix turns about the model's origin, so that its translation mixed in a straight line under a large turn
    // swings the joint far off its path (a staff attack's elbow 54 units off half way between two frames 7 units apart)
    const Bone ma = FromQuaternion(da.rotation, da.translation);
    const Bone mb = FromQuaternion(db.rotation, db.translation);
    Bone out = FromQuaternion({q[0] * scale, q[1] * scale, q[2] * scale, q[3] * scale}, {});
    for (std::size_t r = 0; r < 3; r++) {
        const auto at = [&basePose, r](const Bone& m) {
            return (((m.matrix[r][0] * basePose.matrix[0][3]) + (m.matrix[r][1] * basePose.matrix[1][3])) + (m.matrix[r][2] * basePose.matrix[2][3])) +
                   m.matrix[r][3];
        };
        const float joint = (w * at(ma)) + (c * at(mb));
        out.matrix[r][3] = joint - at(out);
    }
    return out;
}

namespace {

// the frames of a looping animation run off its end: round to its start again, through a virtual frame between its end
// and its start
[[nodiscard]] AnimationFrames LoopedFrames(const BoneOverride& bone, float newFrame, float endFrame, int animSize) noexcept
{
    AnimationFrames frames;
    int& current = frames.current;
    int& next = frames.next;
    float& lerp = frames.lerp;
    if (bone.animSpeed < 0.0f) {
        if (newFrame < endFrame + 1.0f && newFrame >= endFrame) { // a virtual frame between the end and the start
            lerp = (endFrame + 1.0f) - newFrame;
            current = bone.endFrame;
            next = bone.startFrame;
        }
        else {
            if (newFrame <= endFrame + 1.0f) {
                newFrame = Wrapped(newFrame, endFrame, animSize);
            }
            lerp = static_cast<float>(Q_ceil(static_cast<double>(newFrame)) - static_cast<double>(newFrame));
            current = Truncated(Q_ceil(static_cast<double>(newFrame)));
            next = static_cast<float>(current) <= endFrame + 1.0f ? bone.startFrame : current - 1;
        }
    }
    else {
        if (newFrame > endFrame - 1.0f && newFrame < endFrame) { // a virtual frame between the end and the start
            lerp = newFrame - static_cast<float>(Truncated(static_cast<double>(newFrame)));
            current = Truncated(static_cast<double>(newFrame));
            next = bone.startFrame;
        }
        else {
            if (newFrame >= endFrame) {
                newFrame = Wrapped(newFrame, endFrame, animSize);
            }
            lerp = newFrame - static_cast<float>(Truncated(static_cast<double>(newFrame)));
            current = Truncated(static_cast<double>(newFrame));
            next = newFrame >= endFrame - 1.0f ? bone.startFrame : current + 1;
        }
    }
    return frames;
}

} // namespace

std::optional<AnimationFrames> TimeAnimation(const BoneOverride& bone, int currentTime) noexcept
{
    assert(bone.startFrame >= 0 && bone.startFrame < FRAMES_LIMIT && bone.endFrame >= LowestEndFrame(bone.startFrame, bone.endFrame) &&
           bone.endFrame < FRAMES_LIMIT);
    const float animSpeed = bone.animSpeed;
    // in 64 bits: a start time a call's frame put far from now (the same values where an int's difference is exact)
    float time = static_cast<float>(std::int64_t{Any(bone.flags & OverrideFlags::AnimPaused) ? bone.pauseTime : currentTime} - bone.startTime) / 50.0f;
    time = std::max(time, 0.0f); // -0 and a NaN stay, as the engines' test left them
    const float newFrame = static_cast<float>(bone.startFrame) + (time * animSpeed);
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
            return LoopedFrames(bone, newFrame, endFrame, animSize);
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
        current = Truncated(static_cast<double>(newFrame));
        lerp = newFrame - static_cast<float>(current);
        next = current + 1;
        if (next >= bone.endFrame) {
            // the first frame only for a loop; else the last one
            next = loop ? bone.startFrame : bone.endFrame - 1;
        }
        return frames;
    }
    lerp = static_cast<float>(Q_ceil(static_cast<double>(newFrame)) - static_cast<double>(newFrame));
    current = Truncated(Q_ceil(static_cast<double>(newFrame)));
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

namespace {

// what a bone's override sets: its frames and blend (in frames), its angles' flags, whether the blend is its own, and
// whether its animation has ended
struct OverrideApplied {
    OverrideFlags angles = OverrideFlags::None;
    bool ownBlend = false; // the blend is this bone's override's, not one its parent's frames carry down
    bool animationEnded = false;
};

[[nodiscard]] OverrideApplied ApplyOverride(const BoneOverride& o, int time, BoneFrames& frames) noexcept
{
    OverrideApplied applied;
    applied.angles = o.flags & OverrideFlags::AnglesTotal;
    constexpr OverrideFlags animated = OverrideFlags::AnimOverrideLoop | OverrideFlags::AnimOverride;
    if (Any(o.flags & OverrideFlags::AnimBlend)) {
        // only while some of the blend is left, so that a blend higher up the hierarchy is not corrupted
        const auto blendTime = static_cast<float>(std::int64_t{time} - o.blendStart);
        if (blendTime >= 0.0f && blendTime < static_cast<float>(o.blendTime)) {
            frames.blendFrame = o.blendFrame;
            frames.blendOldFrame = o.blendLerpFrame;
            frames.blendLerp = blendTime / static_cast<float>(o.blendTime);
            frames.blendMode = true;
            frames.blendStart = o.blendStart;
            applied.ownBlend = true;
        }
        else {
            frames.blendMode = false;
        }
    }
    else if (Any(o.flags & animated)) {
        frames.blendMode = false; // an animation of its own, without a blend
    }
    if (Any(o.flags & animated)) {
        if (const std::optional<AnimationFrames> timed = TimeAnimation(o, time)) {
            frames.currentFrame = timed->current;
            frames.newFrame = timed->next;
            frames.backlerp = timed->lerp;
        }
        else {
            applied.animationEnded = true;
        }
    }
    return applied;
}

// a frame out of the animation reads its first; a blend frame's whole part too (the files hold no frame past their
// last, which the engines' rule, below the frames' count plus one, read from the compressed bones' bytes)
void BoundToAnimation(BoneFrames& frames, const Animation& animation) noexcept
{
    if (frames.newFrame < 0 || frames.newFrame >= animation.numFrames) {
        frames.newFrame = 0;
    }
    if (frames.currentFrame < 0 || frames.currentFrame >= animation.numFrames) {
        frames.currentFrame = 0;
    }
    const auto blendFrame = static_cast<double>(frames.blendFrame);
    if (Q_isnan(blendFrame) != 0 || blendFrame < 0.0 || blendFrame >= static_cast<double>(animation.numFrames)) {
        frames.blendFrame = 0.0f;
    }
    if (frames.blendOldFrame < 0 || frames.blendOldFrame >= animation.numFrames) {
        frames.blendOldFrame = 0;
    }
}

} // namespace

BoneResult EvaluateBone(const BoneInputs& in, const Animation& animation, BoneFrames& frames) noexcept
{
    // the inputs BoneInputs says are never null
    assert(in.root != nullptr && in.basePose != nullptr && in.basePoseInverse != nullptr && in.blend != nullptr && in.previous != nullptr);
    assert(in.override == nullptr || !Any(in.override->flags & OverrideFlags::AnglesTotal) || in.override->angles != nullptr);
    BoneResult result;
    const OverrideApplied applied = in.override != nullptr ? ApplyOverride(*in.override, in.time, frames) : OverrideApplied{};
    const OverrideFlags angles = applied.angles;
    const bool ownBlend = applied.ownBlend;
    result.animationEnded = applied.animationEnded;
    BoundToAnimation(frames, animation);

    // the animation's matrix at the bone's frames
    const Bone local = frames.backlerp == 0.0f ? AnimationBone(animation, frames.currentFrame, in.bone)
                                               : AnimationBetween(animation, frames.newFrame, frames.backlerp, frames.currentFrame, in.bone, *in.basePose);
    // the root has no parent: its replaced angles are taken from the root matrix
    const Bone& parent = in.parent != nullptr ? *in.parent : *in.root;
    BlendPoses& poses = *in.blend;
    if (!frames.blendMode) {
        result.matrix = Composed(in, angles, parent, local);
        poses.shownInBlend = false;
        return result;
    }

    // during a blend, the animation before's matrix at the frame it was left at, and the bone with each animation composed
    // down the blend's own bones: from the parent's evaluated matrix at the bone whose override blends, from the parent's
    // two below it; the two joints then blended. The frame left at lies between its whole frame and the one after by its
    // fraction, as the animation's own frames above (the engines weighed the two the other way round: 747.8 at 747.2, so
    // that every blend started up to a frame from the pose it left)
    const float back = frames.blendFrame - static_cast<float>(static_cast<int>(frames.blendFrame));
    const Bone before = AnimationBetween(animation, frames.blendOldFrame, back, static_cast<int>(frames.blendFrame), in.bone, *in.basePose);
    const bool newBlend = !poses.known || poses.blend != frames.blendStart;
    if (newBlend) {
        poses.known = true;
        poses.blend = frames.blendStart;
        poses.shownLocal = ShownLocal(in, angles, poses);
    }
    const bool fromParent = ownBlend || in.parentBlend == nullptr;
    poses.before = Composed(in, angles, fromParent ? parent : in.parentBlend->before, poses.shownLocal ? *poses.shownLocal : before);
    poses.now = Composed(in, angles, fromParent ? parent : in.parentBlend->now, local);
    result.matrix =
        MultiplyBones(BlendJoints(frames.blendLerp, MultiplyBones(poses.now, *in.basePose), MultiplyBones(poses.before, *in.basePose), poses.turn, newBlend),
                      *in.basePoseInverse);
    // the bone as shown now, for a blend that would start during this one
    poses.shownInBlend = true;
    poses.shownParent = parent;
    poses.shownTime = in.time;
    return result;
}

} // namespace ghoul2
