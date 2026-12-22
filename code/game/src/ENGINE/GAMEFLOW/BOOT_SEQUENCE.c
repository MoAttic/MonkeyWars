/**
 * @module The press latch of the boot and attract sequences.
 */
#include "PORT/BOOT_SEQUENCE.H"

#include "PORT/GAME_OPTIONS.H"

typedef enum PressState { PRESS_IDLE, PRESS_PENDING, PRESS_TAKEN } PressState;
typedef enum SequenceContext { SEQUENCE_BOOTSTRAP, SEQUENCE_BOOT, SEQUENCE_ACTIVE, SEQUENCE_INACTIVE } SequenceContext;

static PressState s_press;
static SequenceContext s_context;
static int s_boot_step = -1;

/**
 * Moves the sequence on one event. A change of active state drops the press taken so far.
 * @param begin True to open the attract sequence, false to close it.
 */
static void sequence_move(bool begin) {
    const bool active = s_context != SEQUENCE_INACTIVE;

    if (begin && s_context == SEQUENCE_BOOTSTRAP) {
        s_context = SEQUENCE_BOOT;
    } else if (begin != active) {
        s_context = begin ? SEQUENCE_ACTIVE : SEQUENCE_INACTIVE;
        s_press = PRESS_IDLE;
    }
}

/**
 * Takes the waiting press.
 * @return True when one waited.
 */
static bool press_take(void) {
    const bool pending = s_press == PRESS_PENDING;

    if (pending) {
        s_press = PRESS_TAKEN;
    }
    return pending;
}

void G_BootPress(void) {
    if (s_context == SEQUENCE_BOOT || s_context == SEQUENCE_ACTIVE) {
        s_press = PRESS_PENDING;
    }
}

void G_BootStart(void) {
    s_context = SEQUENCE_BOOT;
    s_boot_step = -1;
    s_press = PRESS_IDLE;
}

bool G_BootSkip(void) {
    return s_context == SEQUENCE_BOOT && G_OptionToggle("g_skipIntro");
}

bool G_BootTake(int step) {
    bool pending = false;

    if (s_context == SEQUENCE_BOOT) {
        if (s_boot_step != step) {
            s_boot_step = step;
            s_press = PRESS_IDLE;
        }
        if (step >= 0) {
            pending = press_take();
        }
    }
    return pending;
}

void G_SequenceBegin(void) {
    sequence_move(true);
}

void G_SequenceEnd(void) {
    sequence_move(false);
}

bool G_SequencePending(void) {
    return s_context == SEQUENCE_ACTIVE && s_press == PRESS_PENDING;
}

bool G_SequenceTake(void) {
    return s_context == SEQUENCE_ACTIVE && press_take();
}

bool G_SequenceEnterTake(void) {
    G_SequenceBegin();
    return G_SequenceTake();
}
