/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module ADD CONTENT as a player sees it (sys_add_content.h): the press opens the black panel over the game and silences the music, a
 * ROM is added with keys or a pointer, the close brings the music back, and the packs are loaded again, after a match only once it ended.
 * The installer, the editions and the disk are real. usage: test_add_content_overlay FIXTURES WORK_DIR
 */
#include <math.h>
#include <threads.h>

#include "content_disk.h"
#include "motech/render.h"
#include "sys/sys_add_content.h"
#include "ui/ui_inset.h"

enum { WIDTH = 1280, HEIGHT = 720, TICKS_MOST = 100000 };

static const char *s_fixtures;
static bool s_match, s_silent;
static int s_holds, s_reloads;
static MoTechInsetFrame s_frame;
static MoTechInstaller *s_drawn; /* the installer of the last picture */
static int s_quads;
static MoTechQuad s_first;

int real_frame(MoTechInstaller *installer, float width, float height, MoTechInsetFrame *out) __asm__("__real_motech_installer_frame");
int stub_frame(MoTechInstaller *installer, float width, float height, MoTechInsetFrame *out) __asm__("__wrap_motech_installer_frame");

/** Keeps the panel of the last picture, so that the test knows where its places are. */
int stub_frame(MoTechInstaller *installer, float width, float height, MoTechInsetFrame *out) {
    const int status = real_frame(installer, width, height, out);
    s_frame = *out;
    s_drawn = installer;
    return status;
}

int real_step(MoTechInstaller *installer) __asm__("__real_motech_installer_step");
int stub_step(MoTechInstaller *installer) __asm__("__wrap_motech_installer_step");

static thrd_t s_pictures;          /* the thread that ticks and draws */
static atomic_int s_read_in_ticks; /* steps of a check that it took itself */

/** Notes a step of a check that holds up a picture. */
int stub_step(MoTechInstaller *installer) {
    if (motech_installer_phase(installer) == MOTECH_INSTALLER_CHECK && thrd_equal(thrd_current(), s_pictures))
        (void)atomic_fetch_add(&s_read_in_ticks, 1);
    return real_step(installer);
}

static bool waits(void) {
    return s_match;
}

static void hold_music(bool held) {
    Test_Check(held != s_silent, "the music is held once and given back once");
    s_silent = held;
    ++s_holds;
}

static void reload(void) {
    Test_Check(!s_match, "no pack is loaded while a match holds the old ones");
    ++s_reloads;
}

static const SysAddContentHooks k_hooks = {.waits = waits, .hold_music = hold_music, .reload = reload};

static int take_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    if (s_quads == 0)
        s_first = *quad;
    ++s_quads;
    return MOTECH_OK;
}

/** Draws a picture and counts its rectangles. */
static int draw(void) {
    const MoTechRendererApi renderer = {.draw_quad = take_quad};
    s_quads = 0;
    Test_Check(UI_InsetEmit(&renderer, WIDTH, HEIGHT) == MOTECH_OK, "a picture");
    return s_quads;
}

static InstContentSetup setup_of(void) {
    static char roms[INST_PATH];
    static MoTechInstallerPlace place;
    Test_Text(roms, sizeof roms, "%s", under("roms"));
    place = (MoTechInstallerPlace){.title = "ROM folder", .path = roms};
    return (InstContentSetup){.game = &inst_game, .user = disk_user, .places = &place, .place_count = 1, .in_match = s_match};
}

static void open_overlay(void) {
    static InstContentSetup setup;
    setup = setup_of();
    Test_Check(Sys_AddContentOpen(&setup, &k_hooks, nullptr) == MOTECH_OK && Sys_AddContentActive(), "the installer opens");
    Test_Check(draw() > 0, "the panel is drawn");
}

/** Ticks until the installer stands still in a phase. */
static void tick_until(MoTechInstallerPhase phase) {
    int ticks = 0;
    while (motech_installer_phase(s_drawn) != phase && ticks++ < TICKS_MOST) {
        Sys_AddContentTick();
        thrd_sleep(&(struct timespec){.tv_nsec = 100000}, nullptr); /* the time of the thread that reads */
    }
    Test_Check(ticks < TICKS_MOST, "the work ends");
}

