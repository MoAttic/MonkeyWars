/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lays one pinned dependency in its directory, for cmake/deps.cmake.
 *
 *   dep_publish publish NAME FROM DIR
 *       Renames the finished tree FROM to DIR. When another configure published the same dependency
 *       first, its tree is as finished as this one, so FROM is removed and DIR is used as it stands.
 *   dep_publish archive NAME ARCHIVE STAGE DIR CMAKE
 *       Extracts ARCHIVE under the empty STAGE and publishes the result, as FetchContent lays an
 *       archive: one top directory becomes DIR itself, and an archive of several top entries
 *       (mesa-dist-win's 7z holds x64/, x86/ and its scripts) becomes DIR holding them all.
 *   dep_publish fetch REPO PIN DIR GIT
 *       Lays the commit or tag PIN of REPO in the new directory DIR. A remote repository gives that
 *       one commit without its history. One on this machine is cloned whole: that costs no network,
 *       and git gives a commit from there only when a branch or tag names it.
 *
 * Every path is absolute. */
#include "host_checked.h"
#include "host_run.h"

#include <dirent.h>
#include <ftw.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 4096 };

/** The number of entries of a folder, 0 when it cannot be read. The first is named into first. */
static int entries(const char *folder, char first[PATH_ROOM]) {
    DIR *dir = opendir(folder);
    if (dir == nullptr)
        return 0;
    int count = 0;
    for (const struct dirent *entry; (entry = readdir(dir)) != nullptr;) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        if (count++ == 0 && first != nullptr)
            Host_Require(Com_Format(first, PATH_ROOM, "%s/%s", folder, entry->d_name), "a path fits");
    }
    Host_Require(closedir(dir) == 0, "a folder closes");
    return count;
}

static int remove_entry(const char *path, const struct stat *found, int kind, struct FTW *walk) {
    (void)found, (void)kind, (void)walk;
    return remove(path);
}

static int publish(const char *name, const char *from, const char *dir) {
    if (rename(from, dir) == 0)
        return EXIT_SUCCESS;
    const int why = errno;
    /* A directory with entries is the finished tree of another configure. */
    if (entries(dir, nullptr) == 0) {
        (void)fprintf(stderr, "dependency %s: could not publish %s: %s\n", name, dir, strerror(why));
        return EXIT_FAILURE;
    }
    Host_Require(nftw(from, remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0, "the late tree goes");
    return EXIT_SUCCESS;
}

/** Makes a folder and each parent it lacks. */
static bool make_folders(const char *path) {
    char part[PATH_ROOM];
    Host_Require(Com_Format(part, sizeof part, "%s", path), "a path fits");
    for (char *at = part + 1; *at != '\0'; at++) {
        if (*at != '/')
            continue;
        *at = '\0';
        if (mkdir(part, 0755) != 0 && errno != EEXIST)
            return false;
        *at = '/';
    }
    return mkdir(part, 0755) == 0 || errno == EEXIST;
}

static int archive(const char *name, const char *file, const char *stage, const char *dir,
                   const char *cmake) {
    char extracted[PATH_ROOM], parent[PATH_ROOM], top[PATH_ROOM];
    Host_Require(Com_Format(extracted, sizeof extracted, "%s/x", stage), "a path fits");
    Host_Require(make_folders(extracted) && chdir(extracted) == 0, "the stage opens");
    char *arguments[] = {(char *)cmake, (char *)"-E", (char *)"tar", (char *)"xf", (char *)file,
                         nullptr};
    if (!Host_Run(arguments, stdout, nullptr)) {
        (void)fprintf(stderr, "dependency %s: could not extract %s\n", name, file);
        return EXIT_FAILURE;
    }
    Host_Require(chdir("/") == 0, "the stage is left");
    const int count = entries(extracted, top);
    if (count == 0) {
        (void)fprintf(stderr, "dependency %s: the archive is empty\n", name);
        return EXIT_FAILURE;
    }
    Host_Require(Com_Format(parent, sizeof parent, "%s", dir), "a path fits");
    char *slash = strrchr(parent, '/');
    Host_Require(slash != nullptr, "the directory is absolute");
    *slash = '\0';
    Host_Require(make_folders(parent), "the parent is made");
    struct stat found;
    const bool one = count == 1 && stat(top, &found) == 0 && S_ISDIR(found.st_mode);
    return publish(name, one ? top : extracted, dir);
}

static bool git(const char *const words[]) {
    return Host_Run((char *const *)words, stdout, nullptr);
}

static int fetch(const char *repo, const char *pin, const char *dir, const char *program) {
    bool done = false;
    if (strncmp(repo, "http://", 7) == 0 || strncmp(repo, "https://", 8) == 0) {
        done = git((const char *const[]){program, "init", "--quiet", dir, nullptr}) &&
               git((const char *const[]){program, "-C", dir, "fetch", "--quiet", "--depth", "1", repo,
                                         pin, nullptr});
        pin = "FETCH_HEAD";
    } else {
        done = git((const char *const[]){program, "clone", "--quiet", repo, dir, nullptr});
    }
    done = done && git((const char *const[]){program, "-C", dir, "-c", "advice.detachedHead=false",
                                             "checkout", "--quiet", pin, nullptr});
    if (done)
        return EXIT_SUCCESS;
    (void)fprintf(stderr, "dependency fetch: %s of %s failed\n", pin, repo);
    return EXIT_FAILURE;
}

int main(int argc, char **argv) {
    if (argc == 5 && strcmp(argv[1], "publish") == 0)
        return publish(argv[2], argv[3], argv[4]);
    if (argc == 7 && strcmp(argv[1], "archive") == 0)
        return archive(argv[2], argv[3], argv[4], argv[5], argv[6]);
    if (argc == 6 && strcmp(argv[1], "fetch") == 0)
        return fetch(argv[2], argv[3], argv[4], argv[5]);
    (void)fputs("usage: dep_publish publish|archive|fetch ...\n", stderr);
    return 2;
}
