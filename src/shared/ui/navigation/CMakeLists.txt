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

# The menus' navigation (where an arrow takes the focus): one static library independent of the engines, built with the
# strict warnings netcodec has, its headers included from src/ (<shared/ui/navigation/navigation.h>); position
# independent, since the multiplayer's UI and cgame modules are shared libraries
add_library(modernjk_ui_navigation STATIC navigation.cpp)
target_include_directories(modernjk_ui_navigation PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_ui_navigation PRIVATE modernjk_options netcodec_warnings)
set_target_properties(modernjk_ui_navigation PROPERTIES POSITION_INDEPENDENT_CODE ON)
# clean under its own clang-tidy checks (.clang-tidy here), so their findings are errors in the clang-tidy preset
modernjk_clang_tidy_as_errors(modernjk_ui_navigation)
