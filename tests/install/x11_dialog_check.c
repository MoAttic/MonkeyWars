/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that MonkeyWars crash report, uninstall, and setup dialogs open on an X11-only Linux
 * session (Wayland absent, Xvfb active) from both the deb binary and a setup install extracted
 * from the standalone .run installer payload. Loads libX11.so.6 with dlopen so the host tool
 * carries no direct X11 link dependency. */
#define _XOPEN_SOURCE 700

#include <X11/Xlib.h>
#include <dirent.h>
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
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
#define FILE_CAP (1024L * 1024 * 1024) /* no input of this check comes near it */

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
    F(XSetErrorHandler)                                                                            \
    F(XFree)                                                                                       \
    F(XFlush)

typedef struct {
#define XLIB_FIELD(fn) __typeof__(&(fn))(fn);
    XLIB_FUNCS(XLIB_FIELD)
#undef XLIB_FIELD
} XlibApi;

static void *g_xlib_handle;
static XlibApi X;
static pid_t g_xvfb_pid = -1;

static bool join_path(char *out, size_t cap, const char *a, const char *b) {
    const size_t la = strlen(a);
    const char *sep = (la > 0 && a[la - 1] != '/') ? "/" : "";
    const int n = snprintf(out, cap, "%s%s%s", a, sep, b);
    return n >= 0 && (size_t)n < cap;
}

static bool load_xlib(void) {
    g_xlib_handle = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!g_xlib_handle) {
        (void)fprintf(stderr, "x11_dialog_check: dlopen(libX11.so.6) failed: %s\n", dlerror());
        return false;
    }
