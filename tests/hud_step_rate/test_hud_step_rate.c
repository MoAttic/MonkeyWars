/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A mover script, a screen message, the toggle menu, a status gauge and the recoil kick run for three seconds twice: with
 * every frame an authored frame, and again with two and with four built frames for each authored frame, each at its own
 * step. Each state of the first run comes in the others within one authored frame. */
#include "../game_camera_split_aim_and_fov_determinism/camera_view.h"

#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "MENU/BUILD/NATIVE.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "SYSTEM/LIST.H"

extern void OnScreen_UpdateMoverScript(COverlay *mover);
extern s32 OnScreen_StartMoverScript(void *widget, s32 *script);
extern void OnScreen_DrawStatusBar(Hud *hud, s32 which);
extern void Camera_DrawAndAdvanceMessages(void *owner, GameplayCamera *racer);
extern void ItemMenu_UpdateToggleMenu(ToggleMenu *menu, SharedPlayer *input);

extern s32 Menu_UpdateMenuEntries(MenuBuildState *menu, struct MessageList *list);
extern s32 Player_UpdatePlayerRespawnDelay(MenuBuildState *menu, struct MessageList *list);

static int s_returned;
void Player_PlacePlayerForRound(SharedPlayer *player) {
    (void)player;
    s_returned++;
}

/* The draws are not looked at. */
void Onscrn_DrawTextF(void *, f32, f32, s32, s32, s32, f32, f32) {}
void Onscrn_DrawText(void *, s32, s32, s32, s32, s32, f32, f32) {}
void OnScreen_FillRectangle(s32, s32, s32, s32, u8, u8, u8, u8) {}
void OnScreen_SetupFillMode(void) {}
void Hud_AnchorBegin(int, int) {}
void Hud_AnchorEnd(void) {}
s32 IsModeThirteen(void) {
    return 1;
}

/* Times are counted in quarters of an authored frame, thirty authored frames a second. */
enum { ONE_STEP = 4, RUN_TIME = 90 * ONE_STEP, RELEASE_TIME = 30 * ONE_STEP, CHANGES = 800 };

typedef enum Track { MOVER, MESSAGE, MENU, BLINK, GAUGE, KICK, TRACKS } Track;

static const char *const track_names[TRACKS] = {"mover", "message", "menu", "blink", "gauge", "kick"};

typedef struct Change {
    int time;
    int64_t state;
} Change;

typedef struct Run {
    Change changes[TRACKS][CHANGES];
    int count[TRACKS];
} Run;

static void note(Run *run, Track track, int time, int64_t state) {
    const int count = run->count[track];
    if (count && run->changes[track][count - 1].state == state)
        return;
    assert(count < CHANGES);
    run->changes[track][count] = (Change){time, state};
    run->count[track] = count + 1;
}

static struct ScreenMessageOwner message_owner;

static void play(Run *run, int period) {
    static s32 script[] = {1, 10, 20, 2, 3, 3, 100, 60, 4, 2, 3, 6};
    static u8 text[] = "ALPHA";
    static COverlay mover;
    static CCameraText message;
    static CItemMenu menu;
    static Hud hud;
    const float step = GAME_AUTHORED_STEP * (float)period / (float)ONE_STEP;

    view_world(1, (ViewSurface){640, 480}, step);
    GameplayCamera *camera = &view_cams[0];
    camera->viewHeight = 480.0f;
    camera->kickStep = 0;

    memset(&message_owner, 0, sizeof message_owner);
    memset(&message, 0, sizeof message);
    List_InitializeIntrusive(&message_owner.activeMessages, 0, sizeof(void *));
    List_InitializeIntrusive(&camera->objects, 0, sizeof(void *));
    message.text = text;
    message.kind = 2;
    message.m_DisplayTime = 15.0f;
    List_AppendIntrusive(&camera->objects, &message);

    memset(&mover, 0, sizeof mover);
    Game_AuthoredFrameNote(false);
    (void)OnScreen_StartMoverScript(&mover, script);

    memset(&menu, 0, sizeof menu);
    menu.m_ItemAlphaFade = -5;
    EXPECT(ItemMenu_SetEntry((char *)&menu, 1, 1, 0, 0, 0.0f, 0, nullptr, nullptr) == 1, "the menu takes an entry");

    memset(&hud, 0, sizeof hud);
    hud.bars[1].mover.state = 1;
    hud.bars[1].target = 100;

    SharedPlayer input = {0};
    for (int start = 0, frame = 0; start < RUN_TIME; start += period, frame++) {
        const int end = start + period;
        Game_AuthoredFrameNote((frame + 1) % (ONE_STEP / period) == 0);
        g_frameElapsedTime = step;

        OnScreen_UpdateMoverScript(&mover);
        const uint64_t at_x = (uint64_t)(int64_t)(mover.x * 256.0f), at_y = (uint64_t)(int64_t)(mover.y * 256.0f);
        note(run, MOVER, end, (int64_t)(((uint64_t)mover.state << 48u) ^ (at_x << 24u) ^ at_y));

        Camera_DrawAndAdvanceMessages(&message_owner, camera);
        note(run, MESSAGE, end, (int64_t)message.kind * 1000 + message.m_nAlpha);

        input.inputFlags = start < RELEASE_TIME ? 0x20 : 0;
        ItemMenu_UpdateToggleMenu((ToggleMenu *)&menu, &input);
        note(run, MENU, end, menu.active * 10000 + menu.m_ModePos * 100 + menu.entries[0].transitionStep + 10);
        note(run, BLINK, end, menu.m_ItemAlphaFade);

        if (start == RELEASE_TIME)
            hud.bars[1].target = 40;
        OnScreen_DrawStatusBar(&hud, 2);
        note(run, GAUGE, end, hud.bars[1].mover.handle);

        Camera_UpdateViewProjectionAndEffects(camera);
        note(run, KICK, end, (int64_t)(camera->kickStep * 10.0f));
    }
}

