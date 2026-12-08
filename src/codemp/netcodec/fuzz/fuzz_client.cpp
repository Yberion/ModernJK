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

// libFuzzer target on the client packet decoder (preset windows-clang-netcodec-fuzz: clang, ASan + UBSan,
// every netcodec target instrumented for coverage): the server decodes packets from anyone. Inputs are decoded with a
// fixed server state: the last message sent is kLatest, and the server holds one base (that of a synthetic packet,
// test/client_synthetic.h, seed 1) for whichever message a packet acknowledges. Each input must decode without fault;
// when it decodes, it is coded again against the base its decoding used and decoded again, and the result must equal
// the first decode (the decoder accepts nothing the encoder cannot code).
// Corpus: fuzz/corpus_client (committed, minimised with -merge=1). It is tied to that state and to the format: after a
// change of either, rebuild it (--write-seeds=<dir> writes 256 synthetic packets coded against the state, then exits;
// fuzz from them, then -merge=1 into an emptied fuzz/corpus_client).
// Run: netcodec_fuzz_client -max_len=4096 -timeout=10 -rss_limit_mb=2048 -max_total_time=<s> <work dir> fuzz/corpus_client
// (new inputs go to the first directory, so keep the committed corpus second)
#include "synthetic.h"

#include <netcodec/codec.h>

#include <client_synthetic.h>
#include <fmt/base.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <ios>

using namespace netcodec;

namespace {

constexpr int64_t kLatest = 1000;

// the one base the server holds, for any acknowledged message; records whether a decode used it
struct AnyBase final : ClientBaseLookup {
    ClientBase base;
    mutable bool used = false;
    [[nodiscard]] bool Find(int64_t /*sequence*/, ClientBase& b) const override
    {
        b = base;
        used = true;
        return true;
    }
};

AnyBase* g_lookup = nullptr;

void WriteSeeds(const char* dir)
{
    ClientPacketEncoder enc;
    ClientPacket p;
    HeaderRecord h;
    PlayerState ps{};
    size_t written = 0;
    for (uint64_t k = 0; k < 256; k++) {
        synth::Rng r(0xC11E0000ULL + k);
        test::SyntheticPacket(r, p, h, ps);
        p.ack = kLatest - static_cast<int64_t>(r.Below(256));
        std::vector<uint8_t> out;
        if (!enc.Encode(p, r.Below(4) != 0 ? &g_lookup->base : nullptr, size_t{1} << 16U, out))
            continue;
        const std::string path = std::string(dir) + "/seed_" + std::to_string(k);
        std::ofstream file(path, std::ios::binary);
        if (!file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()))) {
            fmt::println(stderr, "cannot write {}", path);
            std::exit(1);
        }
        written++;
    }
    fmt::println("{} seeds written to {}", written, dir);
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv) // NOLINT(readability-non-const-parameter,misc-const-correctness): libFuzzer's signature
{
    static AnyBase lookup;
    g_lookup = &lookup;
    synth::Rng r(1);
    ClientPacket p;
    HeaderRecord h;
    PlayerState ps{};
    test::SyntheticPacket(r, p, h, ps);
    lookup.base = ClientBaseOf(h, ps);
    for (int i = 1; i < *argc; i++)
        if (std::strncmp((*argv)[i], "--write-seeds=", 14) == 0) {
            WriteSeeds((*argv)[i] + 14);
            std::exit(0);
        }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    static ClientPacketEncoder enc;
    static ClientPacket d1, d2;
    static std::vector<uint8_t> again;
    g_lookup->used = false;
    if (!DecodeClientPacket(std::span<const uint8_t>(data, size), kLatest, *g_lookup, d1))
        return 0;
    const bool used = g_lookup->used;
    if (!enc.Encode(d1, used ? &g_lookup->base : nullptr, size_t{1} << 16U, again)) {
        fmt::println(stderr, "the encoder refuses a decoded client packet");
        std::abort();
    }
    g_lookup->used = false;
    if (!DecodeClientPacket(again, kLatest, *g_lookup, d2) || g_lookup->used != used || !test::SamePacket(d2, d1)) {
        fmt::println(stderr, "decode(encode(decode(x))) differs from decode(x)");
        std::abort();
    }
    return 0;
}
