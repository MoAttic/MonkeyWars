/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that MonkeyWars crash report, uninstall, and setup dialogs open on an X11-only Linux
 * session (Wayland absent, Xvfb active) from both the deb binary and a setup install extracted
 * from the standalone .run installer payload. Loads libX11.so.6 with dlopen so the host tool
 * carries no direct X11 link dependency. */
#define _POSIX_C_SOURCE 200809L

#include <X11/Xlib.h>
#include <dirent.h>
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define PATH_CAP 2048
#define DIALOG_TIMEOUT_MS 15000
#define XVFB_TIMEOUT_MS 10000

#define XLIB_FUNCS(F)                                                                              \
    F(XOpenDisplay)                                                                                \
    F(XCloseDisplay)                                                                               \
    F(XSelectInput)                                                                                \
    F(XSync)                                                                                       \
    F(XPending)                                                                                    \
    F(XNextEvent)                                                                                  \
    F(XQueryTree)                                                                                  \
    F(XFetchName)                                                                                  \
    F(XGetWindowAttributes)                                                                        \
    F(XInternAtom)                                                                                 \
    F(XSendEvent)                                                                                  \
    F(XFree)                                                                                       \
    F(XFlush)

typedef struct {
#define XLIB_FIELD(fn) __typeof__(fn) *fn;
    XLIB_FUNCS(XLIB_FIELD)
#undef XLIB_FIELD
} XlibApi;

static void *g_xlib_handle;
static XlibApi X;
static pid_t g_xvfb_pid = -1;

static bool join_path(char *out, size_t cap, const char *a, const char *b) {
    const size_t la = strlen(a);
    const size_t lb = strlen(b);
    const size_t sep = (la > 0 && a[la - 1] != '/') ? 1 : 0;
    if (la + sep + lb + 1 > cap)
        return false;
    memcpy(out, a, la);
    if (sep)
        out[la] = '/';
    memcpy(out + la + sep, b, lb + 1);
    return true;
}

static bool load_xlib(void) {
    g_xlib_handle = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!g_xlib_handle) {
        fprintf(stderr, "x11_dialog_check: dlopen(libX11.so.6) failed: %s\n", dlerror());
        return false;
    }
#define XLIB_LOAD(fn)                                                                              \
    do {                                                                                           \
        void *sym = dlsym(g_xlib_handle, #fn);                                                     \
        if (!sym) {                                                                                \
            fprintf(stderr, "x11_dialog_check: missing Xlib symbol %s\n", #fn);                    \
            return false;                                                                          \
        }                                                                                          \
        memcpy(&X.fn, &sym, sizeof X.fn);                                                          \
    } while (0);
    XLIB_FUNCS(XLIB_LOAD)
#undef XLIB_LOAD
    return true;
}

static void stop_xvfb(void) {
    if (g_xvfb_pid > 0) {
        kill(g_xvfb_pid, SIGTERM);
        int status = 0;
        while (waitpid(g_xvfb_pid, &status, 0) < 0 && errno == EINTR) {
        }
        g_xvfb_pid = -1;
    }
    if (g_xlib_handle) {
        dlclose(g_xlib_handle);
        g_xlib_handle = NULL;
    }
}

static int64_t monotonic_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static bool mkdir_p(const char *path) {
    char buf[PATH_CAP];
    const size_t len = strlen(path);
    if (len == 0 || len >= sizeof buf)
        return false;
    memcpy(buf, path, len + 1);
    for (char *p = buf + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(buf, 0755) != 0 && errno != EEXIST)
                return false;
            *p = '/';
        }
    }
    return mkdir(buf, 0755) == 0 || errno == EEXIST;
}

static bool write_text_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    const size_t len = strlen(text);
    const bool ok = fwrite(text, 1, len, f) == len;
    if (fclose(f) != 0)
        return false;
    return ok;
}

