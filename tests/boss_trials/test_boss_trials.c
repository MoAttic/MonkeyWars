/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boss fights over the real game library: a launch seats a new player and picks a character that meets the boss, the
 * stage places the boss with its state, the Bastille shield breaks, stuns and comes back, Tal Set falls three times and a
 * won boss trial records its award. The preset pack, the match start and the seating of an opponent are stand ins. */
#include <string.h>

#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/BOSS_STATE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "PORT/BOSS_GAUGES.H"
#include "PORT/RUNNER_MATCH.H"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

extern void Player_InitializeProfiles(void);
extern int Playerai_BeginRoundEnd(char *pool);

static int s_starts, s_control_mode, s_seated, s_meets_first, s_boss_kind, s_side_first;
static Preset s_preset;

/** A trial outside the main line, which only characters from s_side_first on have in their tree. */
enum { SIDE_TRIAL = 7 };

/* The preset of a level: characters from s_meets_first on meet the boss. The first trial links to the boss trials for
 * every character and to the side trial for the characters that have it. */
Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column)
{
    (void)row;
    memset(&s_preset, 0, sizeof s_preset);
    s_preset.opponents[0][0] = (u8)(column >= s_meets_first ? s_boss_kind : 1);
    if (key == 0) {
        static const u8 bosses[] = {4 + 1, 9 + 1, 22 + 1, 35 + 1};
        memcpy(s_preset.header, bosses, sizeof bosses);
    } else if (key == 4 && column >= s_side_first) {
        s_preset.header[0] = SIDE_TRIAL + 1;
    }
    return &s_preset;
}

void Stage_StartConfiguredMatch(void)
{
    s_starts++;
}

void Control_SetControllerMode(s32 mode)
{
    s_control_mode = mode;
}

s32 Random_AddStageOpponent(u8 *opponent)
{
    (void)opponent;
    return ++s_seated;
}

/** Places one opponent of a kind as the stage start does. */
static void place(int kind)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_preset, 0, sizeof s_preset);
    s_preset.opponents[0][0] = (u8)kind;
    g_currentStagePreset = &s_preset;
    g_gameSettings.counters.m_nTalsetLives = 2;
    s_seated = 0;
    Stage_PlaceStageOpponents();
}

static void launches(void)
{
    static const struct {
        int trial, kind;
    } bosses[] = {{4, BOSS_KIND_BASTILLE}, {9, BOSS_KIND_MANTID}, {22, BOSS_KIND_SYMBIONT}, {35, BOSS_KIND_TALSET}};

    for (size_t i = 0; i < sizeof bosses / sizeof bosses[0]; ++i) {
        Test_Check(Boss_KindOfLevel(bosses[i].trial) == bosses[i].kind, "each boss level has its boss");
        Player_InitializeProfiles();
        memset(&g_gameSettings, 0, sizeof g_gameSettings);
        g_gameSettings.playerSettings[3].enabled = 1;
        s_boss_kind = bosses[i].kind;
        s_meets_first = 2;
        s_starts = s_control_mode = 0;
        Test_Check(Frontend_StartTrial(bosses[i].trial, -1, 1) == 1 && s_starts == 1 && s_control_mode == 1,
                   "a boss launch starts the match");
        Test_Check(g_gameSettings.controllerMode == 1 && g_gameSettings.playerSettings[0].enabled == 1 &&
                       g_gameSettings.playerSettings[0].character == 2 && !g_gameSettings.playerSettings[3].enabled,
                   "one player is seated as the first character that meets the boss");
        Test_Check(g_selectedLevelId == bosses[i].trial && g_trialCatalogue.selection == bosses[i].trial,
                   "the trial of the boss is selected");
        Test_Check(g_localPlayerProfiles[0].fresh != 0, "the seated player belongs to no card");
    }

    s_boss_kind = BOSS_KIND_BASTILLE;
    s_meets_first = 2;
    s_starts = 0;
    Test_Check(Frontend_StartTrial(4, 1, 1) == 0 && s_starts == 0, "a character that meets no boss is refused");
    Test_Check(Frontend_StartTrial(4, 1, 0) == 1 && s_starts == 1 && g_gameSettings.playerSettings[0].character == 1,
               "the trial command takes that character");
    Test_Check(Frontend_StartTrial(0, -1, 0) == 1 && g_gameSettings.playerSettings[0].character == 0 &&
                   g_selectedLevelId == 0,
               "a plain trial starts with the first character");
    s_side_first = 3;
    Test_Check(Frontend_StartTrial(SIDE_TRIAL, -1, 0) == 1 && g_gameSettings.playerSettings[0].character == 3,
               "auto takes the first character whose tree holds the trial");
    s_starts = 0;
    Test_Check(Frontend_StartTrial(SIDE_TRIAL, 1, 0) == 0 && s_starts == 0,
               "a character whose tree lacks the trial is refused");
    s_side_first = TRIAL_CATALOGUE_COUNT;
    Test_Check(Frontend_StartTrial(SIDE_TRIAL, -1, 0) == 0 && s_starts == 0, "a trial no tree holds is refused");
    s_meets_first = 11;
    s_starts = 0;
    Test_Check(Frontend_StartTrial(4, -1, 1) == 1 && g_gameSettings.playerSettings[0].character == 15,
               "auto passes over the four boss characters");
    s_starts = 0;
    Test_Check(Frontend_StartTrial(36, -1, 0) == 0 && Frontend_StartTrial(-1, -1, 0) == 0 && s_starts == 0,
               "a trial outside the arenas is refused");
}

