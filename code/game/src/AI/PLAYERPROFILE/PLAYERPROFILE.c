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

void Player_SetProfileValue14(void *profileStorage, unsigned char value);
void Player_SetProfileValue15(void *object, unsigned char value);
void Player_SetProfileValue16(void *object, unsigned char value);
void Player_SetProfileProgress(void *profileStorage, int progress);
void Player_SetProfileSlotValue(PlayerProfileStorage *obj, int index, char value);
void Player_SetAchievementFlag7(Profile *record, s32 achievementIndex);
void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex);






void Player_InitializeProfile(void *profileStorage) {
    u8 *object = (u8 *)profileStorage;
    s32 i;
    u8 *cursor;

    XPlus_FillMemory(object, 0, 8);
    object[14] = 0;
    Player_SetProfileValue14(object, 0);
    Player_SetProfileValue15(object, 0);
    Player_SetProfileValue16(object, 0);
    Player_SetProfileProgress(object, 0);
    Player_SetProfileSlotValue(object, 0, 2);
    Player_SetProfileSlotValue(object, 1, 2);
    Player_SetProfileSlotValue(object, 2, 2);
    Player_SetProfileSlotValue(object, 3, 2);
    Player_SetProfileSlotValue(object, 4, 2);
    Player_SetProfileSlotValue(object, 5, 2);
    Player_SetProfileSlotValue(object, 6, 2);
    Player_SetProfileSlotValue(object, 7, 2);
    Player_SetProfileSlotValue(object, 8, 2);
    Player_SetProfileSlotValue(object, 9, 2);
    Player_SetProfileSlotValue(object, 10, 2);
    Player_SetProfileSlotValue(object, 17, 2);
    Player_SetProfileSlotValue(object, 18, 2);
    object[23] = 0;
    object[15] = 0;
    ((PlayerProfileStorage *)object)->totals[2] = 0;
    ((PlayerProfileStorage *)object)->totals[0] = 0;
    ((PlayerProfileStorage *)object)->totals[1] = 0;
    object[37] = 0;
    ((PlayerProfileStorage *)object)->state = 0;
    object[12] = 0;
    ((PlayerProfileStorage *)object)->resetSentinelByte = -1;
    XPlus_FillMemory(((Profile *)object)->plays, 0, 36);
    XPlus_FillMemory(&((Profile *)object)->groupFlags, 0, 1);
    XPlus_FillMemory(&((Profile *)object)->achievementFlags[7], 0, 3);
    XPlus_FillMemory(((Profile *)object)->slotLevels, 0, 100);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 0);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 5);
    Player_SetAchievementFlag7(((Profile *)(((uintptr_t)(object)))), 7);
#line 73
    XPlus_FillMemory(&((Profile *)object)->kindFlags[3], 0, 20);
    XPlus_FillMemory(((Profile *)object)->kindFlags, 0, 3);
    XPlus_FillMemory(((Profile *)object)->achievementFlags, 0, 7);
    XPlus_FillMemory(&((PlayerProfileStorage *)object)->unk78, 0, 1);
    XPlus_FillMemory(((PlayerProfileStorage *)object)->unk79, 0, 2);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 0);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 2);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 3);
    Player_SetAchievementFlag2F(((Profile *)(((uintptr_t)(object)))), 4);
#line 82
    XPlus_FillMemory(((PlayerProfileStorage *)object)->unk7B, 0, 2);
    XPlus_FillMemory(((Profile *)object)->levelFlags[0], 0, 5);
    XPlus_FillMemory(((Profile *)object)->levelFlags[2], 0, 5);
    XPlus_FillMemory(((Profile *)object)->levelFlags[3], 0, 5);
    XPlus_FillMemory(((Profile *)object)->levelFlags[1], 0, 5);
    i = 35;
    do {
        ((PlayerProfileStorage *)object)->counters[i] = 0;
        i--;
    } while (i >= 0);
    XPlus_FillMemory(&((Profile *)object)->trackFlags, 0, 1);
    object[394] = 1;
    object[395] = 134;
    object[393] = 0;
    object[396] = 132;
    object[397] = 0;
}

