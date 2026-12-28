# SPDX-License-Identifier: GPL-3.0-or-later
# The sky layers a camera draws. The real sky, plane, sort, frame key and texture cache units run over a faked pack and
# recorded draws. The functions the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/CAMERA/SKY/SKY.c" "${game}/ENGINE/VISDATA/VISDATA.c"
    "${game}/ENGINE/PPDECOM/PPDECOM_QUICKSORTRECORDS.c" "${game}/ENGINE/TEXTLOAD/TEXTLOAD_LOADTEXTUREFRAMETILES.c"
    "${game}/ENGINE/GEOMETRY/GEOMETRY_EFFECTMATERIAL.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_sky_layers test_sky_layers.c ${units})
target_include_directories(test_sky_layers PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_sky_layers PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_sky_layers PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_sky_layers PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_sky_layers PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_sky_layers PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_sky_layers PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_sky_layers PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_sky_layers PRIVATE m)
endif()
add_test(NAME sky_layers COMMAND test_sky_layers)
set_tests_properties(sky_layers PROPERTIES LABELS unit TIMEOUT 10)
