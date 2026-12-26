/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sound cue dispatch, the screen message queue, tutorial layout and game text draw give the same
 * bytes over memory poisoned with 0xA5 and with 0x5A, at odd reference sizes and tick rates, and
 * other bytes for other inputs. */
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "COMMON/AIPROFILE.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/KILL_LINE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "RENDER/RANGENODE.H"
#include "SYSTEM/LIST.H"
#include "TYPES.H"
#include "motech/status.h"
#include "renderer/r_font.h"
#include "test_check.h"
#include "../test_text.h"

extern void Cinema_AddMessage(const char *goal);
extern void Cinema_ClearMessageCount(void);
extern void CCinema_DrawMessages(void);
extern void Camera_DrawAndAdvanceMessages(void *owner, GameplayCamera *racer);
extern void Camera_UpdateScreenMessages(struct ScreenMessageOwner *owner, GameplayCamera *pool);
extern CCameraText *Gsky_PostTargetedScreenMessage(void *owner, void *pool, u8 *text,
                                                   intptr_t target, f32 size);
extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern CCameraText *Sky_PostScreenMessage(void *owner, void *pool, u8 *text, s32 kind, f32 size,
                                          intptr_t target);
extern void Gsky_ActivateAllMessagePools(struct ScreenMessageOwner *owner);
extern void Events_PostGameplayMessage(void *owner, void *actor, s32 event, CVector3 position,
                                       ContactEffectStyle params);
extern void Events_PlayTeamClip(void *source, void *target, s32 kind, CVector3 position,
                                ContactEffectStyle params);
extern void Link_DispatchTrigger(struct Trigger *trigger);
extern void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 shadow,
                                    s32 alpha, s32 language);
extern f32 OnScreen_FitLine(const u8 *text, s32 language, f32 limit, f32 *scale);

enum { NODES = 6, TICK_LIMIT = 2000, LANGUAGES = 7, LINE_LIMIT = 510 };

/* Globals of the units under test. */
GameSession g_gameSession;
Shared_World g_world;
Shared_Game g_gameSettings;
struct FontStyle g_tutorialStatusBars;
void *g_cinemaSequenceState;
struct ActorTriggerOperations *g_actorTriggerDispatchTables[2];
struct RumbleNodePoolView g_controllerRumblePool;
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
s32 g_creditsTextDrawingEnabled;
s32 g_gameLoopFrameCount;
s32 g_frontendCurrentVideoModeIndex;
float g_frameElapsedTime;
u8 g_languageIndex;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];
char g_screenMessageSubstitutionSource[] = "<use this to fade out cinema text>";
char *g_screenMessageSubstitutionReplacement;
float g_cameraMessageResolutionScale = 1.0f;
float g_cameraMessageHorizontalOffsetScale = 0.5f;
float g_cameraMessageDropScale = 18.0f;
float g_cameraMessageVerticalOffsetScale = 0.8f;
float g_cameraMessageLargeTextScale = 0.6f;
float g_cameraMessageSmallTextScale = 0.5f;
float g_cameraMessageDefaultScale = 0.4f;
float g_cameraMessageFadeInAngleScale = 0.0061599859f;
float g_cameraMessageFullAlpha = 1.0f;
float g_cameraMessageFadeOutAngleScale = 0.0123199718f;
float g_cameraMessageFadeOutPhase = 255.0f;
float g_cameraMessageFadeOutAmplitude = 0.33333334f;
float g_cameraMessageLineOffsetScale = 9.0f;
float g_cinemaHighResolutionMessageScale = 0.5f;
float g_cinemaLowResolutionMessageScale = 0.5f;
float g_cinemaFirstMessageScale = 1.0f;
float g_cinemaFollowingMessageScale = 0.35f;
f32 k_eventEmitterAndClipScaleConstants[2] = {0.0039215689f, 1.0f};
float k_teamClipFlagFortyScale = 2.5f;
float k_teamClipFlagTwentyScale = 0.35f;
f32 k_gameplaySoundWeight_de = 1.0f;
f32 k_triggerSoundWeight_de = 1.5f;

static char cue_text[] = "DOOR LOCKED\nFIND THE KEY";
static char *cue_slot = cue_text;
GameplaySoundEntry g_gameplaySoundTable[GAMEPLAY_SOUND_TABLE_COUNT] = {{(void *)&cue_slot, 0},
                                                                       {NULL, 0}};

