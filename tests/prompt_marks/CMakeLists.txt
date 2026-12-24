# SPDX-License-Identifier: GPL-3.0-or-later
# The rules and the table writer of tools/gen_prompt_marks.c. The committed table has its own test in code/ui/tests.
add_executable(test_prompt_mark_rules test_prompt_mark_rules.c "${PROJECT_SOURCE_DIR}/tools/prompt_mark_rules.c")
target_include_directories(test_prompt_mark_rules PRIVATE "${PROJECT_SOURCE_DIR}/tools" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_prompt_mark_rules)
if(RAGE_SANITIZERS)
    target_compile_options(test_prompt_mark_rules PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_prompt_mark_rules PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME prompt_marks COMMAND test_prompt_mark_rules)
set_tests_properties(prompt_marks PROPERTIES LABELS unit TIMEOUT 10)
