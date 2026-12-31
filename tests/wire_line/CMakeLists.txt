# SPDX-License-Identifier: GPL-3.0-or-later
# The lines of the menus: the ways of a map and the leads from the icons of a rack, over made up points.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_ui)
    return()
endif()
add_executable(test_wire_line test_wire_line.c "${PROJECT_SOURCE_DIR}/code/ui/screens/wire_line.c")
target_compile_features(test_wire_line PRIVATE c_std_23)
target_include_directories(test_wire_line PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_wire_line PRIVATE motech_core motech_pointer motech_ui m)
rw_warnings(test_wire_line)
add_test(NAME wire_line COMMAND test_wire_line)
set_tests_properties(wire_line PROPERTIES LABELS unit TIMEOUT 10)
