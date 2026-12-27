# SPDX-License-Identifier: GPL-3.0-or-later
# The script tests of tools/, cmake/ and tools/ci, and the data table checks that need no game build.
# The writer of code/ui/prompt_marks_table.c, run by hand on the carts. tests/prompt_marks tests its rules.
rage_host_tool(RAGE_GEN_PROMPT_MARKS gen_prompt_marks tools/gen_prompt_marks.c
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/prompt_mark_rules.c"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/prompt_mark_rules.h")
# The seeded Controller Pak card writer of the comparison captures.
rage_host_tool(RAGE_PAK_FIXTURE pak_fixture tools/pak_fixture.c "${CMAKE_CURRENT_SOURCE_DIR}/code/input/in_pak_seed.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/code/input/in_cpak.c" "${CMAKE_CURRENT_SOURCE_DIR}/code/input/in_pakfmt.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/code/qcommon/com_badge_seed.c")

# rage_script_test(<name> <script> [args...]): a shell script test with the unit label.
function(rage_script_test name script)
    add_test(NAME ${name} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/${script}" ${ARGN})
    set_tests_properties(${name} PROPERTIES LABELS unit)
endfunction()

# The host tools and their tests check results with the headers of code/.
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/code")
# Every test a CMake file declares carries a gate label.
if(UNIX)
    add_executable(test_test_labels cmake/test_test_labels.c)
    target_include_directories(test_test_labels PRIVATE tests)
    target_compile_definitions(test_test_labels PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(test_test_labels PRIVATE rage_options)
    add_test(NAME test_labels COMMAND test_test_labels "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(test_labels PROPERTIES LABELS unit)
endif()
add_test(NAME dep_archive COMMAND "${CMAKE_COMMAND}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/dep-archive-test"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_dep_archive.cmake")
set_tests_properties(dep_archive PROPERTIES LABELS unit)
# rage_tool_test(<name> <tool>): the unit test cmake/tools/test_<tool>.c, which holds the tool's source and runs it in
# the test process. A trapped exit leaves what the tool held, so the leak check is off.
function(rage_tool_test name tool)
    add_executable(test_${tool} cmake/tools/test_${tool}.c)
    target_include_directories(test_${tool} PRIVATE tests)
    target_compile_definitions(test_${tool} PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(test_${tool} PRIVATE rage_options)
    add_test(NAME ${name} COMMAND test_${tool} "${CMAKE_CURRENT_BINARY_DIR}/${tool}-test")
    set_tests_properties(${name} PROPERTIES LABELS unit
        ENVIRONMENT_MODIFICATION "ASAN_OPTIONS=path_list_append:detect_leaks=0")
endfunction()
# The host tools use POSIX calls, and their tests run on the machine that builds them.
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    rage_tool_test(embed_dxil embed_binary)
    rage_tool_test(release_audit release_audit)
    rage_tool_test(bundle_check bundle_check)
    rage_tool_test(deb_record deb_record)
    rage_tool_test(package_version package_version)
    find_package(Threads REQUIRED)
    target_sources(test_deb_record PRIVATE code/qcommon/com_json.c)
    target_link_libraries(test_deb_record PRIVATE Threads::Threads m)
endif()
foreach(ci commit_msg requirements)
    rage_script_test(ci_${ci} tools/ci/test_${ci}.sh)
endforeach()
# rage_git_tool(<name> <folder> <test name> [test args...]): the tool <folder>/<name>.c and its test
# <folder>/test_<name>.c, which holds the tool's source and answers for git.
function(rage_git_tool name folder test)
    add_executable(${name} ${folder}/${name}.c cmake/tools/host_run.c)
    add_executable(test_${name} ${folder}/test_${name}.c)
    target_include_directories(test_${name} PRIVATE tests)
    foreach(target ${name} test_${name})
        target_include_directories(${target} PRIVATE cmake/tools)
        target_compile_definitions(${target} PRIVATE _XOPEN_SOURCE=700)
        target_link_libraries(${target} PRIVATE rage_options)
    endforeach()
    add_test(NAME ${test} COMMAND test_${name} "${CMAKE_CURRENT_BINARY_DIR}/${name}-test" ${ARGN})
    set_tests_properties(${test} PROPERTIES LABELS unit)
endfunction()
# The capture scene rules, run by hand, and the lints and gates of tools/ci/ci.sh and tools/ci/check.sh.
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    rage_git_tool(scene_map tools/capture capture_scene_map "${CMAKE_CURRENT_SOURCE_DIR}")
    rage_git_tool(native_module_lint tools/ci ci_native_module_lint)
    rage_git_tool(javadoc_lint tools/ci ci_javadoc_lint)
    rage_git_tool(runtime_overlay_lint tools/ci ci_runtime_overlay_lint "${CMAKE_CURRENT_SOURCE_DIR}")
    rage_git_tool(layer_audit tools/ci ci_layer_audit)
    rage_git_tool(tidy_gate tools/ci ci_tidy_gate)
    rage_git_tool(format_check tools/ci ci_format_check)
    # The release and packaging tools of the workflows, and the capture commands run by hand.
    rage_git_tool(android_apk tools/ci ci_android_apk "${CMAKE_CURRENT_SOURCE_DIR}")
    rage_git_tool(android_signing tools/ci ci_android_signing)
    rage_git_tool(release_scan tools/ci ci_release_scan)
    rage_git_tool(capture tools/capture capture_session)
    # The release names of release.yml and the artifact smoke test of tools/ci/install-smoke.sh.
    rage_git_tool(release_names tools/ci ci_release_names)
    rage_git_tool(install_smoke tools/ci ci_install_smoke)
    rage_git_tool(android_build packaging/android ci_android_build "${CMAKE_CURRENT_SOURCE_DIR}")
    add_executable(walkthrough tools/capture/walkthrough.c cmake/tools/host_run.c)
    target_include_directories(walkthrough PRIVATE cmake/tools)
    target_compile_definitions(walkthrough PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(walkthrough PRIVATE rage_options)
    # The scenario runs of docs/Runner.md, played by hand.
    rage_git_tool(run_scenarios ci/runner ci_runner_scenarios)
    foreach(target run_scenarios test_run_scenarios)
        target_sources(${target} PRIVATE code/qcommon/com_sha256.c)
        target_include_directories(${target} PRIVATE code)
    endforeach()
    target_sources(test_run_scenarios PRIVATE code/qcommon/com_json.c)
    target_link_libraries(test_run_scenarios PRIVATE m)
    foreach(target android_signing test_android_signing)
        target_sources(${target} PRIVATE code/qcommon/com_json.c)
        target_include_directories(${target} PRIVATE code)
        target_link_libraries(${target} PRIVATE m)
    endforeach()
    foreach(target release_scan test_release_scan)
        target_sources(${target} PRIVATE code/qcommon/com_sha256.c)
        target_include_directories(${target} PRIVATE code)
    endforeach()
endif()
# The spec wiki pages and their mirror workflow.
if(UNIX)
    add_executable(test_wiki tools/ci/test_wiki.c)
    target_include_directories(test_wiki PRIVATE tests)
    target_compile_definitions(test_wiki PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(test_wiki PRIVATE rage_options)
    add_test(NAME ci_wiki COMMAND test_wiki "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(ci_wiki PROPERTIES LABELS unit)
endif()
# The toolchain the build files and the workflows name, read from the checkout.
if(UNIX)
    add_executable(test_release_workflow tools/ci/test_release_workflow.c code/qcommon/com_json.c)
    target_include_directories(test_release_workflow PRIVATE tests code)
    target_compile_definitions(test_release_workflow PRIVATE _XOPEN_SOURCE=700)
    target_link_libraries(test_release_workflow PRIVATE rage_options m)
    add_test(NAME ci_release_workflow COMMAND test_release_workflow "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(ci_release_workflow PROPERTIES LABELS unit)
endif()
# The order of the steps of tools/ci/ci.sh, read from the script.
add_executable(test_gate_order tools/ci/test_gate_order.c)
target_include_directories(test_gate_order PRIVATE tests)
add_test(NAME ci_gate_order COMMAND test_gate_order "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/ci.sh")
set_tests_properties(ci_gate_order PROPERTIES LABELS unit)
# The duration gate's test runs one case per call. cmake/test_layers.cmake moves the cases to the audit layer.
set(rage_duration_gate_tests "")
foreach(case within over retry wall broken no_result empty excepted_slow excepted_fast excepted_unknown excepted_twice)
    rage_script_test(ci_unit_duration_gate_${case} tools/ci/test_unit_duration_gate.sh ${case})
    list(APPEND rage_duration_gate_tests ci_unit_duration_gate_${case})
endforeach()
add_executable(test_playing_roms tools/ci/test_playing_roms.c code/qcommon/com_json.c)
target_include_directories(test_playing_roms PRIVATE tests code)
target_link_libraries(test_playing_roms PRIVATE rage_options $<$<BOOL:${UNIX}>:m>)
add_test(NAME ci_playing_roms COMMAND test_playing_roms "${CMAKE_CURRENT_SOURCE_DIR}/code/sys/manifest.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set_tests_properties(ci_playing_roms PROPERTIES LABELS unit)

# A 32-bit build has no 64-bit pointer to truncate, and its build packages hold no clang-tidy.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    get_filename_component(rage_clang_dir "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(RAGE_CLANG_TIDY NAMES clang-tidy-${RAGE_REQUIRED_CLANG_MAJOR} clang-tidy HINTS "${rage_clang_dir}"
        DOC "clang-tidy of the pointer truncation test")
    add_test(NAME pointer_truncation COMMAND "${CMAKE_COMMAND}" "-DCLANG_TIDY=${RAGE_CLANG_TIDY}"
        "-DINCLUDES=$<JOIN:$<TARGET_PROPERTY:rw_game,INCLUDE_DIRECTORIES>,|>" -P
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_pointer_truncation.cmake")
    set_tests_properties(pointer_truncation PROPERTIES LABELS unit TIMEOUT 600)
endif()
add_test(NAME rw_game_gate COMMAND "${CMAKE_COMMAND}" "-DCOMPILER=${CMAKE_C_COMPILER}"
    "-DCOMPILER_ID=${CMAKE_C_COMPILER_ID}" "-DTARGET=${CMAKE_C_COMPILER_TARGET}" "-DFLAGS=${CMAKE_C_FLAGS}"
    "-DOPTIONS=$<JOIN:$<TARGET_PROPERTY:rw_game,COMPILE_OPTIONS>,|>" "-DPOINTER=${CMAKE_SIZEOF_VOID_P}"
    "-DWINDOWS=$<BOOL:${WIN32}>" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_rw_game_gate.cmake")
set_tests_properties(rw_game_gate PROPERTIES LABELS unit TIMEOUT 120)
add_executable(test_controller_pak_write_order cmake/test_controller_pak_write_order.c)
target_include_directories(test_controller_pak_write_order PRIVATE tests)
target_link_libraries(test_controller_pak_write_order PRIVATE rage_options)
add_test(NAME controller_pak_write_order COMMAND test_controller_pak_write_order
    "${CMAKE_CURRENT_SOURCE_DIR}/code/game/src/ENGINE/CONTROL/CONTROL.c")
set_tests_properties(controller_pak_write_order PROPERTIES LABELS unit)
