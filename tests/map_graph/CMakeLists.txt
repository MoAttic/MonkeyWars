# SPDX-License-Identifier: GPL-3.0-or-later
# The map of places and ways that the mission tree, the climb and the arenas of Create Match draw with, over made up maps.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_ui)
    return()
endif()
add_executable(test_map_graph test_map_graph.c "${PROJECT_SOURCE_DIR}/code/ui/screens/map_graph.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/vine_way.c" "${PROJECT_SOURCE_DIR}/code/ui/screens/wire_line.c")
target_compile_features(test_map_graph PRIVATE c_std_23)
target_include_directories(test_map_graph PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_map_graph PRIVATE motech_core motech_pointer motech_ui m)
rw_warnings(test_map_graph)
add_test(NAME map_graph COMMAND test_map_graph)
set_tests_properties(map_graph PROPERTIES LABELS unit TIMEOUT 10)
