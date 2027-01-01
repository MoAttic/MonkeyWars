/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_SETUP_CLI_H
#define INST_SETUP_CLI_H
/* The command lines of Setup and of the uninstaller.
 *
 *   (no argument)                          The setup wizard.
 *   --silent [--install-dir DIR] [--portable]
 *                                          Installs or upgrades without a window.
 *   --uninstall, --keep-user-data, --remove-everything [--silent] [--install-dir DIR]
 *                                          Uninstalls. Without DIR: the folder of the program, the registered install or
 *                                          the default folder, whichever holds the game. None of them is a failure.
 *   --version                              Prints the version. */
#include "shimmy/shimmy.h"

/* The whole main() of Setup. Answers the exit code: 0, 1 on failure, 2 on a bad command line. */
int inst_setup_main(const ShimmyGameDescriptor *desc, int argc, char **argv);

/* Uninstalls when argv holds --uninstall, as shimmy_uninstall_main does. Answers -1 when it does not. */
int inst_setup_uninstall(const ShimmyGameDescriptor *desc, int argc, char **argv);

#endif
