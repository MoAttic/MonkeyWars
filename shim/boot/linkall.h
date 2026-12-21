// SPDX-License-Identifier: GPL-3.0-or-later
// Simulate the archive linker over the target's nm records. Only names reached
// from the boot closure, image callbacks and native providers need routing.
#include <ftw.h>
#include <stdarg.h>
#include <sys/wait.h>
typedef NativeJson Json;
#define member NativeJson_Member
#define countof NativeJson_Size
#define at NativeJson_At
#define each(i, a) for (size_t i = 0; i < countof(a); i++)
static const char *keyof(Json *obj, size_t i) {
    return NativeJson_KeyAt(obj, i, NULL);
}
static Json *object(void) {
    Json *v = NativeJson_Object();
    if (!v)
        fail("cannot allocate", "object");
    return v;
}
static void mark(Json *setof, const char *name) {
    if (!member(setof, name))
        set(setof, name, NativeJson_Bool(true));
}
static void putstr(Json *obj, const char *name, const char *value) {
    set(obj, name, NativeJson_String(value));
}
static char *format_text(const char *fmt, ...) {
    va_list ap, copy;
    va_start(ap, fmt);
    va_copy(copy, ap);
    int len = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    char *s = len < 0 ? NULL : malloc((size_t)len + 1);
    if (!s)
        fail("cannot allocate", fmt);
    vsnprintf(s, (size_t)len + 1, fmt, ap);
    va_end(ap);
    return s;
}
static void write_doc(const char *path, Json *doc, int indent) {
    char *text = NativeJson_Dump(doc, indent, NULL);
    FILE *f = fopen(path, "w");
    if (!f || !text || fprintf(f, "%s\n", text) < 0 || fclose(f))
        fail("cannot write", path);
    free(text);
}
static Json *lines_of(const char *file) {
    Json *list = NativeJson_Array();
    char *text = read_text(file, false), *save;
    for (char *s = strtok_r(text, "\r\n", &save); s; s = strtok_r(NULL, "\r\n", &save))
        if (s[strspn(s, " \t")])
            append(list, NativeJson_String(s));
    free(text);
    return list;
}
static const char *prefix, *nm;
static const char *strip_prefix(const char *s) {
    return !strncmp(s, prefix, strlen(prefix)) ? s + strlen(prefix) : s;
}
typedef struct {
    Json *defs, *refs;
    bool pulled;
} Unit;
static Unit *units;
static Json *have, *defined, *seed, *unresolved, *archive, *visited;
static unsigned pulled;
enum Listing { OBJECTS, LIBRARY, PROVIDER, RUNTIME };
static void scan_symbols(char **args, enum Listing mode, Json *paths) {
    int fd[2];
    if (pipe(fd))
        fail("cannot create pipe", args[0]);
    pid_t child = fork();
    if (child < 0)
        fail("cannot fork", args[0]);
    if (!child) {
        close(fd[0]);
        if (dup2(fd[1], STDOUT_FILENO) < 0)
            _exit(126);
        close(fd[1]);
        execvp(args[0], args);
        perror(args[0]);
        _exit(127);
    }
    close(fd[1]);
    FILE *in = fdopen(fd[0], "r");
    if (!in)
        fail("cannot read", args[0]);
    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, in) >= 0) {
        line[strcspn(line, "\r\n")] = 0;
        if (mode == OBJECTS) {
            char *sep = strstr(line, ": ");
            if (!sep)
                continue;
            *sep = 0;
            Json *index = member(paths, line);
            if (!index)
                continue;
            Unit *u = units + NativeJson_GetInteger(index);
            char *sym = sep + 2, *type = strchr(sym, ' ');
            if (!type || !type[1])
                continue;
            *type++ = 0;
            if (*type == 'U')
                mark(u->refs, strip_prefix(sym));
            else if (!strchr("uN-?", *type))
                mark(u->defs, strip_prefix(sym));
        } else if (mode == PROVIDER) {
            const char *sym = strip_prefix(line);
            if (member(archive, sym))
                mark(seed, sym);
        } else {
            char *s = strtok(line, " \t");
            if (!s || !strtok(NULL, " \t"))
                continue;
            s = (char *)strip_prefix(s);
            if (mode == LIBRARY || !strncmp(s, "__", 2))
                mark(have, s);
        }
    }
    free(line);
    if (ferror(in) || fclose(in))
        fail("read failed", args[0]);
    int status;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status))
        fail("command failed", args[0]);
}
static void read_units(Json *boot, Json *members) {
    size_t n = countof(boot) + countof(members);
    units = calloc(n ? n : 1, sizeof(*units));
    if (!units)
        fail("cannot allocate", "archive");
    Json *paths = object();
    for (size_t i = 0; i < n; i++) {
        units[i] = (Unit){object(), object(), false};
        const char *path = str(i < countof(boot) ? at(boot, i) : at(members, i - countof(boot)));
        set(paths, path, NativeJson_Integer(i));
    }
    for (size_t i = 0; i < countof(paths);) {
        char *args[405] = {(char *)nm, "-g", "-A", "-P"};
        size_t k = 4;
        while (i < countof(paths) && k < 404)
            args[k++] = (char *)keyof(paths, i++);
        scan_symbols(args, OBJECTS, paths);
    }
    NativeJson_Free(paths);
    for (size_t i = 0; i < n; i++) {
        Unit *u = units + i;
        each(j, u->defs) {
            const char *s = keyof(u->defs, j);
            if (i < countof(boot)) {
                mark(have, s);
                mark(defined, s);
            } else if (!member(archive, s))
                set(archive, s, NativeJson_Integer(i));
        }
        if (i < countof(boot)) {
            each(j, u->refs) mark(seed, keyof(u->refs, j));
        }
    }
}
static void pull_symbol(const char *name) {
    if (member(have, name) || member(visited, name))
        return;
    mark(visited, name);
    Json *index = member(archive, name);
    if (!index) {
        mark(unresolved, name);
        return;
    }
    Unit *u = units + NativeJson_GetInteger(index);
    if (u->pulled)
        return;
    u->pulled = true;
    pulled++;
    each(i, u->defs) {
        mark(have, keyof(u->defs, i));
        mark(defined, keyof(u->defs, i));
    }
    each(i, u->refs) pull_symbol(keyof(u->refs, i));
}
static void image_symbols(const char *boot) {
    char *path = format_text("%s/image.ld", boot);
    Json *lines = lines_of(path);
    free(path);
    each(i, lines) {
        char *s = (char *)str(at(lines, i));
        s += strspn(s, " \t");
        char *e = s;
        while (*e == '_' || isalnum((unsigned char)*e))
            e++;
        if (e > s && e[strspn(e, " \t")] == '=') {
            char c = *e;
            *e = 0;
            mark(have, strip_prefix(s));
            *e = c;
        }
    }
    NativeJson_Free(lines);
    path = format_text("%s/image.json", boot);
    Json *image = document(path);
    free(path);
    Json *stops = member(image, "function_stops");
    each(i, stops) mark(have, NativeJson_IsObject(stops) ? keyof(stops, i) : str(at(stops, i)));
    NativeJson_Free(image);
    path = format_text("%s/image.c", boot);
    char *text = read_text(path, true);
    free(path);
    if (!text)
        return;
    for (int pass = 0; pass < 2; pass++) {
        const char *tag = pass ? "(N64cCallbackFn)" : ".long ";
        for (char *s = text; (s = strstr(s, tag));) {
            s += strlen(tag);
            char *e = s;
            while (*e == '_' || isalnum((unsigned char)*e))
                e++;
            if (e > s) {
                char c = *e;
                *e = 0;
                mark(seed, pass ? s : strip_prefix(s));
                *e = c;
                s = e;
            }
        }
    }
    free(text);
}

