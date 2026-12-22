#include "PORT/PTR_OPS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#line 1
#ifndef SYSTEM_CONTACT_EFFECT_H
#define SYSTEM_CONTACT_EFFECT_H
#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
/* Contact effect table indexed by effect id: the handler and its delivery flags (0x10 delivers outside scene
 * mode 4; particle impacts also test 1, 2 and 4). The flags word was read as g_animationEventEffectDescriptors. */
typedef void (*ContactEffectHandler)(void *, void *, s32, CVector3, ContactEffectStyle);
typedef struct ContactEffectEntry {
    void *handler;
#line 10
    u32 flags;
} ContactEffectEntry;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
