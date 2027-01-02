# SPDX-License-Identifier: GPL-3.0-or-later
# Compiles the shared GLSL stage bodies in code/sys/shaders. Each body has no version line. The prologue in front of it is
# prologue_spirv.glsl on the desktop. OpenGL ES embeds the joined text behind prologue_es3.glsl or prologue_es2.glsl.
# The desktop bytes are what the platform's one SDL_GPU driver takes: Linux embeds the SPIR-V of glslangValidator for
# Vulkan. Windows embeds DXIL for Direct3D 12, which SPIRV-Cross and then DXC make from that SPIR-V, so a PC or VM with no
# Vulkan driver draws on its Direct3D 12 hardware or on WARP. Every target writes generated/<shader>_<stage>.h with the
# symbol <shader>_<stage>.
set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/code/sys/shaders")
set(shader_gen "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(shader_headers)

if(RAGE_GPU STREQUAL "sdl")
    find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)
endif()
set(shader_prologue "${shader_dir}/prologue_spirv.glsl")

# The Windows shader tools run on the build host: DXC from its pinned release, and SPIRV-Cross built from its pin with the
# host's Clang, so no toolchain setting of the cross build reaches it.
if(WIN32)
    if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "x86_64")
        message(FATAL_ERROR "Windows shaders: the pinned DXC runs on x86_64 Linux, not on "
            "${CMAKE_HOST_SYSTEM_PROCESSOR} ${CMAKE_HOST_SYSTEM_NAME}")
    endif()
    include(ExternalProject)
    rage_dep_archive(dxc 96faadc7f5c282d2ffda49804beb4c3ee38127bc252b723234e3c5cdf7aa39a1
        https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2609/linux_dxc_2026_09_28.x86_x64.tar.gz)
    set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
    FetchContent_MakeAvailable(dxc)
    unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
    set(shader_dxc "${dxc_SOURCE_DIR}/bin/dxc")
    # SOURCE_SUBDIR names no directory, so the sources are fetched and not added to this build.
    rage_dep(spirv_cross https://github.com/KhronosGroup/SPIRV-Cross.git 1a6169566c73d3da552748fc372fe2bbb856e46e
        SOURCE_SUBDIR rage-fetch-only)
    set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
    FetchContent_MakeAvailable(spirv_cross)
    unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
    get_filename_component(shader_clang_dir "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(RAGE_HOST_CXX NAMES clang++-${RAGE_REQUIRED_CLANG_MAJOR} clang++ HINTS "${shader_clang_dir}" REQUIRED
        NO_DEFAULT_PATH DOC "Host C++ compiler for SPIRV-Cross")
    set(shader_cross_dir "${CMAKE_BINARY_DIR}/host-tools/spirv-cross")
    set(shader_cross "${shader_cross_dir}/spirv-cross")
    ExternalProject_Add(rage_spirv_cross
        SOURCE_DIR "${spirv_cross_SOURCE_DIR}"
        BINARY_DIR "${shader_cross_dir}"
        CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=${RAGE_HOST_CXX}"
            "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" -DSPIRV_CROSS_ENABLE_TESTS=OFF
        BUILD_COMMAND "${CMAKE_COMMAND}" --build "${shader_cross_dir}" --target spirv-cross
        BUILD_BYPRODUCTS "${shader_cross}"
        INSTALL_COMMAND "")
endif()

# The prologue is joined to a body when CMake configures, and CMake configures again when either changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_prologue}")
file(READ "${shader_prologue}" shader_prologue_text)
# The surface light and the shadow lookup are the engine's, one text for both devices.
set(shader_light "${motech_SOURCE_DIR}/src/render/light_surface.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_light}")
file(READ "${shader_light}" shader_light_text)
set(shader_combiner "${motech_SOURCE_DIR}/src/render/combiner.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_combiner}")
file(READ "${shader_combiner}" shader_combiner_text)
# The linear fog is one text for both stages, which the unit test renderer_fog_depth builds as C.
set(shader_fog "${shader_dir}/fog_depth.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_fog}")
file(READ "${shader_fog}" shader_fog_text)
# The flash on the weapon in the hand, which the unit test r_test_r_model builds as C.
set(shader_flash "${shader_dir}/weapon_flash.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_flash}")
file(READ "${shader_flash}" shader_flash_text)
# The fade of a clear surface near the scene, which the unit test renderer_soft_depth builds as C.
set(shader_soft "${shader_dir}/soft_depth.glsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_soft}")
file(READ "${shader_soft}" shader_soft_text)
file(MAKE_DIRECTORY "${shader_gen}")

