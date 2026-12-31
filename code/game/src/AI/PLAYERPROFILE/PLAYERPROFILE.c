#include <stdio.h>
#include <string.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include <stddef.h>
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "WORLD/PLAYERAI_RESPAWNFRAGTAGPLAYER.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "WORLD/PLAYERPROFILE.H"
#include "include_asm.h"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "WEAPONS/PLAYER_BUILDWEAPONHANDTRANSFORM.H"
#include "PORT/AWARDS.H"
#include "PORT/CAPTURE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "COMMON/PLAYER_CALLS.H"

void Player_SetProfileValue14(void *profileStorage, unsigned char value);
void Player_SetProfileValue15(void *object, unsigned char value);
void Player_SetProfileValue16(void *object, unsigned char value);
void Player_SetProfileProgress(void *profileStorage, int progress);
void Player_SetProfileSlotValue(Profile *obj, int index, char value);
void Player_SetAchievementFlag7(Profile *record, s32 achievementIndex);
void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex);






void Player_InitializeProfile(void *profileStorage) {
    u8 *object = (u8 *)profileStorage;
    Profile *profile = profileStorage;
    s32 i;

    memset(object, 0, 8);
    object[14] = 0;
    Player_SetProfileValue14(object, 0);
    Player_SetProfileValue15(object, 0);
    Player_SetProfileValue16(object, 0);
    Player_SetProfileProgress(object, 0);
    Player_SetProfileSlotValue(profile, 0, 2);
    Player_SetProfileSlotValue(profile, 1, 2);
    Player_SetProfileSlotValue(profile, 2, 2);
    Player_SetProfileSlotValue(profile, 3, 2);
    Player_SetProfileSlotValue(profile, 4, 2);
    Player_SetProfileSlotValue(profile, 5, 2);
    Player_SetProfileSlotValue(profile, 6, 2);
    Player_SetProfileSlotValue(profile, 7, 2);
    Player_SetProfileSlotValue(profile, 8, 2);
    Player_SetProfileSlotValue(profile, 9, 2);
    Player_SetProfileSlotValue(profile, 10, 2);
    Player_SetProfileSlotValue(profile, 17, 2);
    Player_SetProfileSlotValue(profile, 18, 2);
    object[23] = 0;
    object[15] = 0;
    profile->deaths = 0;
    profile->wins = 0;
    profile->kills = 0;
    object[37] = 0;
    profile->time = 0;
    object[12] = 0;
    profile->player = -1;
    memset(((Profile *)(void *)object)->plays, 0, 36);
    memset(&((Profile *)(void *)object)->groupFlags, 0, 1);
    memset(&((Profile *)(void *)object)->achievementFlags[7], 0, 3);
    memset(((Profile *)(void *)object)->slotLevels, 0, 100);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 0);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 5);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 7);
#line 73
    memset(&((Profile *)(void *)object)->kindFlags[3], 0, 20);
    memset(((Profile *)(void *)object)->kindFlags, 0, 3);
    memset(((Profile *)(void *)object)->achievementFlags, 0, 7);
    profile->statisticsTail = 0;
    memset(profile->unlockFlags, 0, 2);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 0);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 2);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 3);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 4);
#line 82
    memset(&profile->unlockFlags[2], 0, 2);
    memset(((Profile *)(void *)object)->levelFlags[0], 0, 5);
    memset(((Profile *)(void *)object)->levelFlags[2], 0, 5);
    memset(((Profile *)(void *)object)->levelFlags[3], 0, 5);
    memset(((Profile *)(void *)object)->levelFlags[1], 0, 5);
    i = 35;
    do {
        profile->times[i] = 0;
        i--;
    } while (i >= 0);
    memset(&((Profile *)(void *)object)->trackFlags, 0, 1);
    object[394] = 1;
    object[395] = 134;
    object[393] = 0;
    object[396] = 132;
    object[397] = 0;
}


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotResetWord ((u8 *)(ProfileStorage() + 0x8))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotResetFlags ((s8 *)(ProfileStorage() + 0xc))

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotEnabledFlags ((s8 *)(ProfileStorage() + 0xe))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7B ((s8 *)(ProfileStorage() + 0x189))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7D ((s8 *)(ProfileStorage() + 0x18a))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte79 ((s8 *)(ProfileStorage() + 0x18b))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte7A ((s8 *)(ProfileStorage() + 0x18c))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotSettingsByte82 ((s8 *)(ProfileStorage() + 0x18d))