/** Clicks the middle of a place of the last picture. */
static void click(MoTechInsetPart part, size_t index) {
    enum { WINDOW_SCALE = 2 }; /* the window is half as large as the target */
    const MoTechPointerSurface surface = {WIDTH / WINDOW_SCALE, HEIGHT / WINDOW_SCALE, WIDTH, HEIGHT};
    (void)draw();
    for (size_t i = 0; i < s_frame.hit_count; ++i) {
        const MoTechInsetHit *hit = &s_frame.hits[i];
        if (hit->target.part != part || hit->target.index != index)
            continue;
        const MoTechPointerEvent press = {.kind = MOTECH_POINTER_PRESS,
                                          .point = {(hit->rect.x + hit->rect.w / 2) / WINDOW_SCALE,
                                                    (hit->rect.y + hit->rect.h / 2) / WINDOW_SCALE}};
        Sys_AddContentPointer(&press, surface);
        return;
    }
    Test_Check(false, "the place is on the panel");
}

/** Marks the first file of the folder and installs it, with the pointer alone. */
static void add_first_file(void) {
    click(MOTECH_INSET_ROW, 1); /* the way up is the first row */
    click(MOTECH_INSET_BUTTON, 0);
    tick_until(MOTECH_INSTALLER_REVIEW);
    click(MOTECH_INSET_BUTTON, 0);
    tick_until(MOTECH_INSTALLER_REPORT);
}

static void put_rom(const char *kind) {
    char from[INST_PATH];
    Test_Text(from, sizeof from, "%s/%s.z64", s_fixtures, kind);
    copy(from, under("roms/a.z64"));
}

/** The panel dims the whole game and a second press opens none. Going back closes it, and nothing is loaded again for nothing. */
static void a_look_changes_nothing(void) {
    Test_Check(draw() == 0 && !Sys_AddContentActive(), "nothing is drawn before the press");
    Sys_AddContentInput(MOTECH_INSET_ACCEPT);
    Sys_AddContentTick();
    open_overlay();
    Test_Check(s_first.dst.w == WIDTH && s_first.dst.h == HEIGHT && s_first.color.r == 0 && s_first.color.a > 0 && s_first.color.a < 255,
               "the first rectangle dims the game");
    Test_Check(s_silent && s_holds == 1, "the music is silent");
    const InstContentSetup again = setup_of();
    Test_Check(Sys_AddContentOpen(&again, &k_hooks, nullptr) == MOTECH_ERR_EXISTS && s_holds == 1, "a second press opens none");
    Sys_AddContentTick();
    Test_Check(Sys_AddContentActive(), "it stays open");
    Sys_AddContentInput(MOTECH_INSET_BACK);
    Sys_AddContentTick();
    Test_Check(!Sys_AddContentActive() && !s_silent && s_holds == 2, "back closes it and the music comes back");
    Sys_AddContentTick();
    Test_Check(s_reloads == 0 && draw() == 0, "nothing was added, so nothing is loaded");
}

/** From the main menu the packs are loaded as soon as the installer is closed. */
static void an_install_is_loaded_at_once(void) {
    put_rom("good");
    open_overlay();
    add_first_file();
    Test_Check(there("games/ragewars/fake-good.pk3") && s_reloads == 0 && s_silent, "installed, and nothing loaded behind the panel");
    Sys_AddContentInput(MOTECH_INSET_BACK);
    for (int i = 0; i < TICKS_MOST && s_reloads == 0; ++i)
        Sys_AddContentTick();
    Test_Check(s_reloads == 1 && !Sys_AddContentActive() && !s_silent, "the packs are loaded once it is closed");
    Sys_AddContentTick();
    Test_Check(s_reloads == 1, "and once alone");
}

/** In a match the pack lies on the disk and is loaded only after the match, whatever the player does until then. */
static void a_match_keeps_its_packs(void) {
    s_match = true;
    put_rom("alt");
    open_overlay();
    add_first_file();
    Sys_AddContentInput(MOTECH_INSET_BACK);
    for (int i = 0; i < 100; ++i)
        Sys_AddContentTick();
    Test_Check(there("games/ragewars/fake-alt.pk3") && !Sys_AddContentActive() && !s_silent, "installed and closed in the match");
    open_overlay();
    Sys_AddContentInput(MOTECH_INSET_BACK);
    Sys_AddContentTick();
    Test_Check(s_reloads == 1, "a second look in the same match loads nothing either");
    s_match = false;
    for (int i = 0; i < TICKS_MOST && s_reloads == 1; ++i)
        Sys_AddContentTick();
    Test_Check(s_reloads == 2, "the end of the match loads the packs");
}

