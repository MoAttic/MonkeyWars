#include "COMMON/WORLD.H"
#include "COMMON/OBJB.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Sets the resource transition state and sound, while its adjacent helper refreshes the controller-option bit. */


extern void Scene_LoadSceneLight(Shared_World *);
void Scene_SetSelection(void *storage, int selection, int mode) {
 Shared_World *state = storage;
 state->frozen = 1;
 state->selectionState = mode;
 state->selectionValues[1] = selection;
 if(mode==2 && selection!=999)SoundElement_PlayFlatSound(540);
}
void Scene_LoadSelectionLighting(Shared_World *state) {
 Scene_LoadSceneLight((Shared_World *)state);
 g_geometryFogEffectEnabled=(((ResourceSmpFlickerCreateFlickerWidget *)(((Shared_World *)state)->levelInfo))->value>>2)&1;
#line 20
}

/* Processes both pending object lists between update barriers. */

void Cinema_SetPlaybackFlag(void);                                  /* extern */
void Cinema_ClearPlaybackFlag(void);                                  /* extern */
void Scene_DispatchEnabledEntityTrigger(void *, void *);                       /* extern */

void Scene_UpdatePendingObjects(Shared_World *pendingWorld) {
 s32 i,n;
 Cinema_ClearPlaybackFlag();
 n=pendingWorld->recordCount;
 for(i=0;i<n;i++) Scene_DispatchEnabledEntityTrigger(pendingWorld,((void *)(pendingWorld->recordArray+i*20)));
 n=pendingWorld->alternateRecordCount;
 for(i=0;i<n;i++) Scene_DispatchEnabledEntityTrigger(pendingWorld,((void *)(pendingWorld->alternateRecordArray+i*20)));
 Cinema_SetPlaybackFlag();
}
