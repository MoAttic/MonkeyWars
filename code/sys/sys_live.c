/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_live.h"

#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "sys_cvars.h"

/** The cvars each domain owns. Every cvar of the table belongs to exactly one domain. */
static const struct {
    const char *name;
    SysLiveDomain domain;
} owners[] = {
    {SYS_CVAR_FULLSCREEN, SYS_LIVE_DISPLAY},
    {SYS_CVAR_WINDOW_WIDTH, SYS_LIVE_DISPLAY},
    {SYS_CVAR_WINDOW_HEIGHT, SYS_LIVE_DISPLAY},
    {SYS_CVAR_RENDER_SCALE, SYS_LIVE_DISPLAY},
    {SYS_CVAR_ASPECT_RATIO, SYS_LIVE_DISPLAY},
    {SYS_CVAR_DISPLAY, SYS_LIVE_DISPLAY},
    {"r_renderScaleSmooth", SYS_LIVE_DISPLAY},
    {SYS_CVAR_VSYNC, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_VRR, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_FPS_UNLOCK, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_FPS_CAP, SYS_LIVE_PRESENTATION},
    {"r_brightness", SYS_LIVE_GRAPHICS},
    {"r_textureFilter", SYS_LIVE_GRAPHICS},
    {"r_msaa", SYS_LIVE_GRAPHICS},
    {"r_dynamicLighting", SYS_LIVE_GRAPHICS},
    {"r_lightingMode", SYS_LIVE_GRAPHICS},
    {"r_shadowQuality", SYS_LIVE_GRAPHICS},
    {"r_fog", SYS_LIVE_GRAPHICS},
    {"r_fov", SYS_LIVE_GRAPHICS},
    {"r_fov1", SYS_LIVE_GRAPHICS},
    {"r_fov2", SYS_LIVE_GRAPHICS},
    {"r_fov3", SYS_LIVE_GRAPHICS},
    {"r_fov4", SYS_LIVE_GRAPHICS},
    {"r_fov5", SYS_LIVE_GRAPHICS},
    {"r_fov6", SYS_LIVE_GRAPHICS},
    {"r_fov7", SYS_LIVE_GRAPHICS},
    {"r_fov8", SYS_LIVE_GRAPHICS},
    {SYS_CVAR_RENDERER, SYS_LIVE_BACKEND},
    {SYS_CVAR_ADAPTER, SYS_LIVE_BACKEND},
    {SYS_CVAR_SMP, SYS_LIVE_THREADING},
    {SYS_CVAR_WORKER_THREADS, SYS_LIVE_THREADING},
    {SYS_CVAR_AUDIO_DEVICE, SYS_LIVE_AUDIO},
    {SYS_CVAR_AUDIO_CHANNELS, SYS_LIVE_AUDIO},
    {SYS_CVAR_AUDIO_SPATIAL, SYS_LIVE_AUDIO},
    {SYS_CVAR_FS_GAME, SYS_LIVE_VFS_MODS},
};
enum { OWNER_COUNT = sizeof owners / sizeof *owners };

/**
 * Names a domain.
 *
 * @param domain The domain.
 * @return A fixed name.
 */
const char *SysLive_DomainName(SysLiveDomain domain) {
    static const char *const names[SYS_LIVE_DOMAIN_COUNT] = {"Threading", "RendererBackend", "Display",    "Presentation",
                                                             "Graphics",  "Audio",           "VfsMods"};
    return (unsigned)domain < SYS_LIVE_DOMAIN_COUNT ? names[domain] : "Unknown";
}

/**
 * Finds the domain that owns a cvar.
 *
 * @param name Cvar name.
 * @param domain Receives the domain.
 * @return True when a domain owns the cvar.
 */
bool SysLive_DomainOf(const char *name, SysLiveDomain *domain) {
    for (size_t i = 0; name && i < OWNER_COUNT; ++i)
        if (!strcmp(owners[i].name, name)) {
            *domain = owners[i].domain;
            return true;
        }
    return false;
}

/**
 * Lists the cvars a domain owns.
 *
 * @param domain The domain.
 * @param names Receives the borrowed names.
 * @return How many cvars the domain owns.
 */
size_t SysLive_DomainCvars(SysLiveDomain domain, const char *names[SYS_LIVE_DOMAIN_CVARS]) {
    size_t count = 0;
    for (size_t i = 0; i < OWNER_COUNT; ++i)
        if (owners[i].domain == domain && count < SYS_LIVE_DOMAIN_CVARS)
            names[count++] = owners[i].name;
    return count;
}

/**
 * Copies the current cvar text of a domain into the last working values.
 *
 * @param live The seam.
 * @param domain The domain.
 */
static void snapshot(SysLive *live, SysLiveDomain domain) {
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    const size_t count = SysLive_DomainCvars(domain, names);
    for (size_t i = 0; i < count; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(live->cvars, names[i]);
        snprintf(live->good[domain][i], SYS_LIVE_TEXT, "%s", cvar ? cvar->string : "");
    }
}

/**
 * Puts the cvars of a domain back to the last working values and clears their modified marks.
 *
 * @param live The seam.
 * @param domain The domain.
 * @return False when a cvar refused its own last working value.
 */
static bool restore(SysLive *live, SysLiveDomain domain) {
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    const size_t count = SysLive_DomainCvars(domain, names);
    bool ok = true;
    for (size_t i = 0; i < count; ++i) {
        if (motech_cvar_set(live->cvars, names[i], live->good[domain][i]) != MOTECH_OK) {
            fprintf(stderr, "live: %s cannot take back %s\n", names[i], live->good[domain][i]);
            ok = false;
        }
        motech_cvar_clear_modified(live->cvars, names[i]);
    }
    return ok;
}

