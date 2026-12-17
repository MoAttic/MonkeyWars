/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MonkeyWars Setup: Shimmy's installer (wizard, shortcuts, uninstaller) with the port's N64 ROM callbacks
 * (inst_shimmy.c) and the clean game, its shader archive and its default settings embedded by cmake/decomp.cmake. The
 * x86_64 Windows Setup also carries Mesa's software OpenGL (RAGE_SETUP_SOFTWARE_GL), laid in the software folder. */
#include "packaging/native/inst_shimmy.h"
#include <stddef.h>
#include <stdint.h>

extern const unsigned char rage_setup_game[], rage_setup_game_end[];
extern const unsigned char rage_setup_shaders[], rage_setup_shaders_end[];
extern const unsigned char rage_setup_defaults[], rage_setup_defaults_end[];
#if RAGE_SETUP_SOFTWARE_GL
extern const unsigned char rage_setup_software_gl[], rage_setup_software_gl_end[];
extern const unsigned char rage_setup_software_driver[], rage_setup_software_driver_end[];
#endif

static size_t span(const unsigned char *begin, const unsigned char *end) {
    return (size_t)((uintptr_t)end - (uintptr_t)begin);
}

int main(int argc, char **argv) {
    static InstShimmyPayload payload;
    payload = (InstShimmyPayload){
        .game = rage_setup_game,
        .game_size = span(rage_setup_game, rage_setup_game_end),
        .shaders = rage_setup_shaders,
        .shaders_size = span(rage_setup_shaders, rage_setup_shaders_end),
        .defaults = rage_setup_defaults,
        .defaults_size = span(rage_setup_defaults, rage_setup_defaults_end),
    };
#if RAGE_SETUP_SOFTWARE_GL
    static InstShimmyFile software[2];
    software[0] = (InstShimmyFile){"opengl32.dll", rage_setup_software_gl,
                                   span(rage_setup_software_gl, rage_setup_software_gl_end)};
    software[1] = (InstShimmyFile){"libgallium_wgl.dll", rage_setup_software_driver,
                                   span(rage_setup_software_driver, rage_setup_software_driver_end)};
    payload.software = software;
    payload.software_count = sizeof software / sizeof software[0];
#endif
    ShimmyGameDescriptor desc = *inst_shimmy_game();
    inst_shimmy_setup(&desc, &payload);
    return shimmy_installer_main(&desc, argc, argv);
}
