#ifndef ACHIEVE_MATCH_MATCH_UPDATERANKTEXT_H
#define ACHIEVE_MATCH_MATCH_UPDATERANKTEXT_H
#include "TYPES.H"

typedef struct Profile Profile;

void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex);
char *Match_UpdateRankText(s32 index);
/* The title of the rank of a record, which is not written. */
char *Match_RankTitleOf(const Profile *profile);
#endif
