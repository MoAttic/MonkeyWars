#ifndef FRONTEND_RANDOM_SETUPRANDOMTEAMS_H
#define FRONTEND_RANDOM_SETUPRANDOMTEAMS_H
#include "COMMON/ACTIVE.H"
extern void Random_SetupRandomTeams(void);
struct CL_AttractDraw;
/* Seats the bots of a drawn idle demo (client/cl_quick_match.h) and sets the demo's match type flags. The stage, the
 * weapon switches and the limits are the caller's. */
extern void Random_SetupAttractSeats(const struct CL_AttractDraw *draw);

#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
s32 Random_AddStageOpponent(u8 *request);
void Random_NameSeat(Shared_PlayerSettingsRecord *player);
#endif
