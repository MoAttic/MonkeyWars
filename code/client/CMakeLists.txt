# SPDX-License-Identifier: GPL-3.0-or-later
# The client: display and frame rate settings over the MoTech cvars, the Quick Match and update check, and the scenario
# runner with its console match request. Every program links all of it. The runner does nothing without a --runner
# option, so there is no second variant of the game and no selected pair of sources.
add_library(rw_client STATIC
    cl_framerate.c
    cl_quick_match.c
    cl_resolution.c
    cl_runner.c
    cl_runner_catalog.c
    cl_runner_match.c
    cl_runner_script.c
    cl_runner_stats.c
    cl_update_check.c
    cl_update_http.c)
rage_configure_slice_target(rw_client)
target_include_directories(rw_client PUBLIC "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(rw_client PUBLIC rw_input SDL3::SDL3 Threads::Threads m)
rw_warnings(rw_client)
