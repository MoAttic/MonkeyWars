/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A game without pack weapons, for the tests of game units that ask for one. */
#include "PORT/PACK_ARMS.H"

void PackArms_Arm(struct SharedPlayer *player) {
    (void)player;
}

bool PackArms_Give(struct SharedPlayer *player, s32 number, s32 place) {
    (void)player;
    (void)number;
    (void)place;
    return false;
}

void PackArms_Supply(struct SharedPlayer *player, s32 number) {
    (void)player;
    (void)number;
}

void PackArms_Check(struct SharedPlayer *player, s32 number, int condition, int restart, struct RunnerArms *seat) {
    (void)player;
    (void)number;
    (void)condition;
    (void)restart;
    (void)seat;
}

void PackArms_Show(struct SharedPlayer *player, s32 number) {
    (void)player;
    (void)number;
}

void PackArms_Tick(struct LevelActor *actor, struct Dest *fireState) {
    (void)actor;
    (void)fireState;
}

s32 PackArms_BotChoice(struct AiController *brain, u32 others) {
    (void)brain;
    (void)others;
    return -1;
}

bool PackArms_BotHolds(const struct AiController *brain, s32 number) {
    (void)brain;
    (void)number;
    return false;
}

bool PackArms_BotFires(struct AiController *brain) {
    (void)brain;
    return false;
}

void PackArms_Step(void) {
}

void PackArms_Reset(void) {
}

void PackArms_DrawWorld(const struct GameplayCamera *view) {
    (void)view;
}

void PackArms_DrawLines(void) {
}

s32 PackArms_Lying(const void *pickup) {
    (void)pickup;
    return -1;
}

bool PackArms_DrawLying(const struct StaticObject *pickup, void *lights) {
    (void)pickup;
    (void)lights;
    return false;
}

bool PackArms_MayTake(const struct SharedPlayer *player, s32 number) {
    (void)player;
    (void)number;
    return false;
}

bool PackArms_Take(struct SharedPlayer *player, const void *pickup, s32 number) {
    (void)player;
    (void)pickup;
    (void)number;
    return false;
}

uint32_t PackArms_MenuModel(s32 number, float *size) {
    (void)number;
    *size = 0.0f;
    return 0;
}
