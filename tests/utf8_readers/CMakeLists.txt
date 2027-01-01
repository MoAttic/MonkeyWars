# SPDX-License-Identifier: GPL-3.0-or-later
# Stored text has one reader. The script reads every source of the program and names each other file that touches its bytes.
add_test(NAME utf8_readers COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check.cmake")
set_tests_properties(utf8_readers PROPERTIES LABELS audit TIMEOUT 60)
