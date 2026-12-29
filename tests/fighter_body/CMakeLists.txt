# SPDX-License-Identifier: GPL-3.0-or-later
# The bodies of the dead over the real ragdolls, and where a pack character stands, in a match and in its bay of the menu, what it holds and hears and when it falls: the real
# glue and the real lens over a fake rig and renderer.
set(lens "${PROJECT_SOURCE_DIR}/code/game/src/CAMERA/CAMERA/CAMERA_LENS.c")
foreach(part body ground sound)
    string(TOUPPER ${part} file)
    set(unit "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/FIGHTER_${file}.c")
    set_source_files_properties("${unit}" "${lens}" PROPERTIES
        INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
        COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
    set(name test_fighter_${part})
    add_executable(${name} ${name}.c "${unit}" "${lens}" "${PROJECT_SOURCE_DIR}/code/ui/preview_bay.c"
        "${PROJECT_SOURCE_DIR}/code/ui/preview_shape.c")
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit. What a test does not call is dropped with its section.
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
    target_link_libraries(${name} PRIVATE motech_core motech_render motech_viewport)
    if(UNIX)
        target_link_libraries(${name} PRIVATE m)
    endif()
    add_test(NAME fighter_${part} COMMAND ${name})
    set_tests_properties(fighter_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_sources(test_fighter_sound PRIVATE "${PROJECT_SOURCE_DIR}/code/fighter/fighter_voice.c")

# The bodies of the dead: the real glue, push table and physics over a fake model of the cartridge.
if(TARGET motech_jolt)
    add_executable(test_fighter_ground_deadly test_fighter_ground_deadly.c
        "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/FIGHTER_GROUND.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_doll.c")
    target_include_directories(test_fighter_ground_deadly PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_fighter_ground_deadly PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(test_fighter_ground_deadly PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing
        -ffunction-sections -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_fighter_ground_deadly PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_fighter_ground_deadly PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_fighter_ground_deadly PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_fighter_ground_deadly PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(test_fighter_ground_deadly PRIVATE rw_fighter motech_core motech_render motech_viewport motech_jolt)
    add_test(NAME fighter_ground_deadly COMMAND test_fighter_ground_deadly)
    set_tests_properties(fighter_ground_deadly PROPERTIES LABELS unit TIMEOUT 60)

    set(unit "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/FIGHTER_FALLEN.c")
    set_source_files_properties("${unit}" PROPERTIES
        INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
        COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
    add_executable(test_fighter_fallen test_fighter_fallen.c "${unit}" "${PROJECT_SOURCE_DIR}/code/renderer/r_interp.c"
        "${PROJECT_SOURCE_DIR}/code/assets/pack_doll.c" "${PROJECT_SOURCE_DIR}/code/assets/pack_gibs.c")
    target_include_directories(test_fighter_fallen PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_fighter_fallen PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(test_fighter_fallen PRIVATE -w -Werror=incompatible-pointer-types -fno-strict-aliasing
        -ffunction-sections -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_fighter_fallen PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_fighter_fallen PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_fighter_fallen PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_fighter_fallen PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(test_fighter_fallen PRIVATE rw_fighter rw_modes motech_core motech_render motech_viewport motech_ozz motech_jolt)
    add_test(NAME fighter_fallen COMMAND test_fighter_fallen)
    set_tests_properties(fighter_fallen PROPERTIES LABELS unit TIMEOUT 120)
endif()