static void placement(void)
{
    const CGameStatus *counters = &g_gameSettings.counters;
    const Shared_PlayerSettingsRecord *boss = &g_gameSettings.playerSettings[1];

    place(BOSS_KIND_BASTILLE);
    Test_Check(counters->enabled == 1 && boss->controlMode == 2 && counters->m_nBastilleShield == BOSS_SHIELD_FULL &&
                   counters->m_nBastilleTimer == -1,
               "Bastille arrives with a full shield and no stun");
    place(BOSS_KIND_MANTID);
    Test_Check(counters->enabled == 1 && boss->controlMode == 1, "the Mantid fight is on");
    place(BOSS_KIND_SYMBIONT);
    Test_Check(counters->enabled == 1 && boss->controlMode == 1, "the Symbiont fight is on");
    place(BOSS_KIND_TALSET);
    Test_Check(counters->enabled == 1 && boss->controlMode == 1 && counters->m_nTalsetLives == 0,
               "Tal Set arrives with no falls");
}

static void bastille(void)
{
    CGameStatus *counters = &g_gameSettings.counters;
    static const struct {
        int team, ticks;
    } stuns[] = {{0, 75}, {1, 60}, {2, 60}};

    for (size_t i = 0; i < sizeof stuns / sizeof stuns[0]; ++i) {
        place(BOSS_KIND_BASTILLE);
        Test_Check(!Boss_BastilleStunTick(counters) && !Boss_BastilleRestore(counters, 1), "a whole shield has no stun");
        Test_Check(!Boss_BastilleHit(counters, stuns[i].team, 40 * 256) && counters->m_nBastilleShield == 60,
                   "a hit drains the shield by its damage");
        Test_Check(Boss_BastilleHit(counters, stuns[i].team, 90 * 256) && counters->m_nBastilleShield == 0 &&
                       counters->m_nBastilleTimer == stuns[i].ticks,
                   "the hit that empties it starts the stun");
        for (int tick = 0; tick < stuns[i].ticks; ++tick) {
            Test_Check(Boss_BastilleStunTick(counters), "every tick of the stun holds the boss");
            Test_Check(tick == stuns[i].ticks - 1 || !Boss_BastilleRestore(counters, 1), "no shield during the stun");
        }
        Test_Check(!Boss_BastilleRestore(counters, 0) && counters->m_nBastilleShield == 0,
                   "a dead boss gets no shield back");
        Test_Check(Boss_BastilleRestore(counters, 1) && counters->m_nBastilleShield == BOSS_SHIELD_FULL &&
                       counters->m_nBastilleTimer == -1 && !Boss_BastilleRestore(counters, 1),
                   "the shield comes back once, full");
    }
}

