/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RELEASE_AUDIO_RUNTIME_H
#define RELEASE_AUDIO_RUNTIME_H
#include "release_audio_bank.h"
#include "mixout_sdl.h"

/* The playback output the host chose (s_device, s_channels, s_spatial): the device name or auto, the speaker layout
 * (auto, mono, stereo, 5.1, 7.1) and the spatial mode (off, hrtf, surround). Before the audio opens it is kept for the
 * open and returns true. After, the stream opens (if currently muted) or reopens with the new choice; returns false
 * when refused (the old output goes on). */
bool release_audio_output(const char *device, const char *layout, const char *spatial);
/* Handle SDL playback device hotplug events on the host thread. Returns true when output state changed (recovered from
 * mute, switched back to a reconnected preferred device, or fell back after active device removal). */
bool release_audio_hotplug_added(uint32_t device_id);
bool release_audio_hotplug_removed(uint32_t device_id);
/* The playback devices the machine lists now, each name copied into names, at most capacity of them. */
size_t release_audio_devices(char (*names)[MIXOUT_DEVICE_NAME], size_t capacity);
/* Format active audio output device, sample rate, channels, routing/HRTF, and status for crash reports. */
size_t release_audio_format_status(char *out, size_t cap);
/* The mixer blocks made so far, whatever took them (device, capture or silence): the boot log's audio= count. */
unsigned release_audio_blocks_mixed(void);
/* The times the device asked for more PCM than the ring held since the run began (the device went silent and faded). It
 * is never reset, so a report takes the difference between two reads. */
unsigned long long release_audio_underruns(void);

/* The boot thread calls prepare, service and close. The guest registers the
 * live control mapping before constructing the sequence and sound players. */
void release_audio_prepare(const char *cart, uint32_t section_table);
void release_audio_prepare_reader(ReleaseAudioRead read, void *context, size_t length, uint32_t section_table);
void release_audio_register_control(const void *base, int size);
int release_audio_service(void);
/* The loop dropped ns of wall time at the loop's tick rate tick_num / tick_den (a yielded burst, a stall clamp). The audio
 * stream is still owed those frames, so slow GPU frames never shorten or starve it. Boot thread only. */
void release_audio_owe_ns(uint64_t ns, uint32_t tick_num, uint32_t tick_den);
void release_audio_pause(int paused);
int release_audio_paused(void);
/* Closes the playback device and gives its SDL audio subsystem back, and keeps a device from opening again. The platform
 * (SDL_Quit) takes its audio down with it, so this runs before the platform closes. The close after it frees the rest. */
void release_audio_stop_output(void);
int release_audio_close(void);
#ifdef RAGE_NO_SDK_AUDIO
void release_audio_start_worker(int physical_voices, unsigned effect_type, const int32_t *params, int priority);
const char *release_audio_warning(void);
bool release_audio_warning_recoverable(void);
#endif

#endif
