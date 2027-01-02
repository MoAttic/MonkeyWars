# SPDX-License-Identifier: GPL-3.0-or-later
# The screech of a melee attack under each value of its setting: the real weapon event, rule and cvar table of the game. The
# engine and the calls that play are wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

set(target test_melee_vocals)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine motech_core)
foreach(seam Sys_Engine motech_engine_cvars G_SoundShotGain Fighter_PlayCue)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME melee_vocals COMMAND ${target})
set_tests_properties(melee_vocals PROPERTIES LABELS unit TIMEOUT 10)
