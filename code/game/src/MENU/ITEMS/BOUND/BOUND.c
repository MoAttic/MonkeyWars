#include "MENU/OBJECT1C8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/BOUND.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "include_asm.h"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"

f32 Bound_ReadBoundValue(MenuBindingItemView *item) {
#if __SIZEOF_POINTER__ > 4
 Binding *v = GUEST_GET(item->binding, Binding *);
#else
#line 11
 Binding *v = item->binding;
#endif
#line 12
#if __SIZEOF_POINTER__ > 4
 void *p = GUEST_GET_CB(v->storage, void * (*)(void))();
#else
#line 12
 void *p = v->storage();
#endif
#line 13
 switch(v->type) {
 default: return 0.0f;
 case 0: return *(f32 *)p;
 case 3: return *(s8 *)p;
 case 4: return *(s16 *)p;
 case 1: case 2: case 5: return *(s32 *)p;
 case 6: return *(u8 *)p;
 case 7: return *(u16 *)p;
 case 8: return *(u32 *)p;
 }
}

/* Writes a numeric menu value through its bound storage callback using the selected scalar type. */

void Bound_WriteBoundValue(MenuBindingItemView *item,float value) {
 float *storage;
 struct Binding *binding;
 unsigned int *word;
#if __SIZEOF_POINTER__ > 4
 binding=GUEST_GET(item->binding, struct Binding *);
#else
#line 31
 binding=item->binding;
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
 storage=GUEST_GET_CB(binding->storage, void * (*)(void))();
#else
#line 32
 storage=binding->storage();
#endif
#line 33

 switch(binding->type) {
 case 0:*(float *)storage=value;return;
 case 3:*(signed char *)storage=(int)value;return;
 case 4:*(short *)storage=(int)value;return;
 case 1:case 2:case 5:*(int *)storage=(int)value;return;
 case 6:*(unsigned char *)storage=(unsigned int)value;return;
 case 7:*(unsigned short *)storage=(unsigned int)value;return;
 case 8:word=(unsigned int *)storage;*word=(unsigned int)value;return;
 }
}

/* Calls Gobjinst_DrawMaskedModelWithLighting with its three arguments and the table g_defaultParticleLighting as the fourth. */
extern void Gobjinst_DrawMaskedModelWithLighting(void *, void *, void *, void *);

void Bound_DrawActorWithMenuLighting(void *first, void *second, void *third) {
    Gobjinst_DrawMaskedModelWithLighting(first, second, third, &g_defaultParticleLighting);
}

extern void Gobjinst_DrawActorModelWithViewEffects(ObjectItemsDrawActorWithRedMenuEffect *, void *, void *);
void Bound_DrawActorWithRedMenuEffect(ObjectItemsDrawActorWithRedMenuEffect *object, void *context, void *lookup) {
 g_menuModelFillEnabled=3;
 object->view[g_lightingBufferIndex]=g_defaultParticleLighting;
 g_menuModelFillColor[0]=(255.0f);
 g_menuModelFillColor[1]=0;
 g_menuModelFillColor[2]=0;
 g_menuModelFillColor[4]=0;
 g_menuModelFillColor[3]=(float)(g_menuTintAlpha/2);
 Gobjinst_DrawActorModelWithViewEffects(object,context,lookup);
 g_menuModelFillEnabled=0;
}

#if defined(VERSION_US)
char k_BoundEncodedWords[4] =
    "quR";
#endif

#if defined(VERSION_EU_X)
unsigned int k_BoundEncodedWordsBlock2[1] = {
    0x0041D280,
};
#endif

#if defined(VERSION_EU)
unsigned int k_BoundEncodedWordsBlock3[1] = {
    0x4BBE0F47,
};
#endif

#if defined(VERSION_DE)
unsigned int k_BoundEncodedWordsBlock1[1] = {
    0x00443518,
};
#endif
