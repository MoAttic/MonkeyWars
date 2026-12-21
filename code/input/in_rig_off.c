/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The input rig (in_rig.c) in a build with RAGE_DEBUG_SWITCHES off: no virtual pad, no key script. */
#ifdef NATIVE_INPUT_SDL3
#include "in_rig.h"

void IN_RigStart(void) {}
void IN_RigStop(void) {}
void IN_RigTick(void) {}
int IN_RigKeys(long poll, int has_focus, bool *held, int count, int *pressed, int cap)
{
    (void)poll; (void)has_focus; (void)held; (void)count; (void)pressed; (void)cap;
    return -1;
}
void IN_RigLogPorts(const int *present, SDL_Gamepad *const *pads, int count)
{
    (void)present; (void)pads; (void)count;
}
void IN_RigLogPadOpen(SDL_Gamepad *pad, const char *id, int port, int nintendo_confirm, unsigned aliased_triggers)
{
    (void)pad; (void)id; (void)port; (void)nintendo_confirm; (void)aliased_triggers;
}
void IN_RigLogDrain(int context, int focused) { (void)context; (void)focused; }
void IN_RigLogPadButton(unsigned which, int button, int context) { (void)which; (void)button; (void)context; }
void IN_RigLogWheel(int port, int key, int held, int mode) { (void)port; (void)key; (void)held; (void)mode; }
void IN_RigLogKeyboard(int port, int context, int focus, int scheme)
{
    (void)port; (void)context; (void)focus; (void)scheme;
}
#endif
