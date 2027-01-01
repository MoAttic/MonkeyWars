# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the scene particles and the static and simple instances. The real units run over the real game records and
# the test records the calls they make. The functions the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(statinst_units "${game}/ENGINE/INSTANCE/STATINST/STATINST.c"
    "${game}/ENGINE/INSTANCE/STATINST/STATINST_INITIALIZEPLACEDPROP.c"
    "${game}/ENGINE/INSTANCE/STATINST/STATINST_INITPLACEDPROP.c"
    "${game}/ENGINE/INSTANCE/SIMPINST/SIMPLE_DRAWCACHEDMODEL.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_BUILDMATRIX.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_HASKINDZEROENTRY.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c")
set_source_files_properties(${statinst_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_engine_scene_particle_and_statinst_fixes test_engine_scene_particle_and_statinst_fixes.c
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c" ${statinst_units})
target_include_directories(test_engine_scene_particle_and_statinst_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_engine_scene_particle_and_statinst_fixes PRIVATE NON_MATCHING VERSION_US_REV1
    _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_engine_scene_particle_and_statinst_fixes PRIVATE -w -Werror=incompatible-pointer-types
    -UNDEBUG -fno-strict-aliasing -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_engine_scene_particle_and_statinst_fixes PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_engine_scene_particle_and_statinst_fixes PRIVATE -fsanitize=address,undefined
        -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(test_engine_scene_particle_and_statinst_fixes PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_engine_scene_particle_and_statinst_fixes PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_engine_scene_particle_and_statinst_fixes PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_engine_scene_particle_and_statinst_fixes PRIVATE m)
endif()
add_test(NAME engine_scene_particle_and_statinst_fixes COMMAND test_engine_scene_particle_and_statinst_fixes)
set_tests_properties(engine_scene_particle_and_statinst_fixes PROPERTIES LABELS unit TIMEOUT 10)
