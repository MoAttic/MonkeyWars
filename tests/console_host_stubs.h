/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The in game console's seams of code/sys/n64/game_entry.c, faked for the tests that include that file: they run no window
 * and no game, so the console model, the key adapter, the loader request and the shim hooks answer nothing. Include it once,
 * after game_entry.c. */
#ifndef TESTS_CONSOLE_HOST_STUBS_H
#define TESTS_CONSOLE_HOST_STUBS_H

bool n64c_console_attach(Com_Context *common, void (*execute)(void *context), void *context) {
    (void)common;
    (void)execute;
    (void)context;
    return true;
}
void n64c_console_detach(void) {}
const char *n64c_console_text(int *selected_line, int *scale) {
    (void)selected_line;
    (void)scale;
    return NULL;
}
void n64c_console_set_view(int rows, int columns) {
    (void)rows;
    (void)columns;
}
int ConsoleInput_Offer(const SDL_Event *event) {
    (void)event;
    return 0;
}
bool NativeConsole_RequestMatch(const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)spec;
    (void)err;
    (void)err_size;
    return false;
}
void n64c_input_set_console_offer(N64cInputConsoleOffer offer) { (void)offer; }
void n64c_input_set_console_open(N64cInputConsoleOpen query) { (void)query; }
void n64c_boot_frame_set_console_text(N64cFrameConsoleText source) { (void)source; }
void n64c_boot_frame_set_console_view(N64cFrameConsoleView view) { (void)view; }
#endif
