/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MonkeyWars Setup: Shimmy's installer (wizard, shortcuts, uninstaller) with the port's install callback
 * (inst_shimmy.c) and the game, its default settings and, on Linux, the dedicated server embedded by cmake/game.cmake. */
#include "packaging/native/inst_setup_cli.h"
#include "packaging/native/inst_shimmy.h"
#include <stddef.h>
#include <stdint.h>

extern const unsigned char rage_setup_game[], rage_setup_game_end[];
extern const unsigned char rage_setup_defaults[], rage_setup_defaults_end[];
#ifdef __linux__
extern const unsigned char rage_setup_server[], rage_setup_server_end[];
#endif
static size_t span(const unsigned char *begin, const unsigned char *end) {
    return (size_t)((uintptr_t)end - (uintptr_t)begin);
}

int main(int argc, char **argv) {
    static InstShimmyPayload payload;
    payload = (InstShimmyPayload){
        .game = rage_setup_game,
        .game_size = span(rage_setup_game, rage_setup_game_end),
        .defaults = rage_setup_defaults,
        .defaults_size = span(rage_setup_defaults, rage_setup_defaults_end),
#ifdef __linux__
        .server = rage_setup_server,
        .server_size = span(rage_setup_server, rage_setup_server_end),
#endif
    };
    ShimmyGameDescriptor desc = *inst_shimmy_game();
    inst_shimmy_setup(&desc, &payload);
    return inst_setup_main(&desc, argc, argv);
}
