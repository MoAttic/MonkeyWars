# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases and hostile inputs of the native game data units, the join requests and the menu model previews. The first
# three tests link the units under test over faked seams. The table test reads the tables of the real game library.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(prefix game_data_native_and_dialogs_edges)

# native_edges_test(<name> <units>...) builds test_<name>.c over the named game units.
function(native_edges_test name)
    set(target test_${name})
    add_executable(${target} test_${name}.c ${ARGN})
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    add_test(NAME ${prefix}_${name} COMMAND ${target})
    set_tests_properties(${prefix}_${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

set(join_units "${game}/FRONTEND/JOIN/FRONTEND_SELECTNEXTJOINMODEL.c"
    "${game}/FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.c" "${game}/FRONTEND/JOIN/JOIN_GETJOINREQUESTRANK.c"
    "${game}/FRONTEND/JOIN/JOIN_RANDOMIZEJOINREQUESTENTRIES.c" "${game}/FRONTEND/JOIN/JOIN_UPDATEJOINREQUESTDISPLAY.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${game}/DATA/FRONTEND/I/CONSTANTS/G_REWARDITEMTIERS.c" "${game}/DATA/NATIVE/resident.c"
    "${game}/DATA/NATIVE/runtime.c")
set(preview_units "${game}/FRONTEND/PREVIEW/FRONTEND_DRAWMODELPREVIEW.c" "${game}/FRONTEND/PREVIEW/PREVIEW.c"
    "${game}/FRONTEND/PREVIEW/PREVIEW_STAGE.c")
set(native_units "${game}/DATA/NATIVE/audio.c" "${game}/DATA/NATIVE/options.c")
# The game units are older C than the tests.
set_source_files_properties(${join_units} ${preview_units} ${native_units} PROPERTIES COMPILE_OPTIONS "-w")

native_edges_test(native_audio_options ${native_units})
target_link_libraries(test_native_audio_options PRIVATE rage_options motech_core motech_render motech_audio m)
native_edges_test(native_join ${join_units} "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_packs.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_cast.c"
    "${PROJECT_SOURCE_DIR}/code/assets/pack_unlock.c")
target_link_libraries(test_native_join PRIVATE rage_options motech_core motech_pack motech_ui motech_render
    motech_input m)
native_edges_test(native_preview ${preview_units})
target_link_libraries(test_native_preview PRIVATE rage_options motech_core motech_pack motech_ui motech_render
    motech_input motech_viewport motech_interp m)
native_edges_test(native_tables)
target_link_libraries(test_native_tables PRIVATE rw_engine rw_crash_deps)
