# SPDX-License-Identifier: GPL-3.0-or-later
# Player camera look and aim, zoom and field of view, split screen, camera effects, the listeners of the seats and
# determinism, over the real game units of rw_engine.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name look split effects determinism slow_turn stick_turn walk_look listeners tour)
    set(target test_camera_view_${name})
    add_executable(${target} "test_${name}.c")
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -UNDEBUG -Wall -Wextra -Werror
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The tests' stand in for the aim sweep wins over the copy in rw_game.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME camera_view_${name} COMMAND ${target})
    set_tests_properties(camera_view_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The slow turn, the stick turn and the walk run the Input plugin on the engine of its own tests.
set(input_tests "${PROJECT_SOURCE_DIR}/code/input/tests")
foreach(name slow_turn stick_turn walk_look)
    target_sources(test_camera_view_${name} PRIVATE "${input_tests}/in_test_support.c")
    target_include_directories(test_camera_view_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code/input" "${input_tests}")
endforeach()
