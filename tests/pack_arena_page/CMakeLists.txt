# SPDX-License-Identifier: GPL-3.0-or-later
# The setup state of the mode page and the map page with pack arenas, and the rotation. The real units run over faked packs, lists and
# screens.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(unit "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/SETUP/SETUP.c" "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/SETUP/ROTATION.c")
set_source_files_properties(${unit} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_pack_arena_page test_pack_arena_page.c ${unit})
target_compile_features(test_pack_arena_page PRIVATE c_std_23)
target_include_directories(test_pack_arena_page PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(test_pack_arena_page PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_pack_arena_page PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(test_pack_arena_page PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_pack_arena_page PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_pack_arena_page PRIVATE rw_modes motech_core motech_pack motech_ui motech_render motech_input m)
add_test(NAME pack_arena_page COMMAND test_pack_arena_page)
set_tests_properties(pack_arena_page PROPERTIES LABELS unit TIMEOUT 10)
