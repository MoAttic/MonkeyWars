#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "WEAPONS/BARREL_GETIMPACTSLOT.H"

extern s32 InstHdr_GetActorType(void *prop);

/* The types that are hit as a body, which sends its own impact when it is a protected player. */
static bool Barrel_IsBodyType(s32 type) {
    switch (type) {
    case 9:
    case 10:
    case 100:
    case 102:
    case 1120:
    case 1121:
    case 1122:
    case 1123:
    case 1126:
        return true;
    default:
        return false;
    }
}

static s32 Barrel_GetBodyImpactSlot(void *actor) {
    if (*(u8 *)actor != 1) {
        return 4;
    }
    const SharedPlayer *player = actor;
    if (((u32)player->actor.flags & 0x300000U) == 0U) {
        return 4;
    }
    if (((u32)player->fxFlags & 0x18400U) != 0U) {
        return 9;
    }
    const CGameStatus *rules = &g_gameSettings.counters;
    const bool shielded = rules->enabled != 0 &&
                          ((const Shared_PlayerSettingsRecord *)player->record)->character == 11 &&
                          rules->m_nBastilleShield > 0;
    return shielded ? 9 : 4;
}

s32 Barrel_GetImpactSlot(void *actorObject)
{
    const s32 type = InstHdr_GetActorType(actorObject);

    if (Barrel_IsBodyType(type)) {
        return Barrel_GetBodyImpactSlot(actorObject);
    }
    if (type == 103) {
        return 9;
    }
    /* The first twenty types share a slot in pairs. */
    if (type >= 1 && type <= 20) {
        return (type - 1) / 2;
    }
    return 3;
}
