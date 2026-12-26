# SPDX-License-Identifier: GPL-3.0-or-later
# The respawn wait of a collected pickup at every crowd size, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_pickup_respawn_delay test_pickup_respawn_delay.c)
rw_warnings(test_pickup_respawn_delay)
target_include_directories(test_pickup_respawn_delay PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pickup_respawn_delay PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_pickup_respawn_delay PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pickup_respawn_delay PRIVATE rw_engine)
add_test(NAME pickup_respawn_delay COMMAND test_pickup_respawn_delay)
set_tests_properties(pickup_respawn_delay PROPERTIES LABELS unit TIMEOUT 10)
