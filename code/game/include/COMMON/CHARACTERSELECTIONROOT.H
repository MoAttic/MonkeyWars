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
#include "ui/screens/select_step.h"





struct RosterSlot;
typedef struct RosterSlot RosterSlot;









struct StateFlags;

/**
 * Gives a choosing player the next fighter of the question mark in one of its costumes. It walks through every fighter that may be
 * played, those of the roster and those of the packs, in an order drawn at random, and shows none twice before the lap is over.
 * Menu_DrawCharacterPreviews calls it again in every authored frame while the cursor of the fighter stands on the question mark, as
 * often as the cartridge does at any frame rate.
 * @param player Fighter of the match. One who is ready keeps the character.
 */
extern void Menu_RandomizeCharacterPreview(s32 player);

struct SelectionScreenPlayer;

/**
 * Loads the preview model of the character a player's entry names, placed by the roster table for that player's panel. A
 * pack character has no preview model to load: its bay is drawn from its look.
 * @param entry Entry of the player, with its character key or pack kind set.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a slot out of range, a key the roster lacks or a pack character the cast lacks,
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
 * Takes what a fighter stands on and goes on to its next step: the level of a bot, the team where the match plays in teams, and then
 * the fighter is ready, as by Menu_ConfirmPlayerCharacter.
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
 * Moves the cursor of a fighter to a team.
 * @param fighter Fighter of the match, in its team step.
 * @param team The team.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for no such team or a fighter in another step.
 */
int Menu_SetFighterTeam(s32 fighter, s32 team);

/**
 * Takes back the last choice of the player who chooses for a fighter or made it ready. That player chooses for the fighter of that
 * choice again.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a player who made nobody ready.
 */
int Menu_TakeChoiceBack(s32 fighter);

/**
 * Sets the level of a bot of a match.
 * @param fighter Fighter of the match.
 * @param level 0 to 2.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for no such bot or a level its character does not play on.
 */
int Menu_SetBotLevel(s32 fighter, s32 level);

/**
 * Finds the number the match settings give the character of a fighter.
 * @param fighter Fighter of the match, seated.
 * @return The character number.
 */
s32 Menu_FighterCharacter(s32 fighter);

/**
 * Tells which characters the profiles unlocked for the play mode in force.
 * @param open Receives one answer for each of the seventeen rows of the roster table.
 */
void Menu_OpenCharacters(bool open[]);

/**
 * Gives a choosing player the character of a roster row or of the cast. Another character starts in its first costume.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @param row Row of the roster table, or 17 plus the place of a pack character in the cast.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player who is not choosing, a row out of range, a locked character or a pack
 *         character that is hidden, locked or not offered by the play mode, or the refusal of the preview.
 */
int Menu_ChoosePlayerCharacter(s32 player, s32 row);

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
 * open.
 */
void Menu_LeaveHiddenCharacters(void);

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
 * @return The kind of the player in the entry table, or the first fighter of the pack a campaign is played with.
 */
s32 Menu_FirstKind(s32 player);

/** Tells whether the play mode in force is a Trial. */
bool Menu_InTrial(void);

/**
 * Tells whether a bot plays a seat of the Trial being set up.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return True for Player 2 when a bot was chosen for it.
 */
bool Menu_SeatIsBot(s32 player);

/**
 * Counts the costumes a player's profile holds for a character.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @param key Character key.
 * @return The count, at least 1.
 */
s32 Menu_CountCostumes(s32 player, s32 key);

struct ModelPreview;

/**
 * Loads the portrait of a seated player's character for the loadout page.
 * @param model Receives the preview.
 * @param character Character number of the match settings.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a slot out of range or a character the roster lacks, or MOTECH_ERR_NOT_FOUND when
 *         the loaded world holds no such model.
 */
int Menu_LoadLoadoutPreview(struct ModelPreview *model, s32 character, s32 player);

/**
 * Steps a choosing player's costume to the next one the profile unlocked for the character.
 * @param player Player slot below UI_SELECT_PLAYERS.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a player who is not choosing.
 */
int Menu_StepPlayerCostume(s32 player);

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
} BayFighter;

/**
 * Sets the fighters Menu_DrawCharacterPreviews draws in the bays of the mission tree and of a paused match, until it is set
 * again.
 * @param upper The fighter of the upper bay.
 * @param lower The fighter of the lower bay.
 */
void Menu_ShowTreeFighters(BayFighter upper, BayFighter lower);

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

struct StateFlags;


struct CharacterScreenCell;
struct CharacterScreenCell {
    u16 id;
    u16 pad;
};



struct StateMenuCancelCharacterConfirmation;
typedef struct StateMenuCancelCharacterConfirmation StateMenuCancelCharacterConfirmation;




extern s32 Key_GetCharacterPreviewModel(s32 key);

struct CharacterScreenCell;
typedef struct CharacterScreenCell CharacterScreenCell;





struct StateMenuCancelCharacterConfirmation;
struct StateMenuCancelCharacterConfirmation {
    s32 a;
    s32 reservedWordSecond;
    char p0[8];
    s32 reservedWordFifth;
    s32 confirmationState;
    char p1[4896];
    s32 reservedWord;
    s32 reservedWord1;
    char p2[20];
    s32 reservedWord2;
};


extern s32 Menu_CountPendingCharacterSelections(void);
#if defined(__has_include)
#endif
#endif
