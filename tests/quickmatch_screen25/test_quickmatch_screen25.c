/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickmatch through screen 25 to the match start. The real Frontend_StartQuickmatch and the real options image transition
 * run. Everything around them is a stub that writes its name to a log, so the test reads the order the game takes:
 * Quickmatch opens no scenario setup: it commits the rolled arena itself and opens Screen 25, which lays itself out as
 * the host's declarative notice, stays visible on confirm and starts the canonical whoosh transition immediately
 * without closing the panel first, and keeps the notice up until archive buffer release. Quickmatch releases no options
 * scene and no selection indicators, which a setup built match does. Multiplayer, Trials, and every other entry into
 * Screen 25 raise the same notice, but only Quickmatch sounds and sweeps its entry.
 * Only Quickmatch keeps its intro overlay and returns to the main menu on exit. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "PORT/QUICKMATCH.H"

extern void Frontend_StartQuickmatch(void);
extern void Frontend_StartQuickmatchPlayers(int humans);
extern s32 Menu_CreateOptionsImageTransition(void);
extern s32 Menu_DestroyOptionsImageTransition(void);
extern s32 Menu_HandleOptionsTransitionRequest(void *first, void *second, u32 event, s32 value);
extern s32 Menu_StartOptionsImageTransition(void);
extern s32 Menu_DrawOptionsImageTransition(s32 unused0, s32 unused1, s32 event);

enum { LOG_CAPACITY = 4096 };
static char call_log[LOG_CAPACITY];
static int image_state;
static int match_started;
static s32 mode_after_match = -1;
static s32 last_screen;
static int mock_enhanced_menus = 0;

int n64c_enhanced_menus(void) { return mock_enhanced_menus; }

static void note(const char *name)
{
    if (call_log[0]) strncat(call_log, ",", LOG_CAPACITY - strlen(call_log) - 1);
    strncat(call_log, name, LOG_CAPACITY - strlen(call_log) - 1);
}

/* The game's data that the two files read. */
#undef g_localPlayerProfiles
_Alignas(Profile) unsigned char g_localPlayerProfiles[4 * sizeof(Profile)];
s8 g_profileSlotEnabledFlags[4 * sizeof(Profile)];
s32 g_currentStagePreset;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_playModeMenuState;
N64cGuestPtr g_optionsImageTransition;
#else
void *g_playModeMenuState;
s32 *g_optionsImageTransition;
#endif
Shared_Game g_gameSettings;
Shared_World g_world;

static struct Model quickmatch_models[4];
void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind)
{
    (void)world;
    assert(selection == 11);
    if (modelKind >= 11 && modelKind <= 14) {
        return &quickmatch_models[modelKind - 11];
    }
    return NULL;
}

#if __SIZEOF_POINTER__ > 4
static const void *guest_table[64];
static unsigned guest_table_count;
void *n64c_guest_pointer(u32 word)
{
    if (word < 0x80010000u || (word & 3u)) return NULL;
    unsigned idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
#endif

static int bot_characters[3];
static int bot_character_count;

/* Quickmatch's draw. */
int NativeQuickMatch_Roll(NativeQuickMatchSetup *setup, int (*arena_count)(int kind))
{
    (void)arena_count;
    memset(setup, 0, sizeof *setup);
    setup->kind = 1;
    setup->arena = 2;
    setup->bots = 3;
    setup->skill = 2;
    setup->characters[0] = 11;
    setup->characters[1] = 12;
    setup->characters[2] = 13;
    setup->characters[3] = 14;
    memset(setup->weapons, 1, sizeof setup->weapons);
    return 1;
}
void NativeQuickMatch_LogPlayer(int character, int variant, const NativeQuickMatchSetup *setup)
{
    (void)character; (void)variant; (void)setup;
}
void NativeQuickMatch_ClearIntroOverlay(void) { note("clear-quick-intro"); }
static int (*registered_melee_reader)(int character);
void NativeQuickMatch_SetCharacterData(int (*melee_only)(int character)) { registered_melee_reader = melee_only; }
static int noted_humans;
void NativeQuickMatch_NoteHumans(int humans) { noted_humans = humans; }
int NativeQuickMatch_Shuffle(NativeQuickMatchSetup *setup, int (*arena_count)(int kind), int *humans)
{
    *humans = noted_humans;
    return NativeQuickMatch_Roll(setup, arena_count);
}
int ScenarioSetup_GetCategoryEntryCount(int index) { (void)index; return 5; }

static int cup_category = 7;
void ScenarioSetup_SetCupCategory(int category) { cup_category = category; }
/* The arena list entry of a match type, as the catalogue maps it: a distinct value per kind and entry. */
s32 ScenarioSetup_ResolveArenaFromSelection(s32 kind, s32 selection) { return kind * 100 + selection; }
static s32 stage_kind = -1, stage_arena = -1;
void Random_SetSelectedStage(s32 kind, s32 arena)
{
    stage_kind = kind;
    stage_arena = arena;
    note("stage");
}
static int boot_stops;
long long n64c_boot_missing(const char *symbol)
{
    (void)symbol;
    ++boot_stops;
    return 0;
}
static int bot_randomize_count;
static int bot_seat_calls;
static int last_roll_bots;
void Join_ResetJoinRequestEntries(void) {}
void Join_RandomizeJoinRequestEntries(s32 count, s32 level)
{
    (void)level;
    last_roll_bots = count;
}
void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count)
{
    s32 i;
    bot_character_count = count;
    for (i = 0; i < count && i < 3; ++i) {
        bot_characters[i] = characters[i];
    }
}
void Join_SeatJoinRequests(void)
{
    note("seat");
    bot_randomize_count = last_roll_bots;
    ++bot_seat_calls;
}
void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *record) { (void)record; }
void Player_InitializeProfileSlot(s32 slot) { (void)slot; }

