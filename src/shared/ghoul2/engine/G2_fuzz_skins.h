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

// G2_fuzz_skins.h -- the skins the Ghoul2 calls' fuzzers give their models (the multiplayer client's and the single
// player's targets, whose renderers load no skin file): skins 1 to FUZZ_SKINS, each naming some of the surfaces the
// fuzzer knows, turned off (the shader "*off") or drawn with the default shader, so that a skin's surfaces turned off
// (G2API_SetSkin) and the drawing's match of a surface's name in its skin are fuzzed. Skin h names surface k when its
// bit k % 4 is set, turned off when h + k is odd. Included after the renderer's tr_local.h (skin_t, shader_t).
#pragma once

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

inline constexpr int FUZZ_SKINS = 15;

// the skin of a handle, none for a handle out of 1 to FUZZ_SKINS
template <std::size_t N> skin_t* G2Fuzz_Skin(qhandle_t handle, const std::array<const char*, N>& surfaces, const shader_t& drawn)
{
    using SkinSurface = std::remove_pointer_t<std::remove_reference_t<decltype(std::declval<skin_t>().surfaces[0])>>;
    struct Skins {
        shader_t off{};
        std::array<std::array<SkinSurface, N>, FUZZ_SKINS> named{};
        std::array<skin_t, FUZZ_SKINS> skins{};
    };
    static Skins* const made = [&] {
        auto* const s = new Skins{};
        s->off = drawn;
        Q_strncpyz(s->off.name, "*off", sizeof(s->off.name));
        for (int h = 1; h <= FUZZ_SKINS; h++) {
            skin_t& skin = s->skins[h - 1];
            Q_strncpyz(skin.name, "fuzz.skin", sizeof(skin.name));
            for (std::size_t k = 0; k < N; k++) {
                if (((h >> (k % 4)) & 1) == 0) {
                    continue;
                }
                SkinSurface& surface = s->named[h - 1][skin.numSurfaces];
                Q_strncpyz(surface.name, surfaces[k], sizeof(surface.name));
                surface.shader = ((h + static_cast<int>(k)) & 1) != 0 ? &s->off : const_cast<shader_t*>(&drawn);
                skin.surfaces[skin.numSurfaces++] = &surface;
            }
        }
        return s;
    }();
    return handle >= 1 && handle <= FUZZ_SKINS ? &made->skins[handle - 1] : nullptr;
}
