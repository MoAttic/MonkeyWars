#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_PLAYERAI_H
#define RENDER_PLAYERAI_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/VECTOR3.H"
void Playerai_AdvanceRouteCursor(Cursor *cursor);
void Playerai_DrawAnimatedSprite(Shared_Effect *object, void *camera);
void *Playerai_GetRouteCursorNextPoint(Cursor *cursor);
void Playerai_InitializeCompactAnimationState(ActorDefinitionHeader *record);
void Playerai_InitializeRouteCursor(RouteCursorState *cursorState, s32 initialState, CVector3 *position);
#endif