/* The scene and the transition's collaborators. */
void Menu_InitializeOptionsScene(void) { note("scene-init"); }
void Menu_ReleaseOptionsScene(void) { note("scene-release"); }
void SmXlate_SwitchScreen(s32 id)
{
    last_screen = id;
    assert(id == 25);
    note("switch-25");
}
/* Screen 25's archive page, as the screen manager holds it while the screen is open. */
static int screen25_page;
void *Node_GetScreenData(s32 id)
{
    assert(id == 25);
    return &screen25_page;
}
void NativeOptions_LayoutRumbleNotice(void *screen)
{
    assert(screen == &screen25_page);
    note("notice-layout");
}
static int notice_steps;
void NativeOptions_StepRumbleNotice(void) { ++notice_steps; }
void NativeOptions_ReleaseRumbleNotice(void) { note("notice-release"); }
void Frontend_ResetMainMenuWhoosh(void) {}
void ScenarioSetup_ResetSelectionIndicators(void) { note("indicators"); }
void Cinema_ReleaseSequenceContext(void) { note("cinema-release"); }
void Tsmos_ActivateControllerState(void) { note("activate"); }
void Tsmos_DeactivateControllerState(void) { note("deactivate"); }
void MarkMenuEventHandled(void) { note("handled"); }
void *Cache_AllocateMemory(s32 size)
{
    static s32 block[16];
    assert(size <= (s32)sizeof block);
    return block;
}
void Cache_FreeMemory(void *block) { (void)block; }
void Frontend_InitMenuImage(s32 *record, s32 a, s32 b, s32 c, s32 d)
{
    (void)record; (void)a; (void)b; (void)c; (void)d;
    image_state = 0;
}
s32 Frontend_GetMenuImageState(s32 *record) { (void)record; return image_state; }
void Frontend_StartMenuImageTransition(s32 *record)
{
    (void)record;
    image_state = 1;
    note("image-start");
}
static s32 __attribute__((unused)) last_sound = -1;
s32 SoundElement_PlayFlatSound(s32 id)
{
    last_sound = id;
    note("sound");
    return 0;
}
static s32 last_draw_image = -1, last_draw_frame = -1;
void Frontend_DrawMenuImage(s32 *record)
{
    last_draw_image = record[0];
    last_draw_frame = record[5];
    note("image-draw");
}
void Frontend_AdvanceMenuImageTransition(s32 *record)
{
    (void)record;
    image_state = 2;
    note("image-advance");
}
void Stage_StartConfiguredMatch(void)
{
    match_started = 1;
    note("match-start");
}
void Control_SetControllerMode(s32 mode)
{
    mode_after_match = mode;
    note("mode");
}

enum { WHOOSH_SOUND = 3715, WHOOSH_IMAGE = 103, SWEEP_FRAMES = 13 };

/* Runs the 13 draw passes of the sweep that opens the Quickmatch notice, and keeps the call log as it was. */
static void finish_entry_sweep(void)
{
    const size_t keep = strlen(call_log);
    for (int i = 0; i < SWEEP_FRAMES; ++i) Menu_DrawOptionsImageTransition(0, 0, 1);
    call_log[keep] = '\0';
}

