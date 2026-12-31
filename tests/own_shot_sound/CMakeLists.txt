# SPDX-License-Identifier: GPL-3.0-or-later
# The weapon sounds of a player's own, centered, and those of the others, placed: the real particles, weapon events and event layer
# of the game library over a stand-in for the mixer.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_own_shot_sound test_own_shot_sound.c)
rw_warnings(test_own_shot_sound)
target_include_directories(test_own_shot_sound PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_own_shot_sound PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_own_shot_sound PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_own_shot_sound PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_own_shot_sound PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_own_shot_sound PRIVATE rw_engine)
# The test stands in for the mixer and the effect pack, so its own definitions win over the library's.
target_link_options(test_own_shot_sound PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME own_shot_sound COMMAND test_own_shot_sound)
set_tests_properties(own_shot_sound PROPERTIES LABELS unit TIMEOUT 10)
