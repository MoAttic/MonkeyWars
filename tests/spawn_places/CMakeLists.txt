# SPDX-License-Identifier: GPL-3.0-or-later
# The draw of a place in a crowded match over a mocked arena.
set(target test_spawn_places)
add_executable(${target} ${target}.c "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/SPAWN_CHOICE.c")
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
# The headers of the game come last, since some share a name with a system header.
target_compile_options(${target} PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE motech_core)
if(UNIX)
    target_link_libraries(${target} PRIVATE m)
endif()
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME spawn_places COMMAND ${target})
set_tests_properties(spawn_places PROPERTIES LABELS unit TIMEOUT 10)
