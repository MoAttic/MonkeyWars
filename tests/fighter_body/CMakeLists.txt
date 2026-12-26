# SPDX-License-Identifier: GPL-3.0-or-later
# Where a pack character stands, what it holds and hears and when it falls: the real glue over a fake rig and renderer.
foreach(part body ground)
    string(TOUPPER ${part} file)
    set(unit "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/FIGHTER_${file}.c")
    set_source_files_properties("${unit}" PROPERTIES
        INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
        COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
    set(name test_fighter_${part})
    add_executable(${name} ${name}.c "${unit}")
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit. The portrait is dropped with its section.
    target_compile_options(${name} PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing
        -ffunction-sections -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${name} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${name} PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(${name} PRIVATE motech_core motech_render)
    if(UNIX)
        target_link_libraries(${name} PRIVATE m)
    endif()
    add_test(NAME fighter_${part} COMMAND ${name})
    set_tests_properties(fighter_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
