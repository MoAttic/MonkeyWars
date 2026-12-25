# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile inputs and boundaries of the pure qcommon units and the engine list, stream and math helpers.
if(NOT TARGET motech_core)
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(common "${root}/code/qcommon")
set(engine "${root}/code/game/src/ENGINE")
set(engine_units "${engine}/LISTS/LISTS.c" "${engine}/CURVE/CURVE.c" "${engine}/MATTABLE/MATTABLE.c"
    "${engine}/PPDECOM/PPDECOM_QUICKSORTRECORDS.c" "${engine}/PPDECOM/PPDECOM_UNPACKRESOURCE.c"
    "${engine}/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c" "${engine}/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${engine}/GRAPHU64/GRAPHU64_PROJECTONTOCROSSNORMAL.c"
    "${engine}/GRAPHU64/G_VECTORNORMALIZEUNITSCALE.c")
set_source_files_properties(${engine_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set_source_files_properties("${engine}/LISTS/LISTS.c" PROPERTIES COMPILE_DEFINITIONS Graphu64_NextRandom=Test_NextRandom)
# The arc cosine of the engine reads the tables of the game data. The test brings its own, so that one goes by another name.
set_source_files_properties("${engine}/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c" PROPERTIES
    COMPILE_DEFINITIONS Graphu64_ArcCos=Engine_ArcCos)

add_executable(test_qcommon_parse_and_view test_qcommon_parse_and_view.c qcommon_json.c qcommon_match.c qcommon_view.c
    "${common}/com_json.c" "${common}/com_matchcmd.c" "${common}/com_matchspec.c" "${common}/com_sha256.c"
    "${common}/com_split.c" "${common}/com_viewport.c" "${common}/com_surface.c" "${common}/com_tick_shot.c"
    "${common}/com_badge_seed.c")
add_executable(test_engine_lists_and_data test_engine_lists_and_data.c engine_lists.c engine_data.c engine_math.c
    ${engine_units} "${common}/com_rng.c")
target_compile_definitions(test_engine_lists_and_data PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_engine_lists_and_data PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -idirafter "${root}/code/game/include")
target_link_options(test_engine_lists_and_data PRIVATE -Wl,--gc-sections)

foreach(target test_qcommon_parse_and_view test_engine_lists_and_data)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
    target_compile_options(${target} PRIVATE -UNDEBUG)
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
            -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_libraries(${target} PRIVATE motech_core m)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
