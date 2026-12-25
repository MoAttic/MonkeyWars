# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the HUD pass, the font, the fade veil, the menu grade, the image cache and the frame queue.
foreach(module r_hud_and_font_edges r_imagecache_and_queue_edges)
    add_executable(test_${module} test_${module}.c)
    target_link_libraries(test_${module} PRIVATE rw_engine)
    target_include_directories(test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${module})
    add_test(NAME ${module} COMMAND test_${module})
    set_tests_properties(${module} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
