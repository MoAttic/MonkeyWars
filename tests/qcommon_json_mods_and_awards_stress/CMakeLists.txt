# SPDX-License-Identifier: GPL-3.0-or-later
# Edge and stress cases of the pure qcommon units. Each test builds from the units it names, needs no disk and no device,
# and finishes within 100 ms in a Release build.
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

# One unit test: qjm_test_<name> from test_<name>.c plus the listed source files, linked to the MoTech core.
function(qjm_test name)
    cmake_parse_arguments(QJM "" "" "SOURCES;LIBRARIES" ${ARGN})
    add_executable(qjm_test_${name} test_${name}.c ${QJM_SOURCES})
    rage_configure_slice_target(qjm_test_${name})
    target_include_directories(qjm_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(qjm_test_${name} PRIVATE ${QJM_LIBRARIES})
    rw_warnings(qjm_test_${name})
    add_test(NAME qjm_test_${name} COMMAND qjm_test_${name})
    set_tests_properties(qjm_test_${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

qjm_test(json_stress SOURCES "${qcommon}/com_json.c" LIBRARIES m)
qjm_test(mods_stress SOURCES "${qcommon}/pack_mods.c" "${qcommon}/com_json.c" LIBRARIES ${RAGE_SDL_TARGET} m)
qjm_test(console_stress SOURCES "${qcommon}/com_award.c" "${qcommon}/com_matchcmd.c" "${qcommon}/com_matchspec.c")
qjm_test(geometry_stress SOURCES "${qcommon}/com_split.c" "${qcommon}/com_seat.c" "${qcommon}/com_viewport.c"
    "${qcommon}/com_surface.c" "${qcommon}/com_math.c" "${qcommon}/com_badge_seed.c" "${qcommon}/com_matchspec.c"
    LIBRARIES m)
