# SPDX-License-Identifier: GPL-3.0-or-later
# Bit identical digests of the core subsystems over repeated fresh runs, odd surface sizes and odd tick rates.
if(NOT TARGET rw_engine)
    return()
endif()

set(root "${PROJECT_SOURCE_DIR}")
foreach(module qcommon input audio renderer game)
    set(target test_determinism_${module})
    add_executable(${target} test_${module}.c)
    target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    rw_warnings(${target})
    add_test(NAME determinism_${module} COMMAND ${target})
    set_tests_properties(determinism_${module} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# The input engine over an in memory file system is the one of the input plugin's own tests.
target_sources(test_determinism_input PRIVATE "${root}/code/input/tests/in_test_support.c")
target_include_directories(test_determinism_input PRIVATE "${root}/code/input" "${root}/code/input/tests")
# The music bank of the audio tests.
target_include_directories(test_determinism_audio PRIVATE "${root}/code/audio/tests")
target_compile_definitions(test_determinism_game PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_determinism_game PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${root}/code/game/include")
