# SPDX-License-Identifier: GPL-3.0-or-later
# One test per guest record family: the family keeps the 32 bit layout of the guest on the 64 bit build.
# Each test includes the game's own header or source and states the guest sizes and offsets.
# GUEST_LAYOUT_GAME names another copy of code/game, to run a test against the code before its fix.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageGuestLayoutTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT GUEST_LAYOUT_GAME)
    set(GUEST_LAYOUT_GAME "${root}/code/game")
endif()

function(guest_layout_add name target)
    target_include_directories(${target} PRIVATE "${GUEST_LAYOUT_GAME}/include" "${root}/code" "${root}/shim" "${root}/shim/boot")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
    target_compile_options(${target} PRIVATE -std=gnu89 -fno-strict-aliasing -w ${RAGE_ORIGINAL_C_WARNING_FLAGS} -include "${root}/shim/boot/native.h")
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit)
endfunction()

# A test that includes a whole game source leaves its functions out of the link, so the symbols they name need no definition.
function(guest_layout_gc target)
    target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endfunction()

# A test that includes the game's headers and checks the guest offsets and sizes of a record.
function(guest_layout_test name)
    add_executable(test_${name} test_${name}.c)
    guest_layout_add(${name} test_${name})
endfunction()

# A data source of code/game/src and the size of one table in it: the test includes the source and checks sizeof(symbol).
function(guest_data_table_test name source symbol size)
    add_executable(test_${name} test_data_table_guest64.c)
    target_compile_definitions(test_${name} PRIVATE "DATA_SOURCE=\"${GUEST_LAYOUT_GAME}/src/${source}\"" "DATA_SYMBOL=${symbol}" DATA_SIZE=${size})
    guest_layout_gc(test_${name}) # the source may name symbols the test never calls
    guest_layout_add(${name} test_${name})
endfunction()

# A game source and an expression over a record declared in it (a sizeof or an offsetof) with the value the guest lays.
function(guest_expr_test name source expr want)
    add_executable(test_${name} test_expr_guest64.c)
    target_compile_definitions(test_${name} PRIVATE "EXPR_SOURCE=\"${GUEST_LAYOUT_GAME}/src/${source}\"" "EXPR_TEXT=${expr}" EXPR_WANT=${want})
    guest_layout_gc(test_${name})
    guest_layout_add(${name} test_${name})
endfunction()

guest_layout_test(audio_event_guest64)
guest_layout_test(match_score_screen_guest64)
guest_data_table_test(frame_profile_guest64 ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORPOSE.c Shared_FrameProfile 44)
guest_expr_test(turret_nav_work_guest64 AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c "sizeof(NavWork)" 300)
guest_expr_test(turret_nav_result_guest64 AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c "sizeof(NavResult)" 136)
guest_expr_test(turret_nav_projection_guest64 AI/ENEMIES/TURRETAI/TURRET_TRACKTARGET.c "offsetof(NavResult, workspace.projection)" 8)
guest_data_table_test(data_table_polytrak2_guest64 ENGINE/ANIM/POLYTRAK2/POLYTRAK2_SAMPLEVECTORTRACK_DATA.c k_Polytrak2SamplevectortrackEncodedWords 84)
guest_data_table_test(data_table_rumble_guest64 ENGINE/PARTICLE/RUMBLE_SAMPLEPACKEDFLOATRANGE_DATA.c g_Rumble_SamplePackedFloatRangeConstantsUsRev1 12)
guest_data_table_test(data_table_alcseqsectoticks_guest64 DATA/OVERLAYS/THREE/RESOURCES/ALCSEQSECTOTICKS_DATA.c k_AlcseqsectoticksEncodedWords 12)
guest_data_table_test(data_table_graphu64_guest64 ENGINE/GRAPHU64/GRAPHU64_NEGATEWRAPPEDVALUE_DATA.c k_Graphu64NegatewrappedvalueEncodedWords 12)
guest_data_table_test(data_table_save_guest64 DATA/OVL1_C/SAVE.c k_saveFloatConstantWordsBlock1 12)
guest_data_table_test(data_table_xmath_guest64 UI/X_FILES/X_MATH/XMATH_SUBTRACTANGLESCENTERED_DATA.c k_xmathSubtractanglescenteredDataFloatConstantWords 20)
guest_data_table_test(data_table_cseq_constants_guest64 DATA/AUDIO_SEQUENCE_DATA/COMPACT_SEQUENCE_CONSTANTS/CSEQ.c k_cseqFloatConstantWords 12)
guest_data_table_test(data_table_cseq_ticks_guest64 DATA/AUDIO_SEQUENCE_DATA/COMPACT_SEQUENCE_TICKS_TO_SECONDS/CSEQ.c g_alCSeqTicksToSecConstantsUsRev1 20)
guest_data_table_test(data_table_cseq_sec_guest64 DATA/AUDIO_SEQUENCE_DATA/CSEQ/CSEQ.c g_alCSeqSecToTicksConstantWords 12)
guest_data_table_test(data_table_video_scale_guest64 DATA/FRONTEND/C/CONSTANTS/VIDEO_SCALE_UNSIGNED_BIAS_DATA.c g_videoScaleUnsignedBias_StorageWords 12)
guest_data_table_test(data_table_track_overlay_guest64 DATA/RSP/RSP/TRACK_DRAWTRACKOVERLAY_DATA.c k_TrackDrawtrackoverlayEncodedWordsBlock1 12)