# rage_shader_join(<joined file> <prologue text> <body file> <define lines>): writes one whole shader text.
function(rage_shader_join joined prologue_text body defines)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_dir}/${body}")
    file(READ "${shader_dir}/${body}" body_text)
    string(REPLACE "/* MOTECH_LIGHT_SURFACE */" "${shader_light_text}" body_text "${body_text}")
    string(REPLACE "/* MOTECH_COMBINER */" "${shader_combiner_text}" body_text "${body_text}")
    string(REPLACE "/* RW_FOG_DEPTH */" "${shader_fog_text}" body_text "${body_text}")
    string(REPLACE "/* RW_WEAPON_FLASH */" "${shader_flash_text}" body_text "${body_text}")
    string(REPLACE "/* RW_SOFT_DEPTH */" "${shader_soft_text}" body_text "${body_text}")
    # Written only when the text changes: a newer file would compile the shaders and relink every user of the renderer.
    set(joined_text "${prologue_text}\n${defines}${body_text}")
    set(written_text "")
    if(EXISTS "${joined}")
        file(READ "${joined}" written_text)
    endif()
    if(NOT written_text STREQUAL joined_text)
        file(WRITE "${joined}" "${joined_text}")
    endif()
endfunction()

# rage_shader(<symbol> <vert|frag> <body file> <define lines>): generated/<symbol>.h from the prologue, the defines and
# the body.
function(rage_shader symbol stage body defines)
    set(joined "${shader_gen}/${symbol}.glsl")
    set(output "${shader_gen}/${symbol}.h")
    rage_shader_join("${joined}" "${shader_prologue_text}" "${body}" "${defines}")
    set(commands)
    set(tools)
    set(spirv "${shader_gen}/${symbol}.spv")
    set(commands COMMAND ${GLSLANG_VALIDATOR} -Os -g0 -S ${stage} -V "${joined}" -o "${spirv}")
    set(embedded "${spirv}")
    if(WIN32)
        set(hlsl "${shader_gen}/${symbol}.hlsl")
        set(embedded "${shader_gen}/${symbol}.dxil")
        set(profile_vert vs_6_0)
        set(profile_frag ps_6_0)
        list(APPEND commands
            COMMAND "${shader_cross}" "${spirv}" --hlsl --shader-model 60 --output "${hlsl}"
            COMMAND "${shader_dxc}" -nologo -T ${profile_${stage}} -E main -Fo "${embedded}" "${hlsl}")
        set(tools rage_spirv_cross "${shader_cross}" "${shader_dxc}")
    endif()
    add_custom_command(OUTPUT "${output}"
        ${commands}
        COMMAND "${RAGE_EMBED_BINARY}" --input "${embedded}" --output "${output}" --symbol "${symbol}" --shader
        DEPENDS "${joined}" "${RAGE_EMBED_BINARY}" ${tools} VERBATIM)
    set(shader_headers ${shader_headers} "${output}" PARENT_SCOPE)
endfunction()

# rage_shaders_es(<gles3|gles2> <folder> <headers variable>): the texts that a version of OpenGL ES embeds, behind its
# prologue. A version of a test on a Linux host puts the folder on its include path.
set(shader_prologue_gles3 prologue_es3.glsl)
set(shader_texts_gles3 triangle_vert:triangle.vert triangle_frag:triangle.frag shadow_vert:shadow.vert shadow_frag:shadow.frag)
set(shader_prologue_gles2 prologue_es2.glsl)
set(shader_texts_gles2 triangle_es2_vert:triangle.vert triangle_es2_frag:triangle.frag depth_es2_vert:shadow.vert
    depth_es2_frag:shadow.frag)
