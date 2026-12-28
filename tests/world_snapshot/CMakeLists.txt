# SPDX-License-Identifier: GPL-3.0-or-later
# The world snapshot over a small world of the test: the real snapshot and random units, a real MoTech session over the
# loopback backend, and the weapon force table that the hurting effect types must cover.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_session)
    return()
endif()
set(snapshot_unit "${PROJECT_SOURCE_DIR}/code/game/src/NET/WORLD_SNAPSHOT.c")
set_source_files_properties(${snapshot_unit} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_world_snapshot test_world_snapshot.c ${snapshot_unit}
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c" "${PROJECT_SOURCE_DIR}/code/fighter/fighter_force.c")
target_compile_features(test_world_snapshot PRIVATE c_std_23)
target_include_directories(test_world_snapshot PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_world_snapshot PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_world_snapshot PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_world_snapshot PRIVATE motech_session motech_rng motech_core motech_render)
if(RAGE_SANITIZERS)
    target_compile_options(test_world_snapshot PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_world_snapshot PRIVATE -fsanitize=address,undefined)
endif()
if(UNIX)
    target_link_libraries(test_world_snapshot PRIVATE m)
endif()
add_test(NAME world_snapshot COMMAND test_world_snapshot)
set_tests_properties(world_snapshot PROPERTIES LABELS unit TIMEOUT 10)
