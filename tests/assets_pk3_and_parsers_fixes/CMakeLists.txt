# SPDX-License-Identifier: GPL-3.0-or-later
# Child names of a .pk3 directory listing: each one once, also when other names sort between a file and the directory
# of the same name.
set(target test_assets_pk3_and_parsers_fixes)
add_executable(${target} test_assets_pk3_and_parsers_fixes.c)
target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
target_compile_features(${target} PRIVATE c_std_23)
target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
target_link_libraries(${target} PRIVATE rage_pk3)
add_test(NAME assets_pk3_and_parsers_fixes COMMAND ${target})
set_tests_properties(assets_pk3_and_parsers_fixes PROPERTIES TIMEOUT 20 LABELS unit)
