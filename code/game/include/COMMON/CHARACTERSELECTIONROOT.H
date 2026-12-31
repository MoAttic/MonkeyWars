#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CHARACTERSELECTIONROOT_H
#define COMMON_CHARACTERSELECTIONROOT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/LABEL.H"
#include "trials/trials_roster.h"
#include "ui/screens/select_category.h"
#include "ui/screens/select_step.h"

/**
 * Gives a choosing player the next fighter of the question mark in one of its costumes. It walks through every fighter that may be
 * played, those of the roster and those of the packs, in an order drawn at random, and shows none twice before the lap is over. A
 * category of the page leaves only its own fighters in that walk.
 * Menu_DrawCharacterPreviews calls it again in every authored frame while the cursor of the fighter stands on the question mark, as
 * often as the cartridge does at any frame rate.
 * @param player Fighter of the match. One who is ready keeps the character.
 */
extern void Menu_RandomizeCharacterPreview(s32 player);

struct SelectionScreenPlayer;

/**
 * Loads the preview model of the character a player's entry names, placed by the roster table for that player's panel. A
 * pack character has no preview model to load: its bay is drawn from its look.
 * @param entry Entry of the player, with the number of its character set.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a slot out of range or a number that names nobody,
 *         or MOTECH_ERR_NOT_FOUND when the loaded world holds no such model.
 */
int Menu_LoadCharacterPreview(struct SelectionScreenPlayer *entry, s32 player);

/**
 * Tells whether a fighter is seated and not ready yet.
 * @param player Fighter of the match.
 * @return True while the character and costume of the fighter may change.
 */
bool Menu_PlayerIsChoosing(s32 player);

/**
 * Finds the first fighter of the set the page shows.
 * @return Its number from 0, a multiple of UI_SELECT_SEATS, 0 with no page open.
 */
s32 Menu_FirstOnShow(void);

/**
 * Hands every player a fighter to choose for: the own one, then the next open bot. A new set on show starts with every cursor on
 * its character.
 */
void Menu_AssignPicks(void);

/**
 * Finds the seat of the page whose cursor the input of a player moves.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return The seat, or SELECT_NOBODY.
 */
s32 Menu_DrivenSeat(s32 player);

/**
 * Tells whether a fighter waits for somebody to choose for it.
 * @param fighter Fighter of the match.
 * @return True for one who is not ready and whom nobody chooses for now.
 */
bool Menu_FighterIsIdle(s32 fighter);

/**
 * Takes what a fighter stands on and goes on to its next step (select_step.h), after the last of which it is ready, as by
 * Menu_ConfirmPlayerCharacter.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for one who is ready or whose character may not be chosen, or the refusal of the confirm.
 */
int Menu_AcceptStep(s32 fighter);

/**
 * Goes back to the step before the one a fighter is in.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND on the first step and for a fighter who is ready.
 */
int Menu_StepBack(s32 fighter);

/** Finds the step of a fighter, SELECT_STEP_DONE for one who is ready. */
SelectStep Menu_FighterStep(s32 fighter);

/**
 * Takes a fighter back to the choice of its character, for a press on a portrait.
 * @param fighter Fighter of the match, not ready.
 */
void Menu_ReturnToGrid(s32 fighter);

/**
 * Finds the team a fighter may not join, because everyone else is ready in it and the match would have one side.
 * @param fighter Fighter of the match.
 * @return The team, or -1 while another fighter is not ready, for a match of one, for one without teams and for one with more sides.
 */
s32 Menu_BarredTeam(s32 fighter);

/**
 * Turns what is chosen for a fighter in its step, around both ends: its character through those that may be chosen, its level through
 * those the character plays on, its skin, or its team. The team that would leave everyone on one side is passed over.
 * @param fighter Fighter of the match, not ready.
 * @param way 1 for the next one, -1 for the one before.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a fighter who is ready, or the refusal of the preview.
 */
int Menu_TurnStep(s32 fighter, s32 way);

/**
 * Takes back the last choice of the player who chooses for a fighter or made it ready. That player chooses for the fighter of that
 * choice again.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who made nobody ready.
 */
int Menu_TakeChoiceBack(s32 fighter);

/**
 * Tells which characters the profiles unlocked for the play mode in force.
 * @param open Receives one answer for each of the seventeen rows of the roster table.
 */
void Menu_OpenCharacters(bool open[]);

/**
 * Gives a choosing player the character of a cell. Another character starts in its first costume. A refusal leaves the player on
 * the character, the costume and the bust it had.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @param cell The cell, as Fighter_Cell counts it.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player who is not choosing, a cell out of range, a locked character or a pack
 *         character that is hidden, locked or not offered by the play mode, or the refusal of the preview.
 */
int Menu_ChoosePlayerCharacter(s32 player, s32 cell);

/**
 * Tells whether a bay shows glass because its first fighter is not there yet. A bay that shows a fighter keeps him until the
 * next one is ready. Menu_DrawCharacterPreviews steps the bays.
 * @param seat Seat 0 to UI_SELECT_SEATS - 1. The other pages use the first four.
 * @return True while the bay waits.
 */
