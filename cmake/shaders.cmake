# SPDX-License-Identifier: GPL-3.0-or-later
# Compiles the shared GLSL stage bodies in code/sys/shaders. Each body has no version line. The prologue in front of it is
# prologue_spirv.glsl for glslangValidator on the desktop (SPIR-V for SDL_GPU) and prologue_es3.glsl on Android, where the
# joined text is embedded for GLES 3.0. Both targets write generated/<shader>_<stage>.h with the symbol <shader>_<stage>.
set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/code/sys/shaders")
set(shader_gen "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(shader_headers)

if(RAGE_ANDROID)
    set(shader_prologue "${shader_dir}/prologue_es3.glsl")
else()
    find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)
    set(shader_prologue "${shader_dir}/prologue_spirv.glsl")
endif()

# The prologue and a body are joined when CMake configures, and CMake configures again when either changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${shader_prologue}")
file(READ "${shader_prologue}" shader_prologue_text)
file(MAKE_DIRECTORY "${shader_gen}")

foreach(stage vert frag)
    foreach(shader triangle seal)
        set(body "${shader_dir}/${shader}.${stage}")
        set(joined "${shader_gen}/${shader}.${stage}.glsl")
        set(output "${shader_gen}/${shader}_${stage}.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${body}")
        file(READ "${body}" shader_body_text)
        file(WRITE "${joined}" "${shader_prologue_text}\n${shader_body_text}")
        if(RAGE_ANDROID)
            set(embedded "${joined}")
        else()
            set(embedded "${shader_gen}/${shader}.${stage}.spv")
        endif()
        set(compile_commands)
        if(NOT RAGE_ANDROID)
            set(compile_commands COMMAND ${GLSLANG_VALIDATOR} -S "${stage}" -V "${joined}" -o "${embedded}")
        endif()
        add_custom_command(OUTPUT "${output}"
            ${compile_commands}
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${embedded}" "-DOUTPUT=${output}" "-DSYMBOL=${shader}_${stage}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
            DEPENDS "${joined}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
        list(APPEND shader_headers "${output}")
    endforeach()
endforeach()

# The mesh fragment stage is also built as three smaller bodies, selected by RW_VARIANT (1 plain, 2 glyph, 3 lit). A draw
# that needs no lights, no combiner program and no volumetric fog runs the plain body, a lit draw with no shadow casters
# runs the lit body, and a glyph runs the glyph body, so a device with no hardware (a software Vulkan) neither compiles nor
# steps the whole body for every pixel. Each writes
# generated/triangle_<variant>_frag.h with the symbol triangle_<variant>_frag.
set(shader_variant_plain 1)
set(shader_variant_glyph 2)
set(shader_variant_lit 3)
foreach(variant plain glyph lit)
    set(body "${shader_dir}/triangle.frag")
    set(joined "${shader_gen}/triangle_${variant}.frag.glsl")
    set(output "${shader_gen}/triangle_${variant}_frag.h")
    file(READ "${body}" shader_body_text)
    file(WRITE "${joined}" "${shader_prologue_text}\n#define RW_VARIANT ${shader_variant_${variant}}\n${shader_body_text}")
    if(RAGE_ANDROID)
        set(embedded "${joined}")
        set(compile_commands)
    else()
        set(embedded "${shader_gen}/triangle_${variant}.frag.spv")
        set(compile_commands COMMAND ${GLSLANG_VALIDATOR} -S frag -V "${joined}" -o "${embedded}")
    endif()
    add_custom_command(OUTPUT "${output}"
        ${compile_commands}
        COMMAND ${CMAKE_COMMAND} "-DINPUT=${embedded}" "-DOUTPUT=${output}" "-DSYMBOL=triangle_${variant}_frag"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS "${joined}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
    list(APPEND shader_headers "${output}")
endforeach()

add_custom_target(rage_shaders DEPENDS ${shader_headers})
