#include "PORT/GAME_AUDIO.H"
#include "PORT/MATCH_ROLES.H"
#include <math.h>
#include "WEAPONS/WEAPON_RACK.H"
#include "AI/CTEAMSELECT/CTEAMSELECT.H"
extern int TeamSelect_TryCloseWeaponWheel(void *, void *);
extern int Weapon_PickRandomArmedWeapon(void *);
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include <stddef.h>
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "include_asm.h"
#include "MENU/TEAMMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MATH_HELPERS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/PLAYER_RECORD_AND_FRAGTAG_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "abi.h"
#include "MENU/RESET_STORAGE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "MENU/TEAM/TEAM_VIEW_UPDATE_CALLBACK.H"
#include "MENU/TEAM/WEAPON_WHEEL_RESET_AND_ANGLE_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/HUD_VIEW.H"

extern s32 Playerai_PlayerHasAmmoForWeapon(void *, s32);

/* 80217388_4.CPP */
void TeamSelect_DrawWeaponIcons(CBarrel *menu, Item *items, s32 count, SharedPlayer *player) {
    s32 width;
    s32 height;
    f32 fade;
    s32 level;
    f32 alpha;
    s32 red;
    s32 green;
    s32 blue;
    GameplayCamera *view;
    HudCounterView area;
    Item *item;

    level = g_gameSettings.hudFade + 64;
    fade = menu->m_Alpha * (level < 256 ? (f32)level : 255.0f);
    item = items;
    while (--count != -1) {
        view = ((GameplayCamera *)(player->view));
#line 53
        area = Hud_ViewOf(view);
        alpha = item->width;
        if (item->icon != 0) {
            OnScreen_GetImageDimensions(item->icon, 0, &width, &height);
            if (menu->m_Selected == item->slot) {
                red = (s32)(cosf(menu->m_Glow) * 63.0f + 192.0f);
                blue = red;
                alpha = 1.0f;
                green = red;
            } else {
                red = Playerai_PlayerHasAmmoForWeapon(player, item->weapon);
                red = red == 0 ? 100 : 200;
                green = red;
                blue = red;
            }
            const u32 tint = ((u32)(u8)red << 24U) | ((u32)(u8)green << 16U) |
                             ((u32)(u8)blue << 8U) | (u32)(u8)(s32)(alpha * fade);
            const HudSpritePlace place = Hud_CentredSprite(&area, 320.0f, 240.0f, item->position.x, item->position.y,
                                                           (f32)width, (f32)height, item->height);
            OnScreen_DrawSpriteResource(item->icon, 0, place.x, place.y, place.scaleX, place.scaleY, 1, tint);
        }
        item++;
    }
}

/* Lays out a player's weapon menu when it is active: for each of the eight slots at 0x1C holding a
   weapon it eases the slot's scale toward its target (1.3 times larger under the cursor at 0x37C),
   turns an offset raised by the menu's opening by the slot's angle to place it, and lists it with its
   weapon's icon from g_weaponInfoByType (no icon for a weapon the player does not hold), then passes the list to
   TeamSelect_DrawWeaponIcons. */

extern f32 Graphu64_ApproachValue(f32, f32, f32, f32);

extern void Graphu64_IdentityMatrix(Matrix *);

extern void RollMatrix(Matrix *, f32);

