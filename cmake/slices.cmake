# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical MoTech-backed C23 targets for MonkeyWars 1.1.
# Each Wave 1 slice populates its own target sources while linking the shared MoTech core.

set(RAGE_MOTECH_CORE_LIBS
    motech_core
    motech_pack
    motech_ui
    motech_render
    motech_audio
    motech_input
)

function(rage_configure_slice_target target_name)
    target_compile_features(${target_name} PUBLIC c_std_23)
    target_include_directories(${target_name} PUBLIC
        "${CMAKE_SOURCE_DIR}/code"
    )
    target_link_libraries(${target_name} PUBLIC ${RAGE_MOTECH_CORE_LIBS})
endfunction()
