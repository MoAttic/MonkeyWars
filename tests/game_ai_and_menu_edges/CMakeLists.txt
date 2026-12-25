# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the collision region and bot route helpers, and of the option reads and resident menu data.
set(edges_includes "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
set(edges_definitions NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
set(edges_options -fno-strict-aliasing -UNDEBUG ${RAGE_ORIGINAL_C_WARNING_FLAGS}
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")

# The region and route helpers run in the real game library.
add_executable(test_region_and_nav_edges test_region_and_nav_edges.c)
rw_warnings(test_region_and_nav_edges)
target_include_directories(test_region_and_nav_edges PRIVATE ${edges_includes})
target_compile_definitions(test_region_and_nav_edges PRIVATE ${edges_definitions})
target_compile_options(test_region_and_nav_edges PRIVATE ${edges_options})
target_link_libraries(test_region_and_nav_edges PRIVATE rw_engine m)
add_test(NAME region_and_nav_edges COMMAND test_region_and_nav_edges)
set_tests_properties(region_and_nav_edges PROPERTIES LABELS unit TIMEOUT 10)

# The option and data units are built alone, so the test owns the clock and the engine they read.
set(native "${PROJECT_SOURCE_DIR}/code/game/src/DATA/NATIVE")
set(edges_units "${native}/options.c" "${native}/menu_values.c" "${native}/steering.c" "${native}/video.c"
    "${native}/dialogs.c")
set_source_files_properties(${edges_units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_menu_values_and_options_edges test_menu_values_and_options_edges.c ${edges_units}
    "${PROJECT_SOURCE_DIR}/code/sys/sys_cvars.c")
target_compile_features(test_menu_values_and_options_edges PRIVATE c_std_23)
target_include_directories(test_menu_values_and_options_edges PRIVATE ${edges_includes})
target_compile_definitions(test_menu_values_and_options_edges PRIVATE ${edges_definitions})
target_compile_options(test_menu_values_and_options_edges PRIVATE ${edges_options})
target_link_libraries(test_menu_values_and_options_edges PRIVATE motech_core motech_render m)
add_test(NAME menu_values_and_options_edges COMMAND test_menu_values_and_options_edges)
set_tests_properties(menu_values_and_options_edges PROPERTIES LABELS unit TIMEOUT 10)