/* FNV-1a over everything the units show: values and string bytes, never addresses. */
static uint64_t digest;

static void mix_bytes(const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++)
        digest = (digest ^ bytes[i]) * 1099511628211ull;
}
static void mix_int(long long value) {
    mix_bytes(&value, sizeof value);
}
static void mix_float(float value) {
    mix_bytes(&value, sizeof value);
}
/* A message line ends at its null or newline. */
static void mix_line(const char *text) {
    size_t length = strcspn(text, "\n");
    mix_int((long long)length);
    mix_bytes(text, length);
}

/* Recorded calls. */
static uint32_t last_cue;
static float last_gain;
static int cue_count, glyph_lines, glyphs_remembered;
static char last_line[2 * LINE_LIMIT + 8];
static uint8_t last_rgba[4];

uint32_t G_SoundFlat(uint32_t cue) {
    last_cue = cue;
    cue_count++;
    mix_int(cue);
    return 1;
}
uint32_t G_SoundAtGain(uint32_t cue, CVector3 position, intptr_t owner, float gain) {
    last_cue = cue;
    last_gain = gain;
    cue_count++;
    mix_int(cue);
    mix_float(position.x);
    mix_int((long long)owner);
    mix_float(gain);
    return 1;
}
void G_MusicPlay(uint32_t track) {
    mix_int(track);
}
s32 Track_RequestTrackByKey(s32 key) {
    mix_int(key);
    return 0;
}
void OnScreen_SetupTextRendering(void) {
    g_creditsTextDrawingEnabled = 0;
}
void OnScreen_LoadTextTileModeTwo(void) {
    g_creditsTextDrawingEnabled = 2;
}
void OnScreen_SetTextScale(f32 x, f32 y) {
    mix_float(x);
    mix_float(y);
}
void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                     f32 scaleY) {
    mix_line(text);
    mix_int(x);
    mix_int(y);
    mix_int(alpha);
    mix_int(centred);
    mix_int(shadow);
    mix_float(scaleX);
    mix_float(scaleY);
}
void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX,
                      f32 scaleY) {
    mix_line(text);
    mix_float(x);
    mix_float(y);
    mix_int(alpha);
    mix_int(centred);
    mix_int(shadow);
    mix_float(scaleX);
    mix_float(scaleY);
}
void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    static int font;
    (void)world;
    (void)flags;
    (void)extra;
    mix_int(id);
    return &font;
}
void Cache_UnlockResource(void *cache, CacheResourceNode *resource) {
    (void)cache;
    (void)resource;
}
void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cellWidth) {
    (void)handle;
    glyphs_remembered++;
    mix_int(index);
    mix_int(language);
    mix_int(code);
    mix_int(cellWidth);
}
int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    (void)language;
    (void)out;
    return code % 3 == 0;
}
void R_FontLanguageSet(int language) {
    mix_int(language);
}
float Hud_TextAspectScale(void) {
    return 1.0f;
}
/* One target pixel is one reference unit. */
float Hud_TargetX(float x) {
    return x;
}
float Hud_TargetY(float y) {
    return y;
}
int Hud_TextXY(const char *utf8, float x, float y, float scaleX, float scaleY,
               const uint8_t rgba[4]) {
    glyph_lines++;
    Test_Text(last_line, sizeof last_line, "%s", utf8);
    memcpy(last_rgba, rgba, sizeof last_rgba);
    mix_bytes(utf8, strlen(utf8));
    mix_float(x);
    mix_float(y);
    mix_float(scaleX);
    mix_float(scaleY);
    mix_bytes(rgba, 4);
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "the game stopped: %s\n", format);
    abort();
}

/* The session, one camera and its message nodes. All of it is poisoned before each run. */
static CCameraText nodes[NODES];
static Shared_MenuContext cinema;
static SharedPlayer player;
static LevelActor actors[2];
static Shared_Particle particle;
static struct Kind definition;

static struct ScreenMessageOwner *owner(void) {
    return &g_gameSession.players[0];
}
static GameplayCamera *camera(void) {
    return &owner()->rendering;
}

/* Puts every node back on the free list and empties the view. */
static void fresh_queue(void) {
    List_InitializeIntrusive(&owner()->activeMessages, 0, sizeof(void *));
    List_InitializeIntrusive(&camera()->objects, 0, sizeof(void *));
    for (int i = 0; i < NODES; i++)
        List_AppendIntrusive(&owner()->activeMessages, &nodes[i]);
}

