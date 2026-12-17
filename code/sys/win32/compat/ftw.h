/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RAGE_WIN_FTW_H
#define RAGE_WIN_FTW_H
/* The part of nftw() the installer uses (depth-first, no symlink follow) for the Windows build. */
#include <sys/stat.h>
struct FTW {
    int base;
    int level;
};
enum { FTW_F = 0, FTW_D, FTW_DNR, FTW_DP, FTW_NS, FTW_SL, FTW_SLN };
enum { FTW_PHYS = 1, FTW_MOUNT = 2, FTW_CHDIR = 4, FTW_DEPTH = 8 };
int nftw(const char *path, int (*fn)(const char *, const struct stat *, int, struct FTW *), int descriptors,
         int flags);
#endif
