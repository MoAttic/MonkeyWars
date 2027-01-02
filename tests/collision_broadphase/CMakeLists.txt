# SPDX-License-Identifier: GPL-3.0-or-later
# The broadphase of a sweep against the exact test of every triangle, over the real collision units of the game library.
if(NOT TARGET rw_engine)
    return()
endif()

set(target test_collision_broadphase)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
if(UNIX)
    target_link_libraries(${target} PRIVATE m)
endif()
add_test(NAME collision_broadphase COMMAND ${target})
set_tests_properties(collision_broadphase PROPERTIES LABELS unit TIMEOUT 10)