/* Poisons the state, then sets only what the game's own start would set. */
static void reset(int poison, int width, int height) {
    memset(&g_gameSession, poison, sizeof g_gameSession);
    memset(&g_world, poison, sizeof g_world);
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_tutorialStatusBars, poison, sizeof g_tutorialStatusBars);
    memset(nodes, poison, sizeof nodes);
    memset(&cinema, poison, sizeof cinema);
    memset(&player, poison, sizeof player);
    memset(actors, poison, sizeof actors);
    memset(&particle, poison, sizeof particle);
    memset(&definition, poison, sizeof definition);
    g_cinemaSequenceState = &cinema;
    cinema.active = 0;
    cinema.messageCount = 0;

    List_InitializeIntrusive(&owner()->active, 0, sizeof(void *));
    fresh_queue();
    camera()->viewLeft = 0.0f;
    camera()->viewTop = 0.0f;
    camera()->viewWidth = (float)width;
    camera()->viewHeight = (float)height;
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    g_gameSession.clockPaused = 0;
    g_gameSettings.local = 1;
    g_gameSettings.flags = 0;
    g_gameSettings.language = 0;
    g_world.mode = 4;
    g_world.level = 0;
    g_world.actors = (void *)actors;
    g_gameLoopFrameCount = 77;
    g_frontendCurrentVideoModeIndex = 0;
    g_tutorialStatusBars.envR = 255;
    g_tutorialStatusBars.envG = 200;
    g_tutorialStatusBars.envB = 100;
    last_cue = 0;
    last_gain = 0.0f;
    cue_count = glyph_lines = glyphs_remembered = 0;
}

/* The queued messages in order. The hold time is written only once a message has faded in. */
static void mix_queue(void) {
    mix_int(camera()->objects.count);
    mix_int(owner()->activeMessages.count);
    for (CCameraText *m = camera()->objects.head; m; m = m->next) {
        mix_int(m - nodes);
        mix_int(m->kind);
        mix_int(m->m_nAlpha);
        mix_float(m->alpha);
        mix_int((long long)m->target);
        mix_int(m->pad20);
        mix_line(m->text);
        mix_float(m->m_ModeTime);
        mix_float(m->x);
        mix_float(m->y);
        mix_float(m->m_DisplayTime);
        mix_float(m->m_XScale);
        mix_float(m->m_YScale);
        if (m->kind == 3 && !cinema.active)
            mix_float(m->m_Time);
    }
}

static CCameraText *queued(int index) {
    CCameraText *m = camera()->objects.head;
    while (m && index--)
        m = m->next;
    return m;
}
static bool queued_is(int index, const char *line) {
    const CCameraText *m = queued(index);
    return m && strlen(line) == strcspn(m->text, "\n") && !memcmp(m->text, line, strlen(line));
}

static ContactEffectStyle payload(const void *record) {
    ContactEffectStyle style;
    memcpy(&style, record, sizeof style);
    return style;
}

