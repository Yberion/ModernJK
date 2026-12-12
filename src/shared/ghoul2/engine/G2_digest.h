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

// G2_digest.h -- a digest of what the renderers' Ghoul2 code gives back, bit for bit, the same in the three games'
// renderers: with r_ghoul2Digest 1 set before the renderer loads, each Ghoul2 call of its interface (refexport_t)
// folds into a 64-bit FNV-1a hash its return and what it writes for its caller (the matrices, the frames, the flags,
// the traces' records, the names), the latter only when the call succeeds (a call that fails leaves its outputs as
// they were, which may be unset), and the drawing folds the vertices it skins. The command g2digest prints the hash and
// the calls counted since the last g2digest, then starts again. Two builds that print the same digests over the same
// run (the scenarios, the single player's sessions, a demo played at a fixed frame time, the fuzzers' inputs) gave the
// engines and the games the same results. Each renderer's GetRefAPI installs the wrappers only when the setting is on:
// off, its interface calls its functions directly.

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <type_traits>
#include <utility>

#include <shared/qcommon/q_bone.h>
#include <shared/qcommon/q_collision_record.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/qcommon/q_limits.h>

inline constexpr std::uint64_t G2_DIGEST_START = 0xcbf29ce484222325ULL; // FNV-1a's offset basis
inline constexpr std::uint64_t G2_DIGEST_PRIME = 0x100000001b3ULL;

struct G2Digest {
    bool on = false;
    std::uint64_t hash = G2_DIGEST_START;
    std::uint64_t calls = 0;
};

// one per renderer (and per fuzzer): its calls' digest
inline G2Digest g2Digest;

inline void G2Digest_Bytes(const void* data, std::size_t size)
{
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; i++) {
        g2Digest.hash = (g2Digest.hash ^ bytes[i]) * G2_DIGEST_PRIME;
    }
}

// a value folded as its 32 bits, the lowest byte first, so that every platform folds the same bytes
inline void G2Digest_U32(std::uint32_t value)
{
    const unsigned char bytes[4] = {static_cast<unsigned char>(value), static_cast<unsigned char>(value >> 8), static_cast<unsigned char>(value >> 16),
                                    static_cast<unsigned char>(value >> 24)};
    G2Digest_Bytes(bytes, sizeof(bytes));
}

inline void G2Digest_Int(int value)
{
    G2Digest_U32(static_cast<std::uint32_t>(value));
}

// a float by its bits: -0 and 0, and each NaN, apart
inline void G2Digest_Float(float value)
{
    G2Digest_U32(std::bit_cast<std::uint32_t>(value));
}

inline void G2Digest_Floats(const float* values, int count)
{
    for (int i = 0; i < count; i++) {
        G2Digest_Float(values[i]);
    }
}

// a name, a null one apart from an empty one
inline void G2Digest_String(const char* text)
{
    if (text == nullptr) {
        G2Digest_U32(0xffffffffU);
        return;
    }
    const std::size_t length = std::strlen(text);
    G2Digest_U32(static_cast<std::uint32_t>(length));
    G2Digest_Bytes(text, length);
}

// the vertices a drawn surface was skinned to (each tess.xyz entry's position)
inline void G2Digest_Vertices(const float (*xyz)[4], int count)
{
    if (!g2Digest.on) {
        return;
    }
    for (int i = 0; i < count; i++) {
        G2Digest_Floats(xyz[i], 3);
    }
}

// a call's return
inline void G2Digest_Return(bool value)
{
    G2Digest_U32(value ? 1U : 0U);
}
inline void G2Digest_Return(int value)
{
    G2Digest_Int(value);
}
inline void G2Digest_Return(const char* value)
{
    G2Digest_String(value);
}
template <typename E>
    requires std::is_enum_v<E>
void G2Digest_Return(E value)
{
    G2Digest_U32(static_cast<std::uint32_t>(std::to_underlying(value)));
}
template <typename E> void G2Digest_Return(const std::optional<E>& value)
{
    G2Digest_Return(value.has_value());
    if (value) {
        G2Digest_Return(*value);
    }
}

