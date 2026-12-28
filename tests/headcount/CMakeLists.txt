# SPDX-License-Identifier: GPL-3.0-or-later
# The humans and bots of a match: every turn of every count a mode allows keeps the sum inside its limits, and the two pages
# that ask for them show their rows. The unit is pure, so no game unit and no renderer is linked.
add_executable(test_headcount test_headcount.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/headcount_page.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c")
target_compile_features(test_headcount PRIVATE c_std_23)
target_include_directories(test_headcount PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_headcount PRIVATE motech_core motech_ui m)
rw_warnings(test_headcount)
add_test(NAME headcount COMMAND test_headcount)
set_tests_properties(headcount PROPERTIES LABELS unit TIMEOUT 10)
