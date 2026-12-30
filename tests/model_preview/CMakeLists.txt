# SPDX-License-Identifier: GPL-3.0-or-later
# A menu fighter is drawn under the lights of the menu, over a paused match too. The real preview unit and the real light
# run. The actor and the renderer are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(units
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PREVIEW/FRONTEND_DRAWMODELPREVIEW.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PREVIEW/PREVIEW_STAGE.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_model_preview test_model_preview.c ${units})
target_compile_features(test_model_preview PRIVATE c_std_23)
target_include_directories(test_model_preview PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(test_model_preview PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
target_compile_options(test_model_preview PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(test_model_preview PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_model_preview PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_model_preview PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport motech_interp m)
add_test(NAME model_preview COMMAND test_model_preview)

# The parts of a fighter a bay shows and measures, by the real part filter of the match.
set(part_units ${units}
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PREVIEW/PREVIEW_MEASURE.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GEOMETRY/GEOMETRY_DRAWCHARACTEREFFECTPARTS.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_shape.c")
set_source_files_properties(${part_units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_preview_parts test_preview_parts.c ${part_units})
target_compile_features(test_preview_parts PRIVATE c_std_23)
target_include_directories(test_preview_parts PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(test_preview_parts PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_preview_parts PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(test_preview_parts PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_preview_parts PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_preview_parts PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport motech_interp m)
add_test(NAME preview_parts COMMAND test_preview_parts)
set_tests_properties(preview_parts PROPERTIES LABELS unit TIMEOUT 10)
set_tests_properties(model_preview PROPERTIES LABELS unit TIMEOUT 10)
