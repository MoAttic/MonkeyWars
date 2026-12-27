/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module MoTech's real audio options table over a faked output, for the menu tests that bind the options rows. The
 * output lists AUTO and the devices a test plugs in, renders every layout and takes every config.
 */
#ifndef TEST_AUDIO_TABLE_H
#define TEST_AUDIO_TABLE_H

#include <stddef.h>

#include "motech/audio_options.h"
#include "motech/status.h"

/** The devices plugged in beside AUTO. A test sets the count and the names. */
static const char *s_test_devices[4];
static size_t s_test_device_count;
static MoTechAudioOptions *s_test_table;

static inline size_t test_device_count(void *self) {
    (void)self;
    return s_test_device_count + 1;
}

static inline const char *test_device_key(void *self, size_t index) {
    (void)self;
    if (!index)
        return "auto";
    return index <= s_test_device_count ? s_test_devices[index - 1] : nullptr;
}

static inline const char *test_device_label(void *self, size_t index) {
    return index ? test_device_key(self, index) : "Auto";
}

static inline uint32_t test_speaker_layouts(void *self) {
    (void)self;
    return (1u << (unsigned)MOTECH_SPEAKERS_COUNT) - 1u;
}

static inline int test_apply(void *self, const MoTechAudioOutputConfig *config) {
    (void)self;
    (void)config;
    return MOTECH_OK;
}

static inline int test_set_muted(void *self, bool muted) {
    (void)self;
    (void)muted;
    return MOTECH_OK;
}

static inline void test_refused(void *user, const char *id, const char *text, int status) {
    (void)user;
    (void)id;
    (void)text;
    (void)status;
}

/** The binding's audio hook. */
static inline MoTechAudioOptions *test_audio_table(void) {
    return s_test_table;
}

/**
 * Opens the table over a registry that holds the four volume cvars.
 * @param cvars The registry.
 * @return MOTECH_OK, the status of motech_audio_options_create, or how many saved values were refused.
 */
static inline int test_audio_table_open(MoTechCvarRegistry *cvars) {
    static const MoTechAudioOutputApi output = {.device_count = test_device_count,
                                                .device_key = test_device_key,
                                                .device_label = test_device_label,
                                                .speaker_layouts = test_speaker_layouts,
                                                .apply = test_apply,
                                                .set_muted = test_set_muted};
    const MoTechAudioOptionsDesc desc = {
        .cvars = cvars,
        .output = &output,
        .opened = {"auto", MOTECH_SPEAKERS_AUTO, false, MOTECH_AUDIO_LATENCY_BALANCED},
        .focused = true,
        .refused = test_refused};
    const int status = motech_audio_options_create(&desc, &s_test_table);
    /* The game puts the saved values live as soon as the table stands (S_OptionsOpen). */
    return status == MOTECH_OK ? motech_audio_options_load(s_test_table) : status;
}

/** Closes the table before its registry goes. */
static inline void test_audio_table_close(void) {
    motech_audio_options_destroy(s_test_table);
    s_test_table = nullptr;
}

#endif
