#ifndef FRONTEND_MENU_CHOICE_FRONTEND_INITPLAYMODEMENU_H
#define FRONTEND_MENU_CHOICE_FRONTEND_INITPLAYMODEMENU_H
int Frontend_BeginModeFade(int target);
int Frontend_BeginTitleFade(void);
void Frontend_EndAttractDemo(void);
int Frontend_EndTitleFade(void);
void Frontend_EnsureStatsProfile(void);
int Frontend_HasPlayedLevels(void);
int Frontend_ModeFadeLanded(int target);
void Frontend_PrepareCustomGame(void);
void Frontend_ResetPlayedLevels(void);
void Frontend_SeatCatalogPlayer(void);
void Frontend_SeatOnePlayer(void);
int Frontend_UnlockedTrialModes(void);
int Frontend_ShuffleQuickmatch(void);
int Frontend_StartAttractDemo(void);
void Frontend_StartNextQuickmatch(void);
void Frontend_StartQuickmatch(void);
void Frontend_StartQuickmatchPlayers(int humans, int bots);
#endif
