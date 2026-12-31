# SPDX-License-Identifier: GPL-3.0-or-later
# The room a turning menu model takes on its page holds the model as it is drawn, at every turn. The real preview unit, the real
# matrices and the real projection run. The renderer and the model are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/FRONTEND/PREVIEW/PREVIEW.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW_STAGE.c"
    "${game}/ENGINE/GRAPHU64/BUILDDIRECTIONMATRIX.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/DATA/NATIVE/frontend_values.c"
    "${game}/DATA/NATIVE/resident.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_bay.c"
    "${PROJECT_SOURCE_DIR}/code/ui/model_sweep.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_menu_model_bound test_menu_model_bound.c ${units})
target_compile_features(test_menu_model_bound PRIVATE c_std_23)
target_include_directories(test_menu_model_bound PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(test_menu_model_bound PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
target_compile_options(test_menu_model_bound PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(test_menu_model_bound PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_menu_model_bound PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_menu_model_bound PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport
    motech_interp m)
add_test(NAME menu_model_bound COMMAND test_menu_model_bound)
set_tests_properties(menu_model_bound PROPERTIES LABELS unit TIMEOUT 10)
