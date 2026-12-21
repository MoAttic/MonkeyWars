#include "include_asm.h"
#include <stddef.h>
#include "COMMON/OBJB.H"
#include "OVLGAME/OVLGAME_INITIALIZEDYNAMICLIGHTPOOL.H"
#include "COMMON/S1.H"
#include "TYPES.H"

/* Initializes a list and its eight records with default state. */



void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *lightPool) {
    f32 initialFade;
    s32 i;
    CDLight *light;

    List_InitializeIntrusive(&lightPool->m_ActiveList, (s32)offsetof(CDLight, m_pPrev), (s32)offsetof(CDLight, m_pNext));
    List_InitializeIntrusive(&lightPool->m_FreeList, (s32)offsetof(CDLight, m_pPrev), (s32)offsetof(CDLight, m_pNext));
    i = 0;
    initialFade = 1.0f;
    do {
        light = &lightPool->m_DLights[i];
        List_AppendIntrusive(&lightPool->m_FreeList, light);
        i += 1;
        ((light->m_pROMLight) = (void *)(0));
#line 30
        light->m_ColorFade = initialFade;
        light->m_bEnabled = 0;
    } while (i < 8);
}

#if defined(VERSION_US)
unsigned int k_DynlightEncodedWords[1] = {
    0x4E657874,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_DynlightOneWords[1] = {
    0x3F800000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_DynlightEncodedWordsBlock2[1] = {
    0x00031C00,
};
#endif

#if defined(VERSION_DE)
unsigned int k_DynlightEncodedWordsBlock1[1] = {
    0x00268D74,
};
#endif
