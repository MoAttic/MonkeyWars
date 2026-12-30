/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match of no more fighters than the original game has, for the tests of game units that ask whether bots crowd. */
#include "AI/NAV/CROWD.H"

bool Nav_IsCrowd(void) {
    return false;
}

void Nav_AddCrowdCosts(const AiController *controller) {
    (void)controller;
}

f32 Nav_CrowdTargetDistance(const AiController *controller, const void *target, f32 distance) {
    (void)controller;
    (void)target;
    return distance;
}

bool Nav_CrowdTargetTaken(const AiController *controller, const void *target, f32 distance) {
    (void)controller;
    (void)target;
    (void)distance;
    return false;
}

f32 Nav_CrowdRoomAt(const AiController *controller, s32 node) {
    (void)controller;
    (void)node;
    return 0.0f;
}

void Nav_KeepApart(AiController *controller) {
    (void)controller;
}

void Nav_EndStepAside(AiController *controller) {
    (void)controller;
}
