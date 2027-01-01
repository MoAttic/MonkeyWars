#include "PORT/PTR_OPS.H"
#line 1
#ifndef GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#define GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#include "TYPES.H"
#include "COMMON/MTX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/SHAREDPLAYER.H"
void Playerai_ApplyPeriodicHazardDamage(void *player, void *unused);
void Playerai_BuildEyeMarkerTransform(SharedPlayer *player);
s32 Playerai_CountActivePlayers(char *object);
void Playerai_DrawHudSprite1FC(char *player, char *view);
void Playerai_DrawHudSprite201(char *player, char *view);
void Playerai_UpdateModelBlend(void *actorView, void *bodyActor, f32 frameStep);
#endif
