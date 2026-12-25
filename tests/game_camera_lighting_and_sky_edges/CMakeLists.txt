# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases and hostile inputs of the camera, lighting, sky and player camera units. The real game library runs over its
# real data units. A test's own stubs come first and win over the library copies they replace.
cmake_minimum_required(VERSION 3.28)

set(game "${PROJECT_SOURCE_DIR}/code/game/src")
# The layout test compiles the camera unit itself, so the calls that unit makes to its own functions meet the stubs.
set(camera_units "${game}/CAMERA/CAMERA/CAMERA.c" "${game}/CAMERA/CAMERA/CAMERA_LENS.c")
set_source_files_properties(${camera_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

foreach(name camera light sky)
    set(target test_edges_${name})
    add_executable(${target} test_edges_${name}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE rw_engine)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME edges_${name} COMMAND ${target})
    set_tests_properties(edges_${name} PROPERTIES LABELS unit TIMEOUT 60)
endforeach()
target_sources(test_edges_camera PRIVATE ${camera_units})