#include "COMMON/SHARED_GAMESLOT.H"

void Player_InitializeProfile(void *profileStorage);

void Player_InitializeProfileSlot(s32 profileSlot) {
    s32 offset;
    u8 *entry;
    const Shared_PlayerSettingsRecord *config;

    offset = profileSlot * (s32)sizeof(Profile);
    entry = (u8 *)g_localPlayerProfiles + offset;
    Player_InitializeProfile(entry);
    *(s32 *)(void *)(g_profileSlotResetWord + offset) = 0;
    g_profileSlotIndices[offset] = (s8)profileSlot;
    g_profileSlotResetFlags[offset] = 0;
    g_profileSlotEnabledFlags[offset] = 1;
    {
        char profileName[9];
        if (snprintf(profileName, sizeof profileName, "PLAYER%d", profileSlot + 1) < 0) {
            profileName[0] = '\0';
        }
        memcpy(entry, profileName, 8);
    }
    config = &g_gameSettings.playerSettings[profileSlot];
    g_profileSlotSettingsByte7B[offset] = config->profileMode;
    g_profileSlotSettingsByte7D[offset] = (s8)config->pitchMode;
    g_profileSlotSettingsByte79[offset] = (s8)config->yawSensitivity;
    g_profileSlotSettingsByte7A[offset] = (s8)config->sensitivity;
    g_profileSlotSettingsByte82[offset] = (s8)config->controllerFlag;
    Capture_SeedProfile(profileSlot, entry);
}

/**
 * Gives every local profile what a new player holds, with no player seated. The game boot calls it once.
 */
void Player_InitializeProfiles(void) {
    for (s32 i = 0; i < (s32)(sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0]); i++) {
        Player_InitializeProfile(&g_localPlayerProfiles[i]);
    }
}

void Player_SetProfileValue14(void *profileStorage, unsigned char value) {
    ((Profile *)profileStorage)->bonus2 = value;
}

/* A bonus is one byte. An award past its end holds it full, where a wrapped byte would take the bonus away. */
static u8 Player_RaiseBonus(u8 bonus, int amount) {
    const int raised = bonus + amount;
    return (u8)(raised > UINT8_MAX ? UINT8_MAX : raised);
}

/** Advance the second bonus byte by ten. */
void Player_AddTenToProfileValue14(void *object) {
    ((Profile *)object)->bonus2 = Player_RaiseBonus(((Profile *)object)->bonus2, 10);
}

/** Read the second bonus byte. */
unsigned char Player_GetProfileValue14(Profile *profileStorage) {
    return profileStorage->bonus2;
}

/** Store a byte in the first bonus field. */
void Player_SetProfileValue15(void *object, unsigned char value) {
    ((Profile *)object)->bonus0 = value;
}

int Player_AddFiftyToProfileValue15(void *player) {
    ((Profile *)player)->bonus0 = Player_RaiseBonus(((Profile *)player)->bonus0, 50);
    return ((Profile *)player)->bonus0;
}

unsigned char Player_GetProfileValue15(Profile *profileStorage) {
    return profileStorage->bonus0;
}

/** Store the supplied byte in the third bonus field. */
void Player_SetProfileValue16(void *object, unsigned char value) {
    ((Profile *)object)->bonus1 = value;
}

int Player_AddFiftyToProfileValue16(void *player) {
    ((Profile *)player)->bonus1 = Player_RaiseBonus(((Profile *)player)->bonus1, 50);
    return ((Profile *)player)->bonus1;
}

/** Read the third bonus byte. */
unsigned char Player_GetProfileValue16(Profile *object) {
    return object->bonus1;
}

void Player_SetProfileProgress(void *profileStorage, int progress) {
    ((Profile *)profileStorage)->progress = progress;
}

/** Advance the progress word by 0x500. */
void Player_AdvanceProfileProgress(void *object) {
    ((Profile *)object)->progress += 1280;
}

/** Return the progress word. */
unsigned int Player_GetProfileProgress(Profile *object) {
    return (unsigned int)object->progress;
}

/* Stores a byte into the object's slot table at 0x18: indices 0 to 10 directly, 17 and 18 into
   slots 11 and 12, and other indices are ignored. */


