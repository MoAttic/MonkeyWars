/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Windows implementations behind compat/win_posix.h. */
#include <windows.h>
#include <direct.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>


static int last_error_to_errno(DWORD error) {
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        return ENOENT;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:
        return EEXIST;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
        return EACCES;
    case ERROR_DIR_NOT_EMPTY:
        return ENOTEMPTY;
    default:
        return EIO;
    }
}

int rage_win_mkdir(const char *path) {
    size_t n = strlen(path);
    /* A bare drive ("C:") exists by definition; _mkdir would fail with the wrong errno. */
    const bool drive = n == 2 && path[1] == ':';
    if (n == 0 || drive) {
        errno = EEXIST;
        return -1;
    }
    return _mkdir(path);
}

int rage_win_rename(const char *from, const char *to) {
    if (MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return 0;
    errno = last_error_to_errno(GetLastError());
    return -1;
}

/* Signal 0 only: does the process exist. A process we may not query counts as existing (EPERM). */
int rage_win_kill(long long pid, int signal) {
    (void)signal;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!process) {
        errno = GetLastError() == ERROR_ACCESS_DENIED ? EPERM : ESRCH;
        return -1;
    }
    DWORD code = 0;
    BOOL ok = GetExitCodeProcess(process, &code);
    CloseHandle(process);
    if (ok && code != STILL_ACTIVE) {
        errno = ESRCH;
        return -1;
    }
    return 0;
}

/* A directory cannot be open()ed on Windows. The installer opens one only to fsync it, which has no Windows
 * equivalent (NTFS journals the rename), so a directory yields a handle on the null device whose commit succeeds. */
int rage_win_open(const char *path, int flags, ...) {
    const unsigned bits = (unsigned)flags;
    const unsigned owner = (unsigned)_S_IREAD | (unsigned)_S_IWRITE;
    int mode = (int)owner;
    if (bits & (unsigned)_O_CREAT) {
        va_list args;
        va_start(args, flags);
        mode = va_arg(args, int);
        va_end(args);
        if (!((unsigned)mode & owner))
            mode = (int)owner;
    }
    DWORD attributes = GetFileAttributesA(path);
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(bits & ((unsigned)_O_WRONLY | (unsigned)_O_RDWR)))
        return _open("NUL", (int)((unsigned)_O_RDONLY | (unsigned)_O_BINARY));
    return _open(path, (int)(bits | (unsigned)_O_BINARY), mode); /* game data is bytes, never text */
}

int rage_win_fsync(int fd) {
    /* The stand-in handle for a directory (see rage_win_open) is the null device: nothing to flush. */
    if (GetFileType((HANDLE)(_get_osfhandle(fd))) == FILE_TYPE_CHAR)
        return 0;
    return _commit(fd);
}

int rage_win_remove(const char *path) {
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        errno = last_error_to_errno(GetLastError());
        return -1;
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryA(path) : DeleteFileA(path))
        return 0;
    errno = last_error_to_errno(GetLastError());
    return -1;
}

struct tm *rage_win_gmtime_r(const time_t *when, struct tm *out) {
    __time64_t wide = *when;
    return _gmtime64_s(out, &wide) ? NULL : out;
}

/* A junction or symbolic link: a reparse point that stands for another path. Other reparse points (cloud
 * placeholders) are ordinary entries. One whose tag cannot be read counts as a link, so it is never descended. */
static int is_link(const char *path) {
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return 0;
    WIN32_FIND_DATAA entry;
    HANDLE find = FindFirstFileA(path, &entry);
    if (find == INVALID_HANDLE_VALUE)
        return 1;
    FindClose(find);
    return IsReparseTagNameSurrogate(entry.dwReserved0) != 0;
}

static int walk(const char *path, int (*fn)(const char *, const struct stat *, int, struct FTW *), int flags,
                int level) {
    struct stat st = {0};
    struct FTW info = {0, level};
    /* stat() follows links, so a physical walk asks first and hands the link itself to fn. */
    if (((unsigned)flags & (unsigned)FTW_PHYS) && is_link(path))
        return fn(path, &st, FTW_SL, &info);
    if (stat(path, &st))
        return fn(path, &st, FTW_NS, &info);
    if (!S_ISDIR(st.st_mode))
        return fn(path, &st, FTW_F, &info);
    const bool depth_first = ((unsigned)flags & (unsigned)FTW_DEPTH) != 0;
    if (!depth_first) {
        int rc = fn(path, &st, FTW_D, &info);
        if (rc)
            return rc;
    }
    char pattern[4096];
    if (snprintf(pattern, sizeof pattern, "%s\\*", path) >= (int)sizeof pattern) {
        errno = ENAMETOOLONG;
        return -1;
    }
    WIN32_FIND_DATAA entry;
    HANDLE find = FindFirstFileA(pattern, &entry);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(entry.cFileName, ".") || !strcmp(entry.cFileName, ".."))
                continue;
            char child[4096];
            if (snprintf(child, sizeof child, "%s\\%s", path, entry.cFileName) >= (int)sizeof child) {
                FindClose(find);
                errno = ENAMETOOLONG;
                return -1;
            }
            int rc = walk(child, fn, flags, level + 1);
            if (rc) {
                FindClose(find);
                return rc;
            }
        } while (FindNextFileA(find, &entry));
        FindClose(find);
    }
    return depth_first ? fn(path, &st, FTW_DP, &info) : 0;
}

int nftw(const char *path, int (*fn)(const char *, const struct stat *, int, struct FTW *), int descriptors,
         int flags) {
    (void)descriptors;
    return walk(path, fn, flags, 0);
}
