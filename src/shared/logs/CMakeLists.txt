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

# The programs' logs (logs.h), after the C++ Core Guidelines: clang-tidy at zero (.clang-tidy)
find_package(Threads REQUIRED)
add_library(modernjk_logs STATIC crash.cpp logs.cpp)
target_include_directories(modernjk_logs PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_logs PUBLIC Threads::Threads PRIVATE modernjk_options modernjk_defines netcodec_warnings)
set_target_properties(modernjk_logs PROPERTIES POSITION_INDEPENDENT_CODE ON)
modernjk_clang_tidy_as_errors(modernjk_logs)