// A pin is positive evidence for a storage address. A function alias
// additionally requires an unambiguous body in the selected source tree.
typedef struct {
    char *path, *text;
    int sdk;
} SourceUnit;
static SourceUnit *files;
static size_t file_count;
static bool no_audio;
static Json *shim_calls, *shim_map, *evidence, *sources, *fresh, *project, *routed, *skipped,
    *needs, *targets;
static Policy policy;
static int collect_source(const char *path, const struct stat *st, int type) {
    (void)st;
    if (type != FTW_F || strstr(path, "/libgcc/") || (no_audio && legacy_audio(path)))
        return 0;
    const char *ext = strrchr(path, '.');
    if (!ext || (strcasecmp(ext, ".c") && strcasecmp(ext, ".cc") && strcasecmp(ext, ".cpp") &&
                 strcasecmp(ext, ".cxx")))
        return 0;
    if (file_count % 256 == 0) {
        files = realloc(files, (file_count + 256) * sizeof(*files));
        if (!files)
            fail("cannot allocate", path);
    }
    files[file_count++] = (SourceUnit){strdup(path), read_text(path, false), -1};
    return 0;
}
static int source_order(const void *a, const void *b) {
    return strcmp(((const SourceUnit *)a)->path, ((const SourceUnit *)b)->path);
}
static int collect_shim(const char *path, const struct stat *st, int type) {
    (void)st;
    const char *base = strrchr(path, '/'), *ext = strrchr(path, '.');
    if (type != FTW_F || !base ||
        (strncmp(base + 1, "n64c_", 5) && strncmp(base + 1, "boot_", 5) && strncmp(base + 1, "sys_", 4) &&
         strncmp(base + 1, "pack_", 5)) ||
        !ext || (strcmp(ext, ".c") && strcmp(ext, ".h")))
        return 0;
    char *text = read_text(path, false);
    for (char *p = text; *p;) {
        if (!isalnum((unsigned char)*p) && *p != '_') {
            p++;
            continue;
        }
        char *start = p;
        while (isalnum((unsigned char)*p) || *p == '_')
            p++;
        if (p[strspn(p, " \t\r\n")] == '(') {
            char c = *p;
            *p = 0;
            mark(shim_calls, start);
            *p = c;
        }
    }
    free(text);
    return 0;
}
static void read_shim(const char *root) {
    shim_calls = object();
    shim_map = object();
    evidence = object();
    const char *port = getenv("N64C_PORT_DIR");
    if (!port)
        fail("missing", "N64C_PORT_DIR");
    char *path = format_text("%s/shim-bindings.txt", port);
    char *text = read_text(path, false), *save;
    for (char *s = strtok_r(text, "\r\n", &save); s; s = strtok_r(NULL, "\r\n", &save)) {
        if (*s == '#')
            continue;
        char *sym = strtok(s, " \t"), *target = strtok(NULL, " \t");
        if (!sym || !target)
            continue;
        putstr(shim_map, sym, target);
        char *note = strtok(NULL, "\n");
        putstr(evidence, sym, note ? note + strspn(note, " \t") : "");
    }
    free(text);
    free(path);
    if (ftw(root, collect_shim, 12))
        fail("cannot read shim", root);
}
static Pin *lookup(const char *s) {
    Pin key = {.name = (char *)s};
    Pin *pin = bsearch(&key, policy.pins, policy.count, sizeof(key), by_name);
    if (!pin && !strncmp(s, "fz_D_", 5))
        return lookup(s + 3);
    return pin;
}
static void compile_re(regex_t *re, const char *fmt, const char *name) {
    char *expr = format_text(fmt, name);
    if (regcomp(re, expr, REG_EXTENDED | REG_NOSUB))
        fail("invalid declaration regex", expr);
    free(expr);
}
typedef struct {
    const char *first;
    bool sdk, already, selected, outside, data;
} Definers;
static Definers definers(const char *name, bool functions_only) {
    regex_t fn, assembly, body, decl;
    compile_re(&fn, "(^|\n)[A-Za-z_][^;\n=]*\\<%s[[:space:]]*\\([^;{]*(\\)[[:space:]]*\\{|\n|$)",
               name);
    compile_re(&assembly, "INCLUDE_ASM\\([^)]*\\<%s[[:space:]]*\\)", name);
    compile_re(&body, "^[A-Za-z_][^(\n]*\\<%s\\>[[:space:]]*(\\[[^]]*\\])*[[:space:]]*(=|;)", name);
    compile_re(&decl,
               "(^|\n)[ \t]*[A-Za-z_][^(\n;]*\\<%s\\>[[:space:]]*(\\[[^]]*\\][[:space:]]*)*(=|;)",
               name);
    Definers d = {0};
    for (size_t i = 0; i < file_count; i++) {
        SourceUnit *f = files + i;
        char *hit = strstr(f->text, name);
        if (!hit)
            continue;
        bool found = !regexec(&fn, f->text, 0, NULL, 0) || !regexec(&assembly, f->text, 0, NULL, 0);
        if (functions_only) {
            if (found) {
                d.first = f->path;
                break;
            }
            continue;
        }
        if (!d.data && !regexec(&decl, f->text, 0, NULL, 0))
            d.data = true;
        while (!found && hit) {
            char *start = hit;
            while (start != f->text && start[-1] != '\n')
                start--;
            if (strncmp(start, "extern", 6) && !regexec(&body, start, 0, NULL, 0))
                found = true;
            hit = strstr(hit + strlen(name), name);
        }
        if (!found)
            continue;
        if (!d.first)
            d.first = f->path;
        if (f->sdk < 0)
            f->sdk = sdk_unit(&policy, f->path);
        d.sdk |= f->sdk;
        d.already |= member(fresh, f->path) != NULL;
        if (member(sources, f->path))
            d.selected = true;
        else
            d.outside = true;
    }
    regfree(&fn);
    regfree(&assembly);
    regfree(&body);
    regfree(&decl);
    return d;
}
static const char *function_at(unsigned long address) {
    const char *one = NULL;
    for (size_t i = 0; i < policy.count; i++) {
        Pin p = policy.pins[i];
        if (p.value != address || !definers(p.name, true).first)
            continue;
        if (one && strcmp(one, p.name))
            return NULL;
        one = p.name;
    }
    return one;
}
static void bind_name(const char *sym, const char *target) {
    putstr(member(project, "bindings"), sym, target);
    mark(targets, target);
}
static char *stop_name(const char *sym, char *reason) {
    putstr(member(project, "stops"), sym, reason);
    char *report = format_text("stop %s", reason);
    free(reason);
    return report;
}
static char *route_name(const char *sym, const char **added) {
    if (member(member(project, "bindings"), sym) || member(member(project, "stops"), sym) ||
        member(member(project, "rom_offsets"), sym) || member(member(project, "data"), sym))
        return NULL;
    const char *pin = str(member(project, "source_pin"));
    Pin *fact = lookup(sym);
    unsigned long value = fact ? fact->value : 0;
    const char *target = NativeJson_GetString(member(shim_map, sym), NULL);
    if (target && member(shim_calls, target)) {
        bind_name(sym, target);
        return format_text("binding %s (declared shim row)", target);
    }
    if (!member(policy.game, sym) && !linked(policy.library, sym) && in_sdk(&policy, (char *)sym)) {
        if (!fact)
            sscanf(strstr(sym, "func_8") + 5, "%8lx", &value);
        char *why = target ? format_text(" = %s (%s); shim lacks %s", target,
                                         NativeJson_GetString(member(evidence, sym), NULL), target)
                           : strdup("; not identified for the shim");
        char *reason =
            format_text("libultra 0x%08lX%s at %.7s (SDK: shim binding decision)", value, why, pin);
        free(why);
        return stop_name(sym, reason);
    }
    Definers d = definers(sym, false);
    bool data = d.data || (fact && strstr(fact->comment, "type:data"));
    if (!strncmp(sym, "fz_D_", 5) && !d.first && fact && value >= 0x80000000) {
        putstr(member(project, "data"), sym, fact->address);
        return format_text("data (fz_ view of %s) %s", sym + 3, fact->address);
    }
    if (d.sdk) {
        if (!data)
            return stop_name(
                sym, strdup("original SDK unit; clean shim required (SDK: shim binding decision)"));
        char *note = format_text(
            "%s | original SDK data needs a clean provider; refusing its code unit", sym);
        append(needs, NativeJson_String(note));
        free(note);
        return NULL;
    }
    if (d.already)
        return NULL;
    if (d.outside && !d.selected) {
        mark(fresh, d.first);
        *added = d.first;
        return NULL;
    }
    if (value >= 0x10000 && value < 0x08000000) {
        const char *alias = function_at(value | 0x80000000);
        if (alias) {
            bind_name(sym, alias);
            free(route_name(alias, added));
            return *added ? NULL : format_text("binding %s", alias);
        }
    }
    if (fact && !d.first && value < 0x4000000 && !strncmp(sym, "D_", 2) && strlen(sym) >= 5 &&
        strlen(sym) <= 8 && strspn(sym + 2, "0123456789ABCDEF") == strlen(sym + 2)) {
        putstr(NativeJson_Section(project, "rom_offsets"), sym, fact->address);
        return format_text("rom %s", fact->address);
    }
    if (!d.outside && !fact && !strncmp(sym, "D_auto_8", 8) && strlen(sym) == 15 &&
        strspn(sym + 7, "0123456789ABCDEF") == 8) {
        const char *fn = function_at(strtoul(sym + 7, NULL, 16));
        if (fn) {
            bind_name(sym, fn);
            return format_text("binding %s", fn);
        }
        char *addr = format_text("0x%s", sym + 7);
        putstr(member(project, "data"), sym, addr);
        free(addr);
        return format_text("data (named) 0x%s", sym + 7);
    }
    if (fact && !d.outside &&
        ((value >= 0x10000 && value < 0x08000000) ||
         (value >= 0x80000000 &&
          (!strncmp(sym, "D_", 2) || !strstr(fact->comment, "type:func"))))) {
        putstr(member(project, "data"), sym, fact->address);
        return format_text("data %s%s", value < 0x08000000 ? "(TLB-mapped) " : "", fact->address);
    }
    if (data) {
        char *note =
            format_text("%s | data with no pinned address at %.7s; %s%s", sym, pin,
                        d.first ? "defined in " : "no C definition", d.first ? d.first : "");
        append(needs, NativeJson_String(note));
        free(note);
        return NULL;
    }
    return stop_name(sym, fact
                              ? format_text("no C definition at %.7s (pinned %s%s%s)", pin,
                                            fact->address, *fact->comment ? " " : "", fact->comment)
                              : format_text("no C definition at %.7s", pin));
}