#define XLIB_LOAD(fn)                                                                              \
    do {                                                                                           \
        void *sym = dlsym(g_xlib_handle, #fn);                                                     \
        if (!sym) {                                                                                \
            (void)fprintf(stderr, "x11_dialog_check: missing Xlib symbol %s\n", #fn);              \
            return false;                                                                          \
        }                                                                                          \
        memcpy((void *)&X.fn, (const void *)&sym, sizeof X.fn);                                    \
    } while (0);
    XLIB_FUNCS(XLIB_LOAD)
#undef XLIB_LOAD
    return true;
}

static void stop_xvfb(void) {
    if (g_xvfb_pid > 0) {
        (void)kill(g_xvfb_pid, SIGTERM);
        int status = 0;
        while (waitpid(g_xvfb_pid, &status, 0) < 0 && errno == EINTR) {
        }
        g_xvfb_pid = -1;
    }
    if (g_xlib_handle) {
        (void)dlclose(g_xlib_handle);
        g_xlib_handle = NULL;
    }
}

static int64_t monotonic_ms(void) {
    struct timespec ts = {0};
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static bool mkdir_p(const char *path) {
    char buf[PATH_CAP];
    const int len = snprintf(buf, sizeof buf, "%s", path);
    if (len <= 0 || (size_t)len >= sizeof buf)
        return false;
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

/* Reads a whole file into a buffer with a NUL after its last byte. The caller frees it. */
static char *read_entire_file(const char *path, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    long sz = -1;
    if (fseek(f, 0, SEEK_END) == 0)
        sz = ftell(f);
    char *buf = NULL;
    if (sz >= 0 && sz < FILE_CAP && fseek(f, 0, SEEK_SET) == 0)
        buf = calloc((size_t)sz + 1, 1);
    size_t n = 0;
    if (buf)
        n = fread(buf, 1, (size_t)sz, f);
    (void)fclose(f);
    if (buf && out_size)
        *out_size = n;
    return buf;
}

/* The fields of an ELF section header and symbol that the payload search reads, at either word size. */
typedef struct {
    uint32_t type, link;
    uint64_t offset, size, addr;
} ElfSection;

typedef struct {
    uint64_t value;
    uint32_t name, shndx;
} ElfSymbol;

typedef struct {
    const unsigned char *bytes;
    size_t size;
    uint64_t shoff;
    uint32_t shnum;
    bool wide;
} ElfImage;

/* Tells whether the range [off, off + len) lies inside size bytes. */
static bool in_range(uint64_t off, uint64_t len, uint64_t size) {
    return off <= size && len <= size - off;
}

static bool elf_open(const unsigned char *bytes, size_t size, ElfImage *img) {
    *img = (ElfImage){.bytes = bytes, .size = size};
    if (size < EI_NIDENT || memcmp(bytes, ELFMAG, SELFMAG) != 0)
        return false;
    uint64_t entry = 0;
    if (bytes[EI_CLASS] == ELFCLASS64 && size >= sizeof(Elf64_Ehdr)) {
        Elf64_Ehdr eh;
        memcpy(&eh, bytes, sizeof eh);
        img->wide = true;
        img->shoff = eh.e_shoff;
        img->shnum = eh.e_shnum;
        entry = sizeof(Elf64_Shdr);
    } else if (bytes[EI_CLASS] == ELFCLASS32 && size >= sizeof(Elf32_Ehdr)) {
        Elf32_Ehdr eh;
        memcpy(&eh, bytes, sizeof eh);
        img->shoff = eh.e_shoff;
        img->shnum = eh.e_shnum;
        entry = sizeof(Elf32_Shdr);
    } else {
        return false;
    }
    return in_range(img->shoff, img->shnum * entry, size);
}

/* Reads one section header. A section with file contents must lie inside the file. */
static bool elf_section(const ElfImage *img, uint32_t index, ElfSection *out) {
    if (index >= img->shnum)
        return false;
    if (img->wide) {
        Elf64_Shdr h;
        memcpy(&h, img->bytes + img->shoff + index * sizeof h, sizeof h);
        *out = (ElfSection){h.sh_type, h.sh_link, h.sh_offset, h.sh_size, h.sh_addr};
    } else {
        Elf32_Shdr h;
        memcpy(&h, img->bytes + img->shoff + index * sizeof h, sizeof h);
        *out = (ElfSection){h.sh_type, h.sh_link, h.sh_offset, h.sh_size, h.sh_addr};
    }
    return out->type == SHT_NOBITS || in_range(out->offset, out->size, img->size);
}

/* Finds a symbol by name in a symbol table. */
static bool elf_symbol(const ElfImage *img, const ElfSection *table, const char *name, ElfSymbol *out) {
    ElfSection strings;
    if (!elf_section(img, table->link, &strings) || strings.type == SHT_NOBITS)
        return false;
    const size_t entry = img->wide ? sizeof(Elf64_Sym) : sizeof(Elf32_Sym);
    const size_t len = strlen(name) + 1;
    for (uint64_t k = 0; k < table->size / entry; ++k) {
        const unsigned char *at = img->bytes + table->offset + k * entry;
        if (img->wide) {
            Elf64_Sym s;
            memcpy(&s, at, sizeof s);
            *out = (ElfSymbol){s.st_value, s.st_name, s.st_shndx};
        } else {
            Elf32_Sym s;
            memcpy(&s, at, sizeof s);
            *out = (ElfSymbol){s.st_value, s.st_name, s.st_shndx};
        }
        if (in_range(out->name, len, strings.size) &&
            memcmp(img->bytes + strings.offset + out->name, name, len) == 0)
            return true;
    }
    return false;
}

/* Finds the file range of the blob between two symbols of one section. */
static bool find_elf_blob(const ElfImage *img, const char *start_sym, const char *end_sym,
                          uint64_t *out_off, uint64_t *out_size) {
    for (uint32_t i = 0; i < img->shnum; ++i) {
        ElfSection table, sec;
        ElfSymbol start, end;
        if (!elf_section(img, i, &table) || table.type != SHT_SYMTAB ||
            !elf_symbol(img, &table, start_sym, &start) || !elf_symbol(img, &table, end_sym, &end) ||
            !elf_section(img, start.shndx, &sec) || sec.type == SHT_NOBITS)
            continue;
        if (start.value < sec.addr || end.value <= start.value ||
            !in_range(start.value - sec.addr, end.value - start.value, sec.size))
            continue;
        *out_off = sec.offset + (start.value - sec.addr);
        *out_size = end.value - start.value;
        return true;
    }
    return false;
}

/* Extracts a named embedded blob (<name> .. <name>_end) from an ELF64 or ELF32 binary. */
static bool extract_elf_blob(const char *elf_path, const char *start_sym, const char *end_sym,
                             const char *out_path, bool executable) {
    size_t file_size = 0;
    unsigned char *bytes = (unsigned char *)read_entire_file(elf_path, &file_size);
    ElfImage img;
    if (!bytes || !elf_open(bytes, file_size, &img)) {
        (void)fprintf(stderr, "x11_dialog_check: %s is not an ELF file\n", elf_path);
        free(bytes);
        return false;
    }

    uint64_t blob_off = 0;
    uint64_t blob_size = 0;
    if (!find_elf_blob(&img, start_sym, end_sym, &blob_off, &blob_size)) {
        (void)fprintf(stderr, "x11_dialog_check: missing embedded payload %s..%s in %s\n", start_sym,
                      end_sym, elf_path);
        free(bytes);
        return false;
    }

    FILE *out = fopen(out_path, "wb");
    if (!out) {
        (void)fprintf(stderr, "x11_dialog_check: cannot create %s\n", out_path);
        free(bytes);
        return false;
    }
    bool ok = fwrite(bytes + blob_off, 1, (size_t)blob_size, out) == (size_t)blob_size;
    if (fclose(out) != 0)
        ok = false;
    free(bytes);
    if (!ok)
        return false;
    return !executable || chmod(out_path, 0755) == 0;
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
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 1;
    }
    const int log_fd = open(log_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);

    const pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        if (log_fd >= 0)
            (void)close(log_fd);
        return 1;
    }
    if (pid == 0) {
        (void)close(pfd[0]);
        if (log_fd >= 0) {
            (void)dup2(log_fd, STDOUT_FILENO);
            (void)dup2(log_fd, STDERR_FILENO);
            (void)close(log_fd);
        }
        char fd_str[32];
        (void)snprintf(fd_str, sizeof fd_str, "%d", pfd[1]);
        (void)execlp("Xvfb", "Xvfb", "-displayfd", fd_str, "-screen", "0", "1024x768x24", "-nolisten",
                     "tcp", "-noreset", (char *)NULL);
        _exit(errno == ENOENT ? 127 : 126);
    }
    (void)close(pfd[1]);
    if (log_fd >= 0)
        (void)close(log_fd);
    g_xvfb_pid = pid;

    char buf[64] = "";
    size_t used = 0;
    bool closed = false;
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
        if (n <= 0) {
            closed = n == 0;
            break;
        }
        used += (size_t)n;
        buf[used] = '\0';
        char *nl = strchr(buf, '\n');
        if (nl) {
            *nl = '\0';
            break;
        }
    }
    (void)close(pfd[0]);

    if (used == 0) {
        /* A closed pipe means the child is exiting, so wait for its status and do not race it. */
        int status = 0;
        pid_t got;
        do {
            got = waitpid(g_xvfb_pid, &status, closed ? 0 : WNOHANG);
        } while (got < 0 && errno == EINTR);
        if (got == g_xvfb_pid) {
            g_xvfb_pid = -1;
            if (WIFEXITED(status) && WEXITSTATUS(status) == 127)
                return 77;
        }
        (void)fprintf(stderr, "x11_dialog_check: Xvfb did not report a display (see %s)\n", log_path);
        return 1;
    }

    const int n = snprintf(display_out, display_cap, ":%s", buf);
    return n >= 0 && (size_t)n < display_cap ? 0 : 1;
}

