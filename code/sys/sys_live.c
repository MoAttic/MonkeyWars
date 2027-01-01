/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_live.h"

#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "sys_cvars.h"
#include "qcommon/com_format.h"

/** A cvar, or the cvars of every seat by the name without the number, and the domain that owns it. */
typedef struct Owner {
    const char *name;
    SysLiveDomain domain;
} Owner;

/** The cvars each domain owns. Every cvar of the two tables belongs to exactly one domain. */
static const Owner owners[] = {
    {SYS_CVAR_FULLSCREEN, SYS_LIVE_DISPLAY},
    {SYS_CVAR_WINDOW_WIDTH, SYS_LIVE_DISPLAY},
    {SYS_CVAR_WINDOW_HEIGHT, SYS_LIVE_DISPLAY},
    {SYS_CVAR_ASPECT_RATIO, SYS_LIVE_DISPLAY},
    {SYS_CVAR_DISPLAY, SYS_LIVE_DISPLAY},
    {SYS_CVAR_VSYNC, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_VRR, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_ORIENTATION, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_FPS_UNLOCK, SYS_LIVE_PRESENTATION},
    {SYS_CVAR_FPS_CAP, SYS_LIVE_PRESENTATION},
    {"r_brightness", SYS_LIVE_GRAPHICS},
    {"r_textureFilter", SYS_LIVE_GRAPHICS},
    {"r_oledCare", SYS_LIVE_GRAPHICS},
    {"r_crt", SYS_LIVE_GRAPHICS},
    {"r_aaMethod", SYS_LIVE_GRAPHICS},
    {"r_msaa", SYS_LIVE_GRAPHICS},
    {"r_levelDynamicLighting", SYS_LIVE_GRAPHICS},
    {"r_weaponDynamicLighting", SYS_LIVE_GRAPHICS},
    {"r_propDynamicLighting", SYS_LIVE_GRAPHICS},
    {"r_bumpMaps", SYS_LIVE_GRAPHICS},
    {"r_shadowQuality", SYS_LIVE_GRAPHICS},
    {"r_fog", SYS_LIVE_GRAPHICS},
    {"r_particles", SYS_LIVE_GRAPHICS},
    {"r_texAnimInterp", SYS_LIVE_GRAPHICS},
    {"r_fov", SYS_LIVE_GRAPHICS},
    {SYS_CVAR_RENDERER, SYS_LIVE_BACKEND},
    {SYS_CVAR_ADAPTER, SYS_LIVE_BACKEND},
    {SYS_CVAR_SMP, SYS_LIVE_THREADING},
    {SYS_CVAR_WORKER_THREADS, SYS_LIVE_THREADING},
    {SYS_CVAR_FS_GAME, SYS_LIVE_VFS_MODS},
};
static const Owner seat_owners[] = {{"r_fov", SYS_LIVE_GRAPHICS}};
enum {
    OWNER_COUNT = sizeof owners / sizeof *owners,
    SEAT_OWNER_COUNT = sizeof seat_owners / sizeof *seat_owners,
    OWNED_COUNT = OWNER_COUNT + SEAT_OWNER_COUNT * COM_SEAT_MAX
};
static_assert(OWNED_COUNT <= SYS_LIVE_CVARS, "the seam has room for every owned cvar");

/**
 * Names an owned cvar.
 *
 * @param index The cvar, below OWNED_COUNT. Those of the seats come last.
 * @param name Receives the name.
 * @return The domain that owns it.
 */
static SysLiveDomain owned_at(size_t index, char name[SYS_SEAT_CVAR_BYTES]) {
    if (index < OWNER_COUNT) {
        Com_Text(name, SYS_SEAT_CVAR_BYTES, "%s", owners[index].name);
        return owners[index].domain;
    }
    const Owner *owner = &seat_owners[(index - OWNER_COUNT) / COM_SEAT_MAX];
    Com_Text(name, SYS_SEAT_CVAR_BYTES, "%s%d", owner->name, (int)((index - OWNER_COUNT) % COM_SEAT_MAX) + 1);
    return owner->domain;
}

