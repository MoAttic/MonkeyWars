/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The content installer over the menus (sys_add_content.h). */
#include "sys/sys_add_content.h"

#include <stdio.h>

#include "motech/status.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"
#include "ui/ui_boot.h"
#include "ui/ui_inset.h"

/** The part of a picture that the work of the installer may take, a quarter of one at 60 a second. */
static constexpr uint64_t WORK_NS = 4000000u;

static struct {
    InstContent *content;       /* what the installer was opened with last, which the light needs after it */
    MoTechInstaller *installer; /* nullptr while none is open */
    const SysAddContentHooks *hooks;
    void *light; /* the work after an install */
    bool due;    /* something was added and the packs are not loaded again yet */
} s_add;

/* The marked files are read and hashed on a thread of their own: a disc image takes far too long in the slices of a picture. One
 * thread at a time may use the installer, so every use of it while it is open holds the lock. The reader gives way between two
 * pieces to a picture or an input that waits. */
static struct {
    Sys_Mutex *lock;
    Sys_Cond *turn;
    Sys_Thread *thread;
    atomic_int waiting;
    atomic_bool stop;
    bool reading; /* under the lock: the thread has not left its loop */
} s_check;

static void refused(const char *what, int status) {
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "content: %s was refused: %s\n", what, motech_status_name(status));
}

/** Takes the installer from the thread that reads. */
static void take(void) {
    (void)atomic_fetch_add(&s_check.waiting, 1);
    Sys_MutexLock(s_check.lock);
    (void)atomic_fetch_sub(&s_check.waiting, 1);
}

static void give_back(void) {
    Sys_CondSignal(s_check.turn);
    Sys_MutexUnlock(s_check.lock);
}

/** Reads the marked files until they are judged, the player leaves the check or the installer is put away. */
static int check_run(void *context) {
    (void)context;
    int status = MOTECH_OK;
    Sys_MutexLock(s_check.lock);
    while (status == MOTECH_OK && !atomic_load(&s_check.stop) &&
           motech_installer_phase(s_add.installer) == MOTECH_INSTALLER_CHECK) {
        if (atomic_load(&s_check.waiting) > 0)
            Sys_CondWait(s_check.turn, s_check.lock);
        else
            status = motech_installer_step(s_add.installer);
    }
    refused("a step", status);
    s_check.reading = false;
    Sys_MutexUnlock(s_check.lock);
    return 0;
}

static void check_join(void) {
    (void)Sys_ThreadJoin(s_check.thread);
    s_check.thread = nullptr;
}

/** Starts the reader unless it runs. The caller holds the lock. */
static void check_start(void) {
    if (s_check.reading)
        return;
    check_join(); /* one that has left its loop */
    s_check.reading = true;
    s_check.thread = Sys_ThreadStart("add content check", check_run, nullptr);
    if (!s_check.thread) {
        s_check.reading = false;
        refused("the thread that reads the files", MOTECH_ERR_NOMEM);
    }
}

static void check_close(void) {
    Sys_CondDestroy(s_check.turn);
    Sys_MutexDestroy(s_check.lock);
    s_check.turn = nullptr;
    s_check.lock = nullptr;
}

/** Lays out the panel for a picture (UI_InsetFrameFn). */
static int panel_frame(void *user, float width, float height, MoTechInsetFrame *out) {
    take();
    const int status = motech_installer_frame(user, width, height, out);
    give_back();
    return status;
}

int Sys_AddContentOpen(const InstContentSetup *setup, const SysAddContentHooks *hooks, const SysBootFont *font) {
    if (Sys_AddContentActive())
        return MOTECH_ERR_EXISTS;
    InstContent *content = inst_content_open(setup);
    if (!content)
        return MOTECH_ERR_NOMEM;
    s_check.lock = Sys_MutexCreate();
    s_check.turn = Sys_CondCreate();
    const int status = s_check.lock && s_check.turn
                           ? motech_installer_create(inst_content_config(content), &s_add.installer)
                           : MOTECH_ERR_NOMEM;
    if (status != MOTECH_OK) {
        check_close();
        inst_content_close(content);
        return status;
    }
    inst_content_close(s_add.content);
    s_add.content = content;
    s_add.hooks = hooks;
    hooks->hold_music(true);
    UI_InsetSet(panel_frame, s_add.installer, font);
    return MOTECH_OK;
}

