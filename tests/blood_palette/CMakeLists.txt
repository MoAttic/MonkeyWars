# SPDX-License-Identifier: GPL-3.0-or-later
# The texture of an effect in the blood color of the match, from the ribbon through the request to the decoded palette. The
# real units run over a faked resource cache. The functions the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(blood_units
    "${game}/FX/FX_DRAWCOLOREDRIBBON.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_RELEASEOWNERLISTONEEFFECTS.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_REQUESTTEXTUREVARIATIONSYNC.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_LOCATETEXTURERESOURCE.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_LOADTEXTUREFRAME.c"
    "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c")
set_source_files_properties(${blood_units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_blood_palette test_blood_palette.c ${blood_units})
rw_warnings(test_blood_palette)
target_include_directories(test_blood_palette PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_blood_palette PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_blood_palette PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_blood_palette PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(test_blood_palette PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_blood_palette PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_blood_palette PRIVATE -Wl,--gc-sections)
endif()
# The units include MoTech headers.
target_link_libraries(test_blood_palette PRIVATE motech_pack)
if(UNIX)
    target_link_libraries(test_blood_palette PRIVATE m)
endif()
add_test(NAME blood_palette COMMAND test_blood_palette)
set_tests_properties(blood_palette PROPERTIES LABELS unit TIMEOUT 10)