/* The three paths that turn a gameplay event into a message and a sound. */
static void run_cues(int hook) {
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    const ResourceManagerState entry = {.active = 0, .count = 0};
    g_gameplaySoundTable[0].hook = hook;

    /* A player's own actor posts to that player's view, any other to the shared one. */
    player.view = camera();
    actors[0].kind = 1;
    actors[0].flags = 0x100000;
    actors[0].behavior.animation = &player;
    Events_PostGameplayMessage(NULL, &actors[0], 0, at, payload(&entry));
    Test_Check(queued_is(0, "DOOR LOCKED") && queued_is(1, "FIND THE KEY"),
               "a cue posts its lines");
    Test_Check(cue_count == (hook != 0) && last_cue == (uint32_t)hook, "a cue plays its hook");
    actors[0].flags = 0;
    Events_PostGameplayMessage(NULL, &actors[0], 0, at, payload(&entry));
    Test_Check(camera()->objects.count == 4, "a world actor posts to the shared view");
    mix_queue();

    /* A trigger with cue 0 runs its action and track request without a message or a sound. */
    static struct ActorTriggerOperations level_table[1];
    g_actorTriggerDispatchTables[0] = level_table;
    struct Trigger trigger = {.sound = 0, .table = 0, .entry = 0, .action = 3, .owner = 1};
    const int cues = cue_count;
    Link_DispatchTrigger(&trigger);
    Test_Check(camera()->objects.count == 4 && cue_count == cues, "cue 0 of a trigger is silent");
    mix_queue();

    /* Team clips: the surface kind of the target picks who hears it and how loud. */
    const EventCounterParameters clip = {.halfBeforeValue = 0, .value = 321, .team = 2};
    *(u8 *)&particle = 0;
    particle.ownerId = (s32 *)(uintptr_t)5;
    Events_PlayTeamClip(NULL, &particle, 0, at, payload(&clip));
    Test_Check(last_cue == 321 && last_gain == 1.0f, "a particle hears the clip at full gain");

    definition.value = 1;
    definition.team = 2;
    actors[1].kind = 1;
    actors[1].definition = (void *)&definition;
    actors[1].behavior.handle = (s32)(1U << 2U);
    const int flags[] = {0, 0x40, 0x20, 0x60};
    const float gains[] = {1.0f, 2.5f, 0.35f, 2.5f};
    for (int i = 0; i < 4; i++) {
        g_gameSettings.flags = flags[i];
        Events_PlayTeamClip(NULL, &actors[1], 0, at, payload(&clip));
        Test_Check(last_gain == gains[i], "the game options scale a character's clip");
    }
    const int heard = cue_count;
    actors[1].behavior.handle = (s32)(1U << 3U);
    Events_PlayTeamClip(NULL, &actors[1], 0, at, payload(&clip));
    g_gameSession.clockPaused = 1;
    Events_PlayTeamClip(NULL, &particle, 0, at, payload(&clip));
    Events_PlayTeamClip(NULL, NULL, 0, at, payload(&clip));
    Test_Check(cue_count == heard, "another team, a paused clock and no target are silent");
    g_gameSession.clockPaused = 0;
}

/* Ticks the view until its queue is empty and returns the ticks taken. */
static int drain(void) {
    int tick = 0;
    for (; camera()->objects.count && tick < TICK_LIMIT; tick++) {
        Camera_DrawAndAdvanceMessages(owner(), camera());
        mix_queue();
    }
    Test_Check(tick < TICK_LIMIT, "every message expires");
    Test_Check(owner()->activeMessages.count == NODES, "expired messages return to the free list");
    return tick;
}

static void run_queue(int rate, int variant) {
    static u8 pair[] = "ALPHA\nBRAVO\n";
    static u8 gapped[] = "FOXTROT\n\nGOLF";
    static u8 first[] = "CHARLIE";
    static u8 second[] = "DELTA";
    static u8 many[] = "1\n2\n3\n4\n5\n6\n7\n8";
    static u8 other[] = "ECHO";
    u8 *extra = variant ? other : first;
    struct ScreenMessageOwner *o = owner();
    GameplayCamera *view = camera();

    fresh_queue();
    g_frameElapsedTime = 60.0f / (float)rate;

    Test_Check(!Gsky_PostScaledScreenMessage(o, NULL, pair, 1.0f), "no view, no message");
    Gsky_PostScaledScreenMessage(o, view, pair, 1.0f);
    Test_Check(view->objects.count == 2 && queued_is(0, "ALPHA") && queued_is(1, "BRAVO"),
               "lines are queued in order and a last newline adds none");
    const int middle = g_hudReferenceViewportWidth / 2;
    Test_Check(queued(0)->x == (float)middle &&
                   queued(0)->y == (float)(g_hudReferenceViewportHeight - 80),
               "a message stands centred above the bottom");

    Gsky_PostTargetedScreenMessage(o, view, extra, 4, 2.0f);
    Gsky_PostTargetedScreenMessage(o, view, second, 9, 0.5f);
    Gsky_PostTargetedScreenMessage(o, view, second, 4, 2.0f);
    Test_Check(view->objects.count == 4 && queued(2)->target == 9 && queued(3)->target == 4 &&
                   queued_is(3, "DELTA"),
               "a new message of a target replaces its old one only");
    mix_queue();

    Test_Check(Gsky_PostScaledScreenMessage(o, view, many, 1.0f) == NULL,
               "a full queue drops the lines it has no node for");
    Test_Check(view->objects.count == NODES && o->activeMessages.count == 0 && queued_is(5, "2"),
               "the queue holds its nodes and no more");
    mix_queue();
    drain();

    Sky_PostScreenMessage(o, view, extra, 2, 1.0f, -1);
    mix_int(drain());

    /* A message posted during a cinema fades the old ones out before it shows. */
    cinema.active = 1;
    cinema.start = 0.0f;
    cinema.end = 10.0f;
    cinema.time = 5.0f;
    Camera_PostScreenMessage(o, view, extra);
    Test_Check(queued(0)->kind == 2, "the first cinema message fades in at once");
    Camera_PostScreenMessage(o, view, second);
    Test_Check(queued(0)->kind == 4 && queued(1)->kind == 1, "the newer message waits");
    int tick = 0;
    for (; queued(0) && queued(0)->kind != 3 && tick < TICK_LIMIT; tick++) {
        Camera_DrawAndAdvanceMessages(o, view);
        mix_queue();
    }
    Test_Check(view->objects.count == 1 && queued_is(0, "DELTA"), "the old message left");
    for (int i = 0; i < 3; i++) {
        Camera_UpdateScreenMessages(o, view);
        mix_queue();
    }
    mix_int(tick);

    /* The reset at the end of a match moves messages back to the free list and loses none. */
    cinema.active = 0;
    /* A blank line inside a text goes into the digest as the queue holds it. */
    fresh_queue();
    Gsky_PostScaledScreenMessage(o, view, gapped, 1.0f);
    mix_queue();
    mix_int(drain());

    fresh_queue();
    Gsky_PostScaledScreenMessage(o, view, pair, 1.0f);
    const int before = view->objects.count;
    Gsky_ActivateAllMessagePools(o);
    Test_Check(view->objects.count < before &&
                   view->objects.count + o->activeMessages.count == NODES,
               "a reset releases messages and keeps every node");
    mix_queue();
}

