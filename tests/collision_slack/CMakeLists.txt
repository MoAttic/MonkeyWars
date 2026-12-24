# SPDX-License-Identifier: GPL-3.0-or-later
# The slack table of the collision tests. The real cylinder and offset polygon tests run over the real table of resident.c.
# The functions and globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/ENGINE/UNICOL/COLLIDE/CCOLLISION_TESTRAYCYLINDER.c"
    "${game}/ENGINE/UNICOL/COLLIDE/CCOLLISION_TESTOFFSETPOLYGON.c" "${game}/ENGINE/UNICOL/PLANE/PLANE.c"
    "${game}/ENGINE/UNICOL/PLANE/CCOLLISION_INTERSECTFRONTPLANEPOINT.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c" "${game}/DATA/NATIVE/resident.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_collision_slack test_collision_slack.c ${units})
target_include_directories(test_collision_slack PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_collision_slack PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_collision_slack PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_collision_slack PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_collision_slack PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_collision_slack PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_collision_slack PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_collision_slack PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_collision_slack PRIVATE m)
endif()
add_test(NAME collision_slack COMMAND test_collision_slack)
set_tests_properties(collision_slack PROPERTIES LABELS unit TIMEOUT 10)
