# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the pure qcommon units. cmake/test_discovery.cmake adds this directory after every library
# exists and labels the tests unit. Each test builds from the units it names, needs no disk and no device, and finishes
# within 100 ms.
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

# One unit test: qc_test_<name> from test_<name>.c plus the listed source files, linked to the MoTech core.
function(qc_test name)
    cmake_parse_arguments(QC "" "" "SOURCES;LIBRARIES" ${ARGN})
    add_executable(qc_test_${name} test_${name}.c ${QC_SOURCES})
    rage_configure_slice_target(qc_test_${name})
    target_include_directories(qc_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(qc_test_${name} PRIVATE ${QC_LIBRARIES})
    rw_warnings(qc_test_${name})
    add_test(NAME qc_test_${name} COMMAND qc_test_${name})
    set_tests_properties(qc_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

# The content header that a join and a recorded match compare.
qc_test(content SOURCES "${qcommon}/com_content.c" "${qcommon}/com_json.c" LIBRARIES m)
# The games of MonkeyWars and where each keeps its progress.
qc_test(game SOURCES "${qcommon}/com_game.c")
qc_test(json SOURCES "${qcommon}/com_json.c" LIBRARIES m)
qc_test(matchspec SOURCES "${qcommon}/com_matchspec.c")
qc_test(rng SOURCES "${qcommon}/com_rng.c")
qc_test(sha256 SOURCES "${qcommon}/com_sha256.c")
qc_test(showcase SOURCES "${qcommon}/com_showcase.c")
# The box tree over mesh triangles against a look at every triangle.
qc_test(tritree SOURCES "${qcommon}/com_tritree.c" LIBRARIES m)
qc_test(surface SOURCES "${qcommon}/com_surface.c" LIBRARIES motech_viewport m)
# The shared hash, checksum and curves, which are inline in their headers.
qc_test(hash_curves LIBRARIES m)
qc_test(crc32)
# The reader of stored text, what a font draws for it and the name contract of the Controller Pak, all inline in their headers.
qc_test(utf8)
qc_test(letters)
qc_test(pakname)
# The mod list over an in memory file system: the test defines the MoTech file system, the name rule and the SDL main
# thread call itself, so it touches no disk and starts no SDL.
qc_test(pack_mods SOURCES "${qcommon}/pack_mods.c" "${qcommon}/com_json.c" LIBRARIES ${RAGE_SDL_TARGET} m)
