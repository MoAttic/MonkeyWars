#ifndef COMMON_RESULTS_TEXT_H
#define COMMON_RESULTS_TEXT_H
/* Results-screen texts: one per language in PAL builds, chosen by the game settings. */
#include "TYPES.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_TEXT.H"
/* The game settings record. */
static inline Shared_Game *currentGame(void) {
    return &g_gameSettings;
}
#define RESULTS_LANGUAGE 0
#define RESULTS_CHARACTERS g_resultCharacterHeadings
#define RESULTS_NAME_FORMAT g_resultsNameFormat_de
/* A results text in the language the game settings select. */
#define RESULTS_TEXT(fixed, table) ((char *)(RW_LOCALIZED_TEXT(fixed, table, table, RESULTS_LANGUAGE)))
#endif
