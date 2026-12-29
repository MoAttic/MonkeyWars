# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the actor geometry and instance units. The math cases run the real game libraries. The pose cases run the
# one pose unit over the real value table and the stubs of the test.
set(pose_unit "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORPOSE.c")
set(value_unit "${PROJECT_SOURCE_DIR}/code/game/src/DATA/NATIVE/game_values.c")
set_source_files_properties(${pose_unit} ${value_unit} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

add_executable(test_engine_geometry_and_gobjinst_fixes test_engine_geometry_and_gobjinst_fixes.c)
target_link_libraries(test_engine_geometry_and_gobjinst_fixes PRIVATE rw_engine)

add_executable(test_engine_geometry_and_gobjinst_pose test_engine_geometry_and_gobjinst_fixes.c ${pose_unit} ${value_unit})
target_compile_definitions(test_engine_geometry_and_gobjinst_pose PRIVATE POSE_SUITE)
target_compile_options(test_engine_geometry_and_gobjinst_pose PRIVATE -ffunction-sections -fdata-sections)
target_link_libraries(test_engine_geometry_and_gobjinst_pose PRIVATE rw_assets)
if(APPLE)
    target_link_options(test_engine_geometry_and_gobjinst_pose PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_engine_geometry_and_gobjinst_pose PRIVATE -Wl,--gc-sections)
endif()
if(RAGE_SANITIZERS)
    target_compile_options(test_engine_geometry_and_gobjinst_pose PRIVATE -fsanitize=address,undefined
        -fno-omit-frame-pointer)
    target_link_options(test_engine_geometry_and_gobjinst_pose PRIVATE -fsanitize=address,undefined)
endif()

foreach(target test_engine_geometry_and_gobjinst_fixes test_engine_geometry_and_gobjinst_pose)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
endforeach()

foreach(name aim_non_finite aim_coincident aim_behind aim_side tilt_non_finite tilt_degenerate tilt_floor neighbours)
    add_test(NAME engine_geometry_and_gobjinst_${name} COMMAND test_engine_geometry_and_gobjinst_fixes ${name})
    set_tests_properties(engine_geometry_and_gobjinst_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
foreach(name bone_parent twist_step picture_pose platform_casts shadow_only)
    add_test(NAME engine_geometry_and_gobjinst_${name} COMMAND test_engine_geometry_and_gobjinst_pose ${name})
    set_tests_properties(engine_geometry_and_gobjinst_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