void TeamSelect_DrawWeaponWheel(CBarrel *menu, void *unusedView, void *viewPlayer) {
    (void)unusedView;
    Matrix matrix;
    CVector3 position;
    Item items[36];
    CVector3 offset;
    s32 count;
    s32 i;
    CBarrelWeapon *slot;
    Item *item;
    f32 target;
    f32 size;
    s32 weapon;

    if (menu->m_Mode != 0) {
        offset.x = 0.0f;
        item = items;
        count = 0;
        offset.y = -0.6f - (0.4f - menu->m_Alpha * 0.4f);
        offset.z = 0.0f;
        for (i = 0; i < 8; i++) {
            slot = &menu->m_WeaponList[i];
            if (menu->m_WeaponList[i].m_Weapon != -1) {
                if (i == menu->m_Selected) {
                    target = g_weaponWheelScalePoolPrefix[1] * 1.3f;
                } else {
                    target = g_weaponWheelScalePoolPrefix[1];
                }
                size = 1.0f;
                slot->m_Scale = Graphu64_ApproachValue(slot->m_Scale, target, g_weaponWheelScalePoolPrefix[1] * 0.1f, g_frameElapsedTime);
                Graphu64_IdentityMatrix(&matrix);
                RollMatrix(&matrix, slot->m_Rot);
                Graphu64_TransformPoint(&matrix, &offset, &position);
                weapon = menu->m_WeaponList[i].m_Weapon;
                if (weapon < 0) {
                    goto no_icon;
                }
                if (Weapon_Info(viewPlayer, weapon) == NULL) {
                no_icon:
                    item->icon = 0;
                item->width = 0.0f;
                    item->slot = i;
                    item->weapon = menu->m_WeaponList[i].m_Weapon;
                    item->position = position;
                } else {
                    item->slot = i;
                    item->weapon = menu->m_WeaponList[i].m_Weapon;
                    item->position = position;
                    item->icon = Weapon_Icon(viewPlayer, Weapon_Info(viewPlayer, weapon));
                    item->width = size;
                    item->height = size;
                }
                item++;
                count++;
            } else {
                item->width = 0.0f;
                item->icon = 0;
            }
        }
        TeamSelect_DrawWeaponIcons(menu, items, count, (SharedPlayer *)viewPlayer);
#line 149
    }
}

/* Returns which of eight menu directions a player's stick points in: -1 inside a dead zone of radius
   60, a diagonal (1, 3, 5 or 7) when both axes are non-zero and their magnitudes differ by less than 46,
   otherwise 2 or 6 when the horizontal axis dominates and 0 or 4 when the vertical one does, reading
   the stick bytes at 0xC6 and 0xC7 of the controller at 0x698. */
s32 TeamSelect_GetEightWayStickSlot(SharedPlayer *player) {
    ControllerProfile *controller;
    s8 x;
    s8 y;
    controller = (ControllerProfile *)((SharedPlayer *)player)->controller;
#line 161
    x = controller->previousStickX;
    y = controller->previousStickY;
    if (x * x + y * y < 3600) {
        return -1;
    }
    if (RW_ABS(RW_ABS(x) - RW_ABS(y)) < 46 && x != 0 && y != 0) {
        if (x * y > 0) {
            if (x > 0) {
                return 1;
            }
            if (controller->previousStickX != 0) {
                return 5;
            }
            return 5;
        }
        return y > 0 ? 7 : 3;
    }
    if (RW_ABS(x) > RW_ABS(y)) {
        return x <= 0 ? 6 : 2;
    }
    if (y > 0) {
        return 0;
    }
    return 4;
}

/* 80217388_6.CPP */
/* Runs a player's weapon menu each frame: the menu button (0x8000 of the controller at 0x698) counts
   only while Playerai_IsRoundEndState allows and the player is no monkey of Frag Tag, which instead
   closes the menu (state 3), as does holding the button while the value at 0x4 is positive; from a
   closed state holding it clears the pending weapon at 0xCC0, rebuilds the menu through TeamSelect_InitWeaponChoices
   and opens it, while releasing it with a weapon pending outside category 8 rebuilds it and marks it
   open; with no category the slot under the cursor from TeamSelect_GetEightWayStickSlot, when it changes, plays sound
   0xD4D for an unowned weapon, forgets an empty slot, moves the cursor at 0x37C and requests the
   slot's weapon at 0x770 unless it is current, switching the slot to the weapon's alternate at 0xC of
   its g_weaponInfoByType record when the player holds that one and input bit 0x1000 is clear. */

/* Asks for the weapon of a slot under the cursor, and offers its alternate in that slot from then on. */
static void TeamSelect_RequestSlotWeapon(CBarrel *menu, SharedPlayer *player, s32 slot) {
    CBarrelWeapon *entry = &menu->m_WeaponList[slot];
    const s32 weapon = entry->m_Weapon;

    menu->m_Selected = slot;
    if (weapon == player->selectedWeapon) {
        return;
    }
    player->requestedWeapon = (s16)weapon;
    if (((u32)player->actor.motionState & 0x1000U) != 0U) {
        return;
    }
    const s32 alternate = Weapon_Info(player, weapon)->fields.alternate;
    if (alternate != -1 && player->slots[alternate].kind != 0) {
        entry->m_Weapon = alternate;
    }
}