/* A window of the dialog's process can go away between two requests. The default handler would end the check. */
static int ignore_x_error(Display *dpy, XErrorEvent *event) {
    (void)dpy;
    (void)event;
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
            (void)X.XFree(name);
            if (found)
                break;
        }
    }
    if (children)
        (void)X.XFree(children);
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
    (void)X.XSendEvent(dpy, win, False, NoEventMask, &ev);
    (void)X.XFlush(dpy);
}

static void drain_events(Display *dpy) {
    while (X.XPending(dpy) > 0) {
        XEvent discard;
        (void)X.XNextEvent(dpy, &discard);
    }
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
    (void)closedir(d);
    return found;
}

/* The connection every dialog case watches. */
typedef struct {
    Display *dpy;
    Window root;
    Atom wm_protocols, wm_delete;
    const char *display;
} Session;

/* One dialog to open and close. The expect fields may be NULL. */
typedef struct {
    const char *name;
    const char *dir;
    char *const *argv;
    const char *title;
    const char *output_extra;
    const char *crash_dir;
    const char *consumed_path;
} DialogCase;

static bool run_x11_dialog_case(const Session *x, const DialogCase *c) {
    char runtime_dir[PATH_CAP], home_dir[PATH_CAP], data_dir[PATH_CAP], config_dir[PATH_CAP],
        cache_dir[PATH_CAP], state_dir[PATH_CAP], out_path[PATH_CAP];
    if (!join_path(runtime_dir, sizeof runtime_dir, c->dir, "runtime") ||
        !join_path(home_dir, sizeof home_dir, c->dir, "home") ||
        !join_path(data_dir, sizeof data_dir, c->dir, "xdg-data") ||
        !join_path(config_dir, sizeof config_dir, c->dir, "xdg-config") ||
        !join_path(cache_dir, sizeof cache_dir, c->dir, "xdg-cache") ||
        !join_path(state_dir, sizeof state_dir, c->dir, "xdg-state") ||
        !join_path(out_path, sizeof out_path, c->dir, "output.txt")) {
        (void)fprintf(stderr, "FAIL [%s]: path too long under %s\n", c->name, c->dir);
        return false;
    }

    if (!mkdir_p(runtime_dir) || !mkdir_p(home_dir) || !mkdir_p(data_dir) || !mkdir_p(config_dir) ||
        !mkdir_p(cache_dir) || !mkdir_p(state_dir)) {
        (void)fprintf(stderr, "FAIL [%s]: cannot create case folders under %s\n", c->name, c->dir);
        return false;
    }

    drain_events(x->dpy);
    (void)X.XSync(x->dpy, False);

    const int out_fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (out_fd < 0)
        return false;

    const pid_t child = fork();
    if (child < 0) {
        (void)close(out_fd);
        return false;
    }
    if (child == 0) {
        (void)unsetenv("WAYLAND_DISPLAY");
        (void)unsetenv("WAYLAND_SOCKET");
        (void)setenv("XDG_RUNTIME_DIR", runtime_dir, 1);
        (void)setenv("DISPLAY", x->display, 1);
        (void)setenv("HOME", home_dir, 1);
        (void)setenv("XDG_DATA_HOME", data_dir, 1);
        (void)setenv("XDG_CONFIG_HOME", config_dir, 1);
        (void)setenv("XDG_CACHE_HOME", cache_dir, 1);
        (void)setenv("XDG_STATE_HOME", state_dir, 1);
        (void)dup2(out_fd, STDOUT_FILENO);
        (void)dup2(out_fd, STDERR_FILENO);
        (void)close(out_fd);
        (void)execv(c->argv[0], c->argv);
        (void)fprintf(stderr, "execv(%s) failed: %s\n", c->argv[0], strerror(errno));
        _exit(127);
    }
    (void)close(out_fd);

    bool window_seen = false;
    int win_w = 0, win_h = 0;
    int status = 0;
    const int xfd = ConnectionNumber(x->dpy);
    const int64_t deadline = monotonic_ms() + DIALOG_TIMEOUT_MS;

    for (;;) {
        const int64_t rem = deadline - monotonic_ms();
        if (rem <= 0) {
            (void)kill(child, SIGKILL);
            while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
            }
            (void)fprintf(stderr, "FAIL [%s]: timed out waiting for '%s'\n", c->name, c->title);
            char *log = read_entire_file(out_path, NULL);
            if (log) {
                (void)fprintf(stderr, "--- %s output ---\n%s\n", c->name, log);
                free(log);
            }
            return false;
        }

        if (!window_seen) {
            Window win = 0;
            if (find_mapped_window(x->dpy, x->root, c->title, &win, &win_w, &win_h)) {
                window_seen = true;
                send_wm_delete(x->dpy, win, x->wm_protocols, x->wm_delete);
            }
        }

        if (waitpid(child, &status, WNOHANG) == child)
            break;

        const int slice = rem < 100 ? (int)rem : 100;
        struct pollfd pfd = {.fd = xfd, .events = POLLIN};
        if (poll(&pfd, 1, slice) > 0 && ((unsigned)pfd.revents & (unsigned)POLLIN))
            drain_events(x->dpy);
    }

    char *output = read_entire_file(out_path, NULL);
    bool ok = true;
    if (!window_seen) {
        (void)fprintf(stderr, "FAIL [%s]: X11 window '%s' never mapped\n", c->name, c->title);
        ok = false;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        (void)fprintf(stderr, "FAIL [%s]: process exited abnormally (status=%d)\n", c->name,
                      WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status));
        ok = false;
    }
    if (!output || !strstr(output, "using the x11 backend after:")) {
        (void)fprintf(stderr, "FAIL [%s]: stderr did not report X11 fallback after Wayland\n", c->name);
        ok = false;
    }
    if (c->output_extra && (!output || !strstr(output, c->output_extra))) {
        (void)fprintf(stderr, "FAIL [%s]: missing expected output '%s'\n", c->name, c->output_extra);
        ok = false;
    }
    if (c->crash_dir && !has_report_bundle(c->crash_dir)) {
        (void)fprintf(stderr, "FAIL [%s]: no crash report bundle written in %s\n", c->name,
                      c->crash_dir);
        ok = false;
    }
    if (c->consumed_path) {
        struct stat st;
        if (stat(c->consumed_path, &st) == 0) {
            (void)fprintf(stderr, "FAIL [%s]: pending crash record was not consumed: %s\n", c->name,
                          c->consumed_path);
            ok = false;
        }
    }
    if (!ok && output)
        (void)fprintf(stderr, "--- %s output ---\n%s\n", c->name, output);
    else if (ok)
        (void)printf("ok [%s]: X11 window '%s' (%dx%d) opened and closed cleanly\n", c->name,
                     c->title, win_w, win_h);
    free(output);
    return ok;
}

