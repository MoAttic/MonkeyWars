# SPDX-License-Identifier: GPL-3.0-or-later
# The light and the dress of placed models from the real game library to the vertices of a rendered pass.
set(arena_tests arena_lighting arena_textures)
# The bounds test watches a child process stop.
if(UNIX)
    list(APPEND arena_tests engine_bounds)
endif()
foreach(name IN LISTS arena_tests)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The pack fixture walks its folder tree with nftw.
target_compile_definitions(test_arena_textures PRIVATE _GNU_SOURCE)
if(UNIX)
    target_compile_definitions(test_engine_bounds PRIVATE _GNU_SOURCE)
    target_link_options(test_engine_bounds PRIVATE "LINKER:--wrap=abort")
endif()
