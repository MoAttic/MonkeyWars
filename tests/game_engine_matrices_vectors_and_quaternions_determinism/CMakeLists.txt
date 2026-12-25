# SPDX-License-Identifier: GPL-3.0-or-later
# The matrix, vector, angle, quaternion and frustum math of code/game/src/ENGINE, linked from the game slice itself so
# the tests run the shipped units over their shipped constants.
if(NOT TARGET rw_engine)
    return()
endif()

foreach(suite matrices vectors determinism)
    set(target test_engine_math_${suite})
    add_executable(${target} test_${suite}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    rw_warnings(${target})
    target_compile_options(${target} PRIVATE -UNDEBUG)
    add_test(NAME engine_math_${suite} COMMAND ${target})
    set_tests_properties(engine_math_${suite} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