static void run_cinema(int variant) {
    static const char *goals[] = {"CAPTURE THE FLAG", "3 MINUTES", "FIVE FRAGS", "NO RADAR",
                                  "A GOAL FAR TOO LONG FOR ONE LINE OF THE TUTORIAL BOX"};
    Cinema_ClearMessageCount();
    for (int i = 0; i < 5; i++)
        Cinema_AddMessage(variant && i == 0 ? "DEATHMATCH" : goals[i]);
    Test_Check(cinema.messageCount == 5 && strlen(cinema.messages[4]) == 39 &&
                   !strncmp(cinema.messages[4], goals[4], 39),
               "a goal is cut to its line");
    CCinema_DrawMessages();
    Cinema_ClearMessageCount();
    Test_Check(cinema.messageCount == 0, "the reset clears the goals");
    CCinema_DrawMessages();
}

static void run_text(int variant) {
    static u8 line[] = "SCORE 10 \xe9$&\nHIDDEN";
    static u8 changed[] = "SCORE 11 \xe9$&\nHIDDEN";
    for (int i = 0; i < 256; i++) {
        g_fontGlyphLookup[i] = (u8)(i == ' ' ? 255 : i);
        g_fontAlternateGlyphLookup[i] = (u8)(i == ' ' ? 255 : i);
    }
    u8 *text = variant ? changed : line;
    for (s32 language = 0; language < LANGUAGES; language++) {
        for (s32 shadow = 0; shadow < 2; shadow++) {
            OnScreen_DrawTextGlyphs(text, 10.0f, 20.0f, 0.5f, 0.75f, shadow, 200, language);
            Test_Check(!strstr(last_line, "HIDDEN") && strstr(last_line, "\xc3\xa9$&"),
                       "a line ends at its newline and keeps high bytes as UTF-8");
            Test_Check(last_rgba[0] == (shadow ? 0 : 255) && last_rgba[3] == 200,
                       "the style colours the line and its shadow is black");
        }
        float scale = 1.0f;
        mix_float(
            OnScreen_FitLine(text, language, (float)g_hudReferenceViewportWidth * 0.1f, &scale));
        mix_float(scale);
    }
    const int drawn = glyph_lines;
    float scale = 1.0f;
    const s32 unknown[] = {-1, LANGUAGES, 0x7fffffff};
    for (int i = 0; i < 3; i++) {
        OnScreen_DrawTextGlyphs(text, 0.0f, 0.0f, 1.0f, 1.0f, 0, 255, unknown[i]);
        Test_Check(OnScreen_FitLine(text, unknown[i], 100.0f, &scale) == 0.0f && scale == 1.0f,
                   "an unknown language has no width");
    }
    OnScreen_DrawTextGlyphs((u8 *)"", 0.0f, 0.0f, 1.0f, 1.0f, 0, 255, 0);
    OnScreen_DrawTextGlyphs(NULL, 0.0f, 0.0f, 1.0f, 1.0f, 0, 255, 0);
    Test_Check(glyph_lines == drawn, "unknown languages and empty lines draw nothing");

    static u8 longest[LINE_LIMIT + 1];
    memset(longest, 'A', LINE_LIMIT);
    OnScreen_DrawTextGlyphs(longest, 0.0f, 0.0f, 1.0f, 1.0f, 0, 255, 0);
    Test_Check(strlen(last_line) == LINE_LIMIT, "the longest line draws whole");
}