function(rage_shaders_es version folder headers)
    file(MAKE_DIRECTORY "${folder}")
    set(prologue "${shader_dir}/${shader_prologue_${version}}")
    set_property(DIRECTORY "${PROJECT_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${prologue}")
    file(READ "${prologue}" prologue_text)
    set(made)
    foreach(text IN LISTS shader_texts_${version})
        string(REGEX MATCH "^(.*):(.*)$" unused "${text}")
        set(symbol "${CMAKE_MATCH_1}")
        set(body "${CMAKE_MATCH_2}")
        set(joined "${folder}/${symbol}.glsl")
        rage_shader_join("${joined}" "${prologue_text}" "${body}" "")
        add_custom_command(OUTPUT "${folder}/${symbol}.h"
            COMMAND "${RAGE_EMBED_BINARY}" --input "${joined}" --output "${folder}/${symbol}.h" --symbol "${symbol}" --shader
            DEPENDS "${joined}" "${RAGE_EMBED_BINARY}" VERBATIM)
        list(APPEND made "${folder}/${symbol}.h")
    endforeach()
    set(${headers} "${made}" PARENT_SCOPE)
endfunction()

if(RAGE_GPU STREQUAL "soft")
    add_custom_target(rage_shaders) # the software device has no shader
    return()
endif()

if(NOT RAGE_GPU STREQUAL "sdl")
    rage_shaders_es(${RAGE_GPU} "${shader_gen}" shader_headers)
    add_custom_target(rage_shaders DEPENDS ${shader_headers})
    return()
endif()

rage_shader(triangle_vert vert triangle.vert "")
foreach(stage vert frag)
    rage_shader(shadow_${stage} ${stage} shadow.${stage} "")
endforeach()
rage_shader(shadow_solid_frag frag shadow.frag "#define RW_KEEPS_ALL 1\n")

# The mesh fragment stage is built in the bodies that RW_VARIANT selects (1 plain, 2 glyph, 3 lit, 4 program,
# 5 the edge smoothing of the composite, 6 flat, 7 lit program). A modulate draw with no lights, alpha compare, three point filter, fade or
# soft edge runs the flat body. Any other draw that
# needs no lights, no combiner program and no volumetric fog runs the plain body, a lit draw runs the lit body of its shadow
# tier, a combiner program with neither lights nor volumetric fog runs the program body, and a glyph runs the glyph body, so a
# device with no hardware (a software rasterizer) neither compiles nor steps the whole body for every pixel.
rage_shader(triangle_lit_program_frag frag triangle.frag "#define RW_VARIANT 7\n")
rage_shader(triangle_plain_frag frag triangle.frag "#define RW_VARIANT 1\n")
rage_shader(triangle_program_frag frag triangle.frag "#define RW_VARIANT 4\n")
rage_shader(triangle_glyph_frag frag triangle.frag "#define RW_VARIANT 2\n")
rage_shader(triangle_fxaa_frag frag triangle.frag "#define RW_VARIANT 5\n")
rage_shader(triangle_flat_frag frag triangle.frag "#define RW_VARIANT 6\n")
rage_shader(triangle_lit_low_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 1\n")
rage_shader(triangle_lit_medium_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 4\n")
rage_shader(triangle_lit_high_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 9\n")
# A wall with baked light runs a lit body that holds nothing but a wall, once with a discard and once without
# (code/sys/sys_gpu_sdl_program.h). Walls cover most of a picture, so the whole lit body costs the most there.
foreach(kind "" _solid)
    set(wall "#define RW_ROLE 1\n")
    if(kind STREQUAL "_solid")
        string(APPEND wall "#define RW_KEEPS_ALL 1\n")
    endif()
    rage_shader(triangle_wall_program${kind}_frag frag triangle.frag "#define RW_VARIANT 7\n${wall}")
    rage_shader(triangle_wall_low${kind}_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 1\n${wall}")
    rage_shader(triangle_wall_medium${kind}_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 4\n${wall}")
    rage_shader(triangle_wall_high${kind}_frag frag triangle.frag "#define RW_VARIANT 3\n#define MOTECH_SHADOW_TAPS 9\n${wall}")
endforeach()

add_custom_target(rage_shaders DEPENDS ${shader_headers})
