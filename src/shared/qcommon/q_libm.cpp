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

// q_libm.cpp -- the out-of-line functions of q_libm.h on LLVM libc's header-only math (libs/llvm-libc, C++17): correctly rounded
// for every float function and every double one except atan and atan2 (within 1 ulp, the same bits everywhere),
// identical on every compiler and platform measured (the same bits as CORE-MATH on the 2,097,152 inputs tested per function).
#include "q_libm.h"

#include <cctype>
#include <cerrno>

// LLVM libc is written in C++17: GCC reports its compound assignments to a volatile, deprecated in C++20
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wvolatile"
#endif
#include <shared/math/acos.h>
#include <shared/math/acosf.h>
#include <shared/math/asin.h>
#include <shared/math/asinf.h>
#include <shared/math/atan.h>
#include <shared/math/atan2.h>
#include <shared/math/atan2f.h>
#include <shared/math/atanf.h>
#include <shared/math/cos.h>
#include <shared/math/cosf.h>
#include <shared/math/cospif.h>
#include <shared/math/log.h>
#include <shared/math/log2.h>
#include <shared/math/log2f.h>
#include <shared/math/logf.h>
#include <shared/math/pow.h>
#include <shared/math/powf.h>
#include <shared/math/rsqrtf.h>
#include <shared/math/sin.h>
#include <shared/math/sinf.h>
#include <shared/math/sinpif.h>
#include <shared/math/tan.h>
#include <shared/math/tanf.h>
#include <shared/math/tanpif.h>
#include <src/__support/str_to_float.h>
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

float Q_sinf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::sinf(x);
}
float Q_cosf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::cosf(x);
}
float Q_tanf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::tanf(x);
}
float Q_asinf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::asinf(x);
}
float Q_acosf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::acosf(x);
}
float Q_atanf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::atanf(x);
}
float Q_atan2f(float y, float x) noexcept
{
    return LIBC_NAMESPACE::shared::atan2f(y, x);
}
float Q_logf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::logf(x);
}
float Q_log2f(float x) noexcept
{
    return LIBC_NAMESPACE::shared::log2f(x);
}
float Q_powf(float x, float y) noexcept
{
    return LIBC_NAMESPACE::shared::powf(x, y);
}
float Q_rsqrtf(float x) noexcept
{
    return LIBC_NAMESPACE::shared::rsqrtf(x);
}
float Q_sinpif(float x) noexcept
{
    return LIBC_NAMESPACE::shared::sinpif(x);
}
float Q_cospif(float x) noexcept
{
    return LIBC_NAMESPACE::shared::cospif(x);
}
float Q_tanpif(float x) noexcept
{
    return LIBC_NAMESPACE::shared::tanpif(x);
}

namespace {
constexpr double kDegreesPerRadian = 57.295779513082320876798154814105; // 180 / pi
}

float Q_atan2degf(float y, float x) noexcept
{
    return static_cast<float>(LIBC_NAMESPACE::shared::atan2(y, x) * kDegreesPerRadian);
}
float Q_atandegf(float x) noexcept
{
    return static_cast<float>(LIBC_NAMESPACE::shared::atan(x) * kDegreesPerRadian);
}
float Q_acosdegf(float x) noexcept
{
    return static_cast<float>(LIBC_NAMESPACE::shared::acos(x) * kDegreesPerRadian);
}

double Q_sin(double x) noexcept
{
    return LIBC_NAMESPACE::shared::sin(x);
}
double Q_cos(double x) noexcept
{
    return LIBC_NAMESPACE::shared::cos(x);
}

namespace {

// x = k / 2 + remainder, the remainder within 1/4 and exact (x - k / 2 subtracts two doubles within a factor 2 of each
// other, or k is 0), quarter the last two bits of k
struct HalfTurns {
    double remainder;
    unsigned quarter;
};

HalfTurns ReduceHalfTurns(double x) noexcept
{
    const double twice = 2.0 * x;
    if (!(Q_fabs(twice) < 0x1p53)) {
        // x is an integer (or not finite: the remainder a NaN), even from 2^53 on; below, its parity: x - 2 floor(x / 2)
        const double odd = Q_fabs(x) < 0x1p53 ? x - (2.0 * Q_floor(0.5 * x)) : 0.0;
        return {.remainder = 0.0 * x, .quarter = odd != 0.0 ? 2U : 0U};
    }
    const double k = Q_round(twice);
    return {.remainder = x - (0.5 * k), .quarter = static_cast<unsigned>(static_cast<long long>(k) & 3)};
}

} // namespace

double Q_sinpi(double x) noexcept
{
    const HalfTurns turns = ReduceHalfTurns(x);
    const double angle = Q_PI * turns.remainder;
    switch (turns.quarter) {
    case 0:
        return Q_sin(angle);
    case 1:
        return Q_cos(angle);
    case 2:
        return -Q_sin(angle);
    default:
        return -Q_cos(angle);
    }
}

double Q_cospi(double x) noexcept
{
    const HalfTurns turns = ReduceHalfTurns(x);
    const double angle = Q_PI * turns.remainder;
    switch (turns.quarter) {
    case 0:
        return Q_cos(angle);
    case 1:
        return -Q_sin(angle);
    case 2:
        return -Q_cos(angle);
    default:
        return Q_sin(angle);
    }
}
double Q_tan(double x) noexcept
{
    return LIBC_NAMESPACE::shared::tan(x);
}
double Q_asin(double x) noexcept
{
    return LIBC_NAMESPACE::shared::asin(x);
}
double Q_acos(double x) noexcept
{
    return LIBC_NAMESPACE::shared::acos(x);
}
double Q_atan(double x) noexcept
{
    return LIBC_NAMESPACE::shared::atan(x);
}
double Q_atan2(double y, double x) noexcept
{
    return LIBC_NAMESPACE::shared::atan2(y, x);
}
double Q_log(double x) noexcept
{
    return LIBC_NAMESPACE::shared::log(x);
}
double Q_log2(double x) noexcept
{
    return LIBC_NAMESPACE::shared::log2(x);
}
double Q_pow(double x, double y) noexcept
{
    return LIBC_NAMESPACE::shared::pow(x, y);
}

namespace {
// LLVM libc's parser as the C library's strtof and strtod
template <typename T> T StrToFloat(const char* str, const char** end) noexcept
{
    const auto result = LIBC_NAMESPACE::internal::strtofloatingpoint<T>(str);
    if (result.error != 0) {
        errno = result.error;
    }
    if (end != nullptr) {
        *end = str + result.parsed_len;
    }
    return result.value;
}

bool OnlySpace(const char* p) noexcept
{
    while (*p != '\0' && std::isspace(static_cast<unsigned char>(*p)) != 0) {
        ++p;
    }
    return *p == '\0';
}
} // namespace

float Q_strtof(const char* str, const char** end) noexcept
{
    return StrToFloat<float>(str, end);
}
double Q_strtod(const char* str, const char** end) noexcept
{
    return StrToFloat<double>(str, end);
}
double Q_atof(const char* str) noexcept
{
    return StrToFloat<double>(str, nullptr);
}

int Q_ScanFloats(const char* str, float* out, int count) noexcept
{
    const char* p = str;
    for (int i = 0; i < count; ++i) {
        const char* end = nullptr;
        const float value = Q_strtof(p, &end);
        if (end == p) {
            // as sscanf: the end of the input before the first number gives -1
            return (i == 0 && OnlySpace(p)) ? -1 : i;
        }
        out[i] = value;
        p = end;
    }
    return count;
}
