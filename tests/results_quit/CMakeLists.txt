# SPDX-License-Identifier: GPL-3.0-or-later
# Leaving the match results: the real row actions of screen 17 and the real match start notice, which remembers a Quickmatch
# match, over fakes of the screen stack and of the calls they make. The linker drops the snapshot of the same unit.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
add_executable(test_results_quit test_results_quit.c
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/OPTIONTRANSITION/OPTIONTRANSITION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/tests/fighter_seat/cast_fake.c")
target_include_directories(test_results_quit PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_results_quit PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_results_quit PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_results_quit PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_results_quit PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_results_quit PRIVATE -Wl,--gc-sections)
target_link_libraries(test_results_quit PRIVATE rw_modes motech_core m)
add_test(NAME results_quit COMMAND test_results_quit)
set_tests_properties(results_quit PROPERTIES LABELS unit TIMEOUT 10)
