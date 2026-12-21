#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Restarts the name entry timer of the panel index when it is in state 12 (name entry). On mode 1 it also moves the
   name cursor on one character, up to the last of 7, gives an empty character the default A, lights the slot's widget
   and plays the move sound. */

extern void *SmpOverlay_GetSlotValue(void *, s32);

enum { NAME_ENTRY_STATE = 12, NAME_CURSOR_LAST = 6, NAME_PHASE_MOVED = 2, NAME_DEFAULT_CHARACTER = 65, MOVE_SOUND = 3700 };

s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode)
{
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    const s32 slot = index & 0xFFFF;
    struct PakProfilePanelState *panel = &menu->players[slot];
    (void)unusedA;
    (void)unusedB;
    if (panel->state == NAME_ENTRY_STATE) {
        void *handle = SmpOverlay_GetSlotValue(GUEST_GET(menu->list, void *), slot);
        panel->nameTimer = 0;
        panel->namePhase = NAME_PHASE_MOVED;
        if (mode == 1) {
            const s32 cursor = panel->nameCursor + 1;
            if (cursor <= NAME_CURSOR_LAST) {
                panel->nameCursor = cursor;
            }
            if (panel->name[panel->nameCursor].available == 0) {
                panel->name[panel->nameCursor].available = NAME_DEFAULT_CHARACTER;
            }
            ((struct WidgetFlagsView *)handle)->alpha = 0xFF;
            SoundElement_PlayFlatSound(MOVE_SOUND);
        }
    }
    return 0;
}
