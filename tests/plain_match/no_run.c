/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A game with no Trials run, for the tests that run the menus or a match and link none of code/game/src/TRIALS. The play mode of a run
 * is never set there, so none of these is reached but the reads that ask whether a run exists. A test with NO_RUN_BEGINS starts one
 * itself, and one with NO_RUN_MAP says who stands on the map of a run and in its matchup and in which arena. No other test has a matchup. */
#include "PORT/TRIAL_MATCHUP.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/status.h"

#ifndef NO_RUN_MAP
TrialsRun *TrialsFlow_Run(void) {
    return nullptr;
}
int TrialsFlow_Level(void) {
    return -1;
}
void Matchup_Seat(void) {}
void Matchup_Enter(void) {}
void Matchup_Leave(void) {}
void Matchup_TakeDraws(void) {}
const struct Shared_PlayerSettingsRecord *Matchup_Fighter(int corner) {
    (void)corner;
    return nullptr;
}
#endif
int TrialsFlow_NewRun(void) {
    return MOTECH_ERR_NOT_FOUND;
}
int TrialsFlow_Enter(void) {
    return MOTECH_ERR_NOT_FOUND;
}
#ifndef NO_RUN_BEGINS
int TrialsFlow_Begin(void) {
    return MOTECH_ERR_NOT_FOUND;
}
#endif
int TrialsFlow_Resume(void) {
    return MOTECH_ERR_NOT_FOUND;
}
void TrialsFlow_ViewPartners(void) {}
void TrialsFlow_FollowViews(void) {}
int TrialsFlow_Catalog(TrialsCatalog *catalog) {
    (void)catalog;
    return MOTECH_ERR_NOT_FOUND;
}
int TrialsFlow_Loadout(s32 player, int *badges, int most) {
    (void)player;
    (void)badges;
    (void)most;
    return 0;
}
const char *TrialsFlow_Name(void) {
    return "";
}
const TrialsRoom *TrialsFlow_Room(void) {
    return nullptr;
}
const char *TrialsFlow_Mode(void) {
    return "";
}
const char *TrialsFlow_ModeTitle(void) {
    return "";
}
void TrialsFlow_Goal(char *goal, size_t size) {
    (void)size;
    goal[0] = '\0';
}
const char *TrialsFlow_Theme(void) {
    return "";
}
int TrialsFlow_StartRoom(void) {
    return MOTECH_ERR_NOT_FOUND;
}
int TrialsFlow_MapAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_ERR_NOT_FOUND;
}
bool TrialsFlow_WeaponOpen(s32 player, s32 weapon) {
    (void)player;
    (void)weapon;
    return true;
}
bool TrialsFlow_RackPacked(s32 player) {
    (void)player;
    return false;
}
void TrialsFlow_ReadRack(s32 player, s32 values[6]) {
    (void)player;
    (void)values;
}
int TrialsFlow_TakeRack(s32 player, const s32 values[6]) {
    (void)player;
    (void)values;
    return MOTECH_ERR_NOT_FOUND;
}
int TrialsFlow_AfterRacks(void) {
    return MOTECH_ERR_NOT_FOUND;
}
void TrialsFlow_ReadBag(UI_SelectBag *bag) {
    (void)bag;
}
int TrialsFlow_BagAction(const MwuiAction *action) {
    (void)action;
    return MOTECH_ERR_NOT_FOUND;
}
void TrialsFlow_EndMatch(void) {
}
int TrialsFlow_NextPage(void) {
    return TRIALS_OWNER_SUBMENU;
}
int TrialsFlow_LeaveMatch(void) {
    return TRIALS_OWNER_SUBMENU;
}
Preset *TrialsMatch_Start(void) {
    return nullptr;
}
Preset *TrialsMatch_Look(void) {
    return nullptr;
}
void TrialsMatch_SeatOthers(void) {
}
void TrialsMatch_SeatLooks(void) {
}
void TrialsMatch_Frame(void) {
}
