# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the model registry: the real registry unit with a faked renderer and pack.
get_filename_component(root "../../../../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(geometry_unit "${root}/code/game/src/ENGINE/GEOMETRY/GEOMETRY_MODEL.c")
set_source_files_properties("${geometry_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_geometry_index test_geometry_index.c "${geometry_unit}" "${root}/code/qcommon/com_tritree.c")
target_include_directories(test_geometry_index PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_geometry_index PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_features(test_geometry_index PRIVATE c_std_23)
# The game headers are older C than the test's own unit. The functions the test does not call go with their sections.
target_compile_options(test_geometry_index PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
target_link_libraries(test_geometry_index PRIVATE motech_core motech_render motech_pack shimmy Threads::Threads)
if(RAGE_SANITIZERS)
    target_compile_options(test_geometry_index PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_geometry_index PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_geometry_index PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_geometry_index PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME geometry_index COMMAND test_geometry_index)
set_tests_properties(geometry_index PROPERTIES LABELS unit TIMEOUT 10)
