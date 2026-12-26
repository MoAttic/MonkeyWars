/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The resolution and frame rate transactions at every odd size and rate: the config.cfg bytes, the
 * console lines and the refusals. The window owner and the disk are fakes. */
#include "../test_text.h"
#include "client/cl_framerate.h"
#include "client/cl_resolution.h"
#include "poisoned.h"

typedef struct {
    Digest *digest;
    bool refuse, fail_write;
} Host;

static bool apply_window(void *context, const CL_Resolution *requested, CL_Resolution *effective,
                         char *error, size_t capacity) {
    Host *host = context;
    if (host->refuse) {
        Test_Text(error, capacity, "window refused");
        return false;
    }
    *effective = *requested;
    return true;
}

static bool apply_unlock(void *context, int requested, int *effective, char *error,
                         size_t capacity) {
    (void)context;
    (void)error;
    (void)capacity;
    *effective = requested;
    return true;
}

static bool save_unlock(void *context, MoTechConfig *config, char *error, size_t capacity) {
    (void)context;
    (void)error;
    (void)capacity;
    return motech_config_save(config, "config.cfg") >= 0;
}

static int write_config(void *context, const char *path, const char *text, size_t size) {
    Host *host = context;
    if (host->fail_write)
        return -1;
    Digest_Text(host->digest, path);
    Digest_Bytes(host->digest, text, size);
    return 0;
}

static void console_line(void *context, const char *text) {
    Host *host = context;
    Digest_Text(host->digest, text);
}

static bool same_display(const CL_Resolution *a, const CL_Resolution *b) {
    return a->width == b->width && a->height == b->height && a->fullscreen == b->fullscreen &&
           a->render_scale == b->render_scale && a->aspect_ratio == b->aspect_ratio;
}

static void resolution(MoTechEngine *engine, Host *host, const Cell *cell) {
    CL_ResolutionSettings settings;
    memset(&settings, cell->poison, sizeof settings);
    Test_Check(CL_ResolutionInit(&settings, engine, apply_window, host), "init");
    const CL_Resolution start = {640, 480, CL_WIN_BORDERLESS, 100, CL_ASPECT_AUTO};
    const CL_Resolution wanted = {cell->width, cell->height, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
    Test_Check(CL_ResolutionConfirm(&settings, &start) && CL_ResolutionApply(&settings, &wanted),
               "apply");
    CL_Resolution read;
    memset(&read, cell->poison, sizeof read);
    Test_Check(CL_ResolutionRead(&settings, &read) && same_display(&read, &wanted),
               "the cvars hold the size");

    CL_Resolution bad[] = {wanted, wanted, wanted, wanted};
    bad[0].width = 0;
    bad[1].height = -1;
    bad[2].fullscreen = CL_WIN_FULLSCREEN + 1;
    bad[3].aspect_ratio = CL_ASPECT_MAX + 1;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!CL_ResolutionApply(&settings, &bad[i]) &&
                       same_display(&settings.working, &wanted),
                   "refused");

    host->fail_write = true;
    Test_Check(!CL_ResolutionApply(&settings, &start) && settings.working_valid &&
                   same_display(&settings.working, &wanted),
               "a failed save restores the display");
    host->fail_write = false;
    host->refuse = true;
    Test_Check(!CL_ResolutionApply(&settings, &start) && same_display(&settings.working, &wanted),
               "window refused");
    host->refuse = false;
    Digest_Text(host->digest, settings.error);
}

static void framerate(MoTechEngine *engine, Host *host, const Cell *cell) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    CL_FramerateSettings settings;
    memset(&settings, cell->poison, sizeof settings);
    Test_Check(CL_FramerateInitDisplay(cvars) &&
                   CL_FramerateInit(&settings, engine, 0, nullptr, apply_unlock, save_unlock, host),
               "init");
    char rate[CL_FRAMERATE_VALUE];
    Test_Text(rate, sizeof rate, "%d", cell->hz);
    Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, rate) == MOTECH_OK, "the rate");
    static const char *const bad[] = {"", "1", "100001", "-37", "984hz", "18446744073709551653"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, bad[i]) != MOTECH_OK, "a bad cap is refused");
    CL_Presentation presentation;
    memset(&presentation, cell->poison, sizeof presentation);
    Test_Check(CL_FramerateReadDisplay(cvars, &presentation) &&
                   presentation.cap_policy == CL_CAP_FIXED &&
                   presentation.cap_hz == (uint32_t)cell->hz,
               "reads back");
    char text[CL_FRAMERATE_VALUE];
    memset(text, cell->poison, sizeof text);
    Test_Check(CL_FramerateFormatCap(&presentation, text, sizeof text) && strcmp(text, rate) == 0,
               "formats");

    const int on = 1, off = 0, third = 2;
    Test_Check(CL_FramerateApply(&settings, &on) == CL_FPS_OK, "unlock");
    host->fail_write = true;
    Test_Check(CL_FramerateApply(&settings, &off) == CL_FPS_SAVE_FAILED && settings.effective == 1,
               "restored");
    host->fail_write = false;
    Digest_Text(host->digest, settings.error);
    Test_Check(CL_FramerateApply(&settings, &third) == CL_FPS_INVALID, "no third state");
    Digest_Text(host->digest, settings.error);
    Test_Check(CL_FramerateApply(&settings, &off) == CL_FPS_OK, "lock");
    (void)motech_console_exec(motech_engine_console(engine), "fps_settings");
    Digest_Text(host->digest, settings.committed);
}

static void scenario(Digest *digest, const Cell *cell) {
    Host host = {.digest = digest};
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    motech_console_set_output(motech_engine_console(engine), console_line, &host);
    motech_config_set_writer(motech_engine_config(engine), write_config, &host);
    /* Both settings stay registered until the engine ends, and no command runs after their scope.
     */
    resolution(engine, &host, cell);
    framerate(engine, &host, cell);
    motech_engine_destroy(engine);
}

int main(void) {
    Cell cells[CELLS_MAX];
    Poisoned_Check(scenario, cells, Matrix_Fill(cells), true);
    return 0;
}
