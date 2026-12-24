#ifndef ACHIEVE_ACHIEVE_RECORDTRIAL_H
#define ACHIEVE_ACHIEVE_RECORDTRIAL_H
/**
 * @module The progress a finished trial leaves in the profiles of its players and on their Controller Paks.
 */

/**
 * Records a trial the humans won: the finished trial, the reward of its preset, the boss badge and the unlocks that follow,
 * then saves every player that came from a card. A lost trial and a match that is no trial change nothing.
 * @return MOTECH_OK, or the first refusal of a card, which Achieve_TrialSaveText then names.
 */
int Achieve_RecordTrialResult(void);

/**
 * Words on how the save of the last recorded trial went.
 * @return The words, empty when no player came from a card.
 */
const char *Achieve_TrialSaveText(void);
#endif