bool Menu_BayWaits(int seat);
/**
 * Tells whether the bay of a seat on the character page shows the fighter the cursor of that seat stands on.
 * @param seat The seat, 0 to UI_SELECT_SEATS - 1.
 * @return True once that fighter stands in the bay.
 */
bool Menu_BayShows(int seat);

/**
 * Moves each choosing player off a pack character that is hidden or locked, to the character of the cartridge that is always
 * open, or in the campaign of a pack to its first fighter who may be chosen.
 */
void Menu_LeaveHiddenCharacters(void);

/**
 * Tells whether a fighter belongs to a category of the page, whether it may be chosen or not.
 * @param category The category.
 * @param number The number of a character of the cartridge or of a pack.
 * @return True for one of the category.
 */
bool Menu_InCategory(SelectCategory category, s32 number);

/** Turns the page to the next category that has a fighter who may be chosen, everybody after the last one. */
void Menu_TurnCategory(void);

/**
 * Moves each fighter somebody chooses the character of off one the category in force does not have, to a fighter of the question mark or
 * else to the first one of the category. A fighter who is ready or past that step stays. A category that lost its last fighter gives way
 * to everybody.
 */
void Menu_KeepToCategory(void);

/**
 * Counts the pack characters the page shows, those that are shut among them.
 * @return The count.
 */
int Menu_OfferedPacks(void);

/**
 * Tells how the page shows a pack character in the play mode in force, by TrialsRoster_Show (trials/trials_roster.h). Every page and
 * draw of character select asks this alone. One that did not load is hidden.
 * @param place Its place in the cast.
 * @return Open, faded or hidden.
 */
TrialsShow Menu_PackShow(int place);

/**
 * Finds the character a player starts on.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return The number of the character of its corner, or of the first fighter of the pack a campaign is played with.
 */
s32 Menu_FirstFighter(s32 player);

/** Tells whether the play mode in force is a Trial. */
bool Menu_InTrial(void);

/**
 * Tells whether a bot plays a seat of the Trial being set up.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return True for Player 2 when a bot was chosen for it.
 */
bool Menu_SeatIsBot(s32 player);

/**
 * Counts the costumes a player's profile holds for a character. A bot of a match has the most any person of the match holds.
 * @param player Fighter of the match, a person below UI_SELECT_PLAYERS.
 * @param number Number of the character.
 * @return The count, at least 1.
 */
s32 Menu_CountCostumes(s32 player, s32 number);

struct ModelPreview;

/**
 * Loads the portrait of a seated player's character: its bust of the cartridge, which has one skin.
 * @param model Receives the preview.
 * @param character Character number of the match settings.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a slot out of range or a character the roster lacks, or MOTECH_ERR_NOT_FOUND when
 *         the loaded world holds no such model.
 */
int Menu_LoadLoadoutPreview(struct ModelPreview *model, s32 character, s32 player);

/**
 * Turns a choosing player's costume through those the profile unlocked for the character. It is worn in the match.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @param way 1 for the next one, -1 for the one before.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a player who is not choosing.
 */
int Menu_StepPlayerCostume(s32 player, s32 way);

/**
 * Makes a fighter ready. A bot of a match goes back into its join request. G_MenuReadyStep leaves the page after the last one.
 * @param player Fighter of the match.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player who is not choosing, a locked character or a pack character that does
 *         not load, or the refusal of the join request.
 */
int Menu_ConfirmPlayerCharacter(s32 player);

/**
 * Takes back the character a player confirmed. The other players keep theirs.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who has not confirmed.
 */
int Menu_ReopenPlayerCharacter(s32 player);

/** A fighter in a bay: its loaded preview, nullptr for an empty bay, and the number of a pack character, whose look is drawn in
 * the place of the preview, 0 for a character of the cartridge. */
typedef struct BayFighter {
    struct ModelPreview *model;
    int pack;
    float turn; /* degrees a pack character stands turned from the way the bay turns it */
} BayFighter;

/**
 * Sets the fighters Menu_DrawCharacterPreviews draws in the bays of the mission tree and of a paused match, until it is set
 * again.
 * @param upper The fighter of the upper bay.
 * @param lower The fighter of the lower bay.
 */
void Menu_ShowTreeFighters(BayFighter upper, BayFighter lower);

/**
 * Sets the fighter Menu_DrawCharacterPreviews draws in the upper bay of the mod pack showcase, in the place of those above.
 * @param fighter The fighter.
 */
void Menu_ShowPackFighter(BayFighter fighter);

/**
 * Sets the fighter Menu_DrawCharacterPreviews draws in the window of CAREER STATS, in the place of those above.
 * @param fighter The fighter.
 */
void Menu_ShowCareerFighter(BayFighter fighter);

/**
 * Draws the bays of the character and loadout pages into the open frame: the bay of each seated player black, then the
 * portrait inside it. Draws the fighters of the mission tree the same way, and nothing while another screen is on top. Call it once a built frame, after the world.
 * @param fighters True to draw the portraits, false for their black bays alone.
 */
void Menu_DrawCharacterPreviews(bool fighters);

struct CharacterScreenCell {
    u16 id;
    u16 pad;
};
typedef struct CharacterScreenCell CharacterScreenCell;

extern s32 Menu_CountPendingCharacterSelections(void);
#if defined(__has_include)
#endif
#endif
