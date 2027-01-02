# SPDX-License-Identifier: GPL-3.0-or-later
# The text of a match and of the menus through the real draw code: that the text cache changes no quad, and what a frame costs
# (bench_hud_text, which no test runs). Only the resource cache and the window are replaced.
set(wrapped Scene_StartWorldEffect Cache_UnlockResource Sys_SetRenderSize Sys_RenderTargetSize R_FramePass)
list(TRANSFORM wrapped PREPEND "-Wl,--wrap=")
foreach(program test_hud_text_cache bench_hud_text)
    add_executable(${program} ${program}.c)
    rw_warnings(${program})
    target_include_directories(${program} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${program} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own units, so they are read as system headers.
    target_compile_options(${program} PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${program} PRIVATE rw_engine m)
    target_link_options(${program} PRIVATE ${wrapped})
endforeach()
target_link_options(test_hud_text_cache PRIVATE "-Wl,--wrap=motech_utf8_valid" "-Wl,--wrap=motech_utf8_next")
add_test(NAME hud_text_cache COMMAND test_hud_text_cache)
set_tests_properties(hud_text_cache PROPERTIES LABELS unit TIMEOUT 10)
