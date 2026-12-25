# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the pure qcommon units over poisoned fresh runs: math, JSON, split screen, seats, the random layers,
# seeded badges and the award console. The units are the real ones; only the award store is faked.
if(NOT TARGET motech_core OR NOT COMMAND rage_configure_slice_target OR NOT COMMAND rw_warnings)
    return()
endif()

set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")
set(target test_qcommon_determinism)
add_executable(${target}
    test_determinism.c digest_math.c digest_json.c digest_split.c digest_random.c
    "${qcommon}/com_math.c" "${qcommon}/com_json.c" "${qcommon}/com_split.c" "${qcommon}/com_surface.c"
    "${qcommon}/com_viewport.c" "${qcommon}/com_seat.c" "${qcommon}/com_rng.c" "${qcommon}/com_badge_seed.c"
    "${qcommon}/com_award.c" "${qcommon}/com_matchspec.c")
rage_configure_slice_target(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(${target} PRIVATE rage_options)
if(UNIX)
    target_link_libraries(${target} PRIVATE m)
endif()
# Every allocation of the binary is filled with the poison byte of the run. The GNU linker's wrap does it, so the same
# fill holds with and without the address sanitizer.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(${target} PRIVATE SUITE_WRAPS_ALLOCATOR)
    target_link_options(${target} PRIVATE "LINKER:--wrap=malloc,--wrap=realloc")
endif()
if(RAGE_SANITIZERS AND NOT MSVC)
    target_compile_options(${target} PRIVATE -fno-sanitize-recover=undefined)
endif()
rw_warnings(${target})
add_test(NAME qcommon_determinism COMMAND ${target})
set_tests_properties(qcommon_determinism PROPERTIES LABELS unit TIMEOUT 10)