/* The row that opens the notice whooshes once: sound 3715 once, image 103 swept from solid frame 12 back to frame 0 by
 * 13 draw passes with no match started, a press during the sweep waiting for its end, then one more whoosh at the
 * press on the notice. A Create with no Quickmatch origin sounds and sweeps nothing. */
static void quickmatch_entry_whoosh(void)
{
    int sounds = 0;
    mock_enhanced_menus = 1;
    call_log[0] = '\0';
    image_state = 0;
    match_started = 0;
    last_sound = -1;
    Frontend_StartQuickmatch();
    Menu_CreateOptionsImageTransition();
    for (const char *at = call_log; (at = strstr(at, "sound")) != NULL; ++at) ++sounds;
    assert(sounds == 1 && last_sound == WHOOSH_SOUND);
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    for (int i = 0; i < SWEEP_FRAMES; ++i) {
        Menu_StartOptionsImageTransition(); /* a press during the sweep waits */
        assert(image_state == 0 && !match_started);
        Menu_DrawOptionsImageTransition(0, 0, 1);
        assert(last_draw_image == WHOOSH_IMAGE && last_draw_frame == SWEEP_FRAMES - 1 - i);
        assert(image_state == 0 && !match_started);
    }
    Menu_DrawOptionsImageTransition(0, 0, 1); /* the sweep is over: a pass draws nothing while no confirm runs */
    assert(last_draw_frame == 0);
    assert(notice_steps == SWEEP_FRAMES + 1); /* the notice panel takes one menu tick on every draw event */
    sounds = 0;
    for (const char *at = call_log; (at = strstr(at, "sound")) != NULL; ++at) ++sounds;
    assert(sounds == 1);
    Menu_StartOptionsImageTransition(); /* the waiting press now runs the confirm whoosh */
    assert(image_state == 1 && strstr(call_log, "image-start") != NULL);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(match_started);
    Menu_DestroyOptionsImageTransition();

    call_log[0] = '\0';
    Menu_CreateOptionsImageTransition(); /* no Quickmatch origin now */
    assert(strstr(call_log, "sound") == NULL);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(strstr(call_log, "image-draw") == NULL);
    Menu_DestroyOptionsImageTransition();
    match_started = 0;
    image_state = 0;
    mock_enhanced_menus = 0;
    call_log[0] = '\0';
}

