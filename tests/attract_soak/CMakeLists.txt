# SPDX-License-Identifier: GPL-3.0-or-later
# Attract matches of every mode with every character over the real game library, and the monkeys of Frag Tag that reach their
# platform. What surrounds the players is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

include("${PROJECT_SOURCE_DIR}/tests/soak_arena.cmake")
set(target test_attract_soak)
add_executable(${target} ${target}.c)
rage_soak_arena(${target})
add_test(NAME attract_soak COMMAND ${target})
set_tests_properties(attract_soak PROPERTIES LABELS unit TIMEOUT 60)
