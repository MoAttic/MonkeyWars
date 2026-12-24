# SPDX-License-Identifier: GPL-3.0-or-later
# The rank title of a profile. The real rank function counts the real flag bits and reads the real title table of
# frontend_values.c. The functions and globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/ACHIEVE/MATCH/MATCH_UPDATERANKTEXT.c" "${game}/DATA/NATIVE/frontend_values.c"
    "${game}/ENGINE/DEFS/DEFS.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_rank_titles test_rank_titles.c ${units})
target_include_directories(test_rank_titles PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_rank_titles PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_rank_titles PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_rank_titles PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_rank_titles PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_rank_titles PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_rank_titles PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_rank_titles PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_rank_titles PRIVATE m)
endif()
add_test(NAME rank_titles COMMAND test_rank_titles)
set_tests_properties(rank_titles PROPERTIES LABELS unit TIMEOUT 10)
