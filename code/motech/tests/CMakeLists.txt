# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the engine contracts that stand in this tree. cmake/test_discovery.cmake adds this directory and labels
# the tests unit. They link the engine core and the JSON unit alone, so nothing of the game can slip into a contract.
add_executable(motech_test_achievement test_achievement.c "${PROJECT_SOURCE_DIR}/code/motech/achievement.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_compile_features(motech_test_achievement PRIVATE c_std_23)
target_include_directories(motech_test_achievement PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(motech_test_achievement PRIVATE motech_core m)
rw_warnings(motech_test_achievement)
add_test(NAME motech_test_achievement COMMAND motech_test_achievement)
set_tests_properties(motech_test_achievement PROPERTIES TIMEOUT 10)
