/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The in game console's seams of code/sys/n64/game_entry.c, faked for the tests that include that file: they run no window
 * and no game, so the console model, the key adapter, the loader request and the shim hooks answer nothing. Include it once,
 * after game_entry.c. */
#ifndef TESTS_CONSOLE_HOST_STUBS_H
#define TESTS_CONSOLE_HOST_STUBS_H

/* A unit that links the real console model (the compat archive holds code/ui/console.c) defines
 * CONSOLE_HOST_STUBS_REAL_MODEL before this header and keeps the model's own calls. */
#ifndef CONSOLE_HOST_STUBS_REAL_MODEL
bool console_attach(Com_Context *common, void (*execute)(void *context), void *context) {
    (void)common;
    (void)execute;
    (void)context;
    return true;
}
void console_detach(void) {}
const char *mwui_console_text(int *selected_line, int *scale) {
    (void)selected_line;
    (void)scale;
    return NULL;
}
void console_set_view(int rows, int columns) {
    (void)rows;
    (void)columns;
}
#endif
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
void native_input_set_console_offer(NativeInputConsoleOffer offer) { (void)offer; }
void native_input_set_console_open(NativeInputConsoleOpen query) { (void)query; }
void n64c_boot_frame_set_console_text(N64cFrameConsoleText source) { (void)source; }
void n64c_boot_frame_set_console_view(N64cFrameConsoleView view) { (void)view; }
/* The game calls the award and cheat commands read: no profile is in use and every cheat is locked. The cheat calls are
 * weak so a unit that fakes the cheats itself (the pages' unit) keeps its own. */
int Award_Present(int profile) { (void)profile; return 0; }
int Award_Get(int profile, int bank, int index) { (void)profile; (void)bank; (void)index; return 0; }
void Award_Set(int profile, int bank, int index, int on) { (void)profile; (void)bank; (void)index; (void)on; }
int Cheat_Need(int i) { (void)i; return 0; }
int Cheat_Total(void) { return 0; }
void Cheat_UnlockAll(void) {}
__attribute__((weak)) int Cheat_IsOn(int i) { (void)i; return 0; }
__attribute__((weak)) void Cheat_Set(int i, int on) { (void)i; (void)on; }
__attribute__((weak)) int Cheat_Locked(int i) { (void)i; return 1; }
#endif
