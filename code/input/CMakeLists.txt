# SPDX-License-Identifier: GPL-3.0-or-later
# The Input plugin: SDL events into MoTechInputEvent, the shared input map over the binds of config.cfg, the Controller
# Pak card store and rumble. One library, one target kind: C23 plain sources, no selected pairs and no build splits.
# code/ui/binding_menu.c is the Game Bindings editor over the same binds and builds into this library, so the editor
# and the binds it edits cannot drift apart.
find_package(Threads REQUIRED)

add_library(rw_input STATIC
    in_capture.c
    in_control_labels.c
    in_cpak.c
    in_keyboard.c
    in_keymap.c
    in_log.c
    in_look.c
    in_map.c
    in_mouse.c
    in_pad.c
    in_pak.c
    in_pakfmt.c
    in_pfs.c
    in_plugin.c
    in_rig.c
    in_runner.c
    in_script.c
    in_sdl.c
    in_seat.c
    in_touch.c
    in_tune.c
    "${PROJECT_SOURCE_DIR}/code/ui/binding_menu.c")
rage_configure_slice_target(rw_input)
target_include_directories(rw_input PUBLIC "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(rw_input PUBLIC SDL3::SDL3 Threads::Threads m)
rw_warnings(rw_input)
