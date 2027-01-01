/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The passes Camera_DrawActiveViews calls, as recorders. They stand before the engine on the link line and include no
 * header of the game, so each one takes whatever it is handed. */
#include <stdbool.h>

int camera_draw_worlds;
int camera_draw_clears;
int camera_draw_lights;
int camera_draw_panels;
int camera_draw_overlays;

void Scene_DrawVisibleInstances(void) { camera_draw_worlds++; }
void ClearDepthRect(void) { camera_draw_clears++; }
void Defs_SetupPointLights(void) { camera_draw_lights++; }
void Hud_PanelBegin(void) { camera_draw_panels++; }
void PlayerOverlay_Show(void) { camera_draw_overlays++; }

void Hud_PanelEnd(void) {}
void Hud_Fill(void) {}
void Hud_Flush(void) {}
void Hud_TargetSize(unsigned *width, unsigned *height) {
    *width = 3840u;
    *height = 2160u;
}
float Hud_TargetX(float x) { return x; }
float Hud_TargetY(float y) { return y; }
bool R_ViewportCover(void) { return true; }
int R_ViewSet(void) { return 0; }
int R_ViewStepSet(void) { return 0; }
bool R_InterpGlobalStep(void) { return false; }
void IN_LookViewStep(void) {}
void S_ListenerSet(void) {}
void S_ListenerBody(void) {}
int Port_LocalControllerPort(void) { return -1; }
void Geometry_InvalidateMaterialKeys(void) {}
void Geometry_SetViewEffect(void) {}
void Textload_SetTextureEffect(void) {}
void TextLoad_ResetTextureCache(void) {}
bool G_FrontendActive(void) { return false; }
int Cinema_IsSequenceInWindow(void) { return 0; }
int Cinema_IsSequenceActive(void) { return 0; }
void Cinema_DrawSequenceOverlay(void) {}
void Playerai_UpdateViewModelBounds(void) {}
void Playerai_DrawPlayersForView(void) {}
void Playerai_DrawPlayerModelsForView(void) {}
void Playerai_DrawViewPlayer(void) {}
void Playerai_DrawViewMatchCountdown(void) {}
void Playerai_UpdateViewPlayerProjection(void) {}
int IsModeThirteen(void) { return 0; }
void Scene_DrawOpaqueActors(void) {}
void Scene_DrawTransparentObjects(void) {}
void Scene_DrawWorldParticlesPass(void) {}
void Fx_DrawBoundedParticleQuads(void) {}
void Fx_DrawLinkedGeometry(void) {}
void PackArms_DrawLines(void) {}
void DrawVisibleEffects(void) {}
void ContactShadow_Flush(void) {}
void Sky_DrawDepthSortedSceneEffects(void) {}
void Gsky_DrawObjectFlares(void) {}
int R_HudDepthClear(void) { return 0; }
void R_LightsCommitFrame(void) {}