/** Ends a round with one boss in the match and both gauges part way, as after a burst, then hands over to the results. */
static void end_round(SharedPlayer *boss, int shown)
{
    static CPlayerPool pool;
    memset(&pool, 0, sizeof pool);
    pool.m_ActiveList.head = pool.m_ActiveList.tail = boss;
    pool.m_ActiveList.count = 1;
    for (int i = 0; i < 2; i++) {
        g_gameSession.hud.bars[i].target = shown;
        g_gameSession.hud.bars[i].mover.handle = shown;
    }
    g_gameSettings.counters.state = 0;
    g_gameSettings.counters.elapsed = 1;
    boss->record->roundEnded = 1;
    Test_Check(Playerai_BeginRoundEnd((char *)&pool) == 1, "the round hands over to the results");
}

/** The results open in the frame a round ends, so the gauges must show what the boss has then. */
static void gauges(void)
{
    static SharedPlayer boss;
    CGameStatus *counters = &g_gameSettings.counters;
    const Bar *bars = g_gameSession.hud.bars;

    place(BOSS_KIND_BASTILLE);
    boss = (SharedPlayer){.record = &g_gameSettings.playerSettings[1]};
    boss.record->character = 11;
    counters->m_nBastilleShield = 0;
    end_round(&boss, 50);
    Test_Check(bars[1].mover.handle == 0 && bars[0].mover.handle == 0, "a Bastille that fell from half health shows none");

    boss.health = 100 * 256;
    counters->m_nBastilleShield = BOSS_SHIELD_FULL;
    end_round(&boss, 80);
    Test_Check(bars[1].mover.handle == 25 && bars[0].mover.handle == BOSS_SHIELD_FULL,
               "a Bastille the clock saved shows the health and shield it has");

    place(BOSS_KIND_TALSET);
    boss.record->character = 14;
    boss.health = 0;
    counters->m_nTalsetLives = BOSS_TALSET_LIVES;
    end_round(&boss, 33);
    Test_Check(bars[0].mover.handle == 0, "Tal Set after the last fall shows none");

    counters->enabled = 0;
    end_round(&boss, 40);
    Test_Check(bars[0].mover.handle == 40 && bars[1].mover.handle == 40, "a match with no boss leaves the gauges alone");
}

static void talset(void)
{
    CGameStatus *counters = &g_gameSettings.counters;

    place(BOSS_KIND_TALSET);
    Test_Check(Boss_TalsetFall(counters) && counters->m_nTalsetLives == 1, "the first fall");
    Test_Check(Boss_TalsetFall(counters) && counters->m_nTalsetLives == 2, "the second fall");
    Test_Check(!Boss_TalsetFall(counters) && counters->m_nTalsetLives == BOSS_TALSET_LIVES,
               "the third fall is the last");
}

static bool bit(const u8 *bits, int index)
{
    return (((unsigned)bits[index / 8] >> ((unsigned)index % 8U)) & 1U) != 0;
}

static void awards(void)
{
    static const struct {
        int level, badge, track;
    } bosses[] = {{4, 45, 0}, {9, 46, 1}, {22, 47, 2}, {35, 48, 3}};
    const Profile *player = &g_localPlayerProfiles[0];

    for (int mode = 1; mode <= 2; ++mode) {
        for (size_t i = 0; i < sizeof bosses / sizeof bosses[0]; ++i) {
            memset(&g_gameSettings, 0, sizeof g_gameSettings);
            memset(&s_preset, 0, sizeof s_preset);
            Player_InitializeProfiles();
            g_gameSettings.controllerMode = (u8)mode;
            g_gameSettings.counters.humanWon = 1;
            g_gameSettings.playerSettings[0].enabled = 1;
            g_selectedLevelId = bosses[i].level;
            g_currentStagePreset = &s_preset;
            g_localPlayerProfiles[0].player = 0;
            g_localPlayerProfiles[0].fresh = 1;
            Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "a won boss trial is recorded");
            if (mode == 1) {
                Test_Check(bit(player->achievementFlags, bosses[i].badge), "a one player win gives the boss badge");
            } else {
                Test_Check(bit(&player->trackFlags, bosses[i].track), "a two player win gives the boss milestone");
            }
        }
    }
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options a launch reads");
    Sys_EngineBind(engine);
    launches();
    placement();
    bastille();
    talset();
    gauges();
    awards();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
