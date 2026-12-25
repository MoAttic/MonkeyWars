# SPDX-License-Identifier: GPL-3.0-or-later
# Exhaustive menu navigation over every registered screen, and stress of the theme, console, prompt and steel cap units.
if(NOT TARGET rw_engine)
    return()
endif()

add_executable(test_ui_nav_graph test_ui_nav_graph.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_include_directories(test_ui_nav_graph PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_ui_nav_graph PRIVATE rw_engine)
# The test stands in for the game side of the menu seam, and keeps each screen definition as it is registered.
target_link_options(test_ui_nav_graph PRIVATE -Wl,--allow-multiple-definition -Wl,--wrap=UI_ScreenRegister)

add_executable(test_ui_nav_stress test_ui_nav_stress.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_include_directories(test_ui_nav_stress PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_ui_nav_stress PRIVATE rw_engine)
target_compile_definitions(test_ui_nav_stress PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")

rw_warnings(test_ui_nav_graph)
rw_warnings(test_ui_nav_stress)
add_test(NAME ui_nav_graph COMMAND test_ui_nav_graph)
set_tests_properties(ui_nav_graph PROPERTIES LABELS unit TIMEOUT 30)
foreach(test_case theme_console prompts caps pack)
    add_test(NAME ui_nav_stress_${test_case} COMMAND test_ui_nav_stress ${test_case})
    set_tests_properties(ui_nav_stress_${test_case} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
