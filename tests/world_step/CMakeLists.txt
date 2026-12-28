# SPDX-License-Identifier: GPL-3.0-or-later
# What a camera may not change in a world step, and the look turn of a command. Runs the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_world_step test_world_step.c)
rw_warnings(test_world_step)
target_include_directories(test_world_step PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_world_step PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_world_step PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_world_step PRIVATE rw_engine)
# The test stands in for the views, so its own calls win over the game's.
target_link_options(test_world_step PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME world_step COMMAND test_world_step)
set_tests_properties(world_step PROPERTIES LABELS unit TIMEOUT 10)
