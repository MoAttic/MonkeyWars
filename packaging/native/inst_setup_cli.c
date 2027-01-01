/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_setup_cli.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_register.h"
#include "shimmy/desktop.h"
#include "shimmy/paths.h"
#include "shimmy/uninstall.h"
#include "shimmy/wizard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#endif

enum { EXIT_BAD_COMMAND = 2 };

#define INSTALL_DIR_FLAG "--install-dir"

static bool has_flag(int argc, char **argv, const char *flag) {
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], flag))
            return true;
    return false;
}

static bool exists(const char *path) {
    struct stat st;
    return !stat(path, &st);
}

/* Whether a folder holds the version marker every Setup install writes. */
static bool is_install(const char *folder) {
    char path[INST_PATH];
    const int n = snprintf(path, sizeof path, "%s/version.txt", folder);
    return n > 0 && n < (int)sizeof path && exists(path);
}

/* Whether a folder the player named holds the marker or the game. */
static bool holds_named_install(const ShimmyGameDescriptor *desc, const char *folder) {
    char path[INST_PATH];
    if (is_install(folder))
        return true;
    return shimmy_desktop_clean_binary_path(desc, folder, path, sizeof path) && exists(path);
}

/* The install an uninstall without --install-dir means. A game file alone, as in a build or download folder, is none. */
static bool find_install(const ShimmyGameDescriptor *desc, char *out, size_t capacity) {
    if (shimmy_paths_binary_dir(out, capacity) && is_install(out))
        return true;
    if (inst_register_location(desc, out, capacity) && is_install(out))
        return true;
    return shimmy_desktop_default_install_dir(desc->id, out, capacity) && is_install(out);
}

/* Drops the entry of an install whose game is gone. A cancelled uninstall, and one that still runs in the copy in the temp
 * folder, leave the game and so the entry. */
static bool prune_entry(const ShimmyGameDescriptor *desc) {
    char location[INST_PATH], binary[INST_PATH];
    if (!inst_register_location(desc, location, sizeof location) ||
        !shimmy_desktop_clean_binary_path(desc, location, binary, sizeof binary) || exists(binary))
        return true;
    return inst_register_remove(desc);
}

static int run_uninstall(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    const int code = shimmy_uninstall_main(desc, argc, argv);
    if (code == 0 && !prune_entry(desc)) {
        (void)fprintf(stderr, "uninstall: cannot remove the uninstall entry of %s\n", desc->title);
        return 1;
    }
    return code;
}

int inst_setup_uninstall(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    if (!has_flag(argc, argv, "--uninstall"))
        return -1;
    static ShimmyUninstallArgs args;
    char err[256];
    if (!shimmy_uninstall_parse_args(argc, argv, &args, err, sizeof err))
        return shimmy_uninstall_main(desc, argc, argv); /* prints the refusal */
    static char found[INST_PATH];
    if (args.install_dir[0]) {
        if (!holds_named_install(desc, args.install_dir)) {
            (void)fprintf(stderr, "uninstall: %s holds no %s install\n", args.install_dir, desc->title);
            return 1;
        }
        return run_uninstall(desc, argc, argv);
    }
    if (!find_install(desc, found, sizeof found)) {
        (void)fprintf(stderr, "uninstall: no %s install found: name its folder with " INSTALL_DIR_FLAG "\n", desc->title);
        return 1;
    }
    char **full = calloc((size_t)argc + 3, sizeof *full);
    if (!full) {
        (void)fprintf(stderr, "uninstall: out of memory\n");
        return 1;
    }
    memcpy(full, argv, (size_t)argc * sizeof *full);
    static char flag[] = INSTALL_DIR_FLAG;
    full[argc] = flag;
    full[argc + 1] = found;
    const int code = run_uninstall(desc, argc + 2, full);
    free(full);
    return code;
}

typedef struct {
    const char *install_dir;
    bool portable;
} SilentInstall;

static bool is_full_path(const char *path) {
#ifdef _WIN32
    const bool drive = path[0] && path[1] == ':';
    const bool share = path[0] == '\\' && path[1] == '\\';
    return drive || share;
#else
    return path[0] == '/';
#endif
}

