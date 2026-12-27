# SPDX-License-Identifier: GPL-3.0-or-later
# Edge and hostile input tests of the random layers, SHA-256, the award console and the mod list, each over the real units.
# The tests fork, make symlinks and use the POSIX file system.
if(NOT UNIX OR ANDROID OR NOT TARGET motech_core)
    return()
endif()

set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

# One unit test: test_<name> from test_<name>.c plus the listed units, named qcommon_pack_rng_<name>.
function(pack_rng_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(test_${name} test_${name}.c ${arg_SOURCES})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(test_${name} PRIVATE rage_options ${arg_LIBRARIES})
    rw_warnings(test_${name})
    add_test(NAME qcommon_pack_rng_${name} COMMAND test_${name} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(qcommon_pack_rng_${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

pack_rng_test(rng_sha256_award
    SOURCES "${qcommon}/com_rng.c" "${qcommon}/com_sha256.c" "${qcommon}/com_award.c" "${qcommon}/com_matchspec.c"
    LIBRARIES motech_core)
target_link_options(test_rng_sha256_award PRIVATE "LINKER:--wrap=abort")
pack_rng_test(pack_mods_edges
    SOURCES "${qcommon}/pack_mods.c" "${qcommon}/com_json.c"
    LIBRARIES motech_pack motech_core ${RAGE_SDL_TARGET} m)
