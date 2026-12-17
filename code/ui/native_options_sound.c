/* SPDX-License-Identifier: GPL-3.0-or-later */
#if RAGE_NATIVE_SETTINGS
#include "ui/n64c_menu.h"
#include "native_options_rows.h"
#include "../game/include/PORT/NATIVE_OPTIONS.H"
#include <stdio.h>
#include <string.h>

/* The Sound Options bars (music and sound) and the Audio Output rows: the audio device, speaker layout and spatial
 * audio. The device list shows what the machine lists now (the
 * topology the host reports), filled when the page opens and refreshed live on hotplug so devices added or removed
 * while the menu is open update immediately. The first entry is AUTO: the system default device. */
enum { OPT_SOUND_DEVICES_MAX = 9, OPT_SOUND_ENTRY_TEXT = 20 };
static const char *const k_layout_names[N64C_LAYOUTS + 1] = {"AUTO", "MONO", "STEREO", "5.1", "7.1", NULL};
static const char *const k_spatial_names[N64C_SPATIALS + 1] = {"OFF", "BINAURAL HRTF", "SURROUND", NULL};
static int s_device_count;
static char s_device_names[OPT_SOUND_DEVICES_MAX][N64C_TOPOLOGY_NAME];
static char s_device_text[OPT_SOUND_DEVICES_MAX + 1][OPT_SOUND_ENTRY_TEXT];
static const char *s_device_values[OPT_SOUND_DEVICES_MAX + 2];

static int sync_devices(const N64cOutputTopology *topology, int force)
{
    const int devices = topology->audio_devices < 0 ? 0
                        : topology->audio_devices > OPT_SOUND_DEVICES_MAX ? OPT_SOUND_DEVICES_MAX
                                                                          : topology->audio_devices;
    int changed = force || devices != s_device_count;
    for (int i = 0; !changed && i < devices; ++i)
        if (strcmp(s_device_names[i], topology->audio_device[i]) != 0) changed = 1;
    if (!changed) return 0;
    s_device_count = devices;
    snprintf(s_device_text[0], sizeof s_device_text[0], "AUTO");
    s_device_values[0] = s_device_text[0];
    for (int i = 0; i < devices; ++i) {
        snprintf(s_device_names[i], sizeof s_device_names[i], "%s", topology->audio_device[i]);
        options_output_label(s_device_text[i + 1], sizeof s_device_text[i + 1], "", s_device_names[i]);
        s_device_values[i + 1] = s_device_text[i + 1];
    }
    s_device_values[devices + 1] = NULL;
    return 1;
}

void options_sound_prepare(void)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    (void)sync_devices(&topology, 1);
}

int options_sound_refresh(void)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    return sync_devices(&topology, 0);
}

static int device_read(const N64cOptions *options)
{
    const char *saved = options->output.audio_device;
    for (int i = 0; saved[0] && i < s_device_count; ++i)
        if (!strcmp(s_device_names[i], saved)) return i + 1;
    return 0;
}
static void device_write(N64cOptions *options, int choice)
{
    memset(options->output.audio_device, 0, sizeof options->output.audio_device);
    if (choice > 0 && choice <= s_device_count)
        snprintf(options->output.audio_device, sizeof options->output.audio_device, "%s", s_device_names[choice - 1]);
}

static int layout_read(const N64cOptions *options)
{
    const int layout = options->output.speaker_layout;
    return layout >= 0 && layout < N64C_LAYOUTS ? layout : 0;
}
static void layout_write(N64cOptions *options, int choice) { options->output.speaker_layout = choice; }

static int spatial_read(const N64cOptions *options)
{
    const int spatial = options->output.spatial;
    return spatial >= 0 && spatial < N64C_SPATIALS ? spatial : 0;
}
static void spatial_write(N64cOptions *options, int choice) { options->output.spatial = choice; }

/* The two bars are the game's own music and effects bytes, read and written live through the game, and archived by the
 * host as s_musicVolume and s_soundVolume (N64C_DO_GAME_SETTINGS) so a start puts them back. */
enum { OPT_VOLUME_MAX = N64C_GAME_VOLUME_MAX, OPT_VOLUME_MUSIC = 0, OPT_VOLUME_EFFECTS = 1 };
static int music_level(void) { return NativeOptions_GetVolume(OPT_VOLUME_MUSIC); }
static void music_set(int level) { NativeOptions_SetVolume(OPT_VOLUME_MUSIC, level); }
static int effects_level(void) { return NativeOptions_GetVolume(OPT_VOLUME_EFFECTS); }
static void effects_set(int level) { NativeOptions_SetVolume(OPT_VOLUME_EFFECTS, level); }

const OptRow k_sound_rows[OPT_SOUND_ROWS] = {
    {.kind = ROW_SLIDER, .section = 0, .caption = "MUSIC:", .what = N64C_DO_GAME_SETTINGS, .level_max = OPT_VOLUME_MAX,
     .level_read = music_level, .level_write = music_set, .game = N64C_GAME_MUSIC_VOLUME},
    {.kind = ROW_SLIDER, .section = 0, .caption = "SOUND:", .what = N64C_DO_GAME_SETTINGS, .level_max = OPT_VOLUME_MAX,
     .level_read = effects_level, .level_write = effects_set, .game = N64C_GAME_SOUND_VOLUME},
    {.kind = ROW_OPEN, .section = 0, .caption = "AUDIO OUTPUT >", .opens = OPT_PAGE_SOUND_OUTPUT},
    {.kind = ROW_BACK},
};

const OptRow k_sound_output_rows[OPT_SOUND_OUTPUT_ROWS] = {
    {.kind = ROW_LIST, .section = 0, .caption = "AUDIO DEVICE:", .values = s_device_values, .what = N64C_DO_OUTPUT,
     .read = device_read, .write = device_write},
    {.kind = ROW_LIST, .section = 0, .caption = "SPEAKER LAYOUT:", .values = k_layout_names, .what = N64C_DO_OUTPUT,
     .read = layout_read, .write = layout_write},
    {.kind = ROW_LIST, .section = 0, .caption = "SPATIAL AUDIO:", .values = k_spatial_names, .what = N64C_DO_OUTPUT,
     .read = spatial_read, .write = spatial_write},
    {.kind = ROW_BACK},
};
#endif
