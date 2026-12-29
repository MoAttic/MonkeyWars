#ifndef ACHIEVE_ACHIEVE_RECORDTRIAL_H
#define ACHIEVE_ACHIEVE_RECORDTRIAL_H
/**
 * @module The progress a finished trial leaves in the profiles of its players and in their stores (PORT/PLAYER_STORE.H).
 */

/** What the last finished trial gave its player, for the results page of the trial. */
typedef struct TrialOutcome {
    unsigned serial;   /* counts the finished trials, so a page can tell a new result from the last one */
    int player;        /* the seat of the player the page shows */
    int failed;        /* 1 for a lost trial */
    int repeated;      /* 1 when the reward of the trial was taken before */
    int reward;        /* the result of Match_ApplyLevelCompletionReward, which is also its model, or -1 */
    const char *words; /* names the reward in place of the words of its number, nullptr for those */
    int pack_weapon;   /* the number of the pack weapon a trial of a mod gives, 0 for none. It shows in place of reward */
    int badge;         /* the achievement a boss trial gave for the first time, or -1 */
    int unlocked;      /* the character the last trial of the ladder unlocked, or -1 */
    int ladder_done;   /* 1 for the won last trial of the timed trials */
    int campaign_done; /* 1 for the won last trial of the campaign */
} TrialOutcome;

/**
 * Tells what the last finished trial gave.
 * @return The outcome, never null.
 */
const TrialOutcome *Achieve_TrialOutcome(void);

/**
 * Records a trial the humans won: the finished trial, the reward of its preset, the boss badge and the unlocks that follow,
 * then saves every player that came from a card. A lost trial and a match that is no trial change nothing.
 * @return MOTECH_OK, or the first refusal of a card, which Achieve_SaveText then names.
 */
int Achieve_RecordTrialResult(void);

/**
 * Gives the result of a match of a Trials run the reward its page shows, after Achieve_RecordTrialResult.
 * @param reward The number of a reward of the cartridge, which is also its model, or -1 for one with words alone.
 * @param words Its words, which stay, or nullptr for those of the number.
 */
void Achieve_GiveReward(int reward, const char *words);

/**
 * Tells whether a human of the match came from a Controller Pak, so its progress has a store.
 * @return true when one did.
 */
bool Achieve_CanSavePlayers(void);

/**
 * Writes the progress of each human that came from a Controller Pak to its store: back to the pak after a match of Turok: Rage
 * Wars, else to the save file.
 * @return MOTECH_OK, also with no such player, or the first refusal of a card, which Achieve_SaveText then names.
 */
int Achieve_SavePlayers(void);

/**
 * Words on how the last save since the match ended went.
 * @return The words, empty when nothing was saved.
 */
const char *Achieve_SaveText(void);
#endif
