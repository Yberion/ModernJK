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

// G2_digest_fuzz.h -- the Ghoul2 calls' fuzzers' inputs replayed through two builds with the digest (G2_digest.h): with
// GHOUL2_FUZZ_DIGEST=<file>, each input appends a line to the file, the input's own FNV-1a hash, the digest of its calls
// and their count, so that two builds' files, sorted, compare input by input. A corpus is replayed with -runs=0.

#pragma once

#include "G2_digest.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

// the file the digests go to, none when the digest is off
inline const char* G2Digest_FuzzFile()
{
    return std::getenv("GHOUL2_FUZZ_DIGEST");
}

// before an input: its digest started again
inline void G2Digest_FuzzStart()
{
    g2Digest.hash = G2_DIGEST_START;
    g2Digest.calls = 0;
}

// after an input: its line written
inline void G2Digest_FuzzEnd(const std::uint8_t* data, std::size_t size)
{
    const char* file = G2Digest_FuzzFile();
    if (!g2Digest.on || file == nullptr) {
        return;
    }
    const std::uint64_t calls = g2Digest.hash;
    const std::uint64_t count = g2Digest.calls;
    G2Digest_FuzzStart();
    G2Digest_Bytes(data, size);
    if (std::FILE* out = std::fopen(file, "a")) {
        Q_FilePrintln(out, "{:016x} {:016x} {}", g2Digest.hash, calls, count);
        std::fclose(out);
    }
}
