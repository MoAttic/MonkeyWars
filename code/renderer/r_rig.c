/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rig of the level on screen: set by the level loader, read once a frame by the model renderer. */
#include "r_rig.h"

#include <pthread.h>

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static R_Rig s_rig;
static bool s_present;

void R_RigSet(const R_Rig *rig) {
    pthread_mutex_lock(&s_lock);
    s_rig = *rig;
    s_present = true;
    pthread_mutex_unlock(&s_lock);
}

void R_RigClear(void) {
    pthread_mutex_lock(&s_lock);
    s_present = false;
    pthread_mutex_unlock(&s_lock);
}

bool R_RigSnapshot(R_Rig *out) {
    pthread_mutex_lock(&s_lock);
    const bool present = s_present;
    if (present)
        *out = s_rig;
    pthread_mutex_unlock(&s_lock);
    return present;
}
