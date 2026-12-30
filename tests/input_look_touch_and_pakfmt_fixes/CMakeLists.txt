# SPDX-License-Identifier: GPL-3.0-or-later
# Edge inputs of the look, tune, touch, mouse, pad, seat, script, map, keyboard and Controller Pak modules.
set(name input_look_touch_and_pakfmt_fixes)
add_executable(test_${name}
    test_${name}.c
    "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c"
    # The seeded card is built by the badge tools, not by the plugin, so the test compiles it in.
    "${PROJECT_SOURCE_DIR}/code/input/in_pak_seed.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_badge_seed.c")
target_link_libraries(test_${name} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_${name})
add_test(NAME ${name} COMMAND test_${name})
set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
