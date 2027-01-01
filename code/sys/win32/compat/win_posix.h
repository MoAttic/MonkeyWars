/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RAGE_WIN_POSIX_H
#define RAGE_WIN_POSIX_H
/* POSIX names the shared sources use, mapped onto the C runtime and Win32 for the mingw-w64 build. Reached only
 * through the wrapper headers beside it (sys/stat.h, unistd.h, fcntl.h), which include the system header first so
 * the macros below never meet its declarations. Only the installer includes them: <io.h> defines F_OK, which the
 * game's own enum must not see. The shared files stay free of #ifdef _WIN32. */
#ifdef _WIN32
#include <time.h> /* before the macros below, so its own gmtime_r is not renamed */
#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0x0080 /* _O_NOINHERIT */
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif

/* Implemented in win_posix.c (library rage_win). Every macro below is function-like: an object-like one also rewrites
 * each struct member of that name, such as the .open of a MoTechPackStore. */
int rage_win_mkdir(const char *path);
int rage_win_rename(const char *from, const char *to);
int rage_win_kill(long long pid, int signal);
int rage_win_open(const char *path, int flags, ...);
int rage_win_fsync(int fd);
int rage_win_remove(const char *path);
struct tm *rage_win_gmtime_r(const time_t *when, struct tm *out); /* time_t is 32 bits in the i686 build */

#define mkdir(path, mode) rage_win_mkdir(path)
#define rename(from, to) rage_win_rename(from, to)
#define kill(pid, sig) rage_win_kill(pid, sig)
#define open(...) rage_win_open(__VA_ARGS__)
#define fsync(fd) rage_win_fsync(fd)
#define remove(path) rage_win_remove(path) /* the CRT remove() cannot delete a directory */
#define gmtime_r(when, out) rage_win_gmtime_r(when, out)
#endif
#endif
