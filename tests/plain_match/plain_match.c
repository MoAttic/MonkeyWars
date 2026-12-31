/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A plain match for the tests of game units: no scripted pilot, no showcase and no pack sounds or
 * pictures. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

struct SharedPlayer;

int Runner_BotPilot(void);
void G_ShowcaseFrame(void);
int G_ShowcaseIntroLoop(void);
float G_ShowcaseIntroTime(float time, float step, float start, float end);
int G_ShowcaseTitleAlpha(void);
bool Fighter_PlayCue(struct SharedPlayer *player, const char *cue);
bool Fighter_PlayContact(struct SharedPlayer *player, const char *cue);
void Fighter_PlaySelect(int number);
void Fighter_SeesTarget(const struct SharedPlayer *player);
void Fighter_SoundReset(void);
void Fighter_SoundStep(void);
bool Fighter_KeepsGibBurst(const struct SharedPlayer *player);
bool Fighter_Ready(int number);
bool Fighter_PortraitReady(int number, int seat);
bool Fighter_WheelReady(int number);
void Fighter_LeavePortrait(int seat);
void Fighter_DrawPortrait(int number, int seat, float turn);
void G_Fatal(const char *format, ...);

int Runner_BotPilot(void) {
    return 0;
}

void G_ShowcaseFrame(void) {}

int G_ShowcaseIntroLoop(void) {
    return 0;
}

float G_ShowcaseIntroTime(float time, float step, float start, float end) {
    (void)start;
    (void)end;
    return time + step;
}

int G_ShowcaseTitleAlpha(void) {
    return UINT8_MAX;
}

bool Fighter_PlayCue(struct SharedPlayer *player, const char *cue) {
    (void)player;
    (void)cue;
    return false;
}

bool Fighter_PlayContact(struct SharedPlayer *player, const char *cue) {
    return Fighter_PlayCue(player, cue);
}

void Fighter_PlaySelect(int number) {
    (void)fprintf(stderr, "a match without packs chose character %d\n", number);
    abort();
}

void Fighter_SeesTarget(const struct SharedPlayer *player) {
    (void)player;
}

void Fighter_SoundReset(void) {}

void Fighter_SoundStep(void) {}

bool Fighter_KeepsGibBurst(const struct SharedPlayer *player) {
    (void)player;
    return true;
}

bool Fighter_Ready(int number) {
    (void)fprintf(stderr, "a match without packs asked for the look of character %d\n", number);
    abort();
}

bool Fighter_PortraitReady(int number, int seat) {
    (void)seat;
    return Fighter_Ready(number);
}

bool Fighter_WheelReady(int number) {
    return Fighter_Ready(number);
}

void Fighter_LeavePortrait(int seat) {
    (void)fprintf(stderr, "a match without packs took down the picture of seat %d\n", seat);
    abort();
}

void Fighter_DrawPortrait(int number, int seat, float turn) {
    (void)turn;
    (void)fprintf(stderr, "a match without packs drew the picture of character %d for seat %d\n",
                  number, seat);
    abort();
}

/* Weak, so a test with its own fatal exit keeps it. */
__attribute__((weak)) void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "fatal: %s\n", format);
    abort();
}
