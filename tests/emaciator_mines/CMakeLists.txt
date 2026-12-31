# SPDX-License-Identifier: GPL-3.0-or-later
# The shrink cue of a charged Emaciator hit and the lamp of a placed PFM Mine. Each test runs one real unit of the game and
# stands in for the calls it makes, so neither links the game library.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(shrink_sound_units "${game}/AI/PLAYER/PLAYER_DEATH.c")
set(mine_lamp_units "${game}/ENGINE/PARTICLE/PARTICLE_DRAWMODEL.c")
set(motech_include "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(${shrink_sound_units} ${mine_lamp_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name shrink_sound mine_lamp)
    add_executable(test_${name} test_${name}.c ${${name}_units})
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests" "${motech_include}")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit. The functions no test calls are dropped with their sections.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_${name} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_${name} PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(test_${name} PRIVATE rw_modes)
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