static void TeamSelect_MoveWheelCursor(CBarrel *menu, SharedPlayer *player) {
    const s32 slot = TeamSelect_GetEightWayStickSlot(player);

    if (slot == menu->m_WheelIndexLastFrame) {
        return;
    }
    if (slot != -1) {
        const CBarrelWeapon *entry = &menu->m_WeaponList[slot];
        if (entry->m_bEnabled == 0) {
            G_SoundFlat(3405);
            return;
        }
        if (entry->m_Weapon < 0) {
            menu->m_WheelIndexLastFrame = -1;
            return;
        }
        TeamSelect_RequestSlotWeapon(menu, player, slot);
    }
    menu->m_WheelIndexLastFrame = slot;
}

/* The wheel button, which counts neither at the end of a round nor for a monkey, whose wheel closes. */
static s32 TeamSelect_ReadWheelButton(CBarrel *menu, SharedPlayer *player) {
    s32 held = (s32)((u32)((ControllerProfile *)player->controller)->buttons & 0x8000U);

    if (Playerai_IsRoundEndState(player) != 0) {
        held = 0;
    }
    if (G_IsMonkey(player->record)) {
        held = 0;
        menu->m_Mode = 3;
    }
    if (held && menu->m_Time > 0.0f) {
        menu->m_Mode = 3;
    }
    return held;
}

/* Opens a closed or closing wheel. Returns whether the stick steers it now. */
static bool TeamSelect_OpenWheel(CBarrel *menu, SharedPlayer *player, s32 held) {
    if (!held) {
        if (menu->m_DisplaySlot != -1 && menu->m_DisplaySlot != 8) {
            TeamSelect_InitWeaponChoices(menu, 0, player);
            menu->m_Mode = 1;
        }
        return false;
    }
    menu->m_DisplaySlot = -1;
    TeamSelect_InitWeaponChoices(menu, held, player);
    player->locked = 1;
    menu->m_Mode = 1;
    return true;
}

static void TeamSelect_UpdateWeaponWheelInput(CBarrel *menu, SharedPlayer *player) {
    const s32 held = TeamSelect_ReadWheelButton(menu, player);
    const bool closed = menu->m_Mode == 0 || menu->m_Mode == 3;

    if (closed && !TeamSelect_OpenWheel(menu, player, held)) {
        return;
    }
    if (menu->m_DisplaySlot == -1) {
        TeamSelect_MoveWheelCursor(menu, player);
    }
}


int Weaponai_NextAvailableWeapon(void *);
s32 Rumble_SetEffectOwnerSlot(void *, s32);
extern int ContPad_NativeWeaponWheelHeld(const void *);
/* Switches weapons by the pad: the random draw of the fourteenth slot, the quick switch, or the wheel. Returns false
 * when the panel does not run this frame. */
static bool TeamSelect_ReadWeaponButtons(CBarrel *state, SharedPlayer *player) {
    const ControllerProfile *pad = (const ControllerProfile *)player->controller;
    const s32 style = ((Shared_PlayerSettingsRecord *)player->record)->controllerFlag;

    if (player->slot == 14) {
        if (!player->weapon.behavior.state) {
            return false;
        }
        if (((u32)pad->pressedButtons & 0x8000U) != 0U) {
            player->requestedWeapon = (s16)Weapon_PickRandomArmedWeapon(player);
        }
        return true;
    }
    if (((u32)pad->history[0] & 0x8000U) != 0U && style) {
        player->requestedWeapon = (s16)Weaponai_NextAvailableWeapon(player);
        return true;
    }
    const bool wheelShown = state->m_DisplaySlot != -1 && state->m_DisplaySlot != 8;
    if (style != 1 || wheelShown) {
        TeamSelect_UpdateWeaponWheelInput(state, player);
    }
    return true;
}

static void TeamSelect_AnimateDraftPanel(CBarrel *state, SharedPlayer *player, bool nativeHeld);

