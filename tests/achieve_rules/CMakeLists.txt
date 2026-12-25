# SPDX-License-Identifier: GPL-3.0-or-later
# The unlock, reward and level weapon rules of the real game library at and past the edges of their records.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_achieve_rules test_achieve_rules.c)
rw_warnings(test_achieve_rules)
target_include_directories(test_achieve_rules PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_achieve_rules PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_achieve_rules PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_achieve_rules PRIVATE rw_engine)
# The test stands in for the level data, so its own call wins over the game's.
target_link_options(test_achieve_rules PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME achieve_rules COMMAND test_achieve_rules)
set_tests_properties(achieve_rules PROPERTIES LABELS unit TIMEOUT 10)