static char *read_entire_file(const char *path, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    const long sz = ftell(f);
    if (sz < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    const size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = '\0';
    if (out_size)
        *out_size = n;
    return buf;
}

/* Extracts a named embedded blob (<name> .. <name>_end) from an ELF64 or ELF32 binary. */
static bool extract_elf_blob(const char *elf_path, const char *start_sym, const char *end_sym,
                             const char *out_path, bool executable) {
    size_t file_size = 0;
    unsigned char *img = (unsigned char *)read_entire_file(elf_path, &file_size);
    if (!img || file_size < EI_NIDENT || memcmp(img, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "x11_dialog_check: %s is not an ELF file\n", elf_path);
        free(img);
        return false;
    }

    uint64_t blob_off = 0;
    uint64_t blob_size = 0;
    bool found = false;

    if (img[EI_CLASS] == ELFCLASS64 && file_size >= sizeof(Elf64_Ehdr)) {
        Elf64_Ehdr eh;
        memcpy(&eh, img, sizeof eh);
        const Elf64_Shdr *shdrs = (const Elf64_Shdr *)(img + eh.e_shoff);
        if (eh.e_shoff + (uint64_t)eh.e_shnum * sizeof(Elf64_Shdr) > file_size) {
            free(img);
            return false;
        }
        for (uint16_t i = 0; i < eh.e_shnum && !found; ++i) {
            if (shdrs[i].sh_type != SHT_SYMTAB || shdrs[i].sh_link >= eh.e_shnum)
                continue;
            const Elf64_Shdr *strsec = &shdrs[shdrs[i].sh_link];
            const char *strtab = (const char *)(img + strsec->sh_offset);
            const size_t count = shdrs[i].sh_size / sizeof(Elf64_Sym);
            const Elf64_Sym *syms = (const Elf64_Sym *)(img + shdrs[i].sh_offset);
            bool have_start = false, have_end = false;
            Elf64_Sym s_start = {0}, s_end = {0};
            for (size_t k = 0; k < count; ++k) {
                if (syms[k].st_name >= strsec->sh_size)
                    continue;
                const char *name = strtab + syms[k].st_name;
                if (strcmp(name, start_sym) == 0) {
                    s_start = syms[k];
                    have_start = true;
                } else if (strcmp(name, end_sym) == 0) {
                    s_end = syms[k];
                    have_end = true;
                }
            }
            if (have_start && have_end && s_start.st_shndx < eh.e_shnum &&
                s_end.st_value > s_start.st_value) {
                const Elf64_Shdr *sec = &shdrs[s_start.st_shndx];
                blob_off = sec->sh_offset + (s_start.st_value - sec->sh_addr);
                blob_size = s_end.st_value - s_start.st_value;
                found = true;
            }
        }
    } else if (img[EI_CLASS] == ELFCLASS32 && file_size >= sizeof(Elf32_Ehdr)) {
        Elf32_Ehdr eh;
        memcpy(&eh, img, sizeof eh);
        const Elf32_Shdr *shdrs = (const Elf32_Shdr *)(img + eh.e_shoff);
        if (eh.e_shoff + (uint64_t)eh.e_shnum * sizeof(Elf32_Shdr) > file_size) {
            free(img);
            return false;
        }
        for (uint16_t i = 0; i < eh.e_shnum && !found; ++i) {
            if (shdrs[i].sh_type != SHT_SYMTAB || shdrs[i].sh_link >= eh.e_shnum)
                continue;
            const Elf32_Shdr *strsec = &shdrs[shdrs[i].sh_link];
            const char *strtab = (const char *)(img + strsec->sh_offset);
            const size_t count = shdrs[i].sh_size / sizeof(Elf32_Sym);
            const Elf32_Sym *syms = (const Elf32_Sym *)(img + shdrs[i].sh_offset);
            bool have_start = false, have_end = false;
            Elf32_Sym s_start = {0}, s_end = {0};
            for (size_t k = 0; k < count; ++k) {
                if (syms[k].st_name >= strsec->sh_size)
                    continue;
                const char *name = strtab + syms[k].st_name;
                if (strcmp(name, start_sym) == 0) {
                    s_start = syms[k];
                    have_start = true;
                } else if (strcmp(name, end_sym) == 0) {
                    s_end = syms[k];
                    have_end = true;
                }
            }
            if (have_start && have_end && s_start.st_shndx < eh.e_shnum &&
                s_end.st_value > s_start.st_value) {
                const Elf32_Shdr *sec = &shdrs[s_start.st_shndx];
                blob_off = sec->sh_offset + (s_start.st_value - sec->sh_addr);
                blob_size = s_end.st_value - s_start.st_value;
                found = true;
            }
        }
    }

    if (!found || blob_off + blob_size > file_size) {
        fprintf(stderr, "x11_dialog_check: missing embedded payload %s..%s in %s\n", start_sym,
                end_sym, elf_path);
        free(img);
        return false;
    }

    FILE *out = fopen(out_path, "wb");
    if (!out) {
        fprintf(stderr, "x11_dialog_check: cannot create %s: %s\n", out_path, strerror(errno));
        free(img);
        return false;
    }
    const bool ok =
        fwrite(img + blob_off, 1, (size_t)blob_size, out) == (size_t)blob_size && fclose(out) == 0;
    free(img);
    if (!ok)
        return false;
    if (executable && chmod(out_path, 0755) != 0)
        return false;
    return true;
}

/* Starts a private Xvfb server using -displayfd. Returns 0 on success, 77 when Xvfb is absent,
 * or 1 on failure. */
static int start_xvfb(const char *work_dir, char *display_out, size_t display_cap) {
    int pfd[2];
    if (pipe(pfd) != 0)
        return 1;
    (void)fcntl(pfd[0], F_SETFD, FD_CLOEXEC);

    char log_path[PATH_CAP];
    if (!join_path(log_path, sizeof log_path, work_dir, "xvfb.log")) {
        close(pfd[0]);
        close(pfd[1]);
        return 1;
    }
    const int log_fd = open(log_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);

    const pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        if (log_fd >= 0)
            close(log_fd);
        return 1;
    }
    if (pid == 0) {
        close(pfd[0]);
        if (log_fd >= 0) {
            dup2(log_fd, STDOUT_FILENO);
            dup2(log_fd, STDERR_FILENO);
            close(log_fd);
        }
        char fd_str[32];
        snprintf(fd_str, sizeof fd_str, "%d", pfd[1]);
        execlp("Xvfb", "Xvfb", "-displayfd", fd_str, "-screen", "0", "1024x768x24", "-nolisten",
               "tcp", "-noreset", (char *)NULL);
        _exit(errno == ENOENT ? 127 : 126);
    }
    close(pfd[1]);
    if (log_fd >= 0)
        close(log_fd);
    g_xvfb_pid = pid;

    char buf[64];
    size_t used = 0;
    const int64_t deadline = monotonic_ms() + XVFB_TIMEOUT_MS;
    while (used + 1 < sizeof buf) {
        const int64_t rem = deadline - monotonic_ms();
        if (rem <= 0)
            break;
        struct pollfd fds = {.fd = pfd[0], .events = POLLIN};
        const int prc = poll(&fds, 1, (int)rem);
        if (prc < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (prc == 0)
            break;
        const ssize_t n = read(pfd[0], buf + used, sizeof buf - 1 - used);
        if (n <= 0)
            break;
        used += (size_t)n;
        buf[used] = '\0';
        char *nl = strchr(buf, '\n');
        if (nl) {
            *nl = '\0';
            break;
        }
    }
    close(pfd[0]);

    if (used == 0) {
        int status = 0;
        const pid_t got = waitpid(g_xvfb_pid, &status, WNOHANG);
        if (got == g_xvfb_pid) {
            g_xvfb_pid = -1;
            if (WIFEXITED(status) && WEXITSTATUS(status) == 127)
                return 77;
        }
        fprintf(stderr, "x11_dialog_check: Xvfb did not report a display (see %s)\n", log_path);
        return 1;
    }

    if (snprintf(display_out, display_cap, ":%s", buf) >= (int)display_cap)
        return 1;
    return 0;
}

static bool find_mapped_window(Display *dpy, Window root, const char *expected_title,
                               Window *out_win, int *out_w, int *out_h) {
    Window root_ret = 0, parent_ret = 0;
    Window *children = NULL;
    unsigned int nchildren = 0;
    if (!X.XQueryTree(dpy, root, &root_ret, &parent_ret, &children, &nchildren))
        return false;
    bool found = false;
    for (unsigned int i = 0; i < nchildren; ++i) {
        XWindowAttributes attr;
        if (!X.XGetWindowAttributes(dpy, children[i], &attr))
            continue;
        if (attr.map_state != IsViewable)
            continue;
        char *name = NULL;
        if (X.XFetchName(dpy, children[i], &name) && name) {
            if (strcmp(name, expected_title) == 0 && attr.width >= 400 && attr.height >= 300) {
                *out_win = children[i];
                *out_w = attr.width;
                *out_h = attr.height;
                found = true;
            }
            X.XFree(name);
            if (found)
                break;
        }
    }
    if (children)
        X.XFree(children);
    return found;
}

static void send_wm_delete(Display *dpy, Window win, Atom wm_protocols, Atom wm_delete) {
    XEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage;
    ev.xclient.window = win;
    ev.xclient.message_type = wm_protocols;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = (long)wm_delete;
    ev.xclient.data.l[1] = CurrentTime;
    X.XSendEvent(dpy, win, False, NoEventMask, &ev);
    X.XFlush(dpy);
}

static bool has_report_bundle(const char *crash_dir) {
    DIR *d = opendir(crash_dir);
    if (!d)
        return false;
    bool found = false;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.')
            continue;
        char bundle_dir[PATH_CAP], report_path[PATH_CAP];
        if (!join_path(bundle_dir, sizeof bundle_dir, crash_dir, ent->d_name) ||
            !join_path(report_path, sizeof report_path, bundle_dir, "report.txt"))
            continue;
        struct stat st;
        if (stat(report_path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0) {
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

static bool run_x11_dialog_case(Display *dpy, Window root, Atom wm_protocols, Atom wm_delete,
                                const char *display_str, const char *case_name,
                                const char *case_dir, char *const argv[], int extra_keep_fd,
                                const char *expected_title, const char *expected_output_extra,
                                const char *expect_crash_dir, const char *expect_consumed_path) {
    char runtime_dir[PATH_CAP], home_dir[PATH_CAP], data_dir[PATH_CAP], config_dir[PATH_CAP],
        cache_dir[PATH_CAP], state_dir[PATH_CAP], out_path[PATH_CAP];
    if (!join_path(runtime_dir, sizeof runtime_dir, case_dir, "runtime") ||
        !join_path(home_dir, sizeof home_dir, case_dir, "home") ||
        !join_path(data_dir, sizeof data_dir, case_dir, "xdg-data") ||
        !join_path(config_dir, sizeof config_dir, case_dir, "xdg-config") ||
        !join_path(cache_dir, sizeof cache_dir, case_dir, "xdg-cache") ||
        !join_path(state_dir, sizeof state_dir, case_dir, "xdg-state") ||
        !join_path(out_path, sizeof out_path, case_dir, "output.txt")) {
        fprintf(stderr, "FAIL [%s]: path too long under %s\n", case_name, case_dir);
        return false;
    }

    if (!mkdir_p(runtime_dir) || !mkdir_p(home_dir) || !mkdir_p(data_dir) || !mkdir_p(config_dir) ||
        !mkdir_p(cache_dir) || !mkdir_p(state_dir)) {
        fprintf(stderr, "FAIL [%s]: cannot create case folders under %s\n", case_name, case_dir);
        return false;
    }

    while (X.XPending(dpy) > 0) {
        XEvent discard;
        X.XNextEvent(dpy, &discard);
    }
    X.XSync(dpy, False);

    const int out_fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (out_fd < 0)
        return false;

    const pid_t child = fork();
    if (child < 0) {
        close(out_fd);
        return false;
    }
    if (child == 0) {
        unsetenv("WAYLAND_DISPLAY");
        unsetenv("WAYLAND_SOCKET");
        setenv("XDG_RUNTIME_DIR", runtime_dir, 1);
        setenv("DISPLAY", display_str, 1);
        setenv("HOME", home_dir, 1);
        setenv("XDG_DATA_HOME", data_dir, 1);
        setenv("XDG_CONFIG_HOME", config_dir, 1);
        setenv("XDG_CACHE_HOME", cache_dir, 1);
        setenv("XDG_STATE_HOME", state_dir, 1);
        dup2(out_fd, STDOUT_FILENO);
        dup2(out_fd, STDERR_FILENO);
        close(out_fd);
        if (extra_keep_fd >= 0) {
            const int flags = fcntl(extra_keep_fd, F_GETFD);
            if (flags >= 0)
                (void)fcntl(extra_keep_fd, F_SETFD, flags & ~FD_CLOEXEC);
        }
        execv(argv[0], argv);
        fprintf(stderr, "execv(%s) failed: %s\n", argv[0], strerror(errno));
        _exit(127);
    }
    close(out_fd);
    if (extra_keep_fd >= 0)
        close(extra_keep_fd);

    bool window_seen = false;
    int win_w = 0, win_h = 0;
    bool child_done = false;
    int status = 0;
    const int xfd = ConnectionNumber(dpy);
    const int64_t deadline = monotonic_ms() + DIALOG_TIMEOUT_MS;

    while (!child_done) {
        const int64_t rem = deadline - monotonic_ms();
        if (rem <= 0) {
            kill(child, SIGKILL);
            while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
            }
            fprintf(stderr, "FAIL [%s]: timed out waiting for '%s'\n", case_name, expected_title);
            char *log = read_entire_file(out_path, NULL);
            if (log) {
                fprintf(stderr, "--- %s output ---\n%s\n", case_name, log);
                free(log);
            }
            return false;
        }

        if (!window_seen) {
            Window win = 0;
            if (find_mapped_window(dpy, root, expected_title, &win, &win_w, &win_h)) {
                window_seen = true;
                send_wm_delete(dpy, win, wm_protocols, wm_delete);
            }
        }

        const pid_t got = waitpid(child, &status, WNOHANG);
        if (got == child) {
            child_done = true;
            break;
        }

        const int slice = rem < 100 ? (int)rem : 100;
        struct pollfd pfd = {.fd = xfd, .events = POLLIN};
        if (poll(&pfd, 1, slice) > 0 && (pfd.revents & POLLIN)) {
            while (X.XPending(dpy) > 0) {
                XEvent ev;
                X.XNextEvent(dpy, &ev);
            }
        }
    }

    char *output = read_entire_file(out_path, NULL);
    bool ok = true;
    if (!window_seen) {
        fprintf(stderr, "FAIL [%s]: X11 window '%s' never mapped\n", case_name, expected_title);
        ok = false;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "FAIL [%s]: process exited abnormally (status=%d)\n", case_name,
                WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status));
        ok = false;
    }
    if (!output || !strstr(output, "using the x11 backend after:")) {
        fprintf(stderr, "FAIL [%s]: stderr did not report X11 fallback after Wayland\n", case_name);
        ok = false;
    }
    if (expected_output_extra && (!output || !strstr(output, expected_output_extra))) {
        fprintf(stderr, "FAIL [%s]: missing expected output '%s'\n", case_name,
                expected_output_extra);
        ok = false;
    }
    if (expect_crash_dir && !has_report_bundle(expect_crash_dir)) {
        fprintf(stderr, "FAIL [%s]: no crash report bundle written in %s\n", case_name,
                expect_crash_dir);
        ok = false;
    }
    if (expect_consumed_path) {
        struct stat st;
        if (stat(expect_consumed_path, &st) == 0) {
            fprintf(stderr, "FAIL [%s]: pending crash record was not consumed: %s\n", case_name,
                    expect_consumed_path);
            ok = false;
        }
    }
    if (!ok && output)
        fprintf(stderr, "--- %s output ---\n%s\n", case_name, output);
    else if (ok)
        printf("ok [%s]: X11 window '%s' (%dx%d) opened and closed cleanly\n", case_name,
               expected_title, win_w, win_h);
    free(output);
    return ok;
}

static bool run_crash_case(Display *dpy, Window root, Atom wm_protocols, Atom wm_delete,
                           const char *display_str, const char *case_name, const char *case_dir,
                           const char *game_bin) {
    char crash_dir[PATH_CAP], pending_path[PATH_CAP];
    if (!join_path(crash_dir, sizeof crash_dir, case_dir, "xdg-state/monkeywars/crashes") ||
        !join_path(pending_path, sizeof pending_path, crash_dir, "pending-1234.crash"))
        return false;
    if (!mkdir_p(crash_dir))
        return false;

    const char *record = "format=shimmy-crash-1\n"
                         "game_id=monkeywars\n"
                         "title=MonkeyWars\n"
                         "version=1.0.3\n"
                         "platform=linux\n"
                         "os=Linux\n"
                         "arch=x86_64\n"
                         "executable=/tmp/monkeywars\n"
                         "pid=1234\n"
                         "time_unix=1700000000\n"
                         "signal=11\n"
                         "signal_name=SIGSEGV\n"
                         "signal_code=1\n"
                         "fault_address=0x0000000000000000\n";
    if (!write_text_file(pending_path, record))
        return false;

    int eof_pipe[2];
    if (pipe(eof_pipe) != 0)
        return false;
    close(eof_pipe[1]); /* Immediate EOF so the crash helper proceeds right to the report dialog. */

    char fd_str[32];
    snprintf(fd_str, sizeof fd_str, "%d", eof_pipe[0]);
    char *argv[] = {(char *)game_bin, (char *)"--shimmy-crash-helper", fd_str, crash_dir, NULL};
    return run_x11_dialog_case(dpy, root, wm_protocols, wm_delete, display_str, case_name, case_dir,
                               argv, eof_pipe[0], "MonkeyWars Crash Report",
                               "MonkeyWars crashed. The report is in ", crash_dir, pending_path);
}

static bool run_system_uninstall_refusal(const char *case_dir, const char *game_bin) {
    char out_path[PATH_CAP];
    if (!join_path(out_path, sizeof out_path, case_dir, "refusal.txt") || !mkdir_p(case_dir))
        return false;
    const int out_fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (out_fd < 0)
        return false;
    const pid_t child = fork();
    if (child < 0) {
        close(out_fd);
        return false;
    }
    if (child == 0) {
        dup2(out_fd, STDOUT_FILENO);
        dup2(out_fd, STDERR_FILENO);
        close(out_fd);
        execl(game_bin, game_bin, "--uninstall", "--install-dir", "/usr/lib/games/monkeywars",
              (char *)NULL);
        _exit(127);
    }
    close(out_fd);
    int status = 0;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
    char *output = read_entire_file(out_path, NULL);
    const bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 1 && output &&
                    strstr(output, "belongs to the system package: run apt remove monkeywars");
    if (!ok) {
        fprintf(stderr, "FAIL [deb-uninstall-system-refusal]: status=%d output=%s\n",
                WIFEXITED(status) ? WEXITSTATUS(status) : -1, output ? output : "(none)");
    } else {
        puts(
            "ok [deb-uninstall-system-refusal]: /usr/lib/games/monkeywars refused in favor of apt");
    }
    free(output);
    return ok;
}

int main(int argc, char **argv) {
    const char *work_dir = NULL;
    const char *deb_game = NULL;
    const char *setup_installer = NULL;
    bool require_xvfb = false;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--require-xvfb") == 0) {
            require_xvfb = true;
        } else if (strcmp(argv[i], "--work") == 0 && i + 1 < argc) {
            work_dir = argv[++i];
        } else if (strcmp(argv[i], "--deb-game") == 0 && i + 1 < argc) {
            deb_game = argv[++i];
        } else if (strcmp(argv[i], "--setup-installer") == 0 && i + 1 < argc) {
            setup_installer = argv[++i];
        } else {
            fprintf(stderr, "usage: x11_dialog_check [--require-xvfb] --work DIR [--deb-game BIN] "
                            "[--setup-installer BIN]\n");
            return 2;
        }
    }
    if (!work_dir || (!deb_game && !setup_installer)) {
        fprintf(stderr, "usage: x11_dialog_check [--require-xvfb] --work DIR [--deb-game BIN] "
                        "[--setup-installer BIN]\n");
        return 2;
    }

    if (!mkdir_p(work_dir)) {
        fprintf(stderr, "x11_dialog_check: cannot create %s\n", work_dir);
        return 1;
    }

    atexit(stop_xvfb);
    if (!load_xlib())
        return 1;

    char display_str[64] = "";
    const int xvfb_rc = start_xvfb(work_dir, display_str, sizeof display_str);
    if (xvfb_rc == 77) {
        if (require_xvfb) {
            fprintf(stderr, "x11_dialog_check: Xvfb is required but not found in PATH\n");
            return 1;
        }
        puts("x11_dialog_check: Xvfb not found, skipping live X11 dialog check");
        return 77;
    }
    if (xvfb_rc != 0)
        return 1;

    Display *dpy = X.XOpenDisplay(display_str);
    if (!dpy) {
        fprintf(stderr, "x11_dialog_check: cannot connect to Xvfb display %s\n", display_str);
        return 1;
    }
    const Window root = DefaultRootWindow(dpy);
    const Atom wm_protocols = X.XInternAtom(dpy, "WM_PROTOCOLS", False);
    const Atom wm_delete = X.XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    X.XSelectInput(dpy, root, SubstructureNotifyMask);
    X.XSync(dpy, False);

    int failures = 0;

    if (deb_game) {
        char dir[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "deb-crash") ||
            !run_crash_case(dpy, root, wm_protocols, wm_delete, display_str, "deb-crash-dialog",
                            dir, deb_game))
            failures++;

        char target_dir[PATH_CAP], ver_path[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "deb-uninstall") ||
            !join_path(target_dir, sizeof target_dir, dir, "user-install") ||
            !join_path(ver_path, sizeof ver_path, target_dir, "version.txt") ||
            !mkdir_p(target_dir) || !write_text_file(ver_path, "1.0.3\n")) {
            failures++;
        } else {
            char *uargv[] = {(char *)deb_game, (char *)"--uninstall", (char *)"--install-dir",
                             target_dir, NULL};
            if (!run_x11_dialog_case(dpy, root, wm_protocols, wm_delete, display_str,
                                     "deb-uninstall-dialog", dir, uargv, -1, "Uninstall MonkeyWars",
                                     NULL, NULL, NULL))
                failures++;
        }

        if (!join_path(dir, sizeof dir, work_dir, "deb-uninstall-refuse") ||
            !run_system_uninstall_refusal(dir, deb_game))
            failures++;
    }

    if (setup_installer) {
        char dir[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "setup-wizard")) {
            failures++;
        } else {
            char *sargv[] = {(char *)setup_installer, NULL};
            if (!run_x11_dialog_case(dpy, root, wm_protocols, wm_delete, display_str,
                                     "setup-wizard-dialog", dir, sargv, -1, "MonkeyWars Setup",
                                     NULL, NULL, NULL))
                failures++;
        }

        /* Stage a clean setup install directly from the .run payload with zero lib/ folder. */
        char install_dir[PATH_CAP], game_out[PATH_CAP], shaders_out[PATH_CAP], cfg_out[PATH_CAP],
            ver_out[PATH_CAP];
        if (!join_path(install_dir, sizeof install_dir, work_dir, "setup-install") ||
            !join_path(game_out, sizeof game_out, install_dir, "monkeywars") ||
            !join_path(shaders_out, sizeof shaders_out, install_dir, "fast3d-shaders.o2r") ||
            !join_path(cfg_out, sizeof cfg_out, install_dir, "default.cfg") ||
            !join_path(ver_out, sizeof ver_out, install_dir, "version.txt") ||
            !mkdir_p(install_dir) ||
            !extract_elf_blob(setup_installer, "rage_setup_game", "rage_setup_game_end", game_out,
                              true) ||
            !extract_elf_blob(setup_installer, "rage_setup_shaders", "rage_setup_shaders_end",
                              shaders_out, false) ||
            !extract_elf_blob(setup_installer, "rage_setup_defaults", "rage_setup_defaults_end",
                              cfg_out, false) ||
            !write_text_file(ver_out, "1.0.3\n")) {
            failures++;
        } else {
            if (!join_path(dir, sizeof dir, work_dir, "setup-crash") ||
                !run_crash_case(dpy, root, wm_protocols, wm_delete, display_str,
                                "setup-crash-dialog", dir, game_out))
                failures++;

            if (!join_path(dir, sizeof dir, work_dir, "setup-uninstall")) {
                failures++;
            } else {
                char *uargv[] = {game_out, (char *)"--uninstall", NULL};
                if (!run_x11_dialog_case(dpy, root, wm_protocols, wm_delete, display_str,
                                         "setup-uninstall-dialog", dir, uargv, -1,
                                         "Uninstall MonkeyWars", NULL, NULL, NULL))
                    failures++;
            }
        }
    }

    X.XCloseDisplay(dpy);
    stop_xvfb();
    if (failures == 0) {
        puts("x11_dialog_check: ok");
        return 0;
    }
    fprintf(stderr, "x11_dialog_check: %d failures\n", failures);
    return 1;
}
