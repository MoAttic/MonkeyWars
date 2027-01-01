/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The null seams of the dedicated server keep the promises the game stops on: the engine
 * takes the three plugins, a frame and its handles are accepted, no pad, card or voice is there,
 * and the stack of open screens tells the game what opened and closed in the order of the real one.
 */
#include <string.h>

#include "assets/pack_light.h"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "input/in_pad.h"
#include "input/in_pfs.h"
#include "input/in_plugin.h"
#include "motech/audio.h"
#include "motech/input.h"
#include "motech/render.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_hud.h"
#include "renderer/r_level_light.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "renderer/r_plugin.h"
#include "server/sv_results.h"
#include "test_check.h"
#include "ui/menu_transition.h"
#include "ui/screens/cover_screens.h"
#include "ui/screens/match_overlay.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { UNKNOWN_OWNER = 4242, OWNER_OPTIONS = 20001, OWNER_MATCH = 14 };

/** What the game heard: an opened owner as it is, a closed one as minus the owner. */
static int heard[32];
static int heard_count;
static int bakes_freed;
static int matches_released;

/**
 * Stands in for the game's hook of an opened screen.
 * @param owner The owner.
 */
void G_MenuOpened(int owner) {
    heard[heard_count++] = owner;
}

/**
 * Stands in for the game's hook of a closed screen.
 * @param owner The owner.
 */
void G_MenuClosed(int owner) {
    heard[heard_count++] = -owner;
}

/** Stands in for the game's release of a match, which must come while the results still stand. */
void G_PauseReleaseMatch(void) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == RESULTS_OWNER_RESULTS, "the match goes before its page");
    ++matches_released;
}

/**
 * Stands in for the asset unit that frees a bake.
 * @param light The bake.
 */
void Pack_BakedLightFree(Pack_BakedLight *light) {
    Test_Check(light != nullptr, "a bake is freed");
    ++bakes_freed;
}

/**
 * Checks what the game heard since the last look.
 * @param expected The openings and closings.
 * @param count How many.
 * @param what What the check proves.
 */
static void expect_heard(const int *expected, int count, const char *what) {
    Test_Check(heard_count == count &&
                   memcmp(heard, expected, (size_t)count * sizeof *expected) == 0,
               what);
    heard_count = 0;
}

/** The engine's registry takes the three plugins and their tables are whole. */
static void check_plugins(void) {
    MoTechPluginRegistry *registry = motech_plugin_registry_create();
    Test_Check(registry != nullptr, "a registry");
    const MoTechPluginInfo plugins[] = {R_Plugin(), IN_Plugin(), S_Plugin()};
    for (size_t i = 0; i < sizeof plugins / sizeof plugins[0]; ++i)
        Test_Check(motech_plugin_register(registry, &plugins[i]) == MOTECH_OK,
                   "the registry takes the plugin");
    Test_Check(motech_renderer_api_complete(plugins[0].api), "the renderer table is whole");
    Test_Check(plugins[0].api == R_RendererApi(), "the game and the engine see one renderer");
    Test_Check(motech_audio_api_complete(plugins[2].api), "the audio table is whole");
    const MoTechInputApi *input = plugins[1].api;
    MoTechInputEvent event;
    Test_Check(input->poll(input->self, &event) == 0, "no input event waits");
    const MoTechAudioApi *audio = plugins[2].api;
    int16_t frames[8];
    memset(frames, 0x55, sizeof frames);
    Test_Check(audio->mix_frames(audio->self, frames, 4) == 4, "four stereo frames are mixed");
    for (size_t i = 0; i < 8; ++i)
        Test_Check(frames[i] == 0, "the mix is silent");
    motech_plugin_registry_destroy(registry);
}

/** The game takes any refusal of a frame as fatal, so a whole frame is accepted and a malformed
 * call is not. */
