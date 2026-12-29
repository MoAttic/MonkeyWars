# SPDX-License-Identifier: GPL-3.0-or-later
# Only Turok: Rage Wars writes a Controller Pak. The script reads every C source of the program and names each caller of a pak
# writer that docs/Games.md does not list.
add_test(NAME controller_pak_writers COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check.cmake")
set_tests_properties(controller_pak_writers PROPERTIES LABELS audit TIMEOUT 60)
