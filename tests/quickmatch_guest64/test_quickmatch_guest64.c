/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for 64-bit host pointer preservation in:
 * 1. TeamSelect_DrawWeaponWheelSprites -> TeamSelect_DrawWeaponWheel -> TeamSelect_DrawWeaponIcons
 * 2. TeamSelect_DrawTeamWheelSprites -> Cteamselect_DrawTeamWheel
 * 3. Pickup_CanCollect -> InstHdr_GetActorType
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/ENTRYRECATE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GFX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void TeamSelect_DrawWeaponWheelSprites(void *menu, void *unusedView, void *player);
extern void TeamSelect_DrawTeamWheelSprites(void *menu, void *unused1, void *player);
extern s32 Pickup_CanCollect(void *prop, ActorPickupCanCollect *actor);

/* Minimal guest pointer table plus a contiguous display-list range for n64c_guest_postinc.
 * Any truncated 64-bit host pointer passed to guest_pointer fails immediately. */
static Gfx dl_buf[64];
enum { DL_GUEST_BASE = 0x80010000u, PTR_GUEST_BASE = 0x80020000u };

static const void *guest_table[64];
static unsigned guest_table_count;

static u32 register_guest(const void *host) {
    unsigned i;
    if (!host) return 0u;
    if ((const u8 *)host >= (const u8 *)dl_buf && (const u8 *)host < (const u8 *)(dl_buf + 64))
        return DL_GUEST_BASE + (u32)((const u8 *)host - (const u8 *)dl_buf);
    for (i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return PTR_GUEST_BASE + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return PTR_GUEST_BASE + (guest_table_count++ << 2);
}

void *guest_pointer(u32 word) {
    unsigned idx;
    if (word == 0u) return NULL;
    if (word >= DL_GUEST_BASE && word < DL_GUEST_BASE + sizeof dl_buf)
        return (u8 *)dl_buf + (word - DL_GUEST_BASE);
    assert(word >= PTR_GUEST_BASE && (word & 3u) == 0u && "truncated host pointer passed to guest_pointer");
    idx = (word - PTR_GUEST_BASE) >> 2;
    assert(idx < guest_table_count);
    return (void *)guest_table[idx];
}

u32 n64c_guest_word(const void *host) { return register_guest(host); }

N64cGuestPtr g_displayListCursor;

/* Globals referenced by CTEAMSELECT.c, PLAYER_RESETPLAYERFORROUND_DATA.c, PICKUP_CANCOLLECT.c. */
Shared_Game g_gameSettings;
f32 g_weaponWheelScalePoolPrefix[2] = { 1.0f, 1.0f };
f32 g_weaponWheelInitialSlotScale = 1.0f;
f32 g_teamWheelResetAngleStep = 0.1f;
f32 g_teamWheelInitialSlotScale = 1.0f;
N64cGuestPtr g_weaponInfoByType[22];

PickupPowerupRow g_pickupPowerupDefinitions[4];
PickupWeaponRow g_pickupWeaponDefinitions[6];
PickupHealthRow g_pickupHealthDefinitions[8];
#undef g_pickupAmmoDefinitions
struct PickupAmmoRecord g_pickupAmmoDefinitions[16];
#define g_pickupAmmoDefinitions STORAGE_VIEW(g_pickupAmmoDefinitions, Shared_PickupAmmoDefinition[16])
PickupSpecialRow g_pickupSpecialDefinitions[3];
s32 g_playerSpecialModelIds[2] = { 99, 100 };
PickupWeaponRow g_pickupSingleDefinitions[2];
PickupSpecialRow g_pickupTargetedDefinitions[16];
#undef g_transientPlayerList
N64cGuestPtr g_transientPlayerList;
MenuMatchGlobals g_frontendScreenStatus;

/* Stubs for TeamSelect_DrawWeaponWheelSprites / TeamSelect_DrawWeaponWheel / TeamSelect_DrawWeaponIcons. */
static int sprite_draws;
static s32 last_sprite_icon;
void Onscrn_SetupSpriteMode(s32 alpha) { (void)alpha; }
void Onscrn_SetSpriteEnvColor(s32 r, s32 g, s32 b, s32 a) { (void)r; (void)g; (void)b; (void)a; }
f32 Graphu64_ApproachValue(f32 cur, f32 target, f32 step) { (void)cur; (void)step; return target; }
void Graphu64_IdentityMatrix(Matrix *m) { memset(m, 0, sizeof *m); }
void RollMatrix(Matrix *m, f32 angle) { (void)m; (void)angle; }
void Graphu64_TransformPoint(Matrix *m, CVector3 *in, CVector3 *out) { (void)m; *out = *in; }
void OnScreen_GetImageDimensions(s32 icon, s32 frame, s32 *w, s32 *h) {
    (void)icon; (void)frame;
    *w = 16; *h = 16;
}
f32 Math_Cosf(f32 x) { (void)x; return 1.0f; }
s32 Playerai_PlayerHasAmmoForWeapon(void *p, s32 w) { (void)p; (void)w; return 1; }
void OnScreen_DrawSpriteResource(s32 icon, s32 frame, f32 x, f32 y, f32 sx, f32 sy, s32 mode) {
    (void)frame; (void)x; (void)y; (void)sx; (void)sy; (void)mode;
    sprite_draws++;
    last_sprite_icon = icon;
}

/* Stubs for TeamSelect_DrawTeamWheelSprites -> Cteamselect_DrawTeamWheel. */
static void *seen_team_menu;
static void *seen_team_player;
void Cteamselect_DrawTeamWheel(void *menu, s32 unused1, void *player) {
    (void)unused1;
    seen_team_menu = menu;
    seen_team_player = player;
}

/* Stubs for Pickup_CanCollect -> InstHdr_GetActorType. */
static void *seen_pickup_prop;
s32 InstHdr_GetActorType(void *prop) {
    seen_pickup_prop = prop;
    return 0x1234;
}
s32 Player_GetAmmoCapacity(ActorPickupCanCollect *actor, s16 index) { (void)actor; (void)index; return 100; }
s32 Player_GetMaxHealth(ActorPickupCanCollect *actor) { (void)actor; return 25600; }

/* Extra stubs for other functions in CTEAMSELECT.c / PICKUP_CANCOLLECT.c if referenced. */
void SoundElement_PlayFlatSound(s32 id) { (void)id; }
s32 Playerai_IsRoundEndState(void *p) { (void)p; return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
s32 Weapon_PickRandomArmedWeapon(void *p) { (void)p; return 0; }
s16 Weaponai_NextAvailableWeapon(void *p) { (void)p; return 0; }
s32 Rumble_SetEffectOwnerSlot(s32 a, s32 b) { (void)a; (void)b; return 0; }
int ContPad_NativeWeaponWheelHeld(const void *p) { (void)p; return 0; }
void Graphu64_WrapPeriodicValue(f32 *v) { (void)v; }
void *Camera_PostScreenMessage(void *a, void *b, u8 *c) { (void)a; (void)b; (void)c; return NULL; }
s32 Player_AddAmmo(void *a, s32 b, s32 c) { (void)a; (void)b; (void)c; return 1; }
s32 SoundElement_PlaySoundAtPosition(s16 a, CVector3 b, s32 c, s32 d) { (void)a; (void)b; (void)c; (void)d; return 0; }
void Gsky_StartFade(void *a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g, s32 h) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
}
void SoundElement_PlayDialogGroup(s32 a) { (void)a; }
f32 g_frameElapsedTime = 1.0f;

int main(void) {
    int i;
    CBarrel *menu;
    Player *player;
    RacerViewport *view;
    ResourceShortIdView *weaponInfo;
    void *prop;
    ActorPickupCanCollect *collector;
    s32 can;

    GUEST_SET(g_displayListCursor, dl_buf);

    /* 1. TeamSelect_DrawWeaponWheelSprites must preserve 64-bit host menu and player pointers. */
    menu = calloc(1, sizeof *menu);
    player = calloc(1, sizeof *player);
    view = calloc(1, sizeof *view);
    weaponInfo = calloc(1, sizeof *weaponInfo);
    assert(menu && player && view && weaponInfo);
    assert(((uintptr_t)menu >> 32) != 0 && "heap pointer must be above 4 GiB to catch 32-bit truncation");
    assert(((uintptr_t)player >> 32) != 0 && "heap pointer must be above 4 GiB to catch 32-bit truncation");

    view->viewportWidth = 320.0f;
    view->viewportHeight = 240.0f;
    GUEST_SET(player->camera, view);
    weaponInfo->resourceId = 777;
    GUEST_SET(g_weaponInfoByType[5], weaponInfo);

    menu->m_Mode = 1;
    menu->m_Alpha = 1.0f;
    menu->m_Selected = 0;
    for (i = 0; i < 8; ++i) {
        menu->m_WeaponList[i].m_Weapon = -1;
    }
    menu->m_WeaponList[0].m_Weapon = 5;
    menu->m_WeaponList[0].m_bEnabled = 1;

    TeamSelect_DrawWeaponWheelSprites(menu, view, player);
    assert(sprite_draws == 1 && "weapon wheel must draw the active weapon icon on 64 bit");
    assert(last_sprite_icon == 777 && "weapon wheel must read icon from g_weaponInfoByType");

    /* 2. TeamSelect_DrawTeamWheelSprites must forward intact 64-bit menu and player pointers. */
    TeamSelect_DrawTeamWheelSprites(menu, view, player);
    assert(seen_team_menu == (void *)menu && "team wheel must receive intact 64-bit menu pointer");
    assert(seen_team_player == (void *)player && "team wheel must receive intact 64-bit player pointer");

    /* 3. Pickup_CanCollect must forward intact 64-bit prop pointer to InstHdr_GetActorType. */
    prop = malloc(64);
    collector = calloc(1, sizeof *collector);
    assert(prop && collector);
    assert(((uintptr_t)prop >> 32) != 0 && "heap prop pointer must be above 4 GiB");
    collector->type = 1;
    collector->flags = 0x100000;
    collector->count = 100;
    g_pickupAmmoDefinitions[0].id = 0x1234;

    can = Pickup_CanCollect(prop, collector);
    assert(seen_pickup_prop == prop && "Pickup_CanCollect must pass intact 64-bit prop pointer to InstHdr_GetActorType");
    assert(can == 1 && "Pickup_CanCollect must accept matching ammo pickup");

    free(collector);
    free(prop);
    free(weaponInfo);
    free(view);
    free(player);
    free(menu);
    puts("quickmatch guest64 pointer preservation ok");
    return 0;
}
