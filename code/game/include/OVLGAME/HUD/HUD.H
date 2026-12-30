#ifndef OVLGAME_HUD_HUD_H
#define OVLGAME_HUD_HUD_H
#include "COMMON/OBJRECAT18V6.H"

typedef struct HudTables {
    Hud panel;
    s32 words[4];                              /* follows the two panel bars */
} HudTables;

void Hud_InitializeWorldActorPools(RibbonWorld *world);
void Hud_ResetHudCharTables(HudTables *hud);
void Hud_StartPanelMovers(void *storage);
#endif
