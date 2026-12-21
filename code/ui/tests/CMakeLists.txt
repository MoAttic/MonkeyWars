# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the menu UI. cmake/test_discovery.cmake adds this directory and labels the tests unit.
add_executable(test_mwui_draw test_mwui_draw.c ../mwui_draw.c ../mwui_menu.c ../mwui_theme.c ../ninepatch.c)
target_link_libraries(test_mwui_draw PRIVATE rw_renderer m)
target_include_directories(test_mwui_draw PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
                           "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_mwui_draw)
add_test(NAME mwui_draw COMMAND test_mwui_draw)

# The UI units that run against the compat library. cmake/test_discovery.cmake adds this directory after the shim, so a
# build without the library skips them.
if(TARGET n64compat)
    # The code and shim include roots, so a test names its units as ui/... and the shim's units as render/....
    function(ui_test_paths target)
        target_include_directories(${target} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    endfunction()
    # One test of a unit, linked against the compat library.
    function(ui_test name)
        add_executable(ui_test_${name} ${ARGN})
        target_link_libraries(ui_test_${name} PRIVATE n64compat)
        ui_test_paths(ui_test_${name})
        target_compile_options(ui_test_${name} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
        add_test(NAME ui_test_${name} COMMAND ui_test_${name})
    endfunction()

    ui_test(notice test_notice.c)
    if(TARGET rw_renderer)
        ui_test(image test_ui_image.c)
        ui_test(hud_flash test_ui_hud_flash.c)
        target_link_libraries(ui_test_hud_flash PRIVATE m)
        ui_test(place test_ui_place.cpp)
        target_link_libraries(ui_test_place PRIVATE m)
        ui_test(mesh test_ui_mesh.c)
        target_link_libraries(ui_test_mesh PRIVATE m)
        ui_test(scene test_ui_scene.c)
        target_link_libraries(ui_test_scene PRIVATE m)
        ui_test(bind_caps test_ui_bind_caps.c)
        ui_test(prompt_marks test_prompt_marks.c)
        ui_test(steel_caps test_steel_caps.c)
    endif()

    # The menu test runs on the guest stacks of the shim, so the image is not position independent.
    ui_test(menu test_menu.c)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        target_link_options(ui_test_menu PRIVATE -no-pie)
    endif()
    if(TARGET SDL3::SDL3-static)
        # The flag mapping test uses SDL constants and calls no SDL functions.
        target_include_directories(ui_test_menu PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(ui_test_menu PRIVATE N64C_TEST_SDL_FLAGS)
    endif()

    # The native UI archive decoder (assets/ui_archive.c): the test includes its source to count every allocation. A user
    # ROM in RAGE_DECOMP_ROM adds the Original archive case.
    add_executable(ui_test_archive test_ui_archive.c)
    ui_test_paths(ui_test_archive)
    target_compile_features(ui_test_archive PRIVATE c_std_11)
    target_compile_options(ui_test_archive PRIVATE -Wall -Wextra -Werror)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(ui_test_archive PRIVATE -m32)
        target_link_options(ui_test_archive PRIVATE -m32)
    endif()
    add_test(NAME ui_test_archive COMMAND ui_test_archive)
    if(RAGE_DECOMP_ROM)
        set_tests_properties(ui_test_archive PROPERTIES ENVIRONMENT "N64C_UI_ARCHIVE_ROM=${RAGE_DECOMP_ROM}")
    endif()

    # The 2D interface texture filter state (Sharp nearest, Smooth linear). Pure C.
    add_executable(ui_test_filter test_ui_filter.c "${PROJECT_SOURCE_DIR}/code/ui/ui_filter.c")
    ui_test_paths(ui_test_filter)
    target_compile_options(ui_test_filter PRIVATE -Wall -Wextra -Werror)
    target_compile_features(ui_test_filter PRIVATE c_std_11)
    if(N64C_M32)
        target_compile_options(ui_test_filter PRIVATE -m32)
        target_link_options(ui_test_filter PRIVATE -m32)
    endif()
    add_test(NAME ui_test_filter COMMAND ui_test_filter)
    set_tests_properties(ui_test_filter PROPERTIES TIMEOUT 10)

    if(N64C_M32 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_executable(ui_test_profile_picker test_profile_picker.c
            "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/CONTROLLER/math_controller_events.c")
        target_compile_definitions(ui_test_profile_picker PRIVATE VERSION_US_REV1)
        # The screen registry (ui/screens.h) names the pages whose pickers the d-pad steers through the stick.
        target_include_directories(ui_test_profile_picker PRIVATE "${PROJECT_SOURCE_DIR}/code")
        target_compile_options(ui_test_profile_picker PRIVATE -m32 -Wall -Wextra -Werror
            -Wno-misleading-indentation -ffunction-sections -fdata-sections
            -iquote "${PROJECT_SOURCE_DIR}/code/game/include")
        target_link_options(ui_test_profile_picker PRIVATE -m32 -Wl,--gc-sections)
        add_test(NAME ui_test_profile_picker COMMAND ui_test_profile_picker)
    endif()

    add_executable(ui_test_pulsing_menu_sprite test_pulsing_menu_sprite.c)
    target_include_directories(ui_test_pulsing_menu_sprite PRIVATE "${PROJECT_SOURCE_DIR}/code/game/include")
    target_compile_definitions(ui_test_pulsing_menu_sprite PRIVATE VERSION_US_REV1)
    add_test(NAME ui_test_pulsing_menu_sprite COMMAND ui_test_pulsing_menu_sprite)

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        set(title_prompt_src "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/PROFILERESET/FRONTEND_CREATEPROFILERESETSCREENGERMAN.c")
        set_source_files_properties("${title_prompt_src}" PROPERTIES
            INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
            COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-Wno-implicit-function-declaration;-include;${N64C_SHIM_DIR}/boot/native.h")
        # The game headers come after the system ones, so libc's stddef.h is not shadowed by the game's 32 bit one.
        set_source_files_properties(test_title_prompt.c test_title_prompt_main.c PROPERTIES
            COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-idirafter;${PROJECT_SOURCE_DIR}/code/game/include")
        add_executable(ui_test_title_prompt test_title_prompt_main.c test_title_prompt.c "${title_prompt_src}")
        target_link_libraries(ui_test_title_prompt PRIVATE n64compat)
        target_include_directories(ui_test_title_prompt PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code" "${N64C_SHIM_DIR}/boot")
        target_compile_definitions(ui_test_title_prompt PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
        target_compile_options(ui_test_title_prompt PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
        target_link_options(ui_test_title_prompt PRIVATE -Wl,--gc-sections)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT N64C_M32)
            target_link_options(ui_test_title_prompt PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
        elseif(N64C_M32)
            target_compile_options(ui_test_title_prompt PRIVATE -m32)
            target_link_options(ui_test_title_prompt PRIVATE -m32)
        endif()
        add_test(NAME ui_test_title_prompt COMMAND ui_test_title_prompt "${PROJECT_SOURCE_DIR}")
    endif()
endif()

if(TARGET rw_renderer)
    add_executable(ui_test_button_icons test_button_icons.c)
    target_link_libraries(ui_test_button_icons PRIVATE n64compat)
    target_compile_options(ui_test_button_icons PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME ui_button_icons COMMAND ui_test_button_icons)
    set_tests_properties(ui_button_icons PROPERTIES LABELS unit)
    add_executable(ui_test_rail_plate test_rail_plate.c)
    target_link_libraries(ui_test_rail_plate PRIVATE n64compat m)
    target_compile_options(ui_test_rail_plate PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME ui_rail_plate COMMAND ui_test_rail_plate)
    set_tests_properties(ui_rail_plate PROPERTIES LABELS unit)
endif()
