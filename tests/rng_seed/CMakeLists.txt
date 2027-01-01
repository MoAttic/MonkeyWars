# SPDX-License-Identifier: GPL-3.0-or-later
# The match seed over the real random layers (com_rng.c) and the real Quickmatch draw.
if(NOT TARGET motech_core)
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_rng_seed)
add_executable(${target} test_rng_seed.c "${root}/code/qcommon/com_note.c" "${root}/code/qcommon/com_rng.c" "${root}/code/client/cl_quick_match.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_link_libraries(${target} PRIVATE motech_core)
target_compile_options(${target} PRIVATE -Werror -UNDEBUG)
add_test(NAME rng_seed COMMAND ${target})
set_tests_properties(rng_seed PROPERTIES LABELS unit TIMEOUT 10)

# The Frag Tag skin and the bot seating of one seed: the real units over the same layers, with the engine calls faked.
set(game "${root}/code/game/src")
set(skin_units "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/ENGINE/SCENE/SCENE_UNPACKIMAGESWITHHIGHBOOST.c" "${game}/FRONTEND/RANDOM/RANDOM_SETUPRANDOMTEAMS.c")
set_source_files_properties(${skin_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_frag_tag_skin test_frag_tag_skin.c ${skin_units} "${root}/code/qcommon/com_rng.c"
    "${game}/FRONTEND/RANDOM/FIGHTER_SEAT.c" "${root}/tests/fighter_seat/cast_fake.c")
target_compile_features(test_frag_tag_skin PRIVATE c_std_23)
target_include_directories(test_frag_tag_skin PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_frag_tag_skin PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_frag_tag_skin PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_frag_tag_skin PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_frag_tag_skin PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_frag_tag_skin PRIVATE -Wl,--gc-sections)
target_link_libraries(test_frag_tag_skin PRIVATE motech_core m)
add_test(NAME frag_tag_skin COMMAND test_frag_tag_skin)
set_tests_properties(frag_tag_skin PROPERTIES LABELS unit TIMEOUT 10)
