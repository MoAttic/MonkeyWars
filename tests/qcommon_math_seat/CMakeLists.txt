# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the math helpers, and of the seats of the gamepad layer with the split screen layout. No window, no device.
add_executable(test_qcommon_math test_math.c "${PROJECT_SOURCE_DIR}/code/qcommon/com_math.c")
rage_configure_slice_target(test_qcommon_math)
target_link_libraries(test_qcommon_math PRIVATE rage_options m)

add_executable(test_qcommon_seat test_seat.c)
target_link_libraries(test_qcommon_seat PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
target_include_directories(test_qcommon_seat PRIVATE "${PROJECT_SOURCE_DIR}/code/input")

foreach(name math seat)
    set(target test_qcommon_${name})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_test(NAME qcommon_${name}_edges COMMAND ${target})
    set_tests_properties(qcommon_${name}_edges PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
