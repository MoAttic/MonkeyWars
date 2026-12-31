# SPDX-License-Identifier: GPL-3.0-or-later
# Pickup_CanCollect and Pickup_DispatchHandler of the real game library against its real pickup tables.
add_executable(test_pickup_collect test_pickup_collect.c)
rw_warnings(test_pickup_collect)
target_include_directories(test_pickup_collect PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pickup_collect PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_pickup_collect PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pickup_collect PRIVATE rw_engine)
# The test's pack weapon stand ins win over the copies in rw_game.
target_link_options(test_pickup_collect PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME pickup_collect COMMAND test_pickup_collect)
set_tests_properties(pickup_collect PROPERTIES LABELS unit TIMEOUT 10)
