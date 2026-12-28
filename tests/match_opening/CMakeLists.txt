# SPDX-License-Identifier: GPL-3.0-or-later
# The camera that opens a match, and the press that ends it. The linker drops the functions that no case reaches.
if(NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(opening_units "${game}/ENGINE/GAMEFLOW/BOOT_SEQUENCE.c" "${game}/ENGINE/GAMEFLOW/UPDATEGAMEMODE.c"
    "${game}/ENGINE/LEVEL/LEVEL_TOUR.c")
set_source_files_properties(${opening_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_match_opening test_match_opening.c ${opening_units}
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
target_link_libraries(test_match_opening PRIVATE motech_core m)
target_include_directories(test_match_opening PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_match_opening PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_match_opening PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing
    -ffunction-sections -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_match_opening PRIVATE -Wl,--gc-sections)
if(RAGE_SANITIZERS)
    target_compile_options(test_match_opening PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_match_opening PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME match_opening COMMAND test_match_opening)
set_tests_properties(match_opening PROPERTIES LABELS unit TIMEOUT 10)