static const char *option(char **args, const char *flag, bool required) {
    for (size_t i = 0; args[i]; i++)
        if (!strcmp(args[i], flag) && args[i + 1])
            return args[i + 1];
    if (required)
        fail("missing option", flag);
    return NULL;
}
static char *sibling(const char *path, const char *name) {
    const char *slash = strrchr(path, '/');
    return format_text("%.*s%s", slash ? (int)(slash + 1 - path) : 0, path, name);
}
static void route_unresolved(void) {
    Json *done = object(), *retired = member(project, "audio_release_excluded");
    while (countof(done) < countof(unresolved)) {
        each(i, unresolved) {
            const char *s = keyof(unresolved, i);
            if (member(done, s))
                continue;
            mark(done, s);
            if (linked(retired, s))
                fail("SDK-free link needs native audio bindings", s);
            if (!lookup(s) && (!identifier(s) || (strncmp(s, "func_", 5) && strncmp(s, "D_", 2))))
                continue;
            const char *added = NULL;
            char *detail = route_name(s, &added);
            if (added)
                putstr(skipped, s, added);
            if (detail) {
                putstr(routed, s, detail);
                free(detail);
            }
        }
        each(i, targets) pull_symbol(keyof(targets, i));
    }
    NativeJson_Free(done);
    Json *stops = member(project, "stops");
    for (size_t i = countof(stops); i; i--) {
        const char *s = keyof(stops, i - 1);
        if (member(defined, s)) {
            NativeJson_Erase(routed, s);
            NativeJson_EraseAt(stops, i - 1);
        }
    }
}
static void emit_manifest(const char *output, size_t n) {
    char *file = sibling(output, "autodata.c");
    FILE *out = fopen(file, "w");
    if (!out)
        fail("cannot create", file);
    fputs("/* Generated: weak zeroed storage for data no unit defines and the pin does not "
          "address. */\n",
          out);
    const char *coff = getenv("N64C_COFF");
    Json *names = object();
    each(i, needs) {
        const char *n = str(at(needs, i));
        char *sym = strndup(n, strcspn(n, " "));
        if (!identifier(sym))
            fail("invalid data name", sym);
        mark(names, sym);
        free(sym);
    }
    each(i, names)
        fprintf(out, "__attribute__((%saligned(16))) char %s[4096];\n",
                *prefix || (coff && *coff && strcmp(coff, "0")) ? "" : "weak, ", keyof(names, i));
    if (!countof(names))
        fputs("typedef void native_autodata_translation_unit;\n", out);
    if (ferror(out) || fclose(out))
        fail("cannot write", file);
    free(file);
    NativeJson_Free(names);
    Json *report = object();
    set(report, "routed", routed);
    set(report, "skipped", skipped);
    set(report, "needs", needs);
    set(report, "refused", object());
    set(report, "members", NativeJson_Integer(n));
    set(report, "pulled", NativeJson_Integer(pulled));
    char *path = format_text("%s.report.json", output);
    const char *dot = strrchr(output, '.');
    if (dot && !strchr(dot, '/'))
        strcpy(path + (dot - output), ".report.json");
    write_doc(output, project, 2);
    write_doc(path, report, 1);
    printf(
        "link-all: %u/%zu archive units pulled, %zu names routed, %zu data needs, %zu unrouted\n",
        pulled, n, countof(routed), countof(needs), countof(skipped));
    free(path);
    NativeJson_Free(report);
}
static int autogen(char **args) {
    const char *boot = option(args, "--boot", true), *source = option(args, "--source", true),
               *output = option(args, "--output", true),
               *provider = option(args, "--provider", false);
    prefix = getenv("N64C_SYMBOL_PREFIX");
    if (!prefix)
        prefix = "";
    nm = getenv("N64C_NM");
    if (!nm || !*nm)
        nm = "nm";
    project = document(option(args, "--manifest", true));
    have = object();
    defined = object();
    archive = object();
    seed = object();
    visited = object();
    unresolved = object();
    sources = object();
    fresh = object();
    routed = object();
    skipped = object();
    needs = NativeJson_Array();
    targets = object();
    no_audio = countof(member(project, "audio_release_excluded")) > 0;
    char *path = format_text("%s/linked-objects.txt", boot);
    Json *roots = lines_of(path), *members = lines_of(option(args, "--members", true));
    free(path);
    read_units(roots, members);
    image_symbols(boot);
    // missing.c supplies these four compiler helpers on 64-bit targets.
    mark(have, "__divdi3");
    mark(have, "__moddi3");
    mark(have, "__udivdi3");
    mark(have, "__umoddi3");
    const char *runtime = option(args, "--runtime", false);
    if (runtime) {
        char *cmd[] = {(char *)nm, "-g", "--defined-only", "-P", (char *)runtime, NULL};
        scan_symbols(cmd, RUNTIME, NULL);
    }
    for (char **a = args; *a; a++)
        if (!strcmp(*a, "--libs")) {
            while (*++a && strncmp(*a, "--", 2)) {
                char *cmd[] = {(char *)nm, "-g", "--defined-only", "-P", *a, NULL};
                scan_symbols(cmd, LIBRARY, NULL);
            }
            break;
        }
    if (provider) {
        char *cmd[] = {(char *)nm, "-u", "-j", (char *)provider, NULL};
        scan_symbols(cmd, PROVIDER, NULL);
    }
    mark(seed, str(member(project, "entry")));
    const char *parts[] = {"bindings", "stops", "data", "rom_offsets"};
    for (int j = 0; j < 4; j++) {
        Json *part = member(project, parts[j]);
        each(i, part) {
            const char *name = keyof(part, i);
            if (j == 1 && member(archive, name))
                NativeJson_Erase(have, name);
            else
                mark(have, name);
            if (!j)
                mark(seed, str(at(part, i)));
        }
    }
    for (size_t i = countof(seed); i; i--)
        pull_symbol(keyof(seed, i - 1));
    Json *list = array(project, "sources");
    each(i, list) mark(sources, str(at(list, i)));
    path = sibling(option(args, "--plan", true), "image-units.txt");
    if (!access(path, F_OK)) {
        list = lines_of(path);
        each(i, list) mark(sources, str(at(list, i)));
        NativeJson_Free(list);
    }
    free(path);
    read_shim(option(args, "--shim", true));
    int cwd = open(".", O_RDONLY);
    if (cwd < 0 || chdir(source))
        fail("cannot enter", source);
    load_policy(&policy, project, "us-rev1");
    if (ftw("src", collect_source, 12))
        fail("cannot read sources", source);
    if (file_count)
        qsort(files, file_count, sizeof(*files), source_order);
    route_unresolved();
    if (fchdir(cwd) || close(cwd))
        fail("cannot restore directory", source);
    emit_manifest(output, countof(members));
    for (size_t i = 0; i < file_count; i++) {
        free(files[i].text);
        free(files[i].path);
    }
    free(files);
    free_policy(&policy);
    for (size_t i = 0; i < countof(members) + countof(roots); i++) {
        NativeJson_Free(units[i].defs);
        NativeJson_Free(units[i].refs);
    }
    free(units);
    Json *cleanup[] = {roots,      members,  project,    have,    defined, archive,
                       seed,       visited,  unresolved, sources, fresh,   targets,
                       shim_calls, shim_map, evidence,   NULL};
    for (int i = 0; cleanup[i]; i++)
        NativeJson_Free(cleanup[i]);
    return 0;
}
