# SPDX-License-Identifier: GPL-3.0-or-later
# The real game with g_chickens 8 on the packs of a USA v1.1 ROM: matches on Crossroads, Cathedral and Hopeless, two of
# them without region polygons under their graph, and the way to Character Select, which loads an empty level behind the page.
# A crash, a missing chicken or two on one spot fail it. RAGE_TEST_ROM or RAGE_DECOMP_ROM names the ROM, and without one the
# test skips with 77.
# cmake/test_discovery.cmake labels the test e2e.
if(NOT TARGET monkeywars_runner OR NOT TARGET run_scenarios)
    return()
endif()
set(run_root "${RAGE_RUN_ROOT}")
if(NOT run_root)
    set(run_root "${CMAKE_CURRENT_BINARY_DIR}/run")
endif()
add_test(NAME chicken_smoke COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/smoke.sh" "$<TARGET_FILE:run_scenarios>"
    "${PROJECT_SOURCE_DIR}" "$<TARGET_FILE:monkeywars_runner>" "${run_root}" "${CMAKE_CURRENT_BINARY_DIR}/work"
    "${RAGE_DECOMP_ROM}")
set_tests_properties(chicken_smoke PROPERTIES TIMEOUT 900 LABELS "e2e;slice" SKIP_RETURN_CODE 77)
