# SPDX-License-Identifier: GPL-3.0-or-later
# Weapon, surface, movement, character and match sound cues of the real game library over a recording audio backend,
# with a determinism matrix of poisoned fresh runs across tick rates.
if(NOT TARGET rw_engine)
    return()
endif()
set(name test_game_sound_cues_determinism)
add_executable(${name} test_sound_cues.c)
rw_warnings(${name})
target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${name} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${name} PRIVATE rw_engine)
# The test stands in for the audio backend and the presentation calls, so its own definitions win over the library's.
target_link_options(${name} PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_sound_cues_determinism COMMAND ${name})
set_tests_properties(game_sound_cues_determinism PROPERTIES LABELS unit TIMEOUT 10)
