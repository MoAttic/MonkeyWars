# SPDX-License-Identifier: GPL-3.0-or-later
add_executable(test_textmeasure test_textmeasure.c)
target_include_directories(test_textmeasure PRIVATE ../../code ../../shim)
rw_warnings(test_textmeasure)
add_test(NAME textmeasure COMMAND test_textmeasure)
set_tests_properties(textmeasure PROPERTIES LABELS unit)