static void check_renderer(void) {
    const uint8_t texel[4] = {1, 2, 3, 4};
    Test_Check(R_FrameBegin(320, 240) == MOTECH_OK && R_FrameBegin(0, 240) != MOTECH_OK,
               "a frame needs a size");
    const R_TextureHandle texture = R_RegisterTexture(1, 1, texel);
    Test_Check(texture != R_TEXTURE_NONE && R_RegisterTexture(1, 1, nullptr) == R_TEXTURE_NONE,
               "a texture needs texels");
    const R_MaterialSpec spec = R_MaterialDefault(texture);
    Test_Check(spec.texture == texture && R_RegisterMaterial(&spec) != R_MATERIAL_NONE,
               "a material over the texture");
    Test_Check(R_HudBegin(0, nullptr) == MOTECH_OK && R_HudFill(0, 0, 1, 1, texel) == MOTECH_OK &&
                   R_HudEnd() == MOTECH_OK,
               "a HUD pass is accepted");
    Test_Check(R_RendererApi()->end_frame(nullptr) == MOTECH_OK, "the frame ends");
    R_FramePacket packet;
    memset(&packet, 0xff, sizeof packet);
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.storage == nullptr,
               "a dropped frame owns nothing");
    Test_Check(!R_FrameReplayable(), "no frame is kept");
    for (unsigned kind = 0; kind < R_WORLD_LIGHT_KIND_COUNT; ++kind)
        Test_Check(R_WorldLightProfileFor(kind) != nullptr,
                   "the game reads the profile of every kind");
    Test_Check(R_WorldLightProfileFor(R_WORLD_LIGHT_KIND_COUNT) == nullptr,
               "an unknown kind has none");
    static Pack_LightProfile profile;
    Pack_BakedLight bake = {.piece_count = 7};
    R_LevelLight *light = nullptr;
    Test_Check(R_LevelLightMake(3, &profile, &bake, &light) == MOTECH_OK && !light, "the light of a level is accepted");
    R_LevelLightShow(light);
    Test_Check(!R_LevelLightHeld(3) && !R_LevelLightShowKept(3), "and none is held");
    R_LevelLightFree(light);
    Test_Check(bakes_freed == 1 && bake.piece_count == 0, "the renderer owns and frees the bake");
}

/** No controller, no card and no voice. */
static void check_devices(void) {
    IN_ContPad pads[IN_PLAYERS];
    memset(pads, 0x55, sizeof pads);
    IN_PadReadAll(pads);
    for (int player = 0; player < IN_PLAYERS; ++player)
        Test_Check(pads[player].errno_ == IN_CONT_NO_CONTROLLER && pads[player].button == 0,
                   "an empty port presses nothing");
    Test_Check(IN_PadPresence() == 0, "no port has a controller");
    Test_Check(IN_PfsInit(0) == PFS_ERR_NOPACK && IN_PfsMotorProbe(0) == PFS_ERR_NOPACK,
               "no slot has a card or a motor");
    uint32_t voice = 99;
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1};
    Test_Check(S_EventPlay(1, &source, &voice) == MOTECH_OK && voice == 0,
               "a cue is taken and no voice starts");
    S_EventsUpdate();
    Test_Check(S_EventSet(voice, &source) == MOTECH_ERR_NOT_FOUND, "no voice is there to move");
    Test_Check(S_EventState(voice) == 0 && S_MusicTrack(1, 1.0f, true) == MOTECH_OK,
               "a song is taken");
}

