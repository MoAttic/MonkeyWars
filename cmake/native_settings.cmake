# SPDX-License-Identifier: GPL-3.0-or-later
# The Enhanced edition's own behaviour inside the original units and the port: the game's own options pages hold the
# PC settings, and original defects the 1:1 build must keep are fixed. OFF is the 1:1 build the lockstep proves: with
# it OFF no unit, no flag and no byte of the guest image differs from a tree without the switch (the stamp text and
# the preprocess flags change only when it is ON).
# The option lives here, ahead of every consumer, so a standalone shim build and the game build read one declaration.
option(RAGE_NATIVE_SETTINGS "Enhanced edition: native options pages and fixed original defects (OFF: the 1:1 build)" OFF)
if(RAGE_NATIVE_SETTINGS)
    # The shim's input code reads the controls store through native_controls.h (NativeControls_Get). This library is
    # that store, so every consumer of the shim links it, with or without the game build.
    # It also holds the native JSON reader and writer (native_json.c) that the settings file and the mods read.
    include("${N64C_SHIM_DIR}/cmake/afile.cmake")
    add_library(rw_native_controls STATIC "${RAGE_PORT_DIR}/native_json.c" "${RAGE_PORT_DIR}/native_controls.c")
    target_compile_definitions(rw_native_controls PRIVATE RAGE_NATIVE_SETTINGS=1)
    target_include_directories(rw_native_controls PUBLIC "${RAGE_PORT_DIR}" PRIVATE "${N64C_SHIM_DIR}")
    target_link_libraries(rw_native_controls PRIVATE rw_afile Threads::Threads)
    rw_warnings(rw_native_controls)
    set_target_properties(rw_native_controls PROPERTIES C_STANDARD 11)
endif()
