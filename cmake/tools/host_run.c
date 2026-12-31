/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "host_run.h"

#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/** Sends stderr of the child to errors. A null errors keeps the caller's. */
static bool send_errors(posix_spawn_file_actions_t *actions, FILE *errors) {
    return !errors || !posix_spawn_file_actions_adddup2(actions, fileno(errors), STDERR_FILENO);
}

/** Sends stdout of the child to out, then stderr as send_errors does. */
static bool redirect(posix_spawn_file_actions_t *actions, FILE *out, FILE *errors) {
    return !posix_spawn_file_actions_adddup2(actions, fileno(out), STDOUT_FILENO) &&
           send_errors(actions, errors);
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return false;
    pid_t pid = 0;
    int status = 0;
    bool ran = redirect(&actions, out, errors) &&
               !posix_spawnp(&pid, arguments[0], &actions, NULL, arguments, environ);
    if (ran) {
        pid_t ended = waitpid(pid, &status, 0);
        while (ended < 0 && errno == EINTR)
            ended = waitpid(pid, &status, 0);
        ran = ended == pid && WIFEXITED(status) && !WEXITSTATUS(status);
    }
    (void)posix_spawn_file_actions_destroy(&actions);
    return ran;
}

bool Host_Start(char *const arguments[], FILE *out) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return false;
    pid_t pid = 0;
    bool started = !posix_spawn_file_actions_adddup2(&actions, fileno(out), STDOUT_FILENO) &&
                   !posix_spawn_file_actions_adddup2(&actions, fileno(out), STDERR_FILENO) &&
                   !posix_spawnp(&pid, arguments[0], &actions, NULL, arguments, environ);
    (void)posix_spawn_file_actions_destroy(&actions);
    return started;
}

bool Host_Wait(void) {
    int status = 0;
    return wait(&status) > 0;
}

long Host_Spawn(char *const arguments[], FILE *out, FILE *errors) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return -1;
    pid_t pid = 0;
    const bool started = redirect(&actions, out, errors) &&
                         !posix_spawnp(&pid, arguments[0], &actions, NULL, arguments, environ);
    (void)posix_spawn_file_actions_destroy(&actions);
    return started ? (long)pid : -1;
}

int Host_Reap(long process) {
    int status = 0;
    if (waitpid((pid_t)process, &status, 0) != (pid_t)process)
        return errno == EINTR ? -1 : 127;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

long Host_ReapAny(int *status) {
    int ended = 0;
    pid_t pid = wait(&ended);
    while (pid < 0 && errno == EINTR)
        pid = wait(&ended);
    if (pid > 0)
        *status = WIFEXITED(ended) ? WEXITSTATUS(ended) : 128 + WTERMSIG(ended);
    return (long)pid;
}

long Host_ChildrenMs(void) {
    struct rusage used;
    if (getrusage(RUSAGE_CHILDREN, &used) != 0)
        return -1;
    return (long)(used.ru_utime.tv_sec + used.ru_stime.tv_sec) * 1000 +
           (long)(used.ru_utime.tv_usec + used.ru_stime.tv_usec) / 1000;
}

void Host_Stop(long process) {
    (void)kill((pid_t)process, SIGTERM);
}

void Host_Replace(char *const arguments[]) {
    (void)execvp(arguments[0], arguments);
}
