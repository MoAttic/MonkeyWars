# SPDX-License-Identifier: GPL-3.0-or-later
# The options row tables, the Player Options binding pages and the pause notices and confirmations over the real screen
# stack, the real Input plugin and the real cvar table on a memory file system. It needs no window, device or cartridge.
if(NOT TARGET rw_engine)
    return()
endif()
set(screens_test test_ui_screens_determinism)
add_executable(${screens_test} test_ui_screens_determinism.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_compile_features(${screens_test} PRIVATE c_std_23)
target_link_libraries(${screens_test} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(${screens_test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${screens_test} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
# The test sees every screen definition on its way into the real registry.
target_link_options(${screens_test} PRIVATE -Wl,--wrap=UI_ScreenRegister)
rw_warnings(${screens_test})
foreach(test_case IN ITEMS rows_tables rows_clamping rows_visibility rows_apply_revert rows_unreadable bind_seats
        bind_conflicts bind_pages dialog_order dialog_churn notice_variants)
    add_test(NAME "screens_determinism_${test_case}" COMMAND ${screens_test} "${test_case}")
    set_tests_properties("screens_determinism_${test_case}" PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# A matrix case compares the digests of its inputs. Each input is one entry, so none sees the state another left behind.
# An input that is not listed here fails the case. A run is <size index>-<rate>-<fill>.
set(sizes 20000x10984 1337x777 419x1999 640x480)
foreach(size RANGE 3)
    list(GET sizes ${size} label)
    set(runs)
    foreach(rate 37 60 144 984)
        list(APPEND runs ${size}-${rate}-165 ${size}-${rate}-90)
    endforeach()
    set(runs_matrix_${label} ${runs})
    list(APPEND runs_matrix_across_sizes ${size}-37-165)
endforeach()
foreach(test_case matrix_20000x10984 matrix_1337x777 matrix_419x1999 matrix_640x480 matrix_across_sizes)
    set(name screens_determinism_${test_case})
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${test_case}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(run IN LISTS runs_${test_case})
        string(REPLACE "-" ";" words "${run}")
        add_test(NAME ${name}_${run} COMMAND ${screens_test} run ${words} "${folder}")
        set_tests_properties(${name}_${run} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${name})
    endforeach()
    add_test(NAME ${name} COMMAND ${screens_test} ${test_case} "${folder}")
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${name})
endforeach()
