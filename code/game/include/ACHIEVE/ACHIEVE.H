#ifndef ACHIEVE_ACHIEVE_H
#define ACHIEVE_ACHIEVE_H
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT91.H"
#include "TYPES.H"

extern void Achieve_UpdateUnlockTiers(s32 index);
extern s32 Achieve_AwardMilestoneCompletion(s32);
extern void Achieve_AwardAllMilestoneAchievement(s32, s32 *);
extern Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column);

/**
 * Gives a one player trial's human the weapons of the character that the player's profile unlocked, each in its slot.
 * @param player Player with a definition and a settings record. A bot and an empty seat are left as they are.
 */
extern void Achieve_ApplyProfileWeaponUnlocks(SharedPlayer *player);

s32 Achieve_AwardCharacterCompletionUnlock(s32 p);
s32 Achieve_CountEarnedAchievements(s32 index);
void Achieve_MarkLevelPlayed(s32 slot);
#endif