void Player_SetProfileSlotValue(Profile *obj, int index, char value) {
    if (index == 17) {
        goto is17;
    }
    if (index < 18) {
        goto below18;
    }
    if (index == 18) {
        goto is18;
    }
    return;
below18:
    if (index >= 11) {
        return;
    }
    if (index < 0) {
        return;
    }
    goto store;
is18:
    index = 12;
    goto store;
is17:
    index = 11;
store:
    obj->levelProgress[index] = (u8)value;
}

/* Increments the object's byte counter for a slot in the table at 0x18: indices 0 to 10 directly,
   17 and 18 as slots 11 and 12, and other indices are ignored. */


void Player_IncrementLevelProgress(Profile *obj, int index) {
    if (index == 17) {
        goto is17;
    }
    if (index < 18) {
        goto below18;
    }
    if (index == 18) {
        goto is18;
    }
    return;
below18:
    if (index >= 11) {
        return;
    }
    if (index < 0) {
        return;
    }
    goto store;
is18:
    index = 12;
    goto store;
is17:
    index = 11;
store:
    obj->levelProgress[index]++;
}

#include "COMMON/SHAREDPLAYER.H"

s32 Player_GetLevelProgress(Profile *obj, s32 index) {
    if (index == 17) {
        goto slot17;
    }
    if (index < 18) {
        goto lower;
    }
    if (index == 18) {
        goto slot18;
    }
    goto invalid;
lower:
    if (index >= 11) { goto invalid; }
    if (index < 0) { goto invalid; }
    goto load;
slot17:
    index = 11;
    goto load;
slot18:
    index = 12;
    goto load;
invalid:
    return 2;
load:
    return obj->levelProgress[index];
}

extern void Graphu64_ScaleVector(void *, void *, f32);

extern void Graphu64_BuildScaleMatrix(void *, f32, f32, f32);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern void Player_BuildPlayerViewTransform(char *, Matrix *);

extern void Player_BuildPlayerOrientation(char *object, CQuatern *output);

extern void MatrixFromQuaternion(f32 *, f32 *);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void SwapMatrixUpForward(void *);

extern void Graphu64_MultiplyAffineMatrices(void *, void *, void *);

extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *, s32, s32);
void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex) {
    Defs_SetBitValue(player->unlockFlags, achievementIndex, 1);
}

s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex)
{
  if (unlockIndex == 16 || unlockIndex == 17)
  {
    return 1;
  }
  return Defs_TestBit(((Profile *)(void *)profileBytes)->unlockFlags, unlockIndex);
}

void Player_SetAchievementFlagByIndex(Profile *player, s32 achievementIndex) {
    u8 *achievementBits;
    s32 mappedAchievementIndex = achievementIndex;

    switch (mappedAchievementIndex) {
    case 16:
        achievementBits = (u8 *)player + offsetof(Profile, achievementFlags) + 46;
        mappedAchievementIndex = 0;
        break;
    case 17:
        achievementBits = (u8 *)player + offsetof(Profile, achievementFlags) + 46;
        mappedAchievementIndex = 1;
        break;
    default:
        achievementBits = (u8 *)player + offsetof(Profile, achievementFlags) + 49;
        break;
    }
    Defs_SetBitValue(achievementBits, mappedAchievementIndex, 1);
}

s32 Player_GetProfileAchievementFlag(Profile *profile, s32 achievementIndex) {
    u8 *achievementBits;
    s32 index = achievementIndex;

    switch (index) {
    case 16:
        achievementBits = (u8 *)profile + offsetof(Profile, achievementFlags) + 46;
        index = 0;
        break;
    case 17:
        achievementBits = (u8 *)profile + offsetof(Profile, achievementFlags) + 46;
        index = 1;
        break;
    default:
        achievementBits = (u8 *)profile + offsetof(Profile, achievementFlags) + 49;
        break;
    }
    return Defs_TestBit(achievementBits, index);
}

void Player_SetAchievementFlag7(Profile *record, s32 achievementIndex) {
    Defs_SetBitValue(&record->achievementFlags[7], achievementIndex, 1);
}

/** Tests bit index of the profile achievement flags at +7 (the character unlocks). */
s32 Player_TestAchievementFlag7(Profile *record, s32 index) {
    return Defs_TestBit(&record->achievementFlags[7], index);
}

