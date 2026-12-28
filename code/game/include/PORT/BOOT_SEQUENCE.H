#ifndef PORT_BOOT_SEQUENCE_H
#define PORT_BOOT_SEQUENCE_H
/**
 * @module The press latch of the boot, demo and match opening sequences. The title screens call G_BootPress when the player
 * presses to go on, the input of each tick reaches the boot screens, the demo and the opening through G_SequencePress of game/g_public.h, and
 * the game mode drivers take the press once for the step they show.
 */
#include <stdbool.h>

/**
 * Records one press of the player in the open sequence. A press outside a boot or attract sequence is dropped.
 */
void G_BootPress(void);

/**
 * Starts the boot sequence at its first step.
 */
void G_BootStart(void);

/**
 * Tells whether the boot sequence runs. While it does, the press latch is the one way a press ends a boot screen.
 * @return True from the start of the boot until the title ends the sequence.
 */
bool G_BootActive(void);

/**
 * Tells whether the boot sequence is skipped, the g_skipIntro option.
 * @return True while the boot sequence runs and the player chose to skip it.
 */
bool G_BootSkip(void);

/**
 * Takes the press of one boot step. Moving to another step drops an untaken press.
 * @param step The step on screen, -1 for a step that takes no press.
 * @return True when a press was waiting for this step.
 */
bool G_BootTake(int step);

/**
 * Opens the attract sequence, or moves the boot sequence on into it.
 */
void G_SequenceBegin(void);

/**
 * Closes the sequence and drops the press taken so far.
 */
void G_SequenceEnd(void);

/**
 * Tells whether a press waits in the open attract sequence.
 * @return True when one waits.
 */
bool G_SequencePending(void);

/**
 * Takes the press of the open attract sequence.
 * @return True when a press was waiting.
 */
bool G_SequenceTake(void);

/**
 * Opens the attract sequence and takes its press in one call.
 * @return True when a press was waiting.
 */
bool G_SequenceEnterTake(void);

#endif
