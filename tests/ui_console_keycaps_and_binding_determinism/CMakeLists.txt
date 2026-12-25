# SPDX-License-Identifier: GPL-3.0-or-later
# Bit identical digests of the menu UI: layout, draw commands, text measures and focus state. Every scenario runs three
# times, each in a forked child that starts from the same state with its stack and heap filled with another byte, so a read
# of memory nothing wrote changes a digest. It needs no window, no device and no cartridge.
if(NOT UNIX OR NOT TARGET rw_engine)
    return()
endif()
set(target test_ui_determinism)
add_executable(${target} test_ui_determinism.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/code/ui/tests"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
target_link_libraries(${target} PRIVATE rw_engine)
# The test stands in for the engine binding and the game side of the menu seam, so those win over the ones of the slices.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(${target})
foreach(test_case theme layout text console scene rates steel binding screens)
    add_test(NAME "ui_determinism_${test_case}" COMMAND ${target} "${test_case}")
    set_tests_properties("ui_determinism_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
