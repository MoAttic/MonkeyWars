/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_FS_H
#define COM_FS_H
/* The virtual file system (port format 1, boundary 1). One search path, highest priority first:
 *   <user>/mods/<fs_game>/            loose files
 *   <user>/mods/<fs_game>/ packs (.pk3, .zip), the name that sorts last wins
 *   <user>/base/                      the base pack the installer unpacked from the user's ROM
 * fs_game empty means no mod mounts: every read is the base pack, so the game sees exactly the verified
 * cartridge bytes. Names are relative, '/' separated, with no "..", "." or empty component. Pure C library
 * (stdio, dirent): the installer and the game link it without the rest of the engine. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define COM_FS_BASE "base"
#define COM_FS_MODS "mods"
#define COM_FS_CART "rom.z64" /* the verified cartridge image inside the base pack */

/* ---- zip packs (stored and deflate; no zip64, no encryption) ---- */
typedef struct Com_Zip Com_Zip;
Com_Zip *Com_ZipOpen(const char *path, char *error, size_t capacity);
void Com_ZipClose(Com_Zip *zip);
size_t Com_ZipCount(const Com_Zip *zip);
const char *Com_ZipName(const Com_Zip *zip, size_t index);
uint64_t Com_ZipSize(const Com_Zip *zip, size_t index);
bool Com_ZipIsDirectory(const Com_Zip *zip, size_t index);
/* Index of an exact (case sensitive) name, or -1. */
long Com_ZipFind(const Com_Zip *zip, const char *name);
/* Whole entry into a malloc'd, NUL terminated buffer (free it); NULL with error set when it is larger
 * than maximum, damaged (size or CRC-32 differs) or uses an unsupported method. */
void *Com_ZipExtract(Com_Zip *zip, size_t index, size_t maximum, size_t *size, char *error,
                     size_t capacity);
/* Raw deflate stream into exactly `size` bytes of out. true when the stream is valid and ends there. */
bool Com_Inflate(const uint8_t *in, size_t in_size, uint8_t *out, size_t size);

/* ---- search path ---- */
typedef struct {
    char *path; /* directory, or the pack file when zip is set */
    Com_Zip *zip;
} Com_FsMount;
typedef struct {
    Com_FsMount *mounts; /* [0] is searched first */
    size_t count, capacity;
} Com_FsSearch;

/* A relative resource name the search path accepts. */
bool Com_FsValidName(const char *relative);
/* A mod directory name: letters, digits, '_', '-', '.' (not leading), at most 63, and not "base". */
bool Com_FsValidGame(const char *fs_game);

/* Mounts <user>/base and, for a valid non-empty fs_game, the mod's directory and packs above it.
 * false when the base directory is missing or the arguments are unusable (search left empty). */
bool Com_FsSearchInit(Com_FsSearch *search, const char *user, const char *fs_game);
/* Same search order with an already selected base pack directory. */
bool Com_FsSearchInitBase(Com_FsSearch *search, const char *user, const char *fs_game, const char *base);
void Com_FsSearchFree(Com_FsSearch *search);

/* Append a loose resource layer. Earlier entries win lookup. */
bool Com_FsAppendDirectory(Com_FsSearch *search, const char *path);

/* The mount that serves relative (index into mounts), or -1. */
long Com_FsLocate(const Com_FsSearch *search, const char *relative);
/* The on-disk path of relative when a directory mount serves it (a file inside a pack has none). */
bool Com_FsResolve(const Com_FsSearch *search, const char *relative, char *path, size_t capacity);
/* Whole file from whichever mount serves it (malloc'd, NUL terminated); NULL when absent or too large. */
void *Com_FsReadAll(const Com_FsSearch *search, const char *relative, size_t maximum, size_t *size);
#endif
