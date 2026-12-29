/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a pack character is heard with as it moves: the real watcher and the real voice over a fake match and a fake pack. */
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/GAME_AUDIO.H"
#include "assets/pack_cast.h"
#include "audio/s_events.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

enum { STANDS = 2, WALKS = 3, RISES = 5, FALLS = 6, SWIMS = 12, IN_WATER = 0x1000 };

double g_tickSeconds = 1.0 / 30.0;
float g_playerWalkingStepInterval = 6.0f, g_playerWalkingStepSpeedThreshold = 5.12f;
GameSession g_gameSession;

static Pack_Character s_character = {.id = "scout", .pack = "fixture"};
static bool s_speaks, s_shoots;
static char s_heard[256]; /* the names of the cues, each behind a space */

/** Notes the name of a cue behind those heard before. */
static void hear(const char *cue) {
    const size_t at = strlen(s_heard);
    const int length = snprintf(s_heard + at, sizeof s_heard - at, " %s", cue);
    Test_Check(length > 0 && (size_t)length < sizeof s_heard - at, "the names fit");
}

const Pack_Character *Pack_CastByNumber(int number) {
    return number == PACK_CHARACTER_FIRST ? &s_character : NULL;
}
int Fighter_Number(const Shared_PlayerSettingsRecord *record) {
    return PACK_CHARACTER_FIRST + record->look - 1;
}
bool S_PackQuipOf(const char *pack, const char *owner, S_PackQuip *out) {
    Test_Check(strcmp(pack, "fixture") == 0 && strcmp(owner, "scout") == 0, "the quip of the look");
    *out = (S_PackQuip){.chance = 1.0f, .cooldown = 60.0f};
    return s_speaks;
}
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    return kind == S_OWNER_CHARACTER && strcmp(cue, "select") == 0 ? 77 : 0;
}
uint32_t G_SoundFlat(uint32_t cue) {
    Test_Check(cue == 77, "the select line of the pack");
    hear("select");
    return 1;
}
bool Fighter_PlayCue(SharedPlayer *player, const char *cue) {
    (void)player;
    hear(cue);
    return true;
}
bool Fighter_Shoots(const SharedPlayer *player) {
    (void)player;
    return s_shoots;
}
int Runner_BotPilot(void) {
    return 0;
}
MoTechRng *Com_RngLocal(Com_RngModule module) {
    static MoTechRng random;
    Test_Check(module == COM_RNG_QUIP, "a draw of its own, which leaves the match alone");
    return &random;
}
void G_Fatal(const char *format, ...) {
    (void)format;
    Test_Check(0, "no player without a seat");
}

/** Runs ticks and tells whether exactly these cues were heard. */
static bool hears(int ticks, const char *cues) {
    s_heard[0] = '\0';
    while (ticks-- > 0)
        Fighter_SoundStep();
    return strcmp(s_heard, cues) == 0;
}

/** As hears, for a player that sees its target in each tick. */
static bool sees_and_hears(const SharedPlayer *player, int ticks, const char *cues) {
    s_heard[0] = '\0';
    while (ticks-- > 0) {
        Fighter_SeesTarget(player);
        Fighter_SoundStep();
    }
    return strcmp(s_heard, cues) == 0;
}

int main(void) {
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    player.record = &record;
    player.health = 100;
    player.onGround = 1;
    player.actionState = WALKS;
    player.verticalSpeed = 10.0f;
    g_gameSession.menu[0].m_ActiveList.head = &player;

    Test_Check(hears(60, ""), "a base character makes the sounds of the game alone");
    record.look = 1;
    Test_Check(hears(30, " footstep footstep"), "a step each 0.4 seconds, the pace of the cartridge");
    player.verticalSpeed = 1.0f;
    Test_Check(hears(60, ""), "a creep is silent");
    player.actionState = RISES;
    Test_Check(hears(1, " jump"), "a jump");
    player.actionState = FALLS;
    Test_Check(hears(20, ""), "and its fall");
    player.actionState = STANDS;
    Test_Check(hears(20, " land"), "a landing");
    player.actionState = RISES;
    Test_Check(hears(5, " jump"), "a jump into the water");
    player.actionState = SWIMS;
    player.actor.motionState = IN_WATER;
    Test_Check(hears(20, ""), "ends in the splash that its state plays");
    player.actor.motionState = 0;
    player.actionState = STANDS;
    s_shoots = true;
    Test_Check(hears(30, " attack"), "a burst is one attack");
    s_shoots = false;

    s_speaks = true;
    Test_Check(sees_and_hears(&player, 30, ""), "a human never says a quip");
    player.computerControlled = 1;
    record.locked = 1;
    Test_Check(sees_and_hears(&player, 30, " quip"), "a bot says it once as its target comes in sight");
    Test_Check(hears(90, "") && sees_and_hears(&player, 30, ""), "and not again before its cooldown is over");
    Fighter_SoundReset();
    s_speaks = false;
    Test_Check(sees_and_hears(&player, 30, ""), "a fighter without a quip says none");

    s_heard[0] = '\0';
    Fighter_PlaySelect(PACK_CHARACTER_FIRST);
    Test_Check(strcmp(s_heard, " select") == 0, "the line of a chosen fighter");
    puts("fighter_sound ok");
    return 0;
}