void TeamSelect_UpdateDraftPanel(CBarrel *state, SharedPlayer *player, s32 unused2)
{
    (void)unused2;
    if ((u32)(player->slot - 17) < 2) return;
    if (player->jumpCooldown > 0.0f) return;
    if (Cinema_IsSequenceActive()) return;
    state->m_QuickSelect = ((Shared_PlayerSettingsRecord *)player->record)->controllerFlag == 1;
    const bool nativeHeld = ContPad_NativeWeaponWheelHeld(player) != 0;
    if (!nativeHeld && !TeamSelect_ReadWeaponButtons(state, player)) {
        return;
    }
    if (player->requestedWeapon != player->selectedWeapon && player->rumbleEffect) {
        Rumble_SetEffectOwnerSlot(player->rumbleEffect, 0);
        player->rumbleEffect = 0;
    }
    TeamSelect_AnimateDraftPanel(state, player, nativeHeld);
}

static void TeamSelect_AnimateDraftPanel(CBarrel *state, SharedPlayer *player, bool nativeHeld) {
    switch (state->m_Mode) {
    case 1:
        state->m_Alpha += g_frameElapsedTime * 1.25f;
        if (state->m_DisplaySlot != -1) state->m_Time = 16.0f;
        else state->m_Time = 0.0f;
        if (state->m_Alpha >= 1.0f) {
            state->m_Mode = 2; state->m_Alpha = 1.0f;
            if (state->m_DisplaySlot != -1) state->m_DisplaySlot = 8;
        }
        break;
    case 2:
        if (nativeHeld) break;
        if (!TeamSelect_TryCloseWeaponWheel(state, player)) break;
        state->m_DisplaySlot = -1; player->locked = 0; state->m_Mode = 3;
        [[fallthrough]];
    case 3:
        state->m_Alpha -= g_frameElapsedTime * 0.25f;
        if (state->m_Alpha <= 0.0f) { state->m_Alpha = 0.0f; state->m_Mode = 0; }
        break;
    default:
        break;
    }
    if (state->m_Mode) state->m_Glow += g_frameElapsedTime * (RW_PI_F6 / 6);
    else ((SharedPlayer *)player)->locked = 0;
}

extern f32 g_weaponWheelInitialSlotScale;
/* Fills the first eight weapons of the barrel: a slot shows the weapon the player put in it when m_DisplaySlot
   allows that slot (-1 every slot, 3, 7 or 4 only that slot, else that slot and the next), with its g_weaponInfoByType
   record, whether the player has ammo for it and a rotation of 45 degrees per slot, and m_Selected lands on the
   current weapon; any other slot is empty (-1). */
void TeamSelect_InitWeaponChoices(CBarrel *barrel, s32 buttonAWheel, SharedPlayer *player) {
    s32 choice;
    s32 weapon;
    s32 displaySlot;
    s32 accepted;
    barrel->m_UnderwaterWhenSetup = 0;
    barrel->m_ButtonAWheel = buttonAWheel;
    barrel->m_Selected = -1;
    choice = 0;
    do {
        weapon = Weapon_InPlace(player, choice);
        if (weapon < 0) {
            barrel->m_WeaponList[choice].m_Weapon = -1;
            barrel->m_WeaponList[choice].m_bEnabled = 0;
        } else {
            displaySlot = barrel->m_DisplaySlot;
            if (displaySlot == -1) accepted = 1;
            else if (displaySlot == 3 || displaySlot == 7) accepted = choice == displaySlot;
            else if (displaySlot == 4) accepted = choice == 4;
            else {
                accepted = 0;
                if (choice == displaySlot || choice == displaySlot + 1) accepted = 1;
            }
            if (!accepted) {
                barrel->m_WeaponList[choice].m_Weapon = -1;
                barrel->m_WeaponList[choice].m_bEnabled = 0;
            } else {
                barrel->m_WeaponList[choice].m_Weapon = weapon;
                if (player->selectedWeapon == weapon) barrel->m_Selected = choice;
                ((barrel->m_WeaponList[choice].m_pInfo) = (((void *)(Weapon_Info(player, weapon)))));
#line 379
                if (Playerai_PlayerHasAmmoForWeapon(player, weapon) != 0) barrel->m_WeaponList[choice].m_bEnabled = 1;
                else barrel->m_WeaponList[choice].m_bEnabled = 0;
                barrel->m_WeaponList[choice].m_Spin = 0.0f;
                barrel->m_WeaponList[choice].m_Scale = g_weaponWheelInitialSlotScale;
                barrel->m_WeaponList[choice].m_Rot = (f32)choice * 0.785398245f;
            }
        }
        choice++;
    } while (choice < 8);
    barrel->m_QuickSelect = 1;
}

