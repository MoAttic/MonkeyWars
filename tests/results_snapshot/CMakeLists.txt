# SPDX-License-Identifier: GPL-3.0-or-later
# The results snapshot: the real G_ResultsSnapshot reads one settings record, and the test fakes only the tables and the calls
# it names. The row actions of the same unit are not reached and the linker drops them. The real seats read a faked cast.
add_executable(test_results_snapshot test_results_snapshot.c
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c")
target_include_directories(test_results_snapshot PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_results_snapshot PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_results_snapshot PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_results_snapshot PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_results_snapshot PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_results_snapshot PRIVATE -Wl,--gc-sections)
target_link_libraries(test_results_snapshot PRIVATE rw_modes motech_core)
add_test(NAME results_snapshot COMMAND test_results_snapshot)
set_tests_properties(results_snapshot PROPERTIES LABELS unit TIMEOUT 10)
