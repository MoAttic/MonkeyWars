# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the compile launcher tools/build_env.c and puts it before every compile of the tree. RULE_LAUNCH_COMPILE covers
# normal targets without changing ccache's compiler identity. A host without POSIX calls has no locale to pin.
include("${CMAKE_CURRENT_LIST_DIR}/host_tool.cmake")
if(CMAKE_HOST_UNIX)
    rage_host_tool(RAGE_BUILD_ENV build_env "${CMAKE_CURRENT_LIST_DIR}/../tools/build_env.c"
        "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.c" -D_XOPEN_SOURCE=700
        "-I${CMAKE_CURRENT_LIST_DIR}/tools" "-I${CMAKE_CURRENT_LIST_DIR}/../code"
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/tools/host_run.h" "${CMAKE_CURRENT_LIST_DIR}/tools/host_checked.h")
    set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE "${rage_launch_compile}")
endif()
