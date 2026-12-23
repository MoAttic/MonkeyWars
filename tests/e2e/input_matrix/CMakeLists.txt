# SPDX-License-Identifier: GPL-3.0-or-later
# Headless dynamic input matrix: the MoTech look capture, pointer, touch and cursor modules swept over every rate and size
# of tests/test_matrix.h, with each expected value computed by a formula from the inputs. No window, device or pack is
# needed. cmake/test_discovery.cmake labels each test e2e.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(module look pointer touch cursor)
    add_executable(e2e_input_${module} test_${module}.c)
    target_include_directories(e2e_input_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(e2e_input_${module} PRIVATE rw_engine)
    rw_warnings(e2e_input_${module})
    add_test(NAME input_matrix_${module} COMMAND e2e_input_${module})
    set_tests_properties(input_matrix_${module} PROPERTIES TIMEOUT 120 LABELS "e2e;e2e_input_matrix")
endforeach()