static bool run_crash_case(const Session *x, const char *case_name, const char *case_dir,
                           char *game_bin) {
    char crash_dir[PATH_CAP], pending_path[PATH_CAP];
    if (!join_path(crash_dir, sizeof crash_dir, case_dir, "xdg-data/monkeywars/crashes") ||
        !join_path(pending_path, sizeof pending_path, crash_dir, "pending-1234.crash"))
        return false;
    if (!mkdir_p(crash_dir))
        return false;

    const char *record = "format=shimmy-crash-1\n"
                         "game_id=monkeywars\n"
                         "title=MonkeyWars\n"
                         "version=0.0.0-dev\n"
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
    (void)close(eof_pipe[1]); /* Immediate EOF so the crash helper proceeds right to the report dialog. */

    char fd_str[32];
    (void)snprintf(fd_str, sizeof fd_str, "%d", eof_pipe[0]);
    char helper[] = "--shimmy-crash-helper";
    char *argv[] = {game_bin, helper, fd_str, crash_dir, NULL};
    const DialogCase c = {.name = case_name,
                          .dir = case_dir,
                          .argv = argv,
                          .title = "MonkeyWars Crash Report",
                          .output_extra = "MonkeyWars crashed. The report is in ",
                          .crash_dir = crash_dir,
                          .consumed_path = pending_path};
    const bool ok = run_x11_dialog_case(x, &c);
    (void)close(eof_pipe[0]);
    return ok;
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
        (void)close(out_fd);
        return false;
    }
    if (child == 0) {
        (void)dup2(out_fd, STDOUT_FILENO);
        (void)dup2(out_fd, STDERR_FILENO);
        (void)close(out_fd);
        (void)execl(game_bin, game_bin, "--uninstall", "--install-dir", "/usr/lib/games/monkeywars",
                    (char *)NULL);
        _exit(127);
    }
    (void)close(out_fd);
    int status = 0;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
    char *output = read_entire_file(out_path, NULL);
    const bool ok = WIFEXITED(status) && WEXITSTATUS(status) == 1 && output &&
                    strstr(output, "belongs to the system package: run apt remove monkeywars");
    if (!ok) {
        (void)fprintf(stderr, "FAIL [deb-uninstall-system-refusal]: status=%d output=%s\n",
                      WIFEXITED(status) ? WEXITSTATUS(status) : -1, output ? output : "(none)");
    } else {
        (void)puts(
            "ok [deb-uninstall-system-refusal]: /usr/lib/games/monkeywars refused in favor of apt");
    }
    free(output);
    return ok;
}

