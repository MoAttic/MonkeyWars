/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The live apply seam: every cvar write marks the domain that owns the cvar dirty, and one reconcile call at the
 * top of the frame applies each dirty domain in place. A domain the platform refuses is rolled back: its cvars take the
 * last working values again, the live state is applied again from them, and the exact refusal is reported. Nothing is
 * swapped for another value silently.
 */
#ifndef SYS_LIVE_H
#define SYS_LIVE_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/cvar.h"
#include "qcommon/com_seat.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The settings domains, in the order a reconcile applies them. The backend comes before the domains it resets. */
typedef enum SysLiveDomain {
    SYS_LIVE_THREADING,
    SYS_LIVE_BACKEND,
    SYS_LIVE_DISPLAY,
    SYS_LIVE_PRESENTATION,
    SYS_LIVE_GRAPHICS,
    SYS_LIVE_VFS_MODS,
    SYS_LIVE_DOMAIN_COUNT
} SysLiveDomain;

/** The most cvars one domain owns, one of each seat among them, and the most all domains own. */
#define SYS_LIVE_DOMAIN_CVARS (32 + COM_SEAT_MAX)
#define SYS_LIVE_CVARS (64 + COM_SEAT_MAX)
/** The longest cvar text the rollback snapshot keeps. */
#define SYS_LIVE_TEXT 128
/** The longest refusal text. */
#define SYS_LIVE_ERROR 256
/** The most refusals one reconcile reports. */
#define SYS_LIVE_REFUSALS SYS_LIVE_DOMAIN_COUNT

/**
 * Applies one domain from the cvars as they stand now. A refusal fills error with the exact cause and leaves the live
 * state as it was before the call.
 * @param user The caller context.
 * @param domain The domain to apply.
 * @param cvars Registry that holds the settings.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the live state now matches the cvars of the domain.
 */
typedef bool (*SysLiveApplyFn)(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error,
                               size_t capacity);

/** One refusal of the last reconcile. */
typedef struct SysLiveRefusal {
    SysLiveDomain domain;
    char error[SYS_LIVE_ERROR];
} SysLiveRefusal;

/** A cvar and the domain that owns it. */
typedef struct SysLiveOwned {
    const MoTechCvar *cvar;
    SysLiveDomain domain;
} SysLiveOwned;

/** The seam state: the dirty domains, the last working cvar values and the refusals of the last reconcile. */
typedef struct SysLive {
    MoTechCvarRegistry *cvars;
    SysLiveApplyFn apply;
    void *user;
    SysLiveOwned owned[SYS_LIVE_CVARS]; /* found once, since every frame looks at each */
    size_t owned_count;
    bool dirty[SYS_LIVE_DOMAIN_COUNT];
    char good[SYS_LIVE_DOMAIN_COUNT][SYS_LIVE_DOMAIN_CVARS][SYS_LIVE_TEXT];
    SysLiveRefusal refusals[SYS_LIVE_REFUSALS];
    size_t refusal_count;
    bool failed; /* a rollback was refused too, so the live state is unknown */
} SysLive;

/**
 * Names a domain.
 * @param domain The domain.
 * @return A fixed name such as Display, or Unknown for a value outside the enum.
 */
const char *SysLive_DomainName(SysLiveDomain domain);

/**
 * Finds the domain that owns a cvar.
 * @param name Cvar name.
 * @param domain Receives the domain.
 * @return True when a domain owns the cvar.
 */
bool SysLive_DomainOf(const char *name, SysLiveDomain *domain);

/**
 * Lists the cvars a domain owns.
 * @param cvars Registry that holds every domain cvar.
 * @param domain The domain.
 * @param names Receives up to SYS_LIVE_DOMAIN_CVARS names, which the registry keeps.
 * @return How many cvars the domain owns.
 */
size_t SysLive_DomainCvars(const MoTechCvarRegistry *cvars, SysLiveDomain domain, const char *names[SYS_LIVE_DOMAIN_CVARS]);

/**
 * Starts the seam on a registry whose cvars hold the settings the live state matches now. The values become the last
 * working ones, the modified marks are cleared and no domain is dirty.
 * @param live Receives the seam.
 * @param cvars Registry that holds every domain cvar.
 * @param apply The domain apply call.
 * @param user Context passed to apply.
 * @return False when a domain cvar is not registered, after naming it on stderr.
 */
[[nodiscard]] bool SysLive_Init(SysLive *live, MoTechCvarRegistry *cvars, SysLiveApplyFn apply, void *user);

/**
 * Overrides the last working rollback value of one domain cvar. Use right after SysLive_Init when startup opened a
 * live default that differs from the cvar's initial requested value.
 * @param live The seam.
 * @param name Domain cvar name.
 * @param value Last working value text.
 * @return True when the cvar belongs to a domain and its rollback value was updated.
 */
bool SysLive_SetGood(SysLive *live, const char *name, const char *value);

/**
 * Marks a domain dirty, for a change that is not a cvar write such as an expansion pack added.
 * @param live The seam.
 * @param domain The domain.
 */
void SysLive_MarkDirty(SysLive *live, SysLiveDomain domain);

/**
 * Reads the modified marks of the domain cvars, marks the owning domains dirty and clears the marks. An Options write
 * and a console write both set the mark, so this is the one place a write becomes a dirty domain.
 * @param live The seam.
 * @return How many domains are dirty.
 */
size_t SysLive_Collect(SysLive *live);

/**
 * Tests whether a domain is dirty.
 * @param live The seam.
 * @param domain The domain.
 * @return True when the domain waits for a reconcile.
 */
bool SysLive_IsDirty(const SysLive *live, SysLiveDomain domain);

/**
 * Collects the writes and applies every dirty domain in order. A domain that is refused is rolled back and reported on
 * stderr. A domain that applied marks the domains its change resets: a new backend dirties display, presentation and
 * graphics, so they apply again on the new device in the same call. A refused backend dirties them too, since the
 * device was made again.
 * @param live The seam.
 * @return The number of refusals, or -1 when a rollback was refused too and the live state is unknown. Zero means every
 * dirty domain applied.
 */
int SysLive_Reconcile(SysLive *live);

#ifdef __cplusplus
}
#endif

#endif
