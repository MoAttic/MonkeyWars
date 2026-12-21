/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input rig (native_input_rig.c) in a build with RAGE_DEBUG_SWITCHES off: no virtual pad, no key script. */
#ifdef NATIVE_INPUT_SDL3
#include "native_input_rig.h"

void native_input_rig_start(void) {}
void native_input_rig_stop(void) {}
void native_input_rig_tick(void) {}
int native_input_rig_keys(long poll, int has_focus, bool *held, int count, int *pressed, int cap)
{
    (void)poll; (void)has_focus; (void)held; (void)count; (void)pressed; (void)cap;
    return -1;
}
void native_input_rig_log_ports(const int *present, SDL_Gamepad *const *pads, int count)
{
    (void)present; (void)pads; (void)count;
}
void native_input_rig_log_pad_open(SDL_Gamepad *pad, const char *id, int port, int nintendo_confirm, unsigned aliased_triggers)
{
    (void)pad; (void)id; (void)port; (void)nintendo_confirm; (void)aliased_triggers;
}
void native_input_rig_log_drain(int context, int focused) { (void)context; (void)focused; }
void native_input_rig_log_pad_button(unsigned which, int button, int context) { (void)which; (void)button; (void)context; }
void native_input_rig_log_wheel(int port, int key, int held, int mode) { (void)port; (void)key; (void)held; (void)mode; }
void native_input_rig_log_keyboard(int port, int context, int focus, int scheme)
{
    (void)port; (void)context; (void)focus; (void)scheme;
}
#endif
