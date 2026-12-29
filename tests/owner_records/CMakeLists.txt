# SPDX-License-Identifier: GPL-3.0-or-later
# Who owns what: the particles that share a ribbon, and the mount of a new player. Each test runs one real unit and records
# the calls it makes. Its other functions are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(ribbon_owner_unit "${game}/FX/FX_DRAWCOLOREDRIBBON.c")
set(player_mount_unit "${game}/AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.c")
foreach(name ribbon_owner player_mount)
    set(target test_${name})
    set_source_files_properties("${${name}_unit}" PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
    add_executable(${target} test_${name}.c "${${name}_unit}")
    if(name STREQUAL "player_mount")
        target_sources(${target} PRIVATE "${game}/NET/PLAYER_COMMAND.c") # a new player list resets the command seats
    endif()
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    # The units include MoTech headers.
    target_link_libraries(${target} PRIVATE motech_pack rw_modes)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
