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

// The models' files the renderers read from the disk, a Ghoul2 mesh or animation or an MD3 mesh checked whole before
// its numbers are followed (ghoul2::CheckMeshFile, ghoul2::CheckAnimationFile, ghoul2::CheckMd3File), so that a
// malformed one never reaches the models' cache; a mesh's bones against its animation's. The three games' renderers
// compile it.

#include "G2_file.h"

#include <shared/ghoul2/file.h>
#include <shared/qcommon/q_color.h>
#include <shared/qcommon/q_fmt.h>
#include <shared/rd-common/mdx_format.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>

bool G2_CheckFile(const char* name, const void* buffer, long length)
{
    const std::span<const std::byte> file(static_cast<const std::byte*>(buffer), static_cast<std::size_t>(length));
    std::int32_t ident = 0;
    if (file.size() >= sizeof(ident)) {
        std::memcpy(&ident, file.data(), sizeof(ident));
    }
    std::expected<void, std::string> checked;
    if (file.size() < sizeof(ident)) {
        checked = std::unexpected("its " + std::to_string(file.size()) + " bytes hold no identifier");
    }
    // a mesh's animation is its animation's name with .gla: a file so named read as a mesh would name its own
    // animation in turn, without end
    else if (std::string_view(name).ends_with(".gla") && ident != MDXA_IDENT) {
        checked = std::unexpected(std::string("it is named as an animation but is not one"));
    }
    // an MD3's levels of detail are read by their names (_1.md3, _2.md3) into the MD3's model: another type there
    // would leave its levels unset
    else if (std::string_view(name).ends_with(".md3") && ident != ghoul2::MD3_IDENT) {
        checked = std::unexpected(std::string("it is named as an MD3 but is not one"));
    }
    else if (ident == MDXA_IDENT) {
        checked = ghoul2::CheckAnimationFile(file);
    }
    else if (ident == MDXM_IDENT) {
        checked = ghoul2::CheckMeshFile(file);
    }
    else if (ident == ghoul2::MD3_IDENT) {
        checked = ghoul2::CheckMd3File(file);
    }
    if (!checked) {
        Q_Println(S_COLOR_YELLOW "RE_RegisterModel: {}: {}", name, checked.error());
    }
    return checked.has_value();
}

bool G2_CheckMeshBones(const char* loader, const char* name, int bonesNamed, int animationBones, const char* animName)
{
    if (bonesNamed != animationBones) {
        Q_Println(S_COLOR_YELLOW "{}: {}: its surfaces name {} bones, not the {} of {}.gla", loader, name, bonesNamed, animationBones, animName);
        return false;
    }
    return true;
}
