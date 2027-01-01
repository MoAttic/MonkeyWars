# SPDX-License-Identifier: GPL-3.0-or-later
# Split screen viewport geometry of the real Camera_UpdateViewportLayoutAndBounds, on the 32 and 64 bit guest paths.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCameraSplitTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(camera_unit "${root}/code/game/src/CAMERA/CAMERA/CAMERA.c" "${root}/code/game/src/CAMERA/CAMERA/CAMERA_LENS.c")
set(world_units
    "${root}/code/game/src/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${root}/code/game/src/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${root}/code/game/src/ENGINE/GREGION/GREGION.c"
    "${root}/code/game/src/ENGINE/VISDATA/VISDATA.c")
set_source_files_properties("${camera_unit}" ${world_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w")
# The renderer is the real one: the lens, the view math and the interpolation come from rw_renderer, and no test unit
# carries a copy of them.
add_executable(test_camera_far test_camera_far.c "${camera_unit}" ${world_units})
# -Werror belongs to the test's own sources only. The cartridge units above carry -w alone, so no target wide -Werror
# can land after it and turn their old C warnings back into errors.
set_source_files_properties(test_camera_far.c PROPERTIES COMPILE_OPTIONS "-Werror")
set_source_files_properties(test_camera_split.c PROPERTIES
    COMPILE_OPTIONS "-Werror;-Wno-incompatible-pointer-types")
# The test's own stubs come first and win over the cartridge copies the layout reaches.
add_executable(test_camera_split test_camera_split.c "${camera_unit}")
target_link_options(test_camera_split PRIVATE -Wl,--allow-multiple-definition)
target_link_options(test_camera_far PRIVATE -Wl,--allow-multiple-definition)
target_link_libraries(test_camera_far PRIVATE rw_engine)
target_link_libraries(test_camera_split PRIVATE rw_engine)

foreach(name camera_split camera_far)
    set(target test_${name})
    target_include_directories(${target} PRIVATE "${root}/code")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE m)
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()

# The real Camera_DrawActiveViews with 65 views. The passes it calls are recorders, so no renderer is opened.
add_executable(test_camera_draw test_camera_draw.c camera_draw_passes.c "${camera_unit}")
set_source_files_properties(test_camera_draw.c camera_draw_passes.c PROPERTIES COMPILE_OPTIONS "-Werror")
target_link_options(test_camera_draw PRIVATE -Wl,--allow-multiple-definition -Wl,--gc-sections)
target_include_directories(test_camera_draw PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_camera_draw PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_camera_draw PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_camera_draw PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_camera_draw PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_camera_draw PRIVATE rw_engine m)
add_test(NAME camera_draw COMMAND test_camera_draw)
set_tests_properties(camera_draw PROPERTIES LABELS unit TIMEOUT 30)

# The message, emitter, flare and lens paths on the real units, with the sprite draw recorded.
set(camera_text_units
    "${root}/code/game/src/CAMERA/CAMERA/CAMERA_LENS.c"
    "${root}/code/game/src/CAMERA/GSKY/SKY_POSTSCALEDSCREENMESSAGE.c"
    "${root}/code/game/src/CAMERA/GSKY/SKY_POSTTARGETEDSCREENMESSAGE.c"
    "${root}/code/game/src/CAMERA/GSKY/SKY_DRAWLENSFLARE.c"
    "${root}/code/game/src/ENGINE/CACHE/LIST/LIST.c"
    "${root}/code/qcommon/com_seat.c")
set_source_files_properties("${root}/code/game/src/CAMERA/GSKY/SKY_POSTSCALEDSCREENMESSAGE.c"
    "${root}/code/game/src/CAMERA/GSKY/SKY_POSTTARGETEDSCREENMESSAGE.c"
    "${root}/code/game/src/CAMERA/GSKY/SKY_DRAWLENSFLARE.c" "${root}/code/game/src/ENGINE/CACHE/LIST/LIST.c"
    PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_camera_text test_camera_text.c ${camera_text_units})
target_include_directories(test_camera_text PRIVATE "${root}/code" "${root}/code/game/include")
target_compile_definitions(test_camera_text PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_camera_text PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG)
if(RAGE_SANITIZERS)
    target_compile_options(test_camera_text PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_camera_text PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_camera_text PRIVATE -Wl,--gc-sections)
target_link_libraries(test_camera_text PRIVATE motech_core motech_render m)
add_test(NAME camera_text COMMAND test_camera_text)
set_tests_properties(camera_text PROPERTIES LABELS unit TIMEOUT 10)
