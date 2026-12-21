# SPDX-License-Identifier: GPL-3.0-or-later
# Compiles shared GLSL stage bodies with prologue_spirv.glsl (desktop SPIR-V) or prologue_es3.glsl (Android GLES3).
set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/code/sys/shaders")
set(shader_gen "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(shader_headers)

if(RAGE_ANDROID)
    set(shader_prologue "${shader_dir}/prologue_es3.glsl")
else()
    find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)
    set(shader_prologue "${shader_dir}/prologue_spirv.glsl")
endif()

foreach(stage vert frag)
    foreach(shader triangle seal)
        set(body "${shader_dir}/${shader}.${stage}")
        set(combined "${shader_gen}/${shader}.${stage}.glsl")
        set(output "${shader_gen}/${shader}_${stage}.h")
        if(RAGE_ANDROID)
            add_custom_command(OUTPUT "${output}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${shader_gen}"
                COMMAND ${CMAKE_COMMAND} -E cat "${shader_prologue}" "${body}" > "${combined}"
                COMMAND ${CMAKE_COMMAND} "-DINPUT=${combined}" "-DOUTPUT=${output}"
                    "-DSYMBOL=${shader}_${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
                DEPENDS "${shader_prologue}" "${body}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
        else()
            set(spv "${shader_gen}/${shader}.${stage}.spv")
            add_custom_command(OUTPUT "${output}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${shader_gen}"
                COMMAND ${CMAKE_COMMAND} -E cat "${shader_prologue}" "${body}" > "${combined}"
                COMMAND ${GLSLANG_VALIDATOR} -S "${stage}" -V "${combined}" -o "${spv}"
                COMMAND ${CMAKE_COMMAND} "-DINPUT=${spv}" "-DOUTPUT=${output}"
                    "-DSYMBOL=${shader}_${stage}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
                DEPENDS "${shader_prologue}" "${body}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
        endif()
        list(APPEND shader_headers "${output}")
    endforeach()
endforeach()

add_custom_target(rage_shaders DEPENDS ${shader_headers})
