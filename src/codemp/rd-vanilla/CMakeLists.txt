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

# The multiplayer client's renderer (OpenGL), which the client loads
add_library(rd-vanilla MODULE
	tr_WorldEffects.cpp
	tr_arb.cpp
	tr_backend.cpp
	tr_bsp.cpp
	tr_cmds.cpp
	tr_decals.cpp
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
	tr_subs.cpp
	tr_surface.cpp
	tr_surfacesprites.cpp
	tr_world.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_API.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bolts.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_bones.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_file.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_gore.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_misc.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_surfaces.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skin_cache.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_trace.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_triangle_trees.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_load.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_model.cpp
	${PROJECT_SOURCE_DIR}/src/shared/ghoul2/engine/G2_skeleton.cpp
	../qcommon/q_shared.cpp
	../rd-common/tr_font.cpp
	../rd-common/tr_ghoul2_common.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_curve.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_debug_draw.cpp
	${PROJECT_SOURCE_DIR}/src/shared/rd-common/tr_patch_stitch.cpp)
set_target_properties(rd-vanilla PROPERTIES OUTPUT_NAME "rd-vanilla_${modernjk_ARCH}" PREFIX "")
# its own folder: the renderer's tr_local.h for Ghoul2's shared files (src/shared/ghoul2/engine)
target_include_directories(rd-vanilla PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/src/codemp" "${PROJECT_SOURCE_DIR}/src")
# RENDERER: the instances reached as the renderer's own (G2_types.h)
target_compile_definitions(rd-vanilla PRIVATE RENDERER)
target_link_libraries(rd-vanilla PRIVATE modernjk_shared_common modernjk_rd_common modernjk_render_output_engine modernjk_ghoul2 OpenGL::GL modernjk_options
	modernjk_warnings modernjk_defines)
install(TARGETS rd-vanilla LIBRARY DESTINATION "${modernjk_INSTALL_JKA}")
