/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "mixout.h"

#include <ctype.h>
#include <string.h>

MixoutResult mixout_mapping(MixoutLayout layout, MixoutMapping *mapping)
{
    static const MixoutMapping mono = {1, {MIXOUT_FRONT_CENTER}};
    static const MixoutMapping stereo = {2, {MIXOUT_FRONT_LEFT, MIXOUT_FRONT_RIGHT}};
    static const MixoutMapping surround_5_1 = {6, {MIXOUT_FRONT_LEFT, MIXOUT_FRONT_RIGHT, MIXOUT_FRONT_CENTER, MIXOUT_LFE,
                                                    MIXOUT_REAR_LEFT, MIXOUT_REAR_RIGHT}};
    static const MixoutMapping surround_7_1 = {8, {MIXOUT_FRONT_LEFT, MIXOUT_FRONT_RIGHT, MIXOUT_FRONT_CENTER, MIXOUT_LFE,
                                                    MIXOUT_REAR_LEFT, MIXOUT_REAR_RIGHT, MIXOUT_SIDE_LEFT, MIXOUT_SIDE_RIGHT}};
    if (!mapping) return MIXOUT_INVALID;
    *mapping = (MixoutMapping){0};
    switch (layout) {
    case MIXOUT_MONO: *mapping = mono; return MIXOUT_OK;
    case MIXOUT_STEREO: *mapping = stereo; return MIXOUT_OK;
    case MIXOUT_5_1: *mapping = surround_5_1; return MIXOUT_OK;
    case MIXOUT_7_1: *mapping = surround_7_1; return MIXOUT_OK;
    default: return MIXOUT_UNSUPPORTED;
    }
}

static bool same_text(const char *a, const char *b)
{
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return *a == *b;
}

MixoutLayout mixout_layout_parse(const char *text)
{
    static const struct { const char *name; MixoutLayout layout; } names[] = {
        {"mono", MIXOUT_MONO}, {"stereo", MIXOUT_STEREO}, {"5.1", MIXOUT_5_1}, {"7.1", MIXOUT_7_1}};
    if (text)
        for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
            if (same_text(text, names[i].name)) return names[i].layout;
    return MIXOUT_AUTO;
}

const char *mixout_layout_name(MixoutLayout layout)
{
    switch (layout) {
    case MIXOUT_MONO: return "mono";
    case MIXOUT_STEREO: return "stereo";
    case MIXOUT_5_1: return "5.1";
    case MIXOUT_7_1: return "7.1";
    default: return "auto";
    }
}

MixoutLayout mixout_layout_for_channels(int channels)
{
    if (channels >= 8) return MIXOUT_7_1;
    if (channels >= 6) return MIXOUT_5_1;
    return channels == 1 ? MIXOUT_MONO : MIXOUT_STEREO;
}

MixoutSpatial mixout_spatial_parse(const char *text)
{
    if (text && same_text(text, "hrtf")) return MIXOUT_SPATIAL_HRTF;
    if (text && same_text(text, "surround")) return MIXOUT_SPATIAL_SURROUND;
    return MIXOUT_SPATIAL_OFF;
}

const char *mixout_spatial_name(MixoutSpatial spatial)
{
    return spatial == MIXOUT_SPATIAL_HRTF ? "hrtf" : spatial == MIXOUT_SPATIAL_SURROUND ? "surround" : "off";
}

int mixout_pick_device(const char *const *names, int count, const char *wanted)
{
    if (!names || !wanted || !wanted[0] || same_text(wanted, "auto")) return -1;
    for (int i = 0; i < count; ++i)
        if (names[i] && !strcmp(names[i], wanted)) return i;
    return -1;
}
