#============================================================================
# Copyright (C) 2026, ModernJK contributors
#
# This file is part of the ModernJK source code.
#
# ModernJK is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License version 2 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, see <http://www.gnu.org/licenses/>.
#============================================================================

# Ghoul2's skeleton and test of the traces for the engines (the skeleton's evaluation, the models' skinning for the
# traces, its cache, the exact sweep of a sphere against their triangles): one static library,
# built with the collision's strict warnings, its headers included from src/ (<shared/ghoul2/skin.h>); the file
# format is <shared/rd-common/mdx_format.h>. Position independent, for the client's renderer, a module
add_library(modernjk_ghoul2 STATIC skeleton.cpp skin_cache.cpp trace.cpp tree.cpp)
target_include_directories(modernjk_ghoul2 PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_ghoul2 PUBLIC qlibm PRIVATE modernjk_options modernjk_defines netcodec_warnings)
set_target_properties(modernjk_ghoul2 PROPERTIES POSITION_INDEPENDENT_CODE ON)
modernjk_clang_tidy_as_errors(modernjk_ghoul2)
