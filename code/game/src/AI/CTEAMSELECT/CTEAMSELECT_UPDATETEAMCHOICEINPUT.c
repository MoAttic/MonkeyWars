#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

s32 Cteamselect_TryConfirmTeamChoice(void *menu, void *player) {
#if __SIZEOF_POINTER__ > 4
    if (((((struct ControllerButtonFlagsView *) (GUEST_GET(((struct TeamMenuPlayerLinksView *) ((s8 *) player))->controller, s8 *)))->buttons) & 0x8000) && ((((struct Record *) (GUEST_GET(((struct TeamMenuPlayerLinksView *) ((s8 *) player))->options, s8 *)))->team) != 0xFF)) {
#else
#line 9
    if (((((struct ControllerButtonFlagsView *) ((s8 *) ((struct TeamMenuPlayerLinksView *) ((s8 *) player))->controller))->buttons) & 0x8000) && ((((struct Record *) ((s8 *) ((struct TeamMenuPlayerLinksView *) ((s8 *) player))->options))->team) != 0xFF)) {
#endif
#line 10
        (((struct Object6C *) ((s8 *) menu))->value) = -1;
        return 1;
    }
    return 0;
}
extern void Cteamselect_InitTeamChoices(void *teamMenu);
extern s32 Cteamselect_GetFourWayStickSlot(void *object);
void Cteamselect_UpdateTeamChoiceInput(char *menu, void *player) {
    s32 flags;
    s32 state;
    s32 result;
    s32 value;
    char *entry;
#if __SIZEOF_POINTER__ > 4
    flags = (GUEST_GET(((TeamWeaponRuntimePlayerView *) player)->controller, struct ControllerButtonFlagsView *))->buttons & 0x8000;
#else
#line 23
    flags = ((struct ControllerButtonFlagsView *) ((TeamWeaponRuntimePlayerView *) player)->controller)->buttons & 0x8000;
#endif
#line 24
    state = *(s32 *)menu;
    if ((state == 0) || (state == 3)) {
        if ((g_gameSettings.counters.teams != 0) &&
#if __SIZEOF_POINTER__ > 4
            ((GUEST_GET(((TeamWeaponRuntimePlayerView *) player)->options, struct Record *))->team == 0xFF)) {
#else
#line 27
            (((struct Record *) ((TeamWeaponRuntimePlayerView *) player)->options)->team == 0xFF)) {
#endif
#line 28
            Cteamselect_InitTeamChoices((void *)menu);
            *(s32 *)menu = 1;
        } else {
            return;
        }
    }
    ((TeamWeaponRuntimePlayerView *)(player))->shieldDuration = g_teamWheelPlayerShieldDuration;
    ((TeamWeaponRuntimePlayerView *)(player))->locked = 1;
    ((TeamWeaponRuntimePlayerView *)(player))->lockState = 1;
    result = Cteamselect_GetFourWayStickSlot(player);
    if (result != ((TeamMenuSelectionPairView *)(menu))->hover) {
        if (result != -1) {
            entry = (char *)menu + result * sizeof(TeamMenuSlotView);
            value = ((Entry *)(entry))->team;
            if (((Entry *)(entry))->enabled != 0) {
                if ((s16)value < 0) {
                    ((TeamMenuSelectionPairView *)(menu))->hover = -1;
                    return;
                }
                if (result != ((TeamMenuSelectionPairView *)(menu))->cursor) {
                    ((TeamMenuSelectionPairView *)(menu))->cursor = result;
                }
#if __SIZEOF_POINTER__ > 4
                (GUEST_GET(((TeamWeaponRuntimePlayerView *) player)->options, struct Record *))->team = value;
#else
#line 50
                ((struct Record *) ((TeamWeaponRuntimePlayerView *) player)->options)->team = value;
#endif
#line 51
            } else {
                return;
            }
        }
        ((TeamMenuSelectionPairView *)(menu))->hover = result;
    }
}
