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

#include "skin_cache.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>

namespace ghoul2 {

bool SkinCache::Holds(std::span<const std::byte> key) const noexcept
{
    return valid_ && std::ranges::equal(key, key_);
}

std::span<std::byte> SkinCache::Keep(std::span<const std::byte> key, std::size_t bytes)
{
    key_.assign(key.begin(), key.end());
    if (bytes > capacity_) {
        // NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays): storage allocated without being cleared
        storage_ = std::make_unique_for_overwrite<std::byte[]>(bytes);
        capacity_ = bytes;
    }
    size_ = bytes;
    valid_ = true;
    return {storage_.get(), size_};
}

void SkinCache::Forget() noexcept
{
    valid_ = false;
}

} // namespace ghoul2
