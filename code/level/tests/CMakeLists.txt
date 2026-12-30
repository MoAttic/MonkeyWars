# SPDX-License-Identifier: GPL-3.0-or-later
# One test for each test_<name>.c of this directory, named level_test_<name>. cmake/test_discovery.cmake adds this
# directory after every library exists and labels the tests unit. Each runs on data made in code, most of them on the
# arena of level_fixture.h. A test fakes a seam by defining every function it needs of that unit.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.c")
list(SORT sources)
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME_WE)
    string(REGEX REPLACE "^test_" "" name "${name}")
    set(test level_test_${name})
    add_executable(${test} "${source}")
    target_include_directories(${test} PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/tests" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${test} PRIVATE _GNU_SOURCE)
    target_link_libraries(${test} PRIVATE rw_engine)
    rw_warnings(${test})
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES TIMEOUT 10)
endforeach()

# One test writes an additive pack.
target_link_libraries(level_test_level_nav PRIVATE rage_install)

# The arena with hundreds of points, a slice test by cmake/test_layers.cmake.
add_test(NAME level_test_level_nav_dense COMMAND level_test_level_nav dense)
set_tests_properties(level_test_level_nav_dense PROPERTIES TIMEOUT 10)