/**
 * Names a domain.
 *
 * @param domain The domain.
 * @return A fixed name.
 */
const char *SysLive_DomainName(SysLiveDomain domain) {
    static const char *const names[SYS_LIVE_DOMAIN_COUNT] = {"Threading", "RendererBackend", "Display",    "Presentation",
                                                             "Graphics",  "VfsMods"};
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
    for (size_t i = 0; name && domain && i < OWNER_COUNT; ++i)
        if (!strcmp(owners[i].name, name)) {
            *domain = owners[i].domain;
            return true;
        }
    for (size_t i = 0; name && domain && i < SEAT_OWNER_COUNT; ++i)
        if (Com_SeatOfCvar(seat_owners[i].name, name) >= 0) {
            *domain = seat_owners[i].domain;
            return true;
        }
    return false;
}

/**
 * Lists the cvars a domain owns.
 *
 * @param cvars Registry that holds every domain cvar.
 * @param domain The domain.
 * @param names Receives the names, which the registry keeps.
 * @return How many cvars the domain owns.
 */
size_t SysLive_DomainCvars(const MoTechCvarRegistry *cvars, SysLiveDomain domain, const char *names[SYS_LIVE_DOMAIN_CVARS]) {
    size_t count = 0;
    for (size_t i = 0; names && i < OWNED_COUNT; ++i) {
        char name[SYS_SEAT_CVAR_BYTES];
        if (owned_at(i, name) != domain)
            continue;
        const MoTechCvar *cvar = motech_cvar_find(cvars, name);
        if (cvar && count < SYS_LIVE_DOMAIN_CVARS)
            names[count++] = cvar->name;
    }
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
    const size_t count = SysLive_DomainCvars(live->cvars, domain, names);
    for (size_t i = 0; i < count; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(live->cvars, names[i]);
        Com_Text(live->good[domain][i], SYS_LIVE_TEXT, "%s", cvar ? cvar->string : "");
    }
}

/**
 * Finds a value of a domain that the rollback snapshot cannot keep whole. A cut value restored later would be another
 * setting, so such a value is never taken.
 *
 * @param cvars Registry that holds the settings.
 * @param domain The domain.
 * @return The name of the first cvar whose text is too long, or nullptr when every one fits.
 */
