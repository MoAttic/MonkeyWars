# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile, truncated and odd sized inputs of code/qcommon and the parsers of code/assets. Each program builds from the
# units it names, so the readers run over a faked file system with exact size heap buffers. The mod list and the layered
# mount use a throwaway tree below the working directory.
find_package(Threads REQUIRED)

set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")
set(assets "${PROJECT_SOURCE_DIR}/code/assets")

function(deep_test name)
    cmake_parse_arguments(DEEP "" "" "SOURCES;LIBRARIES" ${ARGN})
    set(target deep_test_${name})
    add_executable(${target} test_${name}.c ${DEEP_SOURCES})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${assets}/tests")
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
    target_compile_features(${target} PRIVATE c_std_23)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_link_libraries(${target} PRIVATE ${DEEP_LIBRARIES})
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME qapp_deep_${name} COMMAND ${target})
    set_tests_properties(qapp_deep_${name} PROPERTIES LABELS slice TIMEOUT 20)
endfunction()

deep_test(json SOURCES "${qcommon}/com_json.c" LIBRARIES m)
deep_test(units SOURCES "${qcommon}/com_math.c" "${qcommon}/com_surface.c"
    "${qcommon}/com_split.c" "${qcommon}/com_seat.c" "${qcommon}/com_tick_shot.c" "${qcommon}/com_badge_seed.c"
    "${qcommon}/com_sha256.c" LIBRARIES motech_viewport m)
deep_test(console SOURCES "${qcommon}/com_award.c" "${qcommon}/com_matchcmd.c" "${qcommon}/com_matchspec.c"
    LIBRARIES motech_core)
deep_test(mods SOURCES "${qcommon}/pack_mods.c" "${qcommon}/com_json.c"
    LIBRARIES motech_pack motech_core ${RAGE_SDL_TARGET} m)
deep_test(pk3 SOURCES "${assets}/pack_plugin.c" "${assets}/pack_additive.c" "${assets}/pack_weapon.c" "${assets}/pack_pk3.c"
    "${qcommon}/com_json.c" LIBRARIES motech_pack motech_core Threads::Threads)
deep_test(readers SOURCES "${assets}/pack_png.c" "${assets}/pack_texture.c" "${assets}/pack_model.c"
    "${assets}/pack_level.c" "${qcommon}/com_json.c" LIBRARIES m)
target_include_directories(deep_test_readers PRIVATE
    "$<TARGET_PROPERTY:motech_pack,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
deep_test(repairs SOURCES "${assets}/anim_clip.c" "${assets}/model_events.c" "${assets}/particle_sounds.c" LIBRARIES m)
