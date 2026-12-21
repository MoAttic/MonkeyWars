# SPDX-License-Identifier: GPL-3.0-or-later
# Split screen viewport geometry of the real Camera_UpdateViewportLayoutAndBounds, on the 32 and 64 bit guest paths.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCameraSplitTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(camera_unit "${root}/code/game/src/CAMERA/CAMERA/CAMERA.c")
set(world_units
    "${root}/code/game/src/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${root}/code/game/src/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${root}/code/game/src/ENGINE/GREGION/GREGION.c"
    "${root}/code/game/src/ENGINE/VISDATA/VISDATA.c")
set_source_files_properties("${camera_unit}" ${world_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-w;-include;${root}/shim/boot/native.h")
add_executable(test_camera_far test_camera_far.c "${camera_unit}" ${world_units} "${root}/code/renderer/r_math.c" "${root}/code/renderer/r_interp.c")
set_source_files_properties(test_camera_split.c PROPERTIES
    COMPILE_OPTIONS "-Wno-incompatible-pointer-types;-include;${root}/shim/boot/native.h")
# The test's own stubs come first and win over the cartridge copies the layout reaches.
add_executable(test_camera_split test_camera_split.c "${camera_unit}" "${root}/code/renderer/r_interp.c")
target_link_options(test_camera_split PRIVATE -Wl,--allow-multiple-definition)

foreach(name camera_split camera_far)
    set(target test_${name})
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/shim" "${root}/shim/boot")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Werror ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
    if(RAGE_N64COMPAT_M32)
        target_compile_options(${target} PRIVATE -m32)
        target_link_options(${target} PRIVATE -m32)
    endif()
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE m)
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()

if(NOT RAGE_N64COMPAT_M32)
    find_package(OpenGL QUIET COMPONENTS OpenGL EGL)
    if(TARGET OpenGL::EGL AND TARGET OpenGL::OpenGL)
        target_sources(test_camera_far PRIVATE camera_far_gl.c)
        target_compile_definitions(test_camera_far PRIVATE CAMERA_EGL)
        target_link_libraries(test_camera_far PRIVATE OpenGL::EGL OpenGL::OpenGL)
        foreach(api gl es)
            add_test(NAME camera_far_${api} COMMAND test_camera_far ${api})
            set_tests_properties(camera_far_${api} PROPERTIES LABELS image TIMEOUT 30)
        endforeach()
    endif()
endif()
