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
