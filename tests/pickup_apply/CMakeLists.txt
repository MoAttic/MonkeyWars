# SPDX-License-Identifier: GPL-3.0-or-later
# What the pickup handlers of the real game library do to a player, at and past the edges of their records.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_pickup_apply test_pickup_apply.c)
rw_warnings(test_pickup_apply)
target_include_directories(test_pickup_apply PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pickup_apply PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_pickup_apply PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pickup_apply PRIVATE rw_engine)
# The test chooses the random draw and hears the cues, so its own calls win over the game's.
target_link_options(test_pickup_apply PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME pickup_apply COMMAND test_pickup_apply)
set_tests_properties(pickup_apply PROPERTIES LABELS unit TIMEOUT 10)
