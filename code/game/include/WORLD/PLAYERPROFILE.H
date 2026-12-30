#ifndef WORLD_PLAYERPROFILE_H
#define WORLD_PLAYERPROFILE_H
#include "COMMON/RESOURCELOADSTATE.H"
#include "WORLD/PLAYERAI_RESPAWNFRAGTAGPLAYER.H"
extern unsigned char Player_GetProfileValue16(struct Profile *object);
extern unsigned char Player_GetProfileValue14(struct Profile *player);
extern unsigned int Player_GetProfileProgress(struct Profile *object);
extern unsigned char Player_GetProfileValue15(struct Profile *player);

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
int Player_AddFiftyToProfileValue15(void *player);
int Player_AddFiftyToProfileValue16(void *player);
void Player_AddTenToProfileValue14(void *object);
void Player_AdvanceProfileProgress(void *object);
s32 Player_GetProfileAchievementFlag(Profile *profile, s32 achievementIndex);
s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex);
void Player_IncrementLevelProgress(Profile *obj, int index);
void Player_InitializeProfile(void *profileStorage);
void Player_InitializeProfiles(void);
void Player_SetAchievementFlagByIndex(Profile *player, s32 achievementIndex);
s32 Player_TestAchievementFlag7(Profile *record, s32 index);
#endif
