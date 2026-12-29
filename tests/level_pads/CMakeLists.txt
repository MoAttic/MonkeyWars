# SPDX-License-Identifier: GPL-3.0-or-later
# The teleporters and springs of a pack arena over the real game library: what they do to a fighter and how a bot takes
# them. The level in play and the calls that leave the unit are wrapped at link time, and only GNU compatible ELF linkers
# can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_level_pads)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam LevelThings_InPlay InstHdr_GetActorMotionState Player_SetPlayerState Player_PlacePlayerAt G_PackLevelCue
        G_SoundAt Scaled_SetBehaviourState)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME level_pads COMMAND ${target})
set_tests_properties(level_pads PROPERTIES LABELS unit TIMEOUT 10)
