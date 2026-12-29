# SPDX-License-Identifier: GPL-3.0-or-later
# The fighters of a match as MoTech participants. Runs the real game library.
add_executable(test_participant test_participant.c)
rw_warnings(test_participant)
target_include_directories(test_participant PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_participant PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_participant PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_participant PRIVATE rw_engine)
# The test stands in for the fatal exit, so its own call wins over the game's.
target_link_options(test_participant PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME participant COMMAND test_participant)
set_tests_properties(participant PROPERTIES LABELS unit TIMEOUT 10)
