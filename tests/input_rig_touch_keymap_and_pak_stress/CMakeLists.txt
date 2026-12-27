# SPDX-License-Identifier: GPL-3.0-or-later
# Stateful sequences, hostile inputs and boundary sizes of the input rig, the touch bridge, the bind grammar and the
# Controller Pak, on the real Input plugin units. They need no window server and no device and finish within 100 ms each.
set(modules keymap pak)
# The rig and touch tests fake SDL calls through linker wraps, so they are Linux only.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND modules rig touch)
endif()
foreach(module IN LISTS modules)
    set(target input_stress_test_${module})
    add_executable(${target} test_${module}_stress.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_link_libraries(${target} PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_test(NAME input_stress_${module} COMMAND ${target})
    set_tests_properties(input_stress_${module} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The rig plugs virtual pads into the fake pads.
    include("${PROJECT_SOURCE_DIR}/tests/fake_pads.cmake")
    rage_fake_pads(input_stress_test_rig)
    # The touch bridge reads the size of a window, which the test fakes.
    foreach(call GetWindowFromID GetWindowSize)
        target_link_options(input_stress_test_touch PRIVATE "LINKER:--wrap=SDL_${call}")
    endforeach()
endif()
