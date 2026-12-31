/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The state of the support screen. See support_state.h.
 */
#include "ui/screens/support_state.h"

#include <stddef.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

/** The words before the address of a link. */
static const char k_opens[] = "Opens ";

static SupportCopy s_copy;
static SupportOpenLink s_open_link;
static bool s_waits;

/**
 * Tells whether a link has a label and an address that fits the line under it.
 * @param label The label.
 * @param url The address.
 * @return True for a link the screen can show.
 */
static bool link_ok(const char *label, const char *url) {
    return label && url && strlen(url) + sizeof k_opens <= SUPPORT_HELPER_CAP;
}

int Support_Arm(const MoTechSupportSplash *splash, SupportOpenLink open_link) {
    if (!splash || !open_link) {
        return MOTECH_ERR_INVALID;
    }
    if (!link_ok(splash->link_label, splash->support_url) || !link_ok(splash->more_work_label, splash->more_work_url)) {
        return MOTECH_ERR_INVALID;
    }
    s_copy.splash = *splash;
    Com_Text(s_copy.link_helper, sizeof s_copy.link_helper, "%s%s", k_opens, splash->support_url);
    Com_Text(s_copy.more_work_helper, sizeof s_copy.more_work_helper, "%s%s", k_opens, splash->more_work_url);
    s_open_link = open_link;
    s_waits = true;
    return MOTECH_OK;
}

bool Support_Waits(void) {
    return s_waits;
}

const SupportCopy *Support_Copy(void) {
    return &s_copy;
}

int Support_Follow(int id) {
    const bool link = id == SUPPORT_ID_LINK || id == SUPPORT_ID_MORE_WORK;
    if (!s_open_link || !link) {
        return MOTECH_ERR_INVALID;
    }
    s_open_link(id == SUPPORT_ID_LINK ? s_copy.splash.support_url : s_copy.splash.more_work_url);
    return MOTECH_OK;
}

void Support_Done(void) {
    s_waits = false;
}
