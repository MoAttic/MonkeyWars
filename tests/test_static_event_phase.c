/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wave 6 R1 slice (sweep.md "Wave 6 sweep"): the original Scene_UpdateStaticEventInstances (src/ENGINE/SCENE/
 * SCENE_FINDTRACKEDACTORS.c, compiled with the game's flags) advances the scene's event phase (+0x1B31C) by
 * g_frameElapsedTime (0x800D2988, ROM 0x8028D67C reads it), not by 1.0. The w6 watch of 0x8013b1a4 at boot, frame time
 * 0.5: oracle 0 -> -0.5 -> 0 -> -0.5 (bf000000), the unfixed port 0 -> -1.0 -> 0 (bf800000). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct StateSceneUpdateStaticEventInstances StateSceneUpdateStaticEventInstances;
extern void Scene_UpdateStaticEventInstances(StateSceneUpdateStaticEventInstances *);
float g_frameElapsedTime;
static int dispatched, dispatch_all;
static int instance;
static void *last_object;
void *n64c_guest_pointer(uint32_t word) { return word == 0x801d0000u ? &instance : NULL; }
void Statinst_DispatchAttachmentEvents(void *object, int32_t all)
{
    last_object = object;
    dispatched++;
    dispatch_all = all;
}
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

enum { PHASE = 0x1B31C, COUNT = 0xC4C, VALUES = 0xB4C };
static _Alignas(8) unsigned char scene[PHASE + 4];
static float phase(void)
{
    float f;
    memcpy(&f, scene + PHASE, 4);
    return f;
}

int main(void)
{
    StateSceneUpdateStaticEventInstances *s = (StateSceneUpdateStaticEventInstances *)scene;
    int32_t one = 1, object = 0x801d0000;
    memcpy(scene + COUNT, &one, 4);
    memcpy(scene + VALUES, &object, 4);
    g_frameElapsedTime = 0.5f;
    Scene_UpdateStaticEventInstances(s);
    check("boot_frame_minus_half", phase() == -0.5f && dispatch_all == 1);
#if UINTPTR_MAX > UINT32_MAX
    check("translated_instance", last_object == &instance);
#else
    check("guest_instance", (uintptr_t)last_object == (uint32_t)object);
#endif
    Scene_UpdateStaticEventInstances(s);
    check("second_frame_zero", phase() == 0.0f && dispatch_all == 0);
    Scene_UpdateStaticEventInstances(s);
    check("third_frame_minus_half", phase() == -0.5f && dispatched == 3);
    g_frameElapsedTime = 1.0f;
    memset(scene + PHASE, 0, 4);
    Scene_UpdateStaticEventInstances(s);
    check("full_frame_minus_one", phase() == -1.0f);
    return failed;
}
