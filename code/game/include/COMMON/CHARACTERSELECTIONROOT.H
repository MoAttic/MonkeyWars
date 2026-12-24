#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_CHARACTERSELECTIONROOT_H
#define COMMON_CHARACTERSELECTIONROOT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/LABEL.H"





extern void Menu_RefreshCharacterUnlocks(void);



struct RosterSlot;
typedef struct RosterSlot RosterSlot;









struct StateFlags;

extern void Menu_RandomizeCharacterPreview(s32 player);

struct SelectionScreenPlayer;

/**
 * Loads the preview model of the character a player's entry names, placed by the roster table for that player's panel.
 * @param entry Entry of the player, with its character key set.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a slot out of range or a key the roster lacks, or MOTECH_ERR_NOT_FOUND when the
 *         loaded world holds no such model.
 */
int Menu_LoadCharacterPreview(struct SelectionScreenPlayer *entry, s32 player);

/**
 * Tells whether a player is seated and still choosing a character.
 * @param player Player slot 0 to 3.
 * @return True while the player's character and costume may change.
 */
bool Menu_PlayerIsChoosing(s32 player);

/**
 * Moves a choosing player to the next character the profiles unlocked, in roster order, with the first costume.
 * @param player Player slot 0 to 3.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player who is not choosing or another delta, or the refusal of the preview.
 */
int Menu_StepPlayerCharacter(s32 player, s32 delta);

/**
 * Steps a choosing player's costume to the next one the profile unlocked for the character.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a player who is not choosing.
 */
int Menu_StepPlayerCostume(s32 player);

/**
 * Confirms a player's character. The last confirm seats the match roster and opens the page that follows: the trial catalog
 * in a one player trial, else the weapon loadout.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a player who is not choosing or a locked character, or the refusal of the
 *         loadout state, in which case the character page stays open.
 */
int Menu_ConfirmPlayerCharacter(s32 player);

/**
 * Takes back the character confirmed by the last confirmed player in slot order.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when no player has confirmed.
 */
int Menu_ReopenPlayerCharacter(void);

/**
 * Draws the character select bays into the open frame: each bay black, then the portrait of a seated player inside it.
 * Draws nothing while another screen is on top. Call it once a built frame, after the world.
 */
void Menu_DrawCharacterPreviews(void);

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

extern void Menu_RefreshPlayerCharacterVariants(s32);
#if defined(__has_include)
#endif
#endif