extern u8 g_localPlayerProfiles[];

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
extern int XStdio_FormatBuffer(void *, const char *, ...);

void Player_InitializeProfileSlot(s32 profileSlot) {
    s32 offset;
    u8 *entry;
    u8 *config;

    offset = profileSlot * sizeof(Profile);
    entry = g_localPlayerProfiles + offset;
    Player_InitializeProfile(entry);
    *(s32 *)(g_profileSlotResetWord + offset) = 0;
    g_profileSlotIndices[offset] = profileSlot;
    g_profileSlotResetFlags[offset] = 0;
    g_profileSlotEnabledFlags[offset] = 1;
    XStdio_FormatBuffer(entry, "PLAYER%d", profileSlot + 1);
    config = (u8 *)&g_gameSettings.playerSettings[profileSlot];
    g_profileSlotSettingsByte7B[offset] = config[123];
    g_profileSlotSettingsByte7D[offset] = config[125];
    g_profileSlotSettingsByte79[offset] = config[121];
    g_profileSlotSettingsByte7A[offset] = config[122];
    g_profileSlotSettingsByte82[offset] = config[130];
}

void Player_SetProfileValue14(void *profileStorage, unsigned char value) {
    ((PlayerProfileStorage *)profileStorage)->value14 = value;
}

/** Advance the byte at offset 0x14 by ten. */
void Player_AddTenToProfileValue14(void *object) {
    ((PlayerProfileStorage *)object)->value14 += 10;
}

/** Read the byte at object offset 0x14. */
unsigned char Player_GetProfileValue14(PlayerProfileStorage *profileStorage) {
    return profileStorage->value14;
}

/** Store a byte in the object field at offset 0x15. */
void Player_SetProfileValue15(void *object, unsigned char value) {
    ((PlayerProfileStorage *)object)->value15 = value;
}

int Player_AddFiftyToProfileValue15(void *player) {
    int v = ((PlayerProfileStorage *)player)->value15 + 50;
    ((PlayerProfileStorage *)player)->value15 = (unsigned char)v;
    return v;
}

unsigned char Player_GetProfileValue15(PlayerProfileStorage *profileStorage) {
    return profileStorage->value15;
}

/** Store the supplied byte at offset 0x16. */
void Player_SetProfileValue16(void *object, unsigned char value) {
    ((PlayerProfileStorage *)object)->value16 = value;
}

int Player_AddFiftyToProfileValue16(void *player) {
    int v = ((PlayerProfileStorage *)player)->value16 + 50;
    ((PlayerProfileStorage *)player)->value16 = (unsigned char)v;
    return v;
}

/** Read the object byte at offset 0x16. */
unsigned char Player_GetProfileValue16(PlayerProfileStorage *object) {
    return object->value16;
}

void Player_SetProfileProgress(void *profileStorage, int progress) {
    ((PlayerProfileStorage *)profileStorage)->progress = progress;
}

/** Advance the word at offset 0x10 by 0x500. */
void Player_AdvanceProfileProgress(void *object) {
    ((PlayerProfileStorage *)object)->progress += 1280;
}

/** Return the word stored at offset 0x10. */
unsigned int Player_GetProfileProgress(PlayerProfileStorage *object) {
    return object->progress;
}

/* Stores a byte into the object's slot table at 0x18: indices 0 to 10 directly, 17 and 18 into
   slots 11 and 12, and other indices are ignored. */


