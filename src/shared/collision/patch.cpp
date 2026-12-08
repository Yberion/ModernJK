/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// patch.cpp -- the curved patches (patch.h) for the games: patch_impl.h's definitions instantiated for double.

#include "patch_impl.h" // IWYU pragma: keep (the templates it defines, instantiated below)
#include "geometry.h"
#include "patch.h"
#include "trace_work.h"
#include "winding.h"

#include <expected>
#include <optional>

namespace collision::detail {

template class PatchBuilder<double>;
template std::expected<Winding<double>, FacetPolygonError> FacetPolygon(const PatchCollide<double>& pc, const Facet& facet) noexcept;
template std::optional<PatchContact<double>> TraceThroughPatchCollide(const TraceWork<double>& tw, const PatchCollide<double>& pc) noexcept;
template bool PositionTestInPatchCollide(const TraceWork<double>& tw, const PatchCollide<double>& pc) noexcept;

} // namespace collision::detail
