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

# The single player's renderers (OpenGL): Jedi Academy's, and Jedi Outcast's from the same sources with JK2_MODE
add_library(sp_renderer_common INTERFACE)
target_sources(sp_renderer_common INTERFACE
	G2_save.cpp
	tr_WorldEffects.cpp
	tr_arb.cpp
	tr_backend.cpp
	tr_bsp.cpp
	tr_cmds.cpp
	tr_draw.cpp
	tr_ghoul2.cpp
	tr_image.cpp
	tr_init.cpp
	tr_light.cpp
	tr_main.cpp
	tr_marks.cpp
	tr_mesh.cpp
	tr_model.cpp
	tr_quicksprite.cpp
	tr_scene.cpp
	tr_shade.cpp
	tr_shade_calc.cpp
	tr_shader.cpp
	tr_shadows.cpp
	tr_skin.cpp
	tr_sky.cpp
	tr_stl.cpp
	tr_subs.cpp
	tr_surface.cpp
	tr_surfacesprites.cpp
	tr_world.cpp
	../qcommon/q_shared.cpp
	../rd-common/tr_font.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_model.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_curve.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_debug_draw.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_patch_stitch.cpp)
# its own folder: the renderer's tr_local.h for Ghoul2's shared files (src/shared/ghoul2/engine)
target_include_directories(sp_renderer_common INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src/code" "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(sp_renderer_common INTERFACE RENDERER _JK2EXE)
target_link_libraries(sp_renderer_common INTERFACE vendored::gsl_lite modernjk_shared_common modernjk_safe_string
	modernjk_rd_common modernjk_render_output_engine modernjk_ghoul2 OpenGL::GL)

if(modernjk_BUILD_SP)
	add_library(rdsp-vanilla MODULE)
	set_target_properties(rdsp-vanilla PROPERTIES OUTPUT_NAME "rdsp-vanilla_${modernjk_ARCH}" PREFIX "")
	target_link_libraries(rdsp-vanilla PRIVATE sp_renderer_common modernjk_options modernjk_warnings modernjk_defines)
	install(TARGETS rdsp-vanilla LIBRARY DESTINATION "${modernjk_INSTALL_JKA}")
endif()

if(modernjk_BUILD_JK2)
	add_library(rdjosp-vanilla MODULE)
	set_target_properties(rdjosp-vanilla PROPERTIES OUTPUT_NAME "rdjosp-vanilla_${modernjk_ARCH}" PREFIX "")
	target_compile_definitions(rdjosp-vanilla PRIVATE JK2_MODE)
	target_link_libraries(rdjosp-vanilla PRIVATE sp_renderer_common modernjk_options modernjk_warnings modernjk_defines)
	install(TARGETS rdjosp-vanilla LIBRARY DESTINATION "${modernjk_INSTALL_JK2}")
endif()