static bool parse_install(int argc, char **argv, SilentInstall *out) {
    const size_t joined = sizeof INSTALL_DIR_FLAG;
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--silent"))
            continue;
        if (!strcmp(arg, "--portable"))
            out->portable = true;
        else if (!strncmp(arg, INSTALL_DIR_FLAG "=", joined))
            out->install_dir = arg + joined;
        else if (!strcmp(arg, INSTALL_DIR_FLAG) && i + 1 < argc)
            out->install_dir = argv[++i];
        else {
            (void)fprintf(stderr, "installer: unknown or incomplete argument %s\n", arg);
            return false;
        }
        if (out->install_dir && !is_full_path(out->install_dir)) {
            (void)fprintf(stderr, "installer: " INSTALL_DIR_FLAG " needs a full path\n");
            return false;
        }
    }
    return true;
}

static int install_silently(const ShimmyGameDescriptor *desc, const SilentInstall *request) {
    static ShimmyWizardState state;
    shimmy_wizard_init(&state, desc);
    static char registered[INST_PATH];
    if (request->install_dir)
        shimmy_wizard_set_destination(&state, request->install_dir);
    else if (inst_register_location(desc, registered, sizeof registered))
        shimmy_wizard_set_destination(&state, registered);
    state.portable_mode = request->portable || shimmy_paths_detect_mode(state.install_dir) == SHIMMY_INSTALL_PORTABLE;
    state.launch_on_finish = false;
    bool ok = shimmy_wizard_execute_install(&state, NULL, NULL);
    if (!ok)
        (void)fprintf(stderr, "installer: %s\n", state.error_message);
    else if (!inst_register_settle(desc)) {
        (void)fprintf(stderr, "installer: cannot remove the uninstall entry of the Portable install\n");
        ok = false;
    } else {
        (void)printf("%s %s installed in %s\n", desc->title, desc->version, state.install_dir);
    }
    shimmy_wizard_destroy(&state);
    return ok ? 0 : 1;
}

static bool is_uninstaller(const char *program) {
    const char *name = program;
    for (const char *p = program; *p; ++p)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return !strcasecmp(name, INST_REGISTER_UNINSTALLER);
}

static int uninstall_command(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    if (has_flag(argc, argv, "--uninstall"))
        return inst_setup_uninstall(desc, argc, argv);
    char **full = calloc((size_t)argc + 2, sizeof *full);
    if (!full) {
        (void)fprintf(stderr, "uninstall: out of memory\n");
        return 1;
    }
    static char flag[] = "--uninstall";
    full[0] = argv[0];
    full[1] = flag;
    memcpy(full + 2, argv + 1, (size_t)(argc - 1) * sizeof *full);
    const int code = inst_setup_uninstall(desc, argc + 1, full);
    free(full);
    return code;
}

/* Setup is a window program, so a command line shows its output only once it joins the console that started it. */
static void join_console(void) {
#ifdef _WIN32
    if (GetStdHandle(STD_ERROR_HANDLE) || !AttachConsole(ATTACH_PARENT_PROCESS))
        return;
    const bool joined = freopen("CONOUT$", "w", stdout) && freopen("CONOUT$", "w", stderr);
    if (!joined)
        OutputDebugStringA("installer: cannot write to the console\n");
#endif
}

int inst_setup_main(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    if (argc > 1)
        join_console();
    if (has_flag(argc, argv, "--version"))
        return shimmy_installer_main(desc, argc, argv);
    const bool asked = has_flag(argc, argv, "--uninstall") || has_flag(argc, argv, "--keep-user-data") ||
                       has_flag(argc, argv, "--remove-everything");
    const bool as_uninstaller = argc > 0 && is_uninstaller(argv[0]);
    if (asked || as_uninstaller)
        return uninstall_command(desc, argc, argv);
    if (has_flag(argc, argv, "--silent")) {
        SilentInstall request = {0};
        return parse_install(argc, argv, &request) ? install_silently(desc, &request) : EXIT_BAD_COMMAND;
    }
    if (argc > 1) {
        (void)fprintf(stderr, "installer: unknown argument %s\n", argv[1]);
        return EXIT_BAD_COMMAND;
    }
    const int code = shimmy_installer_main(desc, argc, argv);
    return inst_register_settle(desc) ? code : 1;
}
