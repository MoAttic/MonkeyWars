# SPDX-License-Identifier: GPL-3.0-or-later
# Where the progress of a player goes after each kind of match, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_player_store test_player_store.c)
rw_warnings(test_player_store)
target_include_directories(test_player_store PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_store PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_player_store PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_player_store PRIVATE rw_engine)
# The test stands in for the card, the shelf and the packs, so its own calls win over the game's.
target_link_options(test_player_store PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME player_store COMMAND test_player_store)
set_tests_properties(player_store PROPERTIES LABELS unit TIMEOUT 10)

# The save file of a profile across DELETE and RENAME, over the real Controller Pak, shelf and store on an in memory disk.
add_executable(test_profile_identity test_profile_identity.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
rw_warnings(test_profile_identity)
target_include_directories(test_profile_identity PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_profile_identity PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_profile_identity PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_profile_identity PRIVATE rw_engine)
# The test chooses the mod that is played, so its own call wins over that of the packs.
target_link_options(test_profile_identity PRIVATE -Wl,--allow-multiple-definition)
foreach(case delete rename cartridge clock)
    add_test(NAME profile_identity_${case} COMMAND test_profile_identity ${case})
    set_tests_properties(profile_identity_${case} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
