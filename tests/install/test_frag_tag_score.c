/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "TYPES.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/NATIVE_OPTIONS.H"
#include <stdint.h>
#include <stdio.h>

Shared_Game g_gameSettings;
static int compatibility;

static struct {
    struct SubActor score;
    ActorNode bot;
    Round round;
} arena;

#if __SIZEOF_POINTER__ > 4
u32 n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host) return 0;
    if (a >= b && a < b + sizeof(arena)) return 0x80100000u + (u32)(a - b);
    return (u32)a;
}
void *n64c_guest_pointer(u32 word)
{
    if (!word) return NULL;
    if (word >= 0x80100000u && word < 0x80100000u + (u32)sizeof(arena))
        return (void *)((uintptr_t)&arena + (word - 0x80100000u));
    return (void *)(uintptr_t)word;
}
#endif

int NativeOptions_FragTagBug(void) { return compatibility; }
int NativeHarness_TakeRoundEnd(int kind) { (void)kind; return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
int Cinema_IsSequenceInWindow(void) { return 0; }
extern s32 Player_CheckScoreLimit(Round *round);

int main(void) {
    arena.score.score = 0;
    arena.bot.kind = 4;
    GUEST_SET(arena.bot.scores, &arena.score);
    GUEST_SET(arena.round.players, &arena.bot);
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.mode = 0;
    g_gameSettings.counters.humanWon = 1;
    if (Player_CheckScoreLimit(&arena.round) || !g_gameSettings.counters.humanWon) {
        fprintf(stderr, "The fixed rule lost a recorded co-op Frag Tag win.\n");
        return 1;
    }
    compatibility = 1;
    if (Player_CheckScoreLimit(&arena.round) || g_gameSettings.counters.humanWon) {
        fprintf(stderr, "The original rule did not reproduce the bot overwriting the win.\n");
        return 1;
    }
    g_gameSettings.counters.teams = 1;
    g_gameSettings.counters.humanWon = 1;
    if (Player_CheckScoreLimit(&arena.round) || !g_gameSettings.counters.humanWon) {
        fprintf(stderr, "The original rule did not preserve the team zero-limit guard.\n");
        return 1;
    }
    return 0;
}
