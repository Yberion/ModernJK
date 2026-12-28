#============================================================================
# Copyright (C) 2013 - 2018, OpenJK contributors
# Copyright (C) 2026, ModernJK contributors
#
# This file is part of the OpenJK source code.
#
# OpenJK is free software; you can redistribute it and/or modify it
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

# The tests of src/shared/qcommon/safe, without a framework (check.h)
add_executable(modernjk_test_safe main.cpp safe/string.cpp safe/limited_vector.cpp)
target_include_directories(modernjk_test_safe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_safe PRIVATE modernjk_safe_string modernjk_options modernjk_warnings
	modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_safe PRIVATE -static)
endif()
add_test(NAME modernjk.safe COMMAND modernjk_test_safe)

# The tests of src/shared/memory, the engines' memory; with AddressSanitizer, an allocation of a size no machine gives
# returns a null pointer, as without it, rather than stopping the test
if(TARGET modernjk_memory)
	add_executable(modernjk_test_memory memory/main.cpp)
	target_include_directories(modernjk_test_memory PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(modernjk_test_memory PRIVATE modernjk_memory modernjk_options modernjk_warnings modernjk_defines
		vendored::fmt)
	if(MINGW)
		target_link_options(modernjk_test_memory PRIVATE -static)
	endif()
	add_test(NAME modernjk.memory COMMAND modernjk_test_memory)
	set_tests_properties(modernjk.memory PROPERTIES ENVIRONMENT "ASAN_OPTIONS=allocator_may_return_null=1")
endif()

# The tests of src/shared/logs, the programs' logs
if(TARGET modernjk_logs)
	add_executable(modernjk_test_logs logs/main.cpp)
	target_include_directories(modernjk_test_logs PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(modernjk_test_logs PRIVATE modernjk_logs modernjk_options modernjk_warnings modernjk_defines
		vendored::fmt)
	if(MINGW)
		target_link_options(modernjk_test_logs PRIVATE -static)
	endif()
	add_test(NAME modernjk.logs COMMAND modernjk_test_logs)
endif()

# The tests of src/code/Ratl, the pool of the single player games' names
add_executable(modernjk_test_ratl Ratl/hash_pool.cpp)
target_include_directories(modernjk_test_ratl PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_ratl PRIVATE modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_ratl PRIVATE -static)
endif()
add_test(NAME modernjk.ratl COMMAND modernjk_test_ratl)

# The tests of src/shared/qcommon/q_fmt.h and q_fmt.cpp
add_executable(modernjk_test_fmt qcommon/q_fmt.cpp "${PROJECT_SOURCE_DIR}/src/shared/qcommon/q_fmt.cpp")
target_include_directories(modernjk_test_fmt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_fmt PRIVATE modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_fmt PRIVATE -static)
endif()
add_test(NAME modernjk.fmt COMMAND modernjk_test_fmt)

# The tests of src/shared/qcommon/q_rand.h and q_rand.cpp: the streams seeded from one fixed seed
add_executable(modernjk_test_rand qcommon/q_rand.cpp "${PROJECT_SOURCE_DIR}/src/shared/qcommon/q_rand.cpp")
target_include_directories(modernjk_test_rand PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_rand PRIVATE qlibm modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_rand PRIVATE -static)
endif()
add_test(NAME modernjk.rand COMMAND modernjk_test_rand)

# The tests of src/shared/qcommon/q_libm.h's Q_sinpi and Q_cospi
add_executable(modernjk_test_libm qcommon/q_libm.cpp)
target_include_directories(modernjk_test_libm PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_libm PRIVATE qlibm modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_libm PRIVATE -static)
endif()
add_test(NAME modernjk.libm COMMAND modernjk_test_libm)

# The tests of src/shared/qcommon/q_pacing.h: the main loop's frame deadlines
add_executable(modernjk_test_pacing qcommon/q_pacing.cpp)
target_include_directories(modernjk_test_pacing PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_pacing PRIVATE modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_pacing PRIVATE -static)
endif()
add_test(NAME modernjk.pacing COMMAND modernjk_test_pacing)

# The tests of src/shared/cgame/cg_frame_rate.h: the frames a second the games show
add_executable(modernjk_test_frame_rate cgame/cg_frame_rate.cpp)
target_include_directories(modernjk_test_frame_rate PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_frame_rate PRIVATE modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_frame_rate PRIVATE -static)
endif()
add_test(NAME modernjk.frame_rate COMMAND modernjk_test_frame_rate)

# The tests of src/shared/sound and of OpenAL Soft as the sound uses it, on the files of sound/data, and of a blade's
# contacts with the world (src/shared/qcommon/q_sound.h)
if(TARGET modernjk_sound AND TARGET vendored::openal)
	add_executable(modernjk_test_sound sound/main.cpp sound/ambient.cpp sound/bank.cpp sound/contacts.cpp sound/decoder.cpp sound/device.cpp sound/stream.cpp
		sound/voices.cpp sound/zones.cpp)
	target_include_directories(modernjk_test_sound PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(modernjk_test_sound PRIVATE modernjk_sound vendored::openal modernjk_options modernjk_warnings
		modernjk_defines vendored::fmt)
	if(MINGW)
		target_link_options(modernjk_test_sound PRIVATE -static)
	endif()
	add_test(NAME modernjk.sound COMMAND modernjk_test_sound "${CMAKE_CURRENT_SOURCE_DIR}/sound/data" "${PROJECT_SOURCE_DIR}/assets")
endif()

# The tests of src/shared/platform and of SDL 3 as it is built for the client, on its dummy video driver (no screen
# needed)
add_executable(modernjk_test_client client/main.cpp client/button.cpp client/field.cpp client/frame_times.cpp client/keynames.cpp client/rumble.cpp
	client/stick.cpp)
target_include_directories(modernjk_test_client PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_client PRIVATE modernjk_client modernjk_options modernjk_warnings modernjk_defines
	vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_client PRIVATE -static)
endif()
add_test(NAME modernjk.client COMMAND modernjk_test_client)

# The tests of src/shared/collision, on a map built in memory
add_executable(modernjk_test_collision collision/main.cpp collision/map.cpp collision/load.cpp collision/trace.cpp collision/world.cpp collision/debug.cpp collision/exact.cpp collision/sectors.cpp
	"${PROJECT_SOURCE_DIR}/src/shared/qcommon/q_rand.cpp")
target_include_directories(modernjk_test_collision PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_collision PRIVATE modernjk_collision modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_collision PRIVATE -static)
endif()
add_test(NAME modernjk.collision COMMAND modernjk_test_collision)

# The tests of src/shared/ghoul2: the skinning against the engines' code before the library, the cache
add_executable(modernjk_test_ghoul2 ghoul2/main.cpp "${PROJECT_SOURCE_DIR}/src/shared/qcommon/q_rand.cpp")
target_include_directories(modernjk_test_ghoul2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_ghoul2 PRIVATE modernjk_ghoul2 modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_ghoul2 PRIVATE -static)
endif()
add_test(NAME modernjk.ghoul2 COMMAND modernjk_test_ghoul2)

# The tests of src/shared/ui, the menus' code that needs no engine (where an arrow takes the focus)
add_executable(modernjk_test_ui ui/main.cpp ui/navigation.cpp)
target_include_directories(modernjk_test_ui PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(modernjk_test_ui PRIVATE modernjk_ui_navigation modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
if(MINGW)
	target_link_options(modernjk_test_ui PRIVATE -static)
endif()
add_test(NAME modernjk.ui COMMAND modernjk_test_ui)
if(TARGET modernjk_platform)
	add_executable(modernjk_test_platform platform/main.cpp platform/gamepad.cpp platform/input.cpp platform/menus.cpp platform/real.cpp
		platform/sdl.cpp platform/window.cpp)
	target_include_directories(modernjk_test_platform PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(modernjk_test_platform PRIVATE modernjk_platform modernjk_platform_menus vendored::sdl
		modernjk_options modernjk_warnings modernjk_defines vendored::fmt)
	if(MINGW)
		target_link_options(modernjk_test_platform PRIVATE -static)
	endif()
	add_test(NAME modernjk.platform COMMAND modernjk_test_platform)
endif()

# The tests of src/shared/rd-common, its output stage without OpenGL; by hand with the argument "real", the stage on
# the system's own driver in a window of the platform layer
if(TARGET modernjk_render_output AND TARGET modernjk_platform)
	add_executable(modernjk_test_rd_common rd-common/main.cpp rd-common/real.cpp)
	target_include_directories(modernjk_test_rd_common PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src")
	target_link_libraries(modernjk_test_rd_common PRIVATE modernjk_render_output modernjk_platform vendored::sdl modernjk_options
		modernjk_warnings modernjk_defines vendored::fmt)
	if(MINGW)
		target_link_options(modernjk_test_rd_common PRIVATE -static)
	endif()
	add_test(NAME modernjk.rd-common COMMAND modernjk_test_rd_common)
endif()
