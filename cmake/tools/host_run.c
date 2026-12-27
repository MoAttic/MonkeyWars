/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "host_run.h"

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions))
        return false;
    pid_t pid = 0;
    int status = 0;
    bool ran =
        !posix_spawn_file_actions_adddup2(&actions, fileno(out), STDOUT_FILENO) &&
        (!errors || !posix_spawn_file_actions_adddup2(&actions, fileno(errors), STDERR_FILENO)) &&
        !posix_spawnp(&pid, arguments[0], &actions, NULL, arguments, environ) &&
        waitpid(pid, &status, 0) == pid && WIFEXITED(status) && !WEXITSTATUS(status);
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
