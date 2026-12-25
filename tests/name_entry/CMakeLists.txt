# SPDX-License-Identifier: GPL-3.0-or-later
# The multiplayer name entry, the game over timer and the debug item text of the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_name_entry test_name_entry.c)
rw_warnings(test_name_entry)
target_include_directories(test_name_entry PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_name_entry PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_name_entry PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_name_entry PRIVATE rw_engine)
# The test presses the cursor keys and ends the match, so its own calls win over the game's.
target_link_options(test_name_entry PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME name_entry COMMAND test_name_entry)
set_tests_properties(name_entry PROPERTIES LABELS unit TIMEOUT 10)
