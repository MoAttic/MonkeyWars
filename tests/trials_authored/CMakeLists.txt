# SPDX-License-Identifier: GPL-3.0-or-later
# The Trials maps that packs author: the real reader and the real rules of a page over a fake pack.
add_executable(test_trials_authored test_trials_authored.c
    "${PROJECT_SOURCE_DIR}/code/trials/trials_authored.c"
    "${PROJECT_SOURCE_DIR}/code/trials/trials_boss.c"
    "${PROJECT_SOURCE_DIR}/code/trials/trials_campaign.c"
    "${PROJECT_SOURCE_DIR}/code/trials/trials_page.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_compile_features(test_trials_authored PRIVATE c_std_23)
target_include_directories(test_trials_authored PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_options(test_trials_authored PRIVATE -UNDEBUG)
if(RAGE_SANITIZERS)
    target_compile_options(test_trials_authored PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_trials_authored PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_trials_authored PRIVATE motech_core $<$<NOT:$<BOOL:${MSVC}>>:m>)
rw_warnings(test_trials_authored)
add_test(NAME trials_authored COMMAND test_trials_authored)
set_tests_properties(trials_authored PROPERTIES LABELS unit TIMEOUT 10)
