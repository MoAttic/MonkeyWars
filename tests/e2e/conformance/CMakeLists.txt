# SPDX-License-Identifier: GPL-3.0-or-later
# MoTech conformance on the real MonkeyWars plugin tables: the Pack, Input and Audio plugins and the GameMod are
# registered on one engine and motech_conformance_run_all checks that engine (cvars, console, config, packs, input, ui
# and audio). The Renderer table is checked on its own before the first tick. cmake/test_discovery.cmake labels the test e2e.
if(NOT TARGET motech_conformance)
    message(FATAL_ERROR "tests/e2e/conformance needs motech_conformance: cmake/motech.cmake must build MoTech physics "
        "(MOTECH_BUILD_PHYSICS ON), since the pinned library builds the conformance checks only beside every module")
endif()
add_executable(e2e_conformance test_conformance.c)
target_include_directories(e2e_conformance PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(e2e_conformance PRIVATE rw_engine rage_install motech_conformance ${RAGE_SDL_TARGET})
rw_warnings(e2e_conformance)
add_test(NAME conformance_run_all COMMAND e2e_conformance "${CMAKE_CURRENT_BINARY_DIR}/work")
set_tests_properties(conformance_run_all PROPERTIES TIMEOUT 60 LABELS "e2e;e2e_conformance"
    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")

# Dynamic conformance over tests/test_matrix.h: the MoTech interpolation cadence, the per seat tuning math and the
# MonkeyWars seat tuning tables against the MoTech seat ranges. Headless, with every expected value computed from the inputs.
foreach(module cadence seat seat_tune)
    add_executable(e2e_${module}_conformance test_${module}.c)
    target_include_directories(e2e_${module}_conformance PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/tests/e2e/input_matrix")
    target_link_libraries(e2e_${module}_conformance PRIVATE rw_engine)
    rw_warnings(e2e_${module}_conformance)
    add_test(NAME conformance_${module} COMMAND e2e_${module}_conformance)
    set_tests_properties(conformance_${module} PROPERTIES TIMEOUT 120 LABELS "e2e;e2e_conformance")
endforeach()
