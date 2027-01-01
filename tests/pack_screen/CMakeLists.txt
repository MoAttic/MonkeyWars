# SPDX-License-Identifier: GPL-3.0-or-later
# The page of a content pack in the real screen registry with real pad input, over made packs. Only the packs, the mods and the
# game side of the menu seam are faked.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_pack_screen)
add_executable(${target} test_pack_screen.c)
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(${target} PRIVATE rw_engine)
# The test's own packs and menu seam win over those of the libraries.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(${target})
add_test(NAME pack_screen COMMAND ${target})
set_tests_properties(pack_screen PROPERTIES TIMEOUT 10 LABELS unit)
