# SPDX-License-Identifier: GPL-3.0-or-later
# Where a pack character stands, what it holds and hears and when it falls: the real glue over a fake rig and renderer.
set(unit "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/FIGHTER_BODY.c")
set_source_files_properties("${unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_fighter_body test_fighter_body.c "${unit}")
target_include_directories(test_fighter_body PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_fighter_body PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit. The portrait is dropped with its section.
target_compile_options(test_fighter_body PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing
    -ffunction-sections -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_fighter_body PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fighter_body PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_fighter_body PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_fighter_body PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_fighter_body PRIVATE motech_core motech_render)
if(UNIX)
    target_link_libraries(test_fighter_body PRIVATE m)
endif()
add_test(NAME fighter_body COMMAND test_fighter_body)
set_tests_properties(fighter_body PROPERTIES LABELS unit TIMEOUT 10)
