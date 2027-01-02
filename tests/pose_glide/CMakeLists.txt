# SPDX-License-Identifier: GPL-3.0-or-later
# The glide of actor bones and of the held weapon between two built frames. The real pose registry, model registry, draw
# queue and part sweeps run. The renderer and the pack are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(geometry "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GEOMETRY")
set(units "${geometry}/GEOMETRY_MODEL.c" "${geometry}/GEOMETRY_DRAWPARTS.c" "${geometry}/GEOMETRY_DRAWMATERIALGROUPS.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_pose_glide test_pose_glide.c "${PROJECT_SOURCE_DIR}/code/renderer/r_interp.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_tritree.c" ${units})
target_include_directories(test_pose_glide PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pose_glide PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_features(test_pose_glide PRIVATE c_std_23)
# The game headers are older C than the test's own unit. The functions the test does not call go with their sections.
target_compile_options(test_pose_glide PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pose_glide PRIVATE motech_core motech_render motech_pack shimmy Threads::Threads m)
if(APPLE)
    target_link_options(test_pose_glide PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_pose_glide PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME pose_glide COMMAND test_pose_glide)
set_tests_properties(pose_glide PROPERTIES LABELS unit TIMEOUT 10)
