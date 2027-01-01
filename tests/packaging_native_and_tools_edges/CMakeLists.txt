# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile, truncated and odd sized inputs for the portable installer helpers and the prompt mark rules.
set(native "${PROJECT_SOURCE_DIR}/packaging/native")

add_executable(test_installer_media_and_zip_edges test_installer_media_and_zip_edges.c "${native}/inst_png.c"
    "${native}/inst_wav.c" "${native}/inst_audio.c" "${native}/inst_midi.c" "${native}/inst_zip.c"
    "${native}/inst_manifest.c" "${native}/inst_texture.c" "${native}/inst_world.c" "${native}/inst_sprite.c")
add_executable(test_installer_paths_i18n_and_marks_edges test_installer_paths_i18n_and_marks_edges.c
    "${native}/inst_paths.c" "${native}/inst_i18n.c" "${native}/inst_letters.c" "${native}/inst_text.c" "${native}/inst_manifest.c"
    "${PROJECT_SOURCE_DIR}/tools/prompt_mark_rules.c")
target_link_libraries(test_installer_paths_i18n_and_marks_edges PRIVATE motech_core)

foreach(name installer_media_and_zip_edges installer_paths_i18n_and_marks_edges)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/tools"
        "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${name})
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    if(RAGE_SANITIZERS AND NOT MSVC)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
            -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