static const char *oversize(const MoTechCvarRegistry *cvars, SysLiveDomain domain) {
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    const size_t count = SysLive_DomainCvars(cvars, domain, names);
    for (size_t i = 0; i < count; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(cvars, names[i]);
        if (cvar && strlen(cvar->string) >= SYS_LIVE_TEXT)
            return names[i];
    }
    return nullptr;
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
    const size_t count = SysLive_DomainCvars(live->cvars, domain, names);
    bool ok = true;
    for (size_t i = 0; i < count; ++i) {
        if (motech_cvar_set(live->cvars, names[i], live->good[domain][i]) != MOTECH_OK) {
            (void)fprintf(stderr, "live: %s cannot take back %s\n", names[i], live->good[domain][i]);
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
 * @return False when a domain cvar is not registered or holds a value too long to keep.
 */
bool SysLive_Init(SysLive *live, MoTechCvarRegistry *cvars, SysLiveApplyFn apply, void *user) {
    if (!live || !cvars || !apply)
        return false;
    *live = (SysLive){.cvars = cvars, .apply = apply, .user = user};
    for (size_t i = 0; i < OWNED_COUNT; ++i) {
        char name[SYS_SEAT_CVAR_BYTES];
        const SysLiveDomain domain = owned_at(i, name);
        const MoTechCvar *cvar = motech_cvar_find(cvars, name);
        if (!cvar) {
            (void)fprintf(stderr, "live: %s is not registered\n", name);
            return false;
        }
        live->owned[live->owned_count++] = (SysLiveOwned){.cvar = cvar, .domain = domain};
    }
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain) {
        const char *name = oversize(cvars, (SysLiveDomain)domain);
        if (name) {
            (void)fprintf(stderr, "live: %s is longer than %d bytes\n", name, SYS_LIVE_TEXT - 1);
            return false;
        }
    }
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain)
        snapshot(live, (SysLiveDomain)domain);
    for (size_t i = 0; i < live->owned_count; ++i)
        motech_cvar_clear_modified(cvars, live->owned[i].cvar->name);
    return true;
}

/**
 * Overrides the last working rollback value of one domain cvar.
 *
 * @param live The seam.
 * @param name Domain cvar name.
 * @param value Last working value text.
 * @return True when the cvar belongs to a domain and its rollback value was updated. A value too long to keep whole is
 * refused.
 */
bool SysLive_SetGood(SysLive *live, const char *name, const char *value) {
    const bool given = live && name && value;
    if (!given || strlen(value) >= SYS_LIVE_TEXT)
        return false;
    SysLiveDomain domain;
    if (!SysLive_DomainOf(name, &domain))
        return false;
    const char *names[SYS_LIVE_DOMAIN_CVARS];
    const size_t count = SysLive_DomainCvars(live->cvars, domain, names);
    for (size_t i = 0; i < count; ++i) {
        if (!strcmp(names[i], name)) {
            Com_Text(live->good[domain][i], SYS_LIVE_TEXT, "%s", value);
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
    if (live && (unsigned)domain < SYS_LIVE_DOMAIN_COUNT)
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
    return live && (unsigned)domain < SYS_LIVE_DOMAIN_COUNT && live->dirty[domain];
}

/**
 * Turns the modified marks into dirty domains.
 *
 * @param live The seam.
 * @return How many domains are dirty.
 */
size_t SysLive_Collect(SysLive *live) {
    if (!live)
        return 0;
    for (size_t i = 0; i < live->owned_count; ++i) {
        const SysLiveOwned *owned = &live->owned[i];
        if (owned->cvar->modified) {
            live->dirty[owned->domain] = true;
            motech_cvar_clear_modified(live->cvars, owned->cvar->name);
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
 * @return 0 when applied, 1 when refused and rolled back, -1 when the rollback was refused too. The display and the
 * presentation give 1 then as well: the window keeps running as it is.
 */
static int reconcile_one(SysLive *live, SysLiveDomain domain) {
    char error[SYS_LIVE_ERROR] = "";
    const char *long_name = oversize(live->cvars, domain);
    if (long_name) {
        Com_Text(error, sizeof error, "%s is longer than %d bytes", long_name, SYS_LIVE_TEXT - 1);
    } else if (live->apply(live->user, domain, live->cvars, error, sizeof error)) {
        snapshot(live, domain);
        return 0;
    }
    if (!error[0])
        Com_Text(error, sizeof error, "the platform refused the change without a reason");
    if (live->refusal_count < SYS_LIVE_REFUSALS) {
        SysLiveRefusal *refusal = &live->refusals[live->refusal_count++];
        refusal->domain = domain;
        Com_Text(refusal->error, sizeof refusal->error, "%s", error);
    }
    (void)fprintf(stderr, "live: %s refused: %s\n", SysLive_DomainName(domain), error);
    const bool back = restore(live, domain);
    char again[SYS_LIVE_ERROR] = "";
    if (!back || !live->apply(live->user, domain, live->cvars, again, sizeof again)) {
        (void)fprintf(stderr, "live: %s rollback refused: %s\n", SysLive_DomainName(domain), again[0] ? again : "no reason");
        /* The last settings are back in the cvars, so a window that refuses them too costs nothing but the change. */
        const bool window_domain = domain == SYS_LIVE_DISPLAY || domain == SYS_LIVE_PRESENTATION;
        if (back && window_domain)
            return 1;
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
    if (!live)
        return -1;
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