static int usage(void) {
    (void)fprintf(stderr, "usage: x11_dialog_check [--require-xvfb] --work DIR [--deb-game BIN] "
                          "[--setup-installer BIN]\n");
    return 2;
}

/* The dialog cases move HOME and the XDG folders under these paths and execute them, so each is made absolute. */
static bool resolve(const char *path, char out[PATH_MAX]) {
    if (realpath(path, out))
        return true;
    (void)fprintf(stderr, "x11_dialog_check: cannot resolve %s: %s\n", path, strerror(errno));
    return false;
}

int main(int argc, char **argv) {
    const char *work_arg = NULL;
    const char *deb_arg = NULL;
    const char *setup_arg = NULL;
    bool require_xvfb = false;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--require-xvfb") == 0) {
            require_xvfb = true;
        } else if (strcmp(argv[i], "--work") == 0 && i + 1 < argc) {
            work_arg = argv[++i];
        } else if (strcmp(argv[i], "--deb-game") == 0 && i + 1 < argc) {
            deb_arg = argv[++i];
        } else if (strcmp(argv[i], "--setup-installer") == 0 && i + 1 < argc) {
            setup_arg = argv[++i];
        } else {
            return usage();
        }
    }
    if (!work_arg || (!deb_arg && !setup_arg))
        return usage();

    if (!mkdir_p(work_arg)) {
        (void)fprintf(stderr, "x11_dialog_check: cannot create %s\n", work_arg);
        return 1;
    }
    static char work_dir[PATH_MAX], deb_game[PATH_MAX], setup_installer[PATH_MAX];
    if (!resolve(work_arg, work_dir) || (deb_arg && !resolve(deb_arg, deb_game)) ||
        (setup_arg && !resolve(setup_arg, setup_installer)))
        return 1;

    if (atexit(stop_xvfb) != 0 || !load_xlib())
        return 1;

    char display_str[64] = "";
    const int xvfb_rc = start_xvfb(work_dir, display_str, sizeof display_str);
    if (xvfb_rc == 77) {
        if (require_xvfb) {
            (void)fprintf(stderr, "x11_dialog_check: Xvfb is required but not found in PATH\n");
            return 1;
        }
        (void)puts("x11_dialog_check: Xvfb not found, skipping live X11 dialog check");
        return 77;
    }
    if (xvfb_rc != 0)
        return 1;

    Display *dpy = X.XOpenDisplay(display_str);
    if (!dpy) {
        (void)fprintf(stderr, "x11_dialog_check: cannot connect to Xvfb display %s\n", display_str);
        return 1;
    }
    (void)X.XSetErrorHandler(ignore_x_error);
    const Session x = {.dpy = dpy,
                       .root = DefaultRootWindow(dpy),
                       .wm_protocols = X.XInternAtom(dpy, "WM_PROTOCOLS", False),
                       .wm_delete = X.XInternAtom(dpy, "WM_DELETE_WINDOW", False),
                       .display = display_str};
    (void)X.XSelectInput(dpy, x.root, SubstructureNotifyMask);
    (void)X.XSync(dpy, False);

    char uninstall_flag[] = "--uninstall";
    int failures = 0;

    if (deb_arg) {
        char dir[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "deb-crash") ||
            !run_crash_case(&x, "deb-crash-dialog", dir, deb_game))
            failures++;

        char target_dir[PATH_CAP], ver_path[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "deb-uninstall") ||
            !join_path(target_dir, sizeof target_dir, dir, "user-install") ||
            !join_path(ver_path, sizeof ver_path, target_dir, "version.txt") ||
            !mkdir_p(target_dir) || !write_text_file(ver_path, "0.0.0-dev\n")) {
            failures++;
        } else {
            char dir_flag[] = "--install-dir";
            char *uargv[] = {deb_game, uninstall_flag, dir_flag, target_dir, NULL};
            const DialogCase c = {.name = "deb-uninstall-dialog",
                                  .dir = dir,
                                  .argv = uargv,
                                  .title = "Uninstall MonkeyWars"};
            if (!run_x11_dialog_case(&x, &c))
                failures++;
        }

        if (!join_path(dir, sizeof dir, work_dir, "deb-uninstall-refuse") ||
            !run_system_uninstall_refusal(dir, deb_game))
            failures++;
    }

    if (setup_arg) {
        char dir[PATH_CAP];
        if (!join_path(dir, sizeof dir, work_dir, "setup-wizard")) {
            failures++;
        } else {
            char *sargv[] = {setup_installer, NULL};
            const DialogCase c = {.name = "setup-wizard-dialog",
                                  .dir = dir,
                                  .argv = sargv,
                                  .title = "MonkeyWars Setup"};
            if (!run_x11_dialog_case(&x, &c))
                failures++;
        }

        /* Stage a clean setup install directly from the .run payload with zero lib/ folder. */
        char install_dir[PATH_CAP], game_out[PATH_CAP], cfg_out[PATH_CAP],
            ver_out[PATH_CAP];
        if (!join_path(install_dir, sizeof install_dir, work_dir, "setup-install") ||
            !join_path(game_out, sizeof game_out, install_dir, "monkeywars") ||
            !join_path(cfg_out, sizeof cfg_out, install_dir, "default.cfg") ||
            !join_path(ver_out, sizeof ver_out, install_dir, "version.txt") ||
            !mkdir_p(install_dir) ||
            !extract_elf_blob(setup_installer, "rage_setup_game", "rage_setup_game_end", game_out,
                              true) ||
            !extract_elf_blob(setup_installer, "rage_setup_defaults", "rage_setup_defaults_end",
                              cfg_out, false) ||
            !write_text_file(ver_out, "0.0.0-dev\n")) {
            failures++;
        } else {
            if (!join_path(dir, sizeof dir, work_dir, "setup-crash") ||
                !run_crash_case(&x, "setup-crash-dialog", dir, game_out))
                failures++;

            if (!join_path(dir, sizeof dir, work_dir, "setup-uninstall")) {
                failures++;
            } else {
                char *uargv[] = {game_out, uninstall_flag, NULL};
                const DialogCase c = {.name = "setup-uninstall-dialog",
                                      .dir = dir,
                                      .argv = uargv,
                                      .title = "Uninstall MonkeyWars"};
                if (!run_x11_dialog_case(&x, &c))
                    failures++;
            }
        }
    }

    (void)X.XCloseDisplay(dpy);
    stop_xvfb();
    if (failures == 0) {
        (void)puts("x11_dialog_check: ok");
        return 0;
    }
    (void)fprintf(stderr, "x11_dialog_check: %d failures\n", failures);
    return 1;
}
