#ifndef COMMON_PLAYER_ACTION_STATE_H
#define COMMON_PLAYER_ACTION_STATE_H

struct ActionState {
    void *enter, *update, *flags;
    int timing[3];
};
extern struct ActionState g_playerActionStateHandlers[];
extern struct ActionState g_playerSpecialAnimationTable[];
#endif
