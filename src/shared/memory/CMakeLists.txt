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

# The engines' memory (memory.h), after the C++ Core Guidelines: clang-tidy at zero (.clang-tidy)
add_library(modernjk_memory STATIC memory.cpp)
target_include_directories(modernjk_memory PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_memory PRIVATE modernjk_options modernjk_defines netcodec_warnings)
set_target_properties(modernjk_memory PROPERTIES POSITION_INDEPENDENT_CODE ON)
modernjk_clang_tidy_as_errors(modernjk_memory)

# The engines' Mem_* functions over the library (engine/), which each engine compiles against its own headers
# (<qcommon/qcommon.h>): one System for the program, the purge, the commands
add_library(modernjk_memory_engine INTERFACE)
target_sources(modernjk_memory_engine INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/engine/mem_engine.cpp")
target_link_libraries(modernjk_memory_engine INTERFACE modernjk_memory)

# The memory's libFuzzer target (clang only): sequences of allocations and frees (fuzz/). It compiles the library's source
# itself, instrumented for its coverage, so that the library the other targets link is not; libFuzzer gives main();
# llvm-mingw's driver refuses -fsanitize=fuzzer, so there the coverage it implies and libFuzzer's archive from the
# compiler's resource folder, as the collision's fuzzers do
if(modernjk_BUILD_FUZZ_TESTS)
	add_executable(memory_fuzz fuzz/fuzz_memory.cpp memory.cpp)
	target_include_directories(memory_fuzz PRIVATE "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(memory_fuzz PRIVATE modernjk_options modernjk_defines netcodec_warnings)
	modernjk_clang_tidy_as_errors(memory_fuzz)
	if(MINGW)
		execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -print-resource-dir OUTPUT_VARIABLE clang_resources
			OUTPUT_STRIP_TRAILING_WHITESPACE)
		target_compile_options(memory_fuzz PRIVATE -fsanitize-coverage=inline-8bit-counters,pc-table,trace-cmp)
		target_link_libraries(memory_fuzz PRIVATE "${clang_resources}/lib/windows/libclang_rt.fuzzer-x86_64.a")
	else()
		target_compile_options(memory_fuzz PRIVATE -fsanitize=fuzzer-no-link)
		target_link_options(memory_fuzz PRIVATE -fsanitize=fuzzer)
	endif()
endif()
