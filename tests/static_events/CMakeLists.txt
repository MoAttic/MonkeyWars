# SPDX-License-Identifier: GPL-3.0-or-later
# The event phase of the scene's static objects, apart from the world clock, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_static_event_phase test_static_event_phase.c)
rw_warnings(test_static_event_phase)
target_include_directories(test_static_event_phase PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_static_event_phase PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_static_event_phase PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_static_event_phase PRIVATE rw_engine)
# The test stands in for the event dispatch and the pack, so its own calls win over the game's.
target_link_options(test_static_event_phase PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME static_event_phase COMMAND test_static_event_phase)
set_tests_properties(static_event_phase PROPERTIES LABELS unit TIMEOUT 10)

# Sizes, table numbers and math inputs past what the engine holds, over the real game library.
add_executable(test_engine_table_bounds test_engine_bounds.c)
rw_warnings(test_engine_table_bounds)
target_include_directories(test_engine_table_bounds PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_engine_table_bounds PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_engine_table_bounds PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_engine_table_bounds PRIVATE rw_engine)
# The test stands in for the fatal stop, the HUD fill and the actor queries, so its own calls win over the game's.
target_link_options(test_engine_table_bounds PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME engine_table_bounds COMMAND test_engine_table_bounds)
set_tests_properties(engine_table_bounds PROPERTIES LABELS unit TIMEOUT 10)