bool Sys_AddContentActive(void) {
    return s_add.installer || s_add.light;
}

/** Tells whether the player has not left the installer yet. The caller holds the lock. */
static bool is_open(void) {
    return motech_installer_phase(s_add.installer) != MOTECH_INSTALLER_CLOSED;
}

void Sys_AddContentInput(MoTechInsetInput input) {
    if (!s_add.installer)
        return;
    take();
    if (is_open())
        refused("an input", motech_installer_input(s_add.installer, input));
    give_back();
}

void Sys_AddContentPointer(const MoTechPointerEvent *event, MoTechPointerSurface surface) {
    MoTechPointerPoint at = {0.0f, 0.0f};
    MoTechInstallerPointer told = {.kind = MOTECH_INSTALLER_POINT};
    if (!s_add.installer || motech_pointer_map(surface, event->point, &at) != MOTECH_OK)
        return;
    told.x = at.x;
    told.y = at.y;
    switch (event->kind) {
    case MOTECH_POINTER_MOVE:
        break;
    case MOTECH_POINTER_PRESS:
        told.kind = MOTECH_INSTALLER_PRESS;
        break;
    case MOTECH_POINTER_WHEEL:
        told.kind = MOTECH_INSTALLER_WHEEL;
        told.wheel = -event->wheel; /* a turn up is above 0 there, and a row down is here */
        break;
    case MOTECH_POINTER_RELEASE:
    case MOTECH_POINTER_BACK:
    default:
        return;
    }
    take();
    if (is_open())
        refused("a pointer", motech_installer_pointer(s_add.installer, told));
    give_back();
}

/** Takes the panel down and frees the installer. The music comes back at once, whatever follows. */
static void put_away(void) {
    UI_InsetSet(nullptr, nullptr, nullptr);
    atomic_store(&s_check.stop, true);
    check_join();
    atomic_store(&s_check.stop, false);
    motech_installer_destroy(s_add.installer);
    s_add.installer = nullptr;
    check_close();
    s_add.hooks->hold_music(false);
}

/** Works on the installs of the open installer until its time of the picture is spent. */
static void work(void) {
    const uint64_t until = Sys_Nanoseconds() + WORK_NS;
    int status = MOTECH_OK;
    while (status == MOTECH_OK && motech_installer_busy(s_add.installer) && Sys_Nanoseconds() < until)
        status = motech_installer_step(s_add.installer);
    refused("a step", status);
}

static void load_packs(void) {
    s_add.due = false;
    s_add.hooks->reload();
}

/** Ends the light and shows its bar no more. */
static void light_end(void) {
    inst_content_config(s_add.content)->host.end(s_add.light);
    s_add.light = nullptr;
    UI_ProgressOverlaySet(false, 0.0f, nullptr);
}

/** Goes on with the light of the levels under a bar. The packs are loaded after it, also when it failed: a level shows its old light
 * then. */
static void light_step(void) {
    MoTechInstallerProgress at = {0};
    const int status = inst_content_config(s_add.content)->host.step(s_add.light, &at);
    if (status == MOTECH_OK && !at.done) {
        UI_ProgressOverlaySet(true, at.fraction, "LIGHTING THE LEVELS");
        return;
    }
    light_end();
    load_packs();
}

void Sys_AddContentTick(void) {
    if (s_add.installer) {
        take();
        if (motech_installer_phase(s_add.installer) == MOTECH_INSTALLER_CHECK)
            check_start();
        else
            work();
        const bool open = is_open();
        give_back();
        if (open)
            return;
        s_add.due = s_add.due || motech_installer_totals(s_add.installer).added > 0;
        put_away();
    }
    if (s_add.light) {
        light_step();
    } else if (s_add.due && !s_add.hooks->waits()) {
        const int status = inst_content_light(s_add.content, &s_add.light);
        refused("the light of the levels", status);
        if (status != MOTECH_OK)
            load_packs();
    }
}

void Sys_AddContentShutdown(void) {
    if (s_add.installer)
        put_away();
    if (s_add.light)
        light_end();
    inst_content_close(s_add.content);
    s_add.content = nullptr;
    s_add.due = false;
}