/* Kill lines: whitespace is normalized and every capacity is respected. */
static void run_format(int poison, int variant) {
    const char *name = variant ? "  Raze   Two  " : "  Raze   One  ";
    for (uint32_t capacity = 0; capacity <= 24; capacity++) {
        char out[3][32];
        memset(out, poison, sizeof out);
        Player_CopyTrimmedName(out[0], capacity, name);
        Player_ComposeKillLine(out[1], capacity, "tagged  by ", name);
        Player_FormatKillStatus(out[2], capacity, "Smacked  by %s.", name);
        for (int i = 0; i < 3; i++) {
            if (capacity) {
                Test_Check(strlen(out[i]) < capacity, "a line fits its slot");
                mix_bytes(out[i], strlen(out[i]));
            }
            for (size_t b = capacity; b < sizeof out[i]; b++)
                Test_Check((unsigned char)out[i][b] == poison, "nothing is written past a slot");
        }
        if (capacity == 24)
            Test_Check(!strncmp(out[1], "tagged by Raze ", 15) &&
                           !strncmp(out[2], "Smacked by Raze ", 16),
                       "runs of spaces become one");
    }
}

static uint64_t run(int poison, int width, int height, int rate, int variant) {
    digest = 14695981039346656037ull;
    reset(poison, width, height);
    run_cues(variant ? 41 : 40);
    run_queue(rate, variant);
    run_cinema(variant);
    run_text(variant);
    run_format(poison, variant);
    return digest;
}

/* Runs fn in a child and reports whether it aborted. */
static bool aborts(void (*fn)(void)) {
    int status = 0;
    Test_Flush(NULL);
    const pid_t pid = fork();
    if (pid == 0) {
        if (!freopen("/dev/null", "w", stderr))
            _exit(2);
        fn();
        _exit(0);
    }
    Test_Check(pid > 0 && waitpid(pid, &status, 0) == pid, "the child ran");
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

static void post_cue(s32 index) {
    const ResourceManagerState entry = {.active = index, .count = 0};
    const CVector3 at = {0.0f, 0.0f, 0.0f};
    reset(0xA5, 640, 480);
    actors[0].kind = 0;
    Events_PostGameplayMessage(NULL, &actors[0], 0, at, payload(&entry));
}
static void cue_empty(void) {
    post_cue(1);
}
static void cue_negative(void) {
    post_cue(-1);
}
static void cue_past_end(void) {
    post_cue(GAMEPLAY_SOUND_TABLE_COUNT);
}
static void line_too_long(void) {
    static u8 text[LINE_LIMIT + 2];
    reset(0xA5, 640, 480);
    memset(text, 'A', LINE_LIMIT + 1);
    OnScreen_DrawTextGlyphs(text, 0.0f, 0.0f, 1.0f, 1.0f, 0, 255, 0);
}

int main(void) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const int rates[] = {37, 60, 144, 984};
    enum { CASES = 4 * 4 * 2 };
    uint64_t seen[CASES];
    int count = 0;

    for (int s = 0; s < 4; s++) {
        for (int r = 0; r < 4; r++) {
            for (int variant = 0; variant < 2; variant++) {
                const int w = sizes[s][0], h = sizes[s][1];
                const uint64_t a = run(0xA5, w, h, rates[r], variant);
                const uint64_t b = run(0x5A, w, h, rates[r], variant);
                Test_Check(a == b, "poisoned fresh runs give the same digest");
                for (int i = 0; i < count; i++)
                    Test_Check(seen[i] != a, "distinct inputs give distinct digests");
                seen[count++] = a;
            }
        }
    }
    Test_Check(aborts(cue_empty), "the empty cue entry is refused");
    Test_Check(aborts(cue_negative), "a negative cue is refused");
    Test_Check(aborts(cue_past_end), "a cue past the table is refused");
    Test_Check(aborts(line_too_long), "a line over the buffer stops the game");
    puts("game_sound_dialogs_and_text_determinism: ok");
    return 0;
}