void Player_SetProfileSlotValue(PlayerProfileStorage *obj, int index, char value) {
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
    obj->slots[index] = value;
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
extern int mwui_enable_all_unlocks(void);
void Player_SetAchievementFlag2F(Profile *player, s32 achievementIndex) {
    Defs_SetBitValue(player->unlockFlags, achievementIndex, 1);
}

s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex)
{
  if (mwui_enable_all_unlocks())
  {
    return 1;
  }
  if (unlockIndex == 16)
  {
    return 1;
  }
  if (unlockIndex == 17)
  {
    if (unlockIndex || profileBytes)
    {
      return 1;
    }
    else
    {
      return 1;
    }
  }
  return Defs_TestBit(((Profile *)profileBytes)->unlockFlags, unlockIndex);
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

    if (mwui_enable_all_unlocks()) {
        return 1;
    }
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

void Player_BuildWeaponHandTransform(char *weaponActor) {
    CVector3 position;
    Matrix worldMatrix;
    CVector3 scaledOffset;
    CVector3 handOffset;
    Matrix offsetMatrix;
    Matrix viewMatrix;
    CQuatern viewOrientation;
    char *object;
    char *orientation;

    object = ((char *)(((LevelActor *)weaponActor)->controller));
#line 394
    handOffset = ((WeaponInfo *) ((void *)(g_weaponInfoByType[((Shared_ActorView *)object)->selectedAction])))->handOffset;
    if (g_weaponHandMirrorX != 0) {
        handOffset.x = -handOffset.x;
    }
    if (g_weaponHandMirrorY != 0) {
        handOffset.y = -handOffset.y;
    }
    if (g_weaponHandMirrorZ != 0) {
        handOffset.z = -handOffset.z;
    }
    Graphu64_ScaleVector(&scaledOffset, &((LevelActor *)weaponActor)->scale, 0.1f);
    Graphu64_BuildScaleMatrix(&offsetMatrix, scaledOffset.x, scaledOffset.y, scaledOffset.z);
    Graphu64_ScaleVector(&handOffset, &handOffset, -10.24f);
    if (((Shared_ActorView *)object)->message != 0) {
        Graphu64_GetMatrixTranslation(&(((GameplayCamera *)(((Shared_ActorView *)object)->message)))->viewOrient, &position);
#line 409
        MatrixFromQuaternion((CQuatern *)(&(((GameplayCamera *)(((Shared_ActorView *)object)->message)))->orientation),
                      &worldMatrix);
#line 411
    } else {
        Player_BuildPlayerViewTransform(object, &viewMatrix);
        Player_BuildPlayerOrientation(object, &viewOrientation);
        Graphu64_GetMatrixTranslation((char *)&viewMatrix, &position);
        MatrixFromQuaternion(&viewOrientation, &worldMatrix);
    }
    orientation = (char *)&((LevelActor *)weaponActor)->transform;
    TranslateMatrix(&offsetMatrix, handOffset.x, handOffset.y, handOffset.z);
    SwapMatrixUpForward(&offsetMatrix);
    Graphu64_MultiplyAffineMatrices((Matrix *)orientation, &offsetMatrix, &worldMatrix);
    TranslateMatrix((Matrix *)orientation, position.x, position.y, position.z);
}

/* The award console's view of a profile (PORT/AWARDS.H). Badges and medals share the achievement bits: the first 36 are
 * the character badges and the 14 after them the match medals. Icons are the character kind bits and unlocks the
 * unlock bits. */
#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()

enum { AWARD_PROFILE_STRIDE = 400, AWARD_BADGES = 36, AWARD_MEDALS = 14, AWARD_ICONS = 36, AWARD_UNLOCKS = 32 };

int Award_Present(int profile) {
    return profile >= 0 && profile < AWARD_PROFILES && g_profileSlotIndices[profile * AWARD_PROFILE_STRIDE] >= 0;
}

static u8 *Award_Bits(int profile, int bank, int index, int *bit) {
    Profile *record;

    if (profile < 0 || profile >= AWARD_PROFILES || index < 0 || !Award_Present(profile)) {
        return 0;
    }
    record = (Profile *)(g_localPlayerProfiles + profile * AWARD_PROFILE_STRIDE);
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
    }
    return 0;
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
