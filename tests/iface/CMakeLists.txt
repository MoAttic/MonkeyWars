# SPDX-License-Identifier: GPL-3.0-or-later
# rw-iface: the platform interfaces (video, audio, input, file/save, core/time) proven in isolation, no ROM needed.
#   cmake --build <dir> --target iface && ctest --test-dir <dir> -L iface
# rw-iface-fault is the same test built against a platform layer with deliberate faults (compiled in only here,
# selected by RW_IFACE_FAULT); every iface_break_* test passes only when the matching interface test turns red.
function(rw_iface_target name defines)
    add_library(${name}_platform STATIC
        core_clock.c "${PROJECT_SOURCE_DIR}/code/sys/sys_file.c"
        "${PROJECT_SOURCE_DIR}/code/sys/sys_input.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_audio.c"
        "${PROJECT_SOURCE_DIR}/code/sys/sys_video.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_world_seal.c"
        ${shader_headers})
    target_include_directories(${name}_platform PUBLIC "${PROJECT_SOURCE_DIR}/code"
        PRIVATE "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(${name}_platform PUBLIC rage_options PRIVATE rw_renderer rw_cpu_budget SDL3::SDL3-static)
    if(defines)
        target_compile_definitions(${name}_platform PRIVATE ${defines})
    endif()
    rw_warnings(${name}_platform)
    add_dependencies(${name}_platform rage_shaders)
    add_executable(${name} rw_iface.c)
    target_compile_definitions(${name} PRIVATE "IFACE_DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\"")
    target_link_libraries(${name} PRIVATE ${name}_platform rw_input rw_sound rw_renderer rw_common SDL3::SDL3-static)
    rw_warnings(${name})
endfunction()
rw_iface_target(rw-iface "")
rw_iface_target(rw-iface-fault RW_IFACE_FAULTS)
add_custom_target(iface DEPENDS rw-iface rw-iface-fault)

foreach(face core file input audio video)
    add_test(NAME iface_${face}
        COMMAND rw-iface ${face} --data "${CMAKE_CURRENT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}/work/${face}")
    add_test(NAME iface_break_${face}
        COMMAND rw-iface-fault ${face} --data "${CMAKE_CURRENT_SOURCE_DIR}" --work "${CMAKE_CURRENT_BINARY_DIR}/work-fault/${face}")
    set_tests_properties(iface_${face} PROPERTIES LABELS iface TIMEOUT 60)
    set_tests_properties(iface_break_${face} PROPERTIES LABELS iface TIMEOUT 60
        ENVIRONMENT "RW_IFACE_FAULT=${face}"
        PASS_REGULAR_EXPRESSION "iface ${face}: FAIL")
endforeach()

# Prove the exact clock/sleep oracles also reject wrong units and request values.
foreach(fault core-clock core-sleep)
    add_test(NAME iface_break_${fault}
        COMMAND rw-iface-fault core --work "${CMAKE_CURRENT_BINARY_DIR}/work-fault/${fault}")
    set_tests_properties(iface_break_${fault} PROPERTIES LABELS iface
        ENVIRONMENT "RW_IFACE_FAULT=${fault}")
endforeach()
set_tests_properties(iface_break_core PROPERTIES PASS_REGULAR_EXPRESSION "iface core: FAIL: 30 Hz: timer interval")
set_tests_properties(iface_break_core-clock PROPERTIES PASS_REGULAR_EXPRESSION "iface core: FAIL: Sys_Nanoseconds changed")
set_tests_properties(iface_break_core-sleep PROPERTIES PASS_REGULAR_EXPRESSION "iface core: FAIL: Sys_Sleep changed")
