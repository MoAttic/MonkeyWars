# SPDX-License-Identifier: GPL-3.0-or-later
# A match drawn on the shown tick alone has the world digests of a match drawn on every tick. Runs over the soak arena, whose
# seams are GNU linker wraps.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

include("${PROJECT_SOURCE_DIR}/tests/soak_arena.cmake")
add_executable(test_shown_tick test_shown_tick.c)
rage_soak_arena(test_shown_tick)
add_test(NAME shown_tick COMMAND test_shown_tick)
set_tests_properties(shown_tick PROPERTIES LABELS unit TIMEOUT 60)
