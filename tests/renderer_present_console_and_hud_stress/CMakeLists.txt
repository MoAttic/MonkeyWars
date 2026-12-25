# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile inputs for the windowless renderer units. test_present_stress covers viewport cover, pass targets and split
# screen rectangles. test_overlay_stress covers the HUD pass, the font cache and the console on a fake platform.
# test_world_stress covers interpolation, models and the dynamic light sidecar.
foreach(area present overlay world)
    set(name renderer_stress_${area})
    add_executable(${name} test_${area}_stress.c)
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${name} PRIVATE rw_engine)
    rw_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 60)
endforeach()
