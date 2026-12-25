# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input, layout, navigation and boundary cases of the widgets, theme, text, caps and registered screens of code/ui.
# The first test drives the pure widgets and the text, console and keycap code over a memory file system. The second opens
# every registered screen through the real registry. Neither needs a window, a device or a cartridge.
if(NOT TARGET rw_engine)
    return()
endif()

function(ui_stress_test name)
    set(target test_ui_stress_${name})
    add_executable(${target} test_ui_stress_${name}.c ${ARGN})
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test stands in for the game side of the seam and the engine binding, so those win over the ones of the slices.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    rw_warnings(${target})
    add_test(NAME ui_stress_${name} COMMAND ${target})
    set_tests_properties(ui_stress_${name} PROPERTIES LABELS unit TIMEOUT 60)
endfunction()

ui_stress_test(widgets "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
ui_stress_test(screens)