int main(void)
{
    quickmatch_entry_whoosh();
    /* Character 11..14 default loadouts: melee at slot 0, bullet weapons at slots 1..2,
     * explosive at slot 4, energy at slots 5..6. */
    {
        static const s32 base_slots[8] = {1219, 1224, 1225, 0, 1230, 1227, 1228, 0};
        for (int c = 0; c < 4; ++c) {
            memcpy(quickmatch_models[c].slots, base_slots, sizeof base_slots);
        }
    }
    /* Seed a stale weapon entry that Quickmatch must clear before filling the rolled character's loadout. */
    g_gameSettings.playerSettings[0].weapons[15] = 1;
    g_gameSettings.playerSettings[0].pad62[15] = 6;

    /* 1. Original mode (enhanced=0) Quickmatch path: manual screen 25 whoosh, then match start. */
    mock_enhanced_menus = 0;
    Frontend_StartQuickmatch();
    assert(last_screen == 25);
    /* The draw reads the character data: a model whose slots hold melee weapons alone is melee only. */
    assert(registered_melee_reader != NULL && !registered_melee_reader(11) && !registered_melee_reader(99));
    {
        s32 saved[8];
        memcpy(saved, quickmatch_models[1].slots, sizeof saved);
        memset(quickmatch_models[1].slots, 0, sizeof saved);
        assert(!registered_melee_reader(12)); /* no weapon at all is not melee only */
        quickmatch_models[1].slots[0] = WEAPON_MODEL_ID_BASE + 1; /* the raptor claw */
        assert(registered_melee_reader(12));
        quickmatch_models[1].slots[2] = WEAPON_MODEL_ID_BASE + 5; /* and a ranged weapon */
        assert(!registered_melee_reader(12));
        memcpy(quickmatch_models[1].slots, saved, sizeof saved);
    }
    assert(!strcmp(call_log, "seat,stage,switch-25"));
    assert(cup_category == -1 && stage_kind == 1 && stage_arena == 102);
    assert(g_gameSettings.controllerMode == 0);
    assert(g_gameSettings.playerSettings[0].character == 11);
    assert(g_gameSettings.playerSettings[0].weapons[15] == 0);
    assert(g_gameSettings.playerSettings[0].weapons[0] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[0] == 0);
    assert(g_gameSettings.playerSettings[0].weapons[5] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[5] == 1);
    assert(g_gameSettings.playerSettings[0].weapons[6] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[6] == 2);
    assert(g_gameSettings.playerSettings[0].weapons[11] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[11] == 4);
    assert(g_gameSettings.playerSettings[0].weapons[8] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[8] == 5);
    assert(g_gameSettings.playerSettings[0].weapons[9] == 1 && (u8)g_gameSettings.playerSettings[0].pad62[9] == 6);
    assert(bot_character_count == 3);
    assert(bot_characters[0] == 12 && bot_characters[1] == 13 && bot_characters[2] == 14);
    assert(g_gameSettings.firstMultiplayerWeaponEnabled == 1);
    {
        int i;
        for (i = 0; i < 9; ++i) {
            assert(g_gameSettings.menuToggles[i] == 1);
        }
    }

    Menu_CreateOptionsImageTransition();

    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1);
    assert(!match_started);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(match_started && mode_after_match == 1);
    assert(!strcmp(call_log,
                   "seat,stage,switch-25,notice-layout,sound,handled,activate,deactivate,"
                   "image-start,image-draw,image-advance,match-start,mode"));
    /* Destroy keeps the page 4 block alive for child destroy traversal. */
    call_log[0] = '\0';
    Menu_DestroyOptionsImageTransition();
    assert(!strcmp(call_log, ""));

    /* 2. Normal multiplayer setup path after Quickmatch: raises the same host notice, tears down cinema/indicators, and
     * clears the Quickmatch intro. */
    call_log[0] = '\0';
    match_started = 0;
    mode_after_match = -1;
    g_gameSettings.controllerMode = 0;
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1);
    assert(!match_started);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(match_started && mode_after_match == 1);
    assert(!strcmp(call_log,
                   "notice-layout,handled,activate,deactivate,cinema-release,indicators,image-start,"
                   "image-draw,image-advance,clear-quick-intro,scene-release,match-start,mode"));
    call_log[0] = '\0';
    Menu_DestroyOptionsImageTransition();
    assert(!strcmp(call_log, ""));

    /* 3. Multi human Quickmatch: H humans plus 4 minus H bots (total 4 combatants) for H in 1..4. */
    for (int humans = 1; humans <= 4; ++humans) {
        bot_randomize_count = 0;
        bot_seat_calls = 0;
        last_roll_bots = -1;
        Frontend_StartQuickmatchPlayers(humans);
        assert(last_screen == 25);
        assert(g_gameSettings.controllerMode == 0 && g_gameSettings.local == 1);
        for (int i = 0; i < 4; ++i) {
            if (i < humans) {
                assert(g_gameSettings.playerSettings[i].enabled == 1);
                assert(g_gameSettings.playerSettings[i].locked == 0);
                assert(g_gameSettings.playerSettings[i].slot == i);
            } else {
                assert(g_gameSettings.playerSettings[i].enabled == 0);
            }
        }
        if (humans < 4) {
            assert(bot_seat_calls == 1 && bot_randomize_count == 4 - humans);
        } else {
            assert(bot_seat_calls == 0 && bot_randomize_count == 0);
        }
    }
    /* 3b. A human count outside 1 to 4 is a caller fault: it stops with a name and starts no match. */
    for (int humans = 0; humans <= 5; humans += 5) {
        const int stops_before = boot_stops;
        last_screen = -1;
        Frontend_StartQuickmatchPlayers(humans);
        assert(boot_stops == stops_before + 1 && last_screen == -1);
    }
    /* 4. Enhanced Edition (enhanced=1, live play): Quickmatch never auto-closes screen 25. Repeated start ticks
     * activate prompt input and stay on the Rumble Pak screen until the player confirms (event 3 value 0xB), then
     * immediately run the canonical whoosh transition without closing the panel first and start the match. */
    mock_enhanced_menus = 1;
    call_log[0] = '\0';
    image_state = 0;
    match_started = 0;
    mode_after_match = -1;
    Frontend_StartQuickmatch();
    assert(last_screen == 25);
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_StartOptionsImageTransition();
    assert(image_state == 0 && !match_started);
    Menu_StartOptionsImageTransition();
    assert(image_state == 0 && !match_started);
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1 && !match_started);
    /* A tick while the transition is in flight is a no-op. */
    Menu_StartOptionsImageTransition();
    assert(image_state == 1 && !match_started);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(match_started && mode_after_match == 1);
    assert(image_state == 2);
    assert(!strcmp(call_log,
                   "seat,stage,switch-25,notice-layout,sound,activate,activate,handled,activate,deactivate,"
                   "image-start,image-draw,image-advance,match-start,mode"));

    /* 4b. Early destroy of Quickmatch Screen 25 clears Quickmatch notice state cleanly so a following standard flow
     * does not inherit the basic menu layout. */
    call_log[0] = '\0';
    Frontend_StartQuickmatch();
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_DestroyOptionsImageTransition();
    assert(!strcmp(call_log, "seat,stage,switch-25,notice-layout,sound"));

    /* 5. Enhanced Edition (enhanced=1, live play): canonical multiplayer setup raises the host notice, waits for screen
     * 25 confirm, then runs the canonical whoosh transition and releases the options scene. */
    call_log[0] = '\0';
    image_state = 0;
    match_started = 0;
    mode_after_match = -1;
    g_gameSettings.controllerMode = 0;
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_StartOptionsImageTransition();
    assert(image_state == 0 && !match_started);
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1 && !match_started);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(match_started && mode_after_match == 1);
    assert(image_state == 2);
    assert(!strcmp(call_log,
                   "notice-layout,activate,handled,activate,deactivate,cinema-release,indicators,image-start,"
                   "image-draw,image-advance,clear-quick-intro,scene-release,match-start,mode"));
    call_log[0] = '\0';
    Menu_DestroyOptionsImageTransition();
    assert(!strcmp(call_log, ""));

    /* 6. Trials (controllerMode 1 and 2): raises the same host notice, skips multiplayer cinema/indicator teardown, and
     * starts the match through the canonical whoosh transition. */
    for (int trial_mode = 1; trial_mode <= 2; ++trial_mode) {
        call_log[0] = '\0';
        image_state = 0;
        match_started = 0;
        mode_after_match = -1;
        g_gameSettings.controllerMode = (s8)trial_mode;
        Menu_CreateOptionsImageTransition();
        finish_entry_sweep();
        Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
        Menu_StartOptionsImageTransition();
        assert(image_state == 1 && !match_started);
        Menu_DrawOptionsImageTransition(0, 0, 1);
        assert(match_started && mode_after_match == 1 && image_state == 2);
        assert(!strcmp(call_log,
                       "notice-layout,handled,activate,deactivate,image-start,image-draw,image-advance,"
                       "clear-quick-intro,scene-release,match-start,mode"));
        call_log[0] = '\0';
        Menu_DestroyOptionsImageTransition();
        assert(!strcmp(call_log, ""));
    }

    /* 7. The Quickmatch exit case. A Quickmatch match leaves for the main menu (screen 3) once, a normal multiplayer
     * match keeps the screen select (screen 20), and a Quickmatch origin the exit never read dies at the next match. */
    mock_enhanced_menus = 0;
    Frontend_StartQuickmatch();
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(Menu_ResolveMatchExitScreen(15) == 15); /* a screen that is not the screen select never reads the origin */
    assert(Menu_ResolveMatchExitScreen(20) == 3);  /* Quickmatch returns to the main menu */
    assert(Menu_ResolveMatchExitScreen(20) == 20); /* and the exit cleared the origin */

    Menu_CreateOptionsImageTransition();

    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(Menu_ResolveMatchExitScreen(20) == 20); /* a normal multiplayer match keeps the screen select */

    Frontend_StartQuickmatch();
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    Menu_DrawOptionsImageTransition(0, 0, 1);
    /* The Quickmatch match ended some other way, so its origin is still set. The next normal match start clears it. */
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(Menu_ResolveMatchExitScreen(20) == 20);

    /* Enhanced Edition waits for screen 25 confirm and still sets and clears the Quickmatch exit origin. */
    mock_enhanced_menus = 1;
    Frontend_StartQuickmatch();
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_StartOptionsImageTransition();
    assert(image_state == 0);
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(Menu_ResolveMatchExitScreen(20) == 3);
    Menu_CreateOptionsImageTransition();
    finish_entry_sweep();
    Menu_StartOptionsImageTransition();
    assert(image_state == 0);
    Menu_HandleOptionsTransitionRequest(NULL, NULL, 3u << 16, 11);
    Menu_StartOptionsImageTransition();
    assert(image_state == 1);
    Menu_DrawOptionsImageTransition(0, 0, 1);
    assert(Menu_ResolveMatchExitScreen(20) == 20);

    puts("quickmatch screen 25 order ok");
    return 0;
}