static void test_same_time(void) {
    static Run full, faster;
    play(&full, ONE_STEP);
    for (int period = ONE_STEP / 2; period > 0; period /= 2) {
        const float step = GAME_AUTHORED_STEP * (float)period / (float)ONE_STEP;
        memset(&faster, 0, sizeof faster);
        play(&faster, period);
        for (int track = 0; track < TRACKS; track++) {
            EXPECT(full.count[track] > 3, "%s barely moved: %d states", track_names[track], full.count[track]);
            /* The blink goes round, so each state is looked for near its own time. */
            for (int i = 0; i < full.count[track]; i++) {
                const Change want = full.changes[track][i];
                bool found = false;
                for (int j = 0; j < faster.count[track] && !found; j++) {
                    const Change got = faster.changes[track][j];
                    found = got.state == want.state && got.time >= want.time - ONE_STEP && got.time <= want.time + ONE_STEP;
                }
                EXPECT(found, "%s state %lld of time %d does not come at step %g", track_names[track],
                       (long long)want.state, want.time, step);
            }
            EXPECT(full.changes[track][full.count[track] - 1].state == faster.changes[track][faster.count[track] - 1].state,
                   "%s ends elsewhere at step %g", track_names[track], step);
        }
    }
}

/* The buttons are read on every frame, so a press between two authored frames is not lost. */
static void test_press_between_authored_frames(void) {
    static CItemMenu menu;
    memset(&menu, 0, sizeof menu);
    EXPECT(ItemMenu_SetEntry((char *)&menu, 1, 1, 0, 0, 0.0f, 0, nullptr, nullptr) == 1, "first entry");
    EXPECT(ItemMenu_SetEntry((char *)&menu, 2, 2, 0, 0, 0.0f, 0, nullptr, nullptr) == 1, "second entry");
    SharedPlayer input = {0};
    input.inputFlags = 0x20;

    Game_AuthoredFrameNote(false);
    ItemMenu_UpdateToggleMenu((ToggleMenu *)&menu, &input);
    EXPECT(menu.active == 1 && menu.m_ModePos == 0, "the press opens the menu: %d %d", menu.active, menu.m_ModePos);

    Game_AuthoredFrameNote(true);
    for (int i = 0; i < 5; i++)
        ItemMenu_UpdateToggleMenu((ToggleMenu *)&menu, &input);
    EXPECT(menu.active == 2, "the menu stands open: %d", menu.active);

    Game_AuthoredFrameNote(false);
    const s32 before = menu.m_LastItemPos;
    input.actionFlags = 0x100;
    ItemMenu_UpdateToggleMenu((ToggleMenu *)&menu, &input);
    EXPECT(menu.m_LastItemPos != before, "the press moves the selection from %d", (int)before);
}

/* The authored frames a dialog takes to open and a dead player waits for its return, at a number of ticks for each. */
static void dialog_times(int ticks, int *opens, int *returns) {
    static struct ControllerProfile pad;
    static SharedPlayer dead;
    static MenuBuildItem item;
    static MenuBuildDefinition definition;
    static MenuBuildEntry entry;
    static MenuBuildState menu;
    static Shared_PlayerSettingsRecord record;
    memset(&menu, 0, sizeof menu);
    memset(&dead, 0, sizeof dead);
    dead.record = &record;
    entry.definition = &item;
    entry.flags = 8; /* it takes no button */
    menu.definition = &definition;
    menu.entries = &entry;
    menu.count = 1;
    menu.input = &pad;
    menu.selectionPlayer = &dead;
    s_returned = *opens = *returns = 0;
    for (int tick = 0; tick < 100 * ticks && s_returned == 0; tick++) {
        Game_AuthoredFrameNote(tick % ticks == ticks - 1);
        (void)Menu_UpdateMenuEntries(&menu, nullptr);
        *opens += menu.state != 2 && tick % ticks == ticks - 1;
        (void)Player_UpdatePlayerRespawnDelay(&menu, nullptr);
        *returns = tick / ticks + 1;
    }
    EXPECT(s_returned == 1 && menu.state == 2, "the dialog stands in state %d and %d players returned", menu.state, s_returned);
    Game_AuthoredFrameNote(true);
}

static void test_dialog(void) {
    int opens = 0, returns = 0;
    dialog_times(1, &opens, &returns);
    EXPECT(returns == 76, "a dead player returns after %d authored frames", returns);
    for (int ticks = 2; ticks <= 8; ticks *= 2) {
        int same_opens = 0, same_returns = 0;
        dialog_times(ticks, &same_opens, &same_returns);
        EXPECT(same_opens == opens && same_returns == returns, "at %d ticks a frame a dialog opens in %d and returns in %d",
               ticks, same_opens, same_returns);
    }
}

int main(void) {
    view_boot();
    test_same_time();
    test_press_between_authored_frames();
    test_dialog();
    return view_finish("hud step rate");
}
