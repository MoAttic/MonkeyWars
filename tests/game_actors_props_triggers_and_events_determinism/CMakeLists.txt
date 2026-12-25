# SPDX-License-Identifier: GPL-3.0-or-later
# Props, triggers, static events and actor states over the real game library. Each suite runs twice over memory filled
# with different bytes and compares the digests of what the units did.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_actor_world_determinism)
add_executable(${target} main.c harness.c test_props.c test_triggers.c test_events.c test_animation.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The test stands in for the pack, the cache, the geometry and the animation sampler, so its own calls win.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
foreach(suite props triggers events animation)
    add_test(NAME actor_world_determinism_${suite} COMMAND ${target} ${suite})
    set_tests_properties(actor_world_determinism_${suite} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
