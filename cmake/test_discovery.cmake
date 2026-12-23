# SPDX-License-Identifier: GPL-3.0-or-later
# Auto-discovery of the two canonical test homes.
#   code/<subsys>/tests/CMakeLists.txt   co-located unit tests, CTest label unit
#   tests/e2e/<suite>/CMakeLists.txt     end-to-end suites, CTest label e2e
# A directory declares its tests with add_test. Discovery appends the label, so a test may carry more labels of its own.
# Call rw_discover_tests() once for the unit directories, and rw_discover_e2e() once after every game target exists, with
# BUILD_TESTING on. A suite returns early when the target it drives is absent. CMake forbids add_subdirectory in a deferred
# call, so the root calls both directly.
function(rw_discover_dir kind dir)
    add_subdirectory("${dir}")
    get_property(found DIRECTORY "${dir}" PROPERTY TESTS)
    foreach(test IN LISTS found)
        set_property(TEST "${test}" DIRECTORY "${dir}" APPEND PROPERTY LABELS ${kind})
    endforeach()
endfunction()

function(rw_discover_e2e)
    file(GLOB lists CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/e2e/*/CMakeLists.txt")
    list(SORT lists)
    foreach(list IN LISTS lists)
        get_filename_component(dir "${list}" DIRECTORY)
        rw_discover_dir(e2e "${dir}")
    endforeach()
endfunction()

function(rw_discover_tests)
    file(GLOB lists CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/code/*/tests/CMakeLists.txt")
    list(SORT lists)
    foreach(list IN LISTS lists)
        get_filename_component(dir "${list}" DIRECTORY)
        rw_discover_dir(unit "${dir}")
    endforeach()
endfunction()

# tests/<suite>/CMakeLists.txt: the suites that sit beside the e2e ones (install, kill_line, textmeasure, ...). Each is
# added once. tests/e2e is discovered by rw_discover_e2e.
function(rw_discover_suites)
    file(GLOB lists CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/*/CMakeLists.txt")
    list(SORT lists)
    foreach(list IN LISTS lists)
        get_filename_component(dir "${list}" DIRECTORY)
        get_filename_component(name "${dir}" NAME)
        if(name STREQUAL "e2e")
            continue()
        endif()
        add_subdirectory("${dir}" "${PROJECT_BINARY_DIR}/tests/${name}")
    endforeach()
endfunction()

# tests/<folder>/test_<name>.c in a folder that holds no CMakeLists.txt: one test each, named <folder>_<name>, linked
# against the slice libraries with tests/ on the include path for test_check.h and test_matrix.h. A slice adds its folder
# of sources and edits no CMake file. A folder with its own CMakeLists.txt is a suite and is added by rw_discover_suites.
function(rw_discover_folder_tests)
    file(GLOB sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/*/test_*.c")
    list(SORT sources)
    foreach(source IN LISTS sources)
        get_filename_component(dir "${source}" DIRECTORY)
        if(EXISTS "${dir}/CMakeLists.txt")
            continue()
        endif()
        get_filename_component(folder "${dir}" NAME)
        get_filename_component(name "${source}" NAME_WE)
        string(REGEX REPLACE "^test_" "" name "${name}")
        set(test "${folder}_${name}")
        add_executable(rw_test_${test} "${source}")
        target_include_directories(rw_test_${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(rw_test_${test} PRIVATE rw_engine)
        rw_warnings(rw_test_${test})
        add_test(NAME ${test} COMMAND rw_test_${test})
        set_tests_properties(${test} PROPERTIES TIMEOUT 10 LABELS "unit")
    endforeach()
endfunction()

# tests/test_<name>.c: one self contained unit test each, linked against the slice libraries. The test is named <name>.
function(rw_discover_loose_tests)
    file(GLOB sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/tests/test_*.c")
    list(SORT sources)
    foreach(source IN LISTS sources)
        get_filename_component(name "${source}" NAME_WE)
        string(REGEX REPLACE "^test_" "" name "${name}")
        add_executable(rw_test_${name} "${source}")
        target_include_directories(rw_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(rw_test_${name} PRIVATE rw_engine)
        rw_warnings(rw_test_${name})
        add_test(NAME ${name} COMMAND rw_test_${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT 10 LABELS "unit;install")
    endforeach()
endfunction()
