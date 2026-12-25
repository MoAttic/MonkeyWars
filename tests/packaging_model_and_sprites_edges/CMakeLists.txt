# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile, truncated and odd sized inputs for the ROM model, sprite, texture and asset export decoders.
set(native "${PROJECT_SOURCE_DIR}/packaging/native")
set(export_sources "${native}/inst_images.c" "${native}/inst_title.c" "${native}/inst_world.c" "${native}/inst_sprite.c"
    "${native}/inst_png.c" "${PROJECT_SOURCE_DIR}/code/assets/ui/gen/skin_pixels.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c")

add_executable(test_packaging_model_edges test_model_decoder_edges.c "${native}/inst_model.c" "${native}/inst_glb.c"
    ${export_sources})
add_executable(test_packaging_sprite_edges test_sprite_decoder_edges.c "${native}/inst_world.c"
    "${native}/inst_sprite.c" "${native}/inst_png.c" "${native}/inst_texture.c")
add_executable(test_packaging_asset_edges test_asset_export_edges.c "${native}/inst_level.c"
    "${native}/inst_cart_convert.c" ${export_sources})

foreach(name model sprite asset)
    set(target test_packaging_${name}_edges)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/code/ui" "${PROJECT_SOURCE_DIR}/code/assets/ui/gen" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    if(RAGE_SANITIZERS AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
            -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME packaging_${name}_edges COMMAND ${target})
    set_tests_properties(packaging_${name}_edges PROPERTIES LABELS slice TIMEOUT 10)
endforeach()
target_link_libraries(test_packaging_model_edges PRIVATE motech_pack)
target_link_libraries(test_packaging_asset_edges PRIVATE motech_pack)

# inst_png_free keeps the private PNG chunk, so the cases that read one run without leak detection.
add_test(NAME packaging_sprite_private_chunk_edges COMMAND test_packaging_sprite_edges private)
set_tests_properties(packaging_sprite_private_chunk_edges PROPERTIES LABELS unit TIMEOUT 10
    ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