// what a call writes through its parameters: the pointers and references to its caller's values that it fills; an
// input of one of these types is folded too (the same in two builds); any other parameter is not
template <typename T> void G2Digest_Out(const T& /*parameter*/) {}
inline void G2Digest_Out(int* value)
{
    if (value != nullptr) {
        G2Digest_Int(*value);
    }
}
// one float: a parameter of the type is a single value (a frame, a speed) or the first of a vector (a vector written is
// a bolt matrix's axis or a ragdoll's bone place, whose matrices other calls give whole)
inline void G2Digest_Out(float* value)
{
    if (value != nullptr) {
        G2Digest_Float(*value);
    }
}
template <typename E>
    requires std::is_enum_v<E>
void G2Digest_Out(E* value)
{
    if (value != nullptr) {
        G2Digest_Return(*value);
    }
}
inline void G2Digest_Out(mdxaBone_t* matrix)
{
    if (matrix != nullptr) {
        G2Digest_Floats(&matrix->matrix[0][0], 12);
    }
}
inline void G2Digest_Out(mdxaBone_t& matrix)
{
    G2Digest_Out(&matrix);
}
inline void G2Digest_Out(char** name)
{
    if (name != nullptr) {
        G2Digest_String(*name);
    }
}
// a trace's records, the empty ones left out: their fields beyond the distance and the entity may be unset
inline void G2Digest_Out(CollisionRecord_t* records)
{
    if (records == nullptr) {
        return;
    }
    for (int i = 0; i < MAX_G2_COLLISIONS; i++) {
        const CollisionRecord_t& r = records[i];
        if (r.mEntityNum == -1) {
            continue;
        }
        G2Digest_Float(r.mDistance);
        G2Digest_Int(r.mEntityNum);
        G2Digest_Int(r.mModelIndex);
        G2Digest_Int(r.mPolyIndex);
        G2Digest_Int(r.mSurfaceIndex);
        G2Digest_Floats(r.mCollisionPosition, 3);
        G2Digest_Floats(r.mCollisionNormal, 3);
        G2Digest_Int(r.mFlags);
        G2Digest_Int(r.mMaterial);
        G2Digest_Int(r.mLocation);
        G2Digest_Float(r.mBarycentricI);
        G2Digest_Float(r.mBarycentricJ);
        G2Digest_Float(r.mFraction);
    }
}

// whether a call succeeded, for its outputs: a bool returned, every other return succeeds
inline bool G2Digest_Succeeded(bool value)
{
    return value;
}
template <typename R> bool G2Digest_Succeeded(const R& /*result*/)
{
    return true;
}

// a function of the interface called through its digest: G2Digested<decltype(&F)>::Call<F>
template <typename Pointer> struct G2Digested;
template <typename R, typename... A> struct G2Digested<R (*)(A...)> {
    template <R (*F)(A...)> static R Call(A... args)
    {
        if (!g2Digest.on) {
            return F(args...);
        }
        g2Digest.calls++;
        if constexpr (std::is_void_v<R>) {
            F(args...);
            (G2Digest_Out(args), ...);
        }
        else {
            R result = F(args...);
            G2Digest_Return(result);
            if (G2Digest_Succeeded(result)) {
                (G2Digest_Out(args), ...);
            }
            return result;
        }
    }
    // the function for an interface's entry, the digest's wrapper when it is on, the function itself otherwise:
    // re.G2API_AddBolt = G2Digested<decltype(re.G2API_AddBolt)>::Entry<G2API_AddBolt>()
    template <R (*F)(A...)> static R (*Entry())(A...) { return g2Digest.on ? &Call<F> : F; }
};

// a call made directly (the fuzzers'), through the digest when it is on
template <auto F, typename... Args> decltype(auto) G2Digest_Call(Args&&... args)
{
    return G2Digested<decltype(F)>::template Call<F>(std::forward<Args>(args)...);
}

// the command g2digest: the digest and the calls since the last one, then a new start
inline void G2Digest_Print()
{
    if (!g2Digest.on) {
        Q_Println("ghoul2 digest off (r_ghoul2Digest 1 before the renderer loads)");
        return;
    }
    Q_Println("ghoul2 digest {:016x} calls {}", g2Digest.hash, g2Digest.calls);
    g2Digest.hash = G2_DIGEST_START;
    g2Digest.calls = 0;
}