/* 80217388_7.CPP */
/** Reset the weapon menu: closed, no cursor or hover, and its thirty-six slots fanned 30 degrees apart. */
void TeamSelect_ResetWeaponWheel(CBarrel *menu) {
    s32 i;

    menu->m_Mode = 0;
    menu->m_Time = 0;
    menu->m_Alpha = 0;
    menu->m_Rot = 0;
    menu->m_Glow = 0;
    menu->m_Selected = -1;
    menu->m_QuickSelect = 1;
    menu->m_DisplaySlot = -1;
    menu->CurrentWeaponListSize = 0;
    menu->m_UnderwaterWhenSetup = 0;
    menu->m_WheelIndexLastFrame = -1;
    for (i = 0; i < 36; i++) {
        menu->m_WeaponList[i].m_Rot = -((f32)i * g_weaponWheelResetAngleStep);
        menu->m_WeaponList[i].m_Spin = 0;
        menu->m_WeaponList[i].m_Scale = g_weaponWheelInitialSlotScale;
    }
}

void TeamSelect_DrawWeaponWheelSprites(CBarrel *menu, void *unusedView, SharedPlayer *player) {
    TeamSelect_DrawWeaponWheel(menu, unusedView, player);
#line 420
}

s32 TeamSelect_TryCloseWeaponWheel(void *resetTimerStorage, void *resetOwnerStorage) {
    f32 closeDelay;

    closeDelay = ((CBarrel *)resetTimerStorage)->m_Time;
    if (closeDelay > 0.0f) {
        ((CBarrel *)resetTimerStorage)->m_Time = closeDelay - g_frameElapsedTime;
        return 0;
    }
    if (((u32)((SharedPlayer *)resetOwnerStorage)->controller->buttons & 0x8000U) != 0U) {
#line 435
        return 0;
    }
    ((CBarrel *)resetTimerStorage)->m_Selected = -1;
    return 1;
}

f32 CTeamSelect_ComputeDirectedAngleStep(f32 currentAngle, f32 targetAngle, s32 turnDirection, f32 approachRate) {
    f32 f1;
    f32 f2;
    f32 f3;

    /* The wrap steps by one period until an angle is in range, which an infinite angle never reaches. */
    if (!isfinite(currentAngle) || !isfinite(targetAngle) || !isfinite(approachRate)) {
        return 0.0f;
    }
    Graphu64_WrapPeriodicValue(&currentAngle);
    Graphu64_WrapPeriodicValue(&targetAngle);
    if (turnDirection > 0) {
        if (targetAngle < currentAngle) {
            targetAngle += g_weaponWheelPositiveAnglePeriod;
        }
    } else if (targetAngle > currentAngle) {
        targetAngle -= g_weaponWheelNegativeAnglePeriod;
    }
    f3 = targetAngle - currentAngle;
    f1 = f3 * approachRate * g_frameElapsedTime;
    f2 = f1;
    if (f1 < 0.0f) {
        f2 = -f1;
    }
    if (f3 < 0.0f) {
        if (-f3 < f2) {
            goto clamp;
        }
    } else if (f3 < f2) {
clamp:
        f1 = f3;
    }
    return f1;
}

/* 800C7338.CPP */

/* ROM-grounded data: src/k_CteamselectEmptyPoolBlock.c */

/* 800C733C.CPP */
/* ROM-grounded data: src/g_weaponWheelResetAngleStepBits_Cteamselect.c */
const float g_weaponWheelResetAngleStepBits[1] = {
    0.17453295f,
};

/* 800C7340.CPP */
/* ROM-grounded data: src/g_weaponWheelAnglePeriodBits_Cteamselect.c */
const float g_weaponWheelAnglePeriodBits[2] = {
    6.283186f, 6.283186f,
};

#if defined(__has_include)
#endif
/* end of guest layout checks */
