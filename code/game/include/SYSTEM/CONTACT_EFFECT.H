#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef SYSTEM_CONTACT_EFFECT_H
#define SYSTEM_CONTACT_EFFECT_H
#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
/* Contact effect table indexed by effect id: the handler and its delivery flags (0x10 delivers outside scene
 * mode 4; particle impacts also test 1, 2 and 4). The flags word was read as g_animationEventEffectDescriptors. */
typedef void (*ContactEffectHandler)(void *, void *, s32, CVector3, ContactEffectStyle);
typedef struct ContactEffectEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 9
    ContactEffectHandler handler;
#endif
#line 10
    u32 flags;
} ContactEffectEntry;
extern unsigned int g_effectCallbackFlags[74];
#define g_effectCallbackFlags STORAGE_VIEW(g_effectCallbackFlags, ContactEffectEntry [])
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_CONTACT_EFFECT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_CONTACT_EFFECT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
