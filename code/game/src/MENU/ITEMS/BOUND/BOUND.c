#include "MENU/OBJECT1C8.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/BOUND.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "include_asm.h"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"

/* Calls Gobjinst_DrawMaskedModelWithLighting with its three arguments and the table g_defaultParticleLighting as the fourth. */
extern void Gobjinst_DrawMaskedModelWithLighting(void *, void *, void *, void *);

void Bound_DrawActorWithMenuLighting(struct LevelActor *first, struct Dest *second, struct ActorRenderSettings *third) {
    Gobjinst_DrawMaskedModelWithLighting(first, second, third, &g_defaultParticleLighting);
}

extern void Gobjinst_DrawActorModelWithViewEffects(LevelActor *, void *, void *);
void Bound_DrawActorWithRedMenuEffect(LevelActor *object, struct Dest *context, struct ActorRenderSettings *lookup) {
 g_menuModelFillEnabled=3;
 object->lighting[g_lightingBufferIndex]=g_defaultParticleLighting;
 g_menuModelFillColor[0]=(255.0f);
 g_menuModelFillColor[1]=0;
 g_menuModelFillColor[2]=0;
 g_menuModelFillColor[4]=0;
 const s32 alpha=g_menuTintAlpha/2;
 g_menuModelFillColor[3]=(float)alpha;
 Gobjinst_DrawActorModelWithViewEffects(object,context,lookup);
 g_menuModelFillEnabled=0;
}