/** The wheel scrolls down with a turn down. A move, a release and a point outside the window are no press. */
static void the_pointer_points(void) {
    enum { FILES = 20 };
    for (int i = 0; i < FILES; ++i) {
        char rel[64];
        Test_Text(rel, sizeof rel, "roms/b%02d.z64", i);
        put(under(rel), "x", 1);
    }
    open_overlay();
    (void)draw();
    const MoTechPointerSurface surface = {WIDTH, HEIGHT, WIDTH, HEIGHT};
    const MoTechRect row = s_frame.hits[0].rect;
    MoTechPointerEvent event = {.kind = MOTECH_POINTER_WHEEL, .wheel = -1, .point = {row.x + 1, row.y + 1}};
    const size_t first = s_frame.hits[0].target.index;
    Sys_AddContentPointer(&event, surface);
    (void)draw();
    Test_Check(s_frame.hits[0].target.index > first, "a turn down shows the rows below");
    event.kind = MOTECH_POINTER_RELEASE;
    Sys_AddContentPointer(&event, surface);
    event.kind = MOTECH_POINTER_MOVE;
    Sys_AddContentPointer(&event, surface);
    event = (MoTechPointerEvent){.kind = MOTECH_POINTER_PRESS, .point = {-5.0f, -5.0f}};
    Sys_AddContentPointer(&event, surface);
    Test_Check(motech_installer_rom_count(s_drawn) == 0, "nothing was marked");
    Sys_AddContentShutdown();
}

/** A disc image is read whole. No picture waits for it, and a cancel or the end of the game stops the reading. */
static void a_disc_is_read_beside_the_pictures(void) {
    enum { DISC_BYTES = 32 << 20 };
    uint8_t *disc = calloc(1, DISC_BYTES);
    Test_Check(disc != nullptr, "the memory of a disc");
    memcpy(disc, "MComprHD", 8);
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->remove_all(fs->self, under("roms")) == MOTECH_OK && (fs->mkdir)(fs->self, under("roms")) == MOTECH_OK,
               "an empty ROM folder");
    put(under("roms/disc.chd"), disc, DISC_BYTES);
    free(disc);
    open_overlay();
    click(MOTECH_INSET_ROW, 1);
    click(MOTECH_INSET_BUTTON, 0);
    tick_until(MOTECH_INSTALLER_REVIEW);
    Test_Check(atomic_load(&s_read_in_ticks) == 0, "no picture read a piece of it");

    Sys_AddContentInput(MOTECH_INSET_BACK); /* to the list of files */
    click(MOTECH_INSET_BUTTON, 0);
    Sys_AddContentTick();
    Sys_AddContentInput(MOTECH_INSET_BACK); /* a cancel while the disc is read */
    Test_Check(motech_installer_phase(s_drawn) == MOTECH_INSTALLER_BROWSE, "the cancel ends the check");
    click(MOTECH_INSET_BUTTON, 0);
    Sys_AddContentTick();
    Sys_AddContentShutdown(); /* and the game ends while it is read again */
    Test_Check(!Sys_AddContentActive() && atomic_load(&s_read_in_ticks) == 0, "the reading ends with the game");
}

/** The end of the game closes an open installer and forgets what waits. */
static void the_game_can_end(void) {
    const int before = s_reloads;
    open_overlay();
    Sys_AddContentShutdown();
    Test_Check(!Sys_AddContentActive() && !s_silent && draw() == 0, "the panel is gone with the game");
    Sys_AddContentTick();
    Sys_AddContentShutdown();
    Test_Check(s_reloads == before, "and nothing is loaded");
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_add_content_overlay FIXTURES WORK_DIR");
    s_fixtures = argv[1];
    disk_start(argv[2]);
    s_pictures = thrd_current();
    a_look_changes_nothing();
    an_install_is_loaded_at_once();
    a_match_keeps_its_packs();
    the_pointer_points();
    a_disc_is_read_beside_the_pictures();
    the_game_can_end();
    return 0;
}
