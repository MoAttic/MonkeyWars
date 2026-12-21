# SPDX-License-Identifier: GPL-3.0-or-later
# The common unit tests live in code/common/tests (cmake/test_discovery.cmake adds them). This directory only adds the
# suites that were declared beside them.
add_subdirectory(../binding_menu binding_menu)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND RAGE_DECOMP_SRC
   AND NOT CMAKE_CROSSCOMPILING AND NOT RAGE_DECOMP_TRACE AND NOT RAGE_DECOMP_COVERAGE)
    add_subdirectory(../pause_options pause_options)
    add_subdirectory(../quickmatch_screen25 quickmatch_screen25)
    add_subdirectory(../trials_whoosh trials_whoosh)
    add_subdirectory(../menu_stack_preview menu_stack_preview)
endif()
