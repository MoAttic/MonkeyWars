/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef MONKEYWARS_MODS_H
#define MONKEYWARS_MODS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef bool (*ModSave)(const char *game);
void Mods_Open(const char *user, const char *fs_game, ModSave save);
void Mods_Mount(const char *base);
void Mods_Close(void);
int Mods_Count(void);
const char *Mods_Name(int index);
int Mods_Current(void);
/* Saves for the next start. The running game's search path is fixed at boot. */
void Mods_Select(int index);
/* True while a choice Mods_Select made is not saved yet. */
bool Mods_Saving(void);
/* The choice becomes the mod the setting names (fs_game, "" for none) with nothing saved: the setting was put back. */
void Mods_Follow(const char *fs_game);
void *Mods_Read(const char *name, size_t maximum, size_t *size);
/* Writes a line to stderr for each music file and model override the mods change, for a mod author. Off at start. */
void Mods_SetTrace(bool on);
bool Mods_Tracing(void);

/* Whole ROM resources are resolved at boot and applied before PI byte conversion. A replacement is only taken when it
 * has the resource's size and fits (the cartridge layout of that resource accepts its bytes); fits may be NULL for a
 * resource with no layout check. Returns false, saying why on stderr, when a replacement exists and was refused. */
typedef bool (*ModCartFit)(const void *bytes, uint32_t size, void *context);
bool Mods_AddCartAsset(const char *label, uint32_t offset, uint32_t bytes, ModCartFit fits, void *context);
void Mods_ApplyCartAssets(uint32_t offset, void *out, uint32_t bytes);

/* Immutable until close. Pixel data is RGBA in top to bottom order. */
typedef struct { const unsigned char *pixels; int width, height; unsigned revision; } ModCrosshair;
ModCrosshair Mods_Crosshair(void);
typedef struct { bool visible; float x, y; } ModCrosshairPlace;
ModCrosshairPlace Mods_CrosshairPlace(bool menu_up, float picture_x, float picture_y, float picture_w, float picture_h);

/* Interleaved float stereo at rate, released with Mods_FreeMusic. */
float *Mods_LoadMusic(unsigned id, unsigned rate, size_t *frames);
void Mods_FreeMusic(float *samples);
/* Named alias for frontend/menu track IDs ("title", "menu", "results"), or NULL. */
const char *Mods_MusicAlias(unsigned id);

/* Native OBJ model overrides (models/weapons/<id>/ and models/characters/<id>/). */
uint32_t Mods_ModelOverrideSize(uint32_t rom_offset, int extra, int sentinel,
                                uint32_t len1, uint32_t len3, uint32_t len4, uint32_t len5,
                                uint32_t bone_count);
int Mods_ModelOverrideBuild(uint32_t rom_offset, void *dst, uint32_t dst_size,
                            int extra, int sentinel,
                            const void *old_sec0, uint32_t old_len0,
                            const void *sec1, uint32_t len1,
                            const void *sec3, uint32_t len3,
                            const void *sec4, uint32_t len4,
                            const void *sec5, uint32_t len5,
                            uint32_t bone_count);

#ifdef __cplusplus
}
#endif
#endif
