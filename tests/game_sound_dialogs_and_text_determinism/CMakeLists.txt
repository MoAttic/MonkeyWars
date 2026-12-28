# SPDX-License-Identifier: GPL-3.0-or-later
# Gameplay sound cues, the screen message queue, tutorial layout and game text draw over poisoned memory. The real units
# run. Audio, font cache and HUD draw calls are recorded.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(sound_text_units
    "${game}/CAMERA/CAMERA/CAMERA.c"
    "${game}/CAMERA/GSKY/SKY_POSTTARGETEDSCREENMESSAGE.c"
    "${game}/CAMERA/GSKY/SKY_POSTSCALEDSCREENMESSAGE.c"
    "${game}/CAMERA/GSKY/RECYCLE/SKY_POSTSCREENMESSAGE.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${game}/ENGINE/CINEMA/CINEMA/CINEMA.c"
    "${game}/ENGINE/EVENTS/EVENTS_PLAYTEAMCLIP.c"
    "${game}/ENGINE/EVENTS/EVENTS_POSTGAMEPLAYMESSAGE.c"
    "${game}/ENGINE/LINK/LINK_DISPATCHMATCHINGTRIGGERS.c"
    "${game}/ENGINE/UNICOL/UNICOL/CCINEMA_DRAWMESSAGES.c"
    "${game}/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c"
    "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c")
set_source_files_properties(${sound_text_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_game_sound_dialogs_and_text_determinism
    test_game_sound_dialogs_and_text_determinism.c "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_match.c"
    ${sound_text_units})
rw_warnings(test_game_sound_dialogs_and_text_determinism)
target_include_directories(test_game_sound_dialogs_and_text_determinism PRIVATE
    "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_sound_dialogs_and_text_determinism PRIVATE NON_MATCHING VERSION_US_REV1
    _LANGUAGE_C)
target_compile_options(test_game_sound_dialogs_and_text_determinism PRIVATE -fno-strict-aliasing -ffunction-sections
    -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_game_sound_dialogs_and_text_determinism PRIVATE -fsanitize=address,undefined
        -fno-omit-frame-pointer)
    target_link_options(test_game_sound_dialogs_and_text_determinism PRIVATE -fsanitize=address,undefined)
endif()
# The units hold more than the test calls, so the unused sections and their references leave the link.
target_link_options(test_game_sound_dialogs_and_text_determinism PRIVATE -Wl,--gc-sections)
target_link_options(test_game_sound_dialogs_and_text_determinism PRIVATE "LINKER:--wrap=abort")
target_link_libraries(test_game_sound_dialogs_and_text_determinism PRIVATE motech_core motech_render m)
add_test(NAME game_sound_dialogs_and_text_determinism COMMAND test_game_sound_dialogs_and_text_determinism)
set_tests_properties(game_sound_dialogs_and_text_determinism PROPERTIES LABELS unit TIMEOUT 10)
