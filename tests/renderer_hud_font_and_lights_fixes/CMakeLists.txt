# SPDX-License-Identifier: GPL-3.0-or-later
# Regressions and edge cases of the HUD, font, glyph, console, light and model units of the renderer.
add_executable(test_renderer_hud_font_and_lights_fixes test_renderer_hud_font_and_lights_fixes.c)
target_link_libraries(test_renderer_hud_font_and_lights_fixes PRIVATE rw_engine)
target_include_directories(test_renderer_hud_font_and_lights_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code")
rw_warnings(test_renderer_hud_font_and_lights_fixes)
add_test(NAME renderer_hud_font_and_lights_fixes COMMAND test_renderer_hud_font_and_lights_fixes)
set_tests_properties(renderer_hud_font_and_lights_fixes PROPERTIES LABELS unit TIMEOUT 10)
