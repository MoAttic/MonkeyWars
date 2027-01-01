# SPDX-License-Identifier: GPL-3.0-or-later
# The view passes of a bot match, asked by command and by the cycle, on the real showcase unit over fakes of the game calls
# it makes. The linker drops the functions no check reaches.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(showcase "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW/SHOWCASE.c")
set_source_files_properties("${showcase}" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_showcase_view test_showcase_view.c "${showcase}"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_note.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_showcase.c")
set_target_properties(test_showcase_view PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON)
target_include_directories(test_showcase_view PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_showcase_view PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_showcase_view PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_showcase_view PRIVATE -Wl,--gc-sections)
target_link_libraries(test_showcase_view PRIVATE motech_core m)
add_test(NAME showcase_view COMMAND test_showcase_view)
set_tests_properties(showcase_view PROPERTIES LABELS unit TIMEOUT 10)