void Player_BuildWeaponHandTransform(struct LevelActor *levelActor, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    char *weaponActor = (char *)levelActor;
    CVector3 position;
    Matrix worldMatrix;
    CVector3 scaledOffset;
    CVector3 handOffset;
    Matrix offsetMatrix;
    Matrix viewMatrix;
    CQuatern viewOrientation;
    char *object;
    char *orientation;

    object = ((char *)(((LevelActor *)(void *)weaponActor)->behavior.animation));
#line 394
    handOffset = Weapon_Info(((SharedPlayer *)(void *)object), ((SharedPlayer *)(void *)object)->selectedWeapon)->bounds.handOffset;
    if (g_weaponHandMirrorX != 0) {
        handOffset.x = -handOffset.x;
    }
    if (g_weaponHandMirrorY != 0) {
        handOffset.y = -handOffset.y;
    }
    if (g_weaponHandMirrorZ != 0) {
        handOffset.z = -handOffset.z;
    }
    Graphu64_ScaleVector(&scaledOffset, &((LevelActor *)(void *)weaponActor)->scale, 0.1f);
    Graphu64_BuildScaleMatrix(&offsetMatrix, scaledOffset.x, scaledOffset.y, scaledOffset.z);
    Graphu64_ScaleVector(&handOffset, &handOffset, -10.24f);
    if (((SharedPlayer *)(void *)object)->view != 0) {
        Graphu64_GetMatrixTranslation(&(((GameplayCamera *)(((SharedPlayer *)(void *)object)->view)))->viewOrient, &position);
#line 409
        MatrixFromQuaternion((f32 *)(CQuatern *)(&(((GameplayCamera *)(((SharedPlayer *)(void *)object)->view)))->orientation),
                      (f32 *)&worldMatrix);
#line 411
    } else {
        Player_BuildPlayerViewTransform(object, &viewMatrix);
        Player_BuildPlayerOrientation(object, &viewOrientation);
        Graphu64_GetMatrixTranslation((char *)&viewMatrix, &position);
        MatrixFromQuaternion(&viewOrientation.x, (f32 *)&worldMatrix);
    }
    orientation = (char *)&((LevelActor *)(void *)weaponActor)->transform;
    TranslateMatrix(&offsetMatrix, handOffset.x, handOffset.y, handOffset.z);
    SwapMatrixUpForward(&offsetMatrix);
    Graphu64_MultiplyAffineMatrices((Matrix *)(void *)orientation, &offsetMatrix, &worldMatrix);
    TranslateMatrix((Matrix *)(void *)orientation, position.x, position.y, position.z);
}

/* The award console's view of a profile (PORT/AWARDS.H). Badges and medals share the achievement bits: the first 36 are
 * the character badges and the 14 after them the match medals. Icons are the character kind bits and unlocks the
 * unlock bits. */
#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()

enum { AWARD_PROFILE_STRIDE = 400, AWARD_BADGES = 36, AWARD_MEDALS = 14, AWARD_ICONS = 36, AWARD_UNLOCKS = 32 };

int Award_Present(int profile) {
    return profile >= 0 && profile < AWARD_PROFILES && g_profileSlotIndices[(ptrdiff_t)profile * AWARD_PROFILE_STRIDE] >= 0;
}

static u8 *Award_Bits(int profile, int bank, int index, int *bit) {
    Profile *record;

    if (index < 0 || !Award_Present(profile)) {
        return 0;
    }
    record = (Profile *)(void *)((u8 *)g_localPlayerProfiles + (ptrdiff_t)profile * AWARD_PROFILE_STRIDE);
    *bit = index;
    switch (bank) {
    case AWARD_BADGE:
        return index < AWARD_BADGES ? record->achievementFlags : 0;
    case AWARD_MEDAL:
        *bit = AWARD_BADGES + index;
        return index < AWARD_MEDALS ? record->achievementFlags : 0;
    case AWARD_ICON:
        return index < AWARD_ICONS ? record->kindFlags : 0;
    case AWARD_UNLOCK:
        return index < AWARD_UNLOCKS ? record->unlockFlags : 0;
    default:
        return 0;
    }
}

int Award_Get(int profile, int bank, int index) {
    int bit = 0;
    u8 *bits = Award_Bits(profile, bank, index, &bit);

    return bits && Defs_TestBit(bits, bit) == 1;
}

void Award_Set(int profile, int bank, int index, int on) {
    int bit = 0;
    u8 *bits = Award_Bits(profile, bank, index, &bit);

    if (bits) {
        Defs_SetBitValue(bits, bit, on != 0);
    }
}
