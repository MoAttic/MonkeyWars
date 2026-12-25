# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the Trials maps. cmake/test_discovery.cmake adds this directory after every library exists and labels
# the tests unit. Every test_<name>.c here is one test named trials_test_<name>, so a new test edits no CMake file. A test embeds
# the documents beside it and reads no disk.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.c")
list(SORT sources)
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME_WE)
    string(REGEX REPLACE "^test_" "" name "${name}")
    set(test "trials_test_${name}")
    add_executable(${test} "${source}")
    target_include_directories(${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${test} PRIVATE rw_engine)
    rw_warnings(${test})
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES TIMEOUT 10)
endforeach()
