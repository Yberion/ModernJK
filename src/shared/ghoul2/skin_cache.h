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

// The skinned surfaces of an entity's models kept for the pose they were skinned in, so that a Ghoul2 test of an
// entity already tested in that pose reads them instead of skinning its models again
#pragma once

#include <cstddef>
#include <span>
#include <vector>
#include <memory>

namespace ghoul2 {

// One entity's: its pose's key, which the caller makes from everything that decides the skinning (the instant, the
// bones' and the surfaces' overrides, the models, the scale, the level of detail), and the storage the caller laid
// its skinned surfaces out in
class SkinCache {
public:
    // whether key is the pose kept
    [[nodiscard]] bool Holds(std::span<const std::byte> key) const noexcept;
    // a new pose kept: its key, and bytes of storage for its surfaces, not cleared (the caller writes what it reads), which
    // stays where it is until a Keep asks for more
    [[nodiscard]] std::span<std::byte> Keep(std::span<const std::byte> key, std::size_t bytes);
    // no pose kept
    void Forget() noexcept;
    // the storage of the pose kept
    [[nodiscard]] std::span<std::byte> Storage() noexcept { return {storage_.get(), size_}; }

private:
    std::vector<std::byte> key_;
    std::unique_ptr<std::byte[]> storage_; // NOLINT(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays): storage allocated without being cleared
    std::size_t capacity_ = 0;
    std::size_t size_ = 0;
    bool valid_ = false;
};

} // namespace ghoul2
