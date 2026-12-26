/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_version.h"

int inst_version_compare(const char *candidate, const char *installed) {
    if (!installed || !installed[0])
        return 0;
    const ShimmyVersionSummary s = inst_shimmy_compare(installed, candidate);
    if (s.relation == SHIMMY_VER_UPGRADE)
        return 1;
    return s.relation == SHIMMY_VER_DOWNGRADE ? -1 : 0;
}
