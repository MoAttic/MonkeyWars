#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "ENGINE/INSTANCE/GOBJINST/PLAYER_DRAWTINTEDPLAYER_DATA.H"

/* GOBJINST_6.CPP */
/* Draws the model of an actor, then clears the fill of the menu models. */
void Gobjinst_DrawActorModelWithViewEffects(LevelActor *actor, void *context, Lookup *lookup) {
    (void)context;
    s32 one;

    if (lookup->drawModel != 0) {
        one = 1;
        Geometry_DrawModelResource(((void **)(lookup->value)), ((void *)(actor->animationMatrices)), one,
#line 70
                      &actor->lighting[g_lightingBufferIndex],
                      0, actor->renderPass);
    }
    g_menuModelFillEnabled = 0;
}

void Gobjinst_DrawActorPartsWithViewEffects(LevelActor *actor, SharedPlayer *player, void *animationContext, Lookup *params) {
    (void)animationContext;
    if (params->drawModel != 0) {
        Geometry_DrawActorModelParts(((void **)(params->value)), player, ((void *)(actor->animationMatrices)), 1, &actor->lighting[g_lightingBufferIndex], 0, actor->renderPass);
#line 87
    }
    g_menuModelFillEnabled = 0;
}
