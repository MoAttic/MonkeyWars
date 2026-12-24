# SPDX-License-Identifier: GPL-3.0-or-later
# The profile a one player trial plays with: what a new one holds, the weapons it gives and the progress a won trial leaves in
# it, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name trial_weapons trial_record)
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
# The record test stands in for the card, the teardown of the match and the screens, so its own calls win over the game's.
target_link_options(test_trial_record PRIVATE -Wl,--allow-multiple-definition)
