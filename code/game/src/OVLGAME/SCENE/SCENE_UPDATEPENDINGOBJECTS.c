#include "PORT/GAME_AUDIO.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJB.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/LEVEL.H"
#include "TYPES.H"
#include "OVLGAME/SCENE/SCENE_UPDATEPENDINGOBJECTS.H"

/* Sets the resource transition state and sound, while its adjacent helper refreshes the controller-option bit. */


extern void Scene_LoadSceneLight(Shared_World *);
void Scene_SetSelection(void *storage, int selection, int mode) {
 Shared_World *state = storage;
 state->frozen = 1;
 state->selectionState = mode;
 state->selectionValues[1] = selection;
 if(mode==2 && selection!=999)G_SoundFlat(540);
}
void Scene_LoadSelectionLighting(Shared_World *state) {
 Scene_LoadSceneLight((Shared_World *)state);
 g_geometryFogEffectEnabled=(s32)(((u32)((ResourceSmpFlickerCreateFlickerWidget *)(((Shared_World *)state)->levelInfo))->value>>2U)&1U);
#line 20
}

/* Processes both pending object lists between update barriers. */

void Cinema_SetPlaybackFlag(void);                                  /* extern */
void Cinema_ClearPlaybackFlag(void);                                  /* extern */
void Scene_DispatchEnabledEntityTrigger(Shared_World *, LevelItem *);         /* extern */

void Scene_UpdatePendingObjects(Shared_World *pendingWorld) {
 s32 i,n;
 Cinema_ClearPlaybackFlag();
 n=pendingWorld->recordCount;
 for(i=0;i<n;i++) Scene_DispatchEnabledEntityTrigger(pendingWorld,&((LevelItem *)pendingWorld->recordArray)[i]);
 n=pendingWorld->alternateRecordCount;
 for(i=0;i<n;i++) Scene_DispatchEnabledEntityTrigger(pendingWorld,&((LevelItem *)pendingWorld->alternateRecordArray)[i]);
 Cinema_SetPlaybackFlag();
}
