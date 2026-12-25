# SPDX-License-Identifier: GPL-3.0-or-later
# Bit-identical results of the collision, region, visibility, light, pose and player movement code over the real game
# library.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(area unicol region_visibility light_instance player)
    set(target test_${area}_digest)
    add_executable(${target} ${target}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    add_test(NAME ${area}_digest COMMAND ${target})
    set_tests_properties(${area}_digest PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The test stands in for the event dispatch, so its own call wins over the game's.
target_link_options(test_light_instance_digest PRIVATE -Wl,--allow-multiple-definition)
