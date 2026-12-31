# SPDX-License-Identifier: GPL-3.0-or-later
# The name over the gauge of every boss and champion, from the room of a run through the real match start to the gauge.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_boss_bar test_boss_bar.c "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c")
rw_warnings(test_boss_bar)
target_include_directories(test_boss_bar PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_boss_bar PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_boss_bar PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_boss_bar PRIVATE rw_engine)
# The test keeps the cast of the packs and the models, so its own calls win over the game's.
target_link_options(test_boss_bar PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME boss_bar COMMAND test_boss_bar)
set_tests_properties(boss_bar PROPERTIES LABELS unit TIMEOUT 10)
