# SPDX-License-Identifier: GPL-3.0-or-later
# The light and the spin of the 3D previews and the item unit the pickups and the Expansion Pak share. The real units run.
# The matrix calls and the shadow quad are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(units
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PREVIEW/PREVIEW_STAGE.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/INSTANCE/SIMPINST/SPINNING_ITEM.c")
add_executable(test_preview_stage test_preview_stage.c ${units})
target_compile_features(test_preview_stage PRIVATE c_std_23)
target_include_directories(test_preview_stage PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_preview_stage PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_preview_stage PRIVATE -fno-strict-aliasing ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_preview_stage PRIVATE motech_core motech_interp motech_render m)
add_test(NAME preview_stage COMMAND test_preview_stage)
set_tests_properties(preview_stage PROPERTIES LABELS unit TIMEOUT 10)