/**
 * Starts the seam.
 *
 * @param live Receives the seam.
 * @param cvars Registry that holds every domain cvar.
 * @param apply The domain apply call.
 * @param user Context passed to apply.
 * @return False when a domain cvar is not registered.
 */
bool SysLive_Init(SysLive *live, MoTechCvarRegistry *cvars, SysLiveApplyFn apply, void *user) {
    if (!live || !cvars || !apply)
        return false;
    *live = (SysLive){.cvars = cvars, .apply = apply, .user = user};
    for (size_t i = 0; i < OWNER_COUNT; ++i)
        if (!motech_cvar_find(cvars, owners[i].name)) {
            fprintf(stderr, "live: %s is not registered\n", owners[i].name);
            return false;
        }
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain)
        snapshot(live, (SysLiveDomain)domain);
    for (size_t i = 0; i < OWNER_COUNT; ++i)
        motech_cvar_clear_modified(cvars, owners[i].name);
    return true;
}

/**
 * Overrides the last working rollback value of one domain cvar.
 *
 * @param live The seam.
 * @param name Domain cvar name.
 * @param value Last working value text.
 * @return True when the cvar belongs to a domain and its rollback value was updated.
 */
bool SysLive_SetGood(SysLive *live, const char *name, const char *value) {
    if (!live || !name || !value)
        return false;
    SysLiveDomain domain;
    if (!SysLive_DomainOf(name, &domain))
        return false;
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    const size_t count = SysLive_DomainCvars(domain, names);
    for (size_t i = 0; i < count; ++i) {
        if (!strcmp(names[i], name)) {
            snprintf(live->good[domain][i], SYS_LIVE_TEXT, "%s", value);
            return true;
        }
    }
    return false;
}

/**
 * Marks a domain dirty.
 *
 * @param live The seam.
 * @param domain The domain.
 */
void SysLive_MarkDirty(SysLive *live, SysLiveDomain domain) {
    if ((unsigned)domain < SYS_LIVE_DOMAIN_COUNT)
        live->dirty[domain] = true;
}

/**
 * Tests whether a domain is dirty.
 *
 * @param live The seam.
 * @param domain The domain.
 * @return True when the domain waits for a reconcile.
 */
bool SysLive_IsDirty(const SysLive *live, SysLiveDomain domain) {
    return (unsigned)domain < SYS_LIVE_DOMAIN_COUNT && live->dirty[domain];
}

/**
 * Turns the modified marks into dirty domains.
 *
 * @param live The seam.
 * @return How many domains are dirty.
 */
size_t SysLive_Collect(SysLive *live) {
    for (size_t i = 0; i < OWNER_COUNT; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(live->cvars, owners[i].name);
        if (cvar && cvar->modified) {
            live->dirty[owners[i].domain] = true;
            motech_cvar_clear_modified(live->cvars, owners[i].name);
        }
    }
    size_t count = 0;
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain)
        count += live->dirty[domain] ? 1u : 0u;
    return count;
}

/**
 * Applies one dirty domain, and rolls it back when the platform refuses it.
 *
 * @param live The seam.
 * @param domain The dirty domain.
 * @return 0 when applied, 1 when refused and rolled back, -1 when the rollback was refused too.
 */
static int reconcile_one(SysLive *live, SysLiveDomain domain) {
    char error[SYS_LIVE_ERROR] = "";
    if (live->apply(live->user, domain, live->cvars, error, sizeof error)) {
        snapshot(live, domain);
        return 0;
    }
    if (!error[0])
        snprintf(error, sizeof error, "the platform refused the change without a reason");
    if (live->refusal_count < SYS_LIVE_REFUSALS) {
        SysLiveRefusal *refusal = &live->refusals[live->refusal_count++];
        refusal->domain = domain;
        snprintf(refusal->error, sizeof refusal->error, "%s", error);
    }
    fprintf(stderr, "live: %s refused: %s\n", SysLive_DomainName(domain), error);
    const bool back = restore(live, domain);
    char again[SYS_LIVE_ERROR] = "";
    if (!back || !live->apply(live->user, domain, live->cvars, again, sizeof again)) {
        fprintf(stderr, "live: %s rollback refused: %s\n", SysLive_DomainName(domain), again[0] ? again : "no reason");
        live->failed = true;
        return -1;
    }
    return 1;
}

/**
 * Collects the writes and applies every dirty domain in order.
 *
 * @param live The seam.
 * @return The number of refusals, or -1 when a rollback was refused too.
 */
int SysLive_Reconcile(SysLive *live) {
    live->refusal_count = 0;
    (void)SysLive_Collect(live);
    int refused = 0;
    for (int index = 0; index < SYS_LIVE_DOMAIN_COUNT; ++index) {
        const SysLiveDomain domain = (SysLiveDomain)index;
        if (!live->dirty[domain])
            continue;
        live->dirty[domain] = false;
        const int result = reconcile_one(live, domain);
        if (result < 0)
            return -1;
        refused += result;
        if (domain == SYS_LIVE_BACKEND) {
            /* A device made again, the new one or the one a refusal kept, starts with its own targets, samplers and swap
             * mode, so the settings that fill them go again. */
            live->dirty[SYS_LIVE_DISPLAY] = true;
            live->dirty[SYS_LIVE_PRESENTATION] = true;
            live->dirty[SYS_LIVE_GRAPHICS] = true;
        }
    }
    return refused;
}