/** The stack opens, brings to the top, cuts and closes as ui_screen.c does, one stack a layer. */
static void check_screens(void) {
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1 && UI_ScreenTop(UI_LAYER_COUNT) == -1,
               "nothing is open");
    Test_Check(UI_ScreenOpen(UNKNOWN_OWNER) == MOTECH_ERR_NOT_FOUND &&
                   UI_ScreenOpen(-1) == MOTECH_ERR_NOT_FOUND,
               "an owner that is no screen is refused");
    Test_Check(UI_ScreenOpen(TITLE_OWNER_BACKDROP) == MOTECH_OK &&
                   UI_ScreenOpen(TITLE_OWNER_PRESS) == MOTECH_OK,
               "the title opens");
    Test_Check(UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP &&
                   UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS,
               "the backdrop stands on its own layer");
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_NOTICE) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_NOTICE) == TRIALS_OWNER_NOTICE,
               "a notice stands on the notice layer");
    expect_heard((const int[]){TITLE_OWNER_BACKDROP, TITLE_OWNER_PRESS, TRIALS_OWNER_NOTICE}, 3,
                 "the game heard each opening");

    Test_Check(UI_ScreenOpen(OWNER_OPTIONS) == MOTECH_OK &&
                   UI_ScreenOpen(TITLE_OWNER_PRESS) == MOTECH_OK,
               "a page over it");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_PRESS,
               "a page that is open comes to the top");
    expect_heard((const int[]){OWNER_OPTIONS}, 1, "a page that is open does not open again");
    Test_Check(UI_ScreenRefresh(OWNER_OPTIONS) == MOTECH_OK &&
                   UI_ScreenRefresh(OWNER_MATCH) == MOTECH_ERR_NOT_FOUND,
               "only an open page refreshes");

    Test_Check(UI_ScreenCut(TITLE_OWNER_MAIN, UI_CUT_OPENING) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN,
               "a cut leaves one page");
    expect_heard((const int[]){-TITLE_OWNER_PRESS, -OWNER_OPTIONS, TITLE_OWNER_MAIN}, 3,
                 "a cut closes from the top");
    Test_Check(UI_ScreenClose(OWNER_OPTIONS) == MOTECH_ERR_NOT_FOUND,
               "a closed page does not close again");
    Test_Check(UI_ScreenClose(TITLE_OWNER_MAIN) == MOTECH_OK && UI_ScreenTop(UI_LAYER_MENU) == -1,
               "the menu closes");
    Test_Check(UI_ScreenTop(UI_LAYER_HUD) == TITLE_OWNER_BACKDROP, "the other layers stay");
    Test_Check(UI_SceneSettled(UI_LAYER_MENU) && !UI_SceneChanging(UI_LAYER_MENU), "no page moves");
    Test_Check(UI_SceneNextStage(UI_LAYER_MENU) == UI_STAGE_MOVING,
               "no page asks for the models of its bays");
    Test_Check(UI_SceneOwner(UI_LAYER_MENU) == -1, "and none is drawn");
    const MatchOverlay over = {.kind = MATCH_OVERLAY_GAME_OVER, .share = 1.0f};
    const MatchOverlayView view = {.box = {0.0f, 0.0f, 1.0f, 1.0f}, .target_w = 1.0f, .target_h = 1.0f};
    Test_Check(MatchOverlay_Show(&over, &view) && !UI_SceneActive(), "the overlay of a view is taken and nobody sees it");
    MatchOverlay_Clear();
}

/** The covers of the sweeps stand on a layer of their own, as in the game. The sweeps are the ones of the game. */
static void check_covers(void) {
    static const int covers[] = {COVER_OWNER_MATCH, COVER_OWNER_RESULTS};
    for (size_t i = 0; i < sizeof covers / sizeof covers[0]; ++i) {
        const int menu = UI_ScreenTop(UI_LAYER_MENU);
        Test_Check(UI_ScreenCut(covers[i], UI_CUT_SETTLED) == MOTECH_OK && UI_ScreenTop(UI_LAYER_COVER) == covers[i] &&
                       UI_ScreenTop(UI_LAYER_MENU) == menu,
                   "a cover lies over the menus");
        Test_Check(UI_ScreenClose(covers[i]) == MOTECH_OK && UI_ScreenTop(UI_LAYER_COVER) == -1, "and lifts");
    }
}

/** Nobody presses a key at a server, so it leaves the results by itself and no other page. */
static void check_results(void) {
    heard_count = 0;
    Test_Check(UI_ScreenOpen(OWNER_OPTIONS) == MOTECH_OK && !Sv_ResultsLeave() &&
                   UI_ScreenTop(UI_LAYER_MENU) == OWNER_OPTIONS && matches_released == 0,
               "another page stays");
    Test_Check(UI_ScreenCut(RESULTS_OWNER_RESULTS, UI_CUT_SETTLED) == MOTECH_OK && Sv_ResultsLeave(),
               "the results are left");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_MAIN && matches_released == 1,
               "the main menu stands and the match is released once");
    Test_Check(!Sv_ResultsLeave() && matches_released == 1, "the main menu stays");
}

/**
 * Runs the checks.
 * @return 0 when all pass.
 */
int main(void) {
    check_plugins();
    check_renderer();
    check_devices();
    check_screens();
    check_covers();
    check_results();
    return 0;
}
