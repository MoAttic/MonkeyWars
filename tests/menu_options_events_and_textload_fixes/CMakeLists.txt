# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the options actions, the match start notice, the radial damage senders, the texture loaders and the weapon
# wheel constants: the real units with their callees recorded.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(edge_units
    "${game}/MENU/OPTIONS/OPTIONS.c"
    "${game}/MENU/OPTIONTRANSITION/OPTIONTRANSITION.c"
    "${game}/MENU/PLAYER_PREVIEW/ACHIEVE/ACHIEVE.c"
    "${game}/ENGINE/EVENTS/EVENTS.c"
    "${game}/ENGINE/EVENTS/EVENTS_APPLYFLAG100RADIALDAMAGE.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_LOCATETEXTURERESOURCE.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_READTEXTUREANIMATIONINFO.c"
    "${game}/ENGINE/TEXTLOAD/TEXTLOAD_RESETTEXTURECACHE.c")
set_source_files_properties(${edge_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(target test_menu_options_events_and_textload_fixes)
add_executable(${target} test_menu_options_events_and_textload_fixes.c ${edge_units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
    "${game}/ENGINE/CONTPAD")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
target_link_libraries(${target} PRIVATE motech_core motech_render m)
add_test(NAME menu_options_events_and_textload_fixes COMMAND ${target})
set_tests_properties(menu_options_events_and_textload_fixes PROPERTIES LABELS unit TIMEOUT 10)
