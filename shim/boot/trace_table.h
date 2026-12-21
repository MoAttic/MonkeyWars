// SPDX-License-Identifier: GPL-3.0-or-later
// The active trace retains the adapter choices of the effective link manifest.
// A game alias is counted as an original hit unless its target has a native body.
#include <fcntl.h>
#include <sys/stat.h>
typedef struct {
    unsigned address;
    const char *names[4];
    size_t count;
} TraceRow;
static bool identifier(const char *name) {
    if (!isalpha((unsigned char)*name) && *name != '_')
        return false;
    for (name++; *name; name++)
        if (!isalnum((unsigned char)*name) && *name != '_')
            return false;
    return true;
}
static void add_name(TraceRow *r, const char *name) {
    if (!identifier(name))
        fail("invalid trace name", name);
    for (size_t i = 0; i < r->count; i++)
        if (!strcmp(r->names[i], name))
            return;
    if (r->count == 4)
        fail("too many trace names", name);
    r->names[r->count++] = name;
}
static size_t read_trace(char *text, TraceRow **rows) {
    size_t n = 0;
    char *lines;
    if (!strtok_r(text, "\n", &lines))
        fail("missing header", "trace");
    for (char *line; (line = strtok_r(NULL, "\n", &lines));) {
        line[strcspn(line, "\r")] = 0;
        if (!line[strspn(line, " \t")])
            continue;
        char *fields, *end;
        char *key = strtok_r(line, "\t", &fields);
        if (!key || strtoul(key, &end, 10) != n + 1 || *end)
            fail("invalid trace order", line);
        char *location = strtok_r(NULL, "\t", &fields);
        if (!location)
            fail("missing trace address", line);
        unsigned long addr = strtoul(location, &end, 16);
        if (*end || addr > 0xffffffffUL)
            fail("invalid trace address", location);
        TraceRow row = {.address = addr};
        for (char *token; (token = strtok_r(NULL, "\t", &fields));)
            add_name(&row, token);
        if (!row.count)
            fail("empty trace row", line);
        if (n % 128 == 0) {
            *rows = realloc(*rows, (n + 128) * sizeof(TraceRow));
            if (!*rows)
                fail("allocation failed", "trace");
        }
        (*rows)[n++] = row;
    }
    if (!n)
        fail("empty trace", "trace");
    return n;
}
static void trace_pins(char *text, TraceRow *rows, size_t count, Com_Json *functions) {
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
        char *name = line + strspn(line, " \t"), *end = name;
        while (isalnum((unsigned char)*end) || *end == '_')
            end++;
        char *eq = end + strspn(end, " \t");
        if (end == name || *eq != '=')
            continue;
        char *start = eq + 1 + strspn(eq + 1, " \t"), *after;
        if (strncmp(start, "0x", 2))
            continue;
        unsigned long addr = strtoul(start, &after, 16);
        if (after[strspn(after, " \t")] != ';')
            continue;
        *end = 0;
        if (strstr(after, "type:func") && identifier(name))
            set(functions, name, Com_JsonBool(true));
        for (size_t i = 0; i < count; i++)
            if (rows[i].address == addr)
                add_name(rows + i, name);
    }
}
static Com_Json *native_functions(Policy *p, char **files) {
    Com_Json *names = Com_JsonObject();
    for (; *files; files++) {
        char *text = read_text(*files, false);
        strip_comments(text);
        for (int i = 0; i < 2; i++) {
            char *cursor = text;
            regmatch_t m[3];
            while (!regexec(i ? &p->assembly : &p->body, cursor, 3, m, 0)) {
                regmatch_t name = m[i ? 1 : 2];
                char saved = cursor[name.rm_eo];
                cursor[name.rm_eo] = 0;
                set(names, cursor + name.rm_so, Com_JsonBool(true));
                cursor[name.rm_eo] = saved;
                cursor += m[0].rm_eo;
            }
        }
        free(text);
    }
    return names;
}
static void bind_trace(Com_Json *native, Com_Json *bound, const char *name,
                       const char *target) {
    if (!identifier(name) || !identifier(target))
        fail("invalid trace binding", name);
    Com_Json *group = Com_JsonSection(native, target);
    set(group, name, Com_JsonBool(true));
    set(group, target, Com_JsonBool(true));
    set(bound, name, Com_JsonBool(true));
    set(bound, target, Com_JsonBool(true));
}
static int trace_table(char **args) {
    TraceRow *rows = NULL;
    size_t count = read_trace(read_text(args[0], false), &rows);
    Com_Json *project = document(args[1]), *bindings = Com_JsonMember(project, "bindings");
    const char *version = str(Com_JsonMember(project, "version"));
    Policy policy = {0};
    function_patterns(&policy);
    Com_Json *natives = native_functions(&policy, args + 4), *functions = Com_JsonObject();
    if (mkdir(args[3], 0777) && errno != EEXIST)
        fail("cannot create", args[3]);
    int output = open(args[3], O_RDONLY | O_DIRECTORY);
    if (output < 0 || chdir(args[2]))
        fail("cannot open trace directories", args[2]);
    char *path = malloc(strlen(version) + sizeof("versions//symbol_addrs.txt"));
    if (!path)
        fail("allocation failed", "pins");
    sprintf(path, "versions/%s/symbol_addrs.txt", version);
    trace_pins(read_text(path, false), rows, count, functions);
    Com_Json *native = Com_JsonObject(), *bound = Com_JsonObject();
    for (size_t i = 0; i < Com_JsonSize(bindings); i++) {
        const char *symbol = Com_JsonKeyAt(bindings, i, NULL),
                   *target = str(Com_JsonAt(bindings, i));
        if (Com_JsonContains(natives, target))
            bind_trace(native, bound, symbol, target);
    }
    for (size_t i = 0; i < count; i++)
        for (size_t j = 0; j < rows[i].count; j++) {
            const char *name = rows[i].names[j];
            Com_JsonErase(functions, name);
            if (Com_JsonContains(natives, name) && !Com_JsonContains(bound, name))
                bind_trace(native, bound, name, name);
        }
    if (fchdir(output))
        fail("cannot enter", args[3]);
    close(output);
    FILE *f = fopen("trace_table.c.tmp", "w");
    if (!f)
        fail("cannot write", "trace_table.c.tmp");
    fprintf(f, "/* Generated boot trace table; addresses and names only. */\n#include "
               "\"trace.h\"\nconst NativeTraceEntry Dbg_TraceEntries[] = {\n");
    for (size_t i = 0; i < count; i++) {
        TraceRow *r = rows + i;
        bool shim = false;
        for (size_t j = 0; j < r->count; j++)
            shim |= Com_JsonContains(bound, r->names[j]);
        fprintf(f, "    {%zu, 0x%08xu, %d, {", i + 1, r->address, shim);
        for (size_t j = 0; j < r->count; j++)
            fprintf(f, "%s\"%s\"", j ? ", " : "", r->names[j]);
        fprintf(f, "}},\n");
    }
    fprintf(f,
            "};\nconst unsigned Dbg_TraceCount = %zu;\n\nconst NativeShimEntry native_shim_entries[] "
            "= {\n",
            count);
    for (size_t i = 0; i < Com_JsonSize(native); i++) {
        Com_Json *group = Com_JsonAt(native, i);
        fprintf(f, "    {\"%s\", \"", Com_JsonKeyAt(native, i, NULL));
        for (size_t j = 0; j < Com_JsonSize(group); j++)
            fprintf(f, "%s%s", j ? " " : "", Com_JsonKeyAt(group, j, NULL));
        fprintf(f, "\"},\n");
    }
    if (!Com_JsonSize(native))
        fprintf(f, "    {0, 0},\n");
    fprintf(f,
            "};\nconst unsigned native_shim_count = %zu;\n\nconst char *const Dbg_TraceFunctions[]"
            "= {\n",
            Com_JsonSize(native));
    size_t untraced = 0;
    for (size_t i = 0; i < Com_JsonSize(functions); i++) {
        const char *name = Com_JsonKeyAt(functions, i, NULL);
        if (Com_JsonContains(natives, name) || Com_JsonContains(bound, name))
            continue;
        fprintf(f, "    \"%s\",\n", name);
        untraced++;
    }
    if (!untraced)
        fprintf(f, "    0,\n");
    fprintf(f, "};\nconst unsigned Dbg_TraceFunctionCount = %zu;\n", untraced);
    if (ferror(f) || fclose(f) || rename("trace_table.c.tmp", "trace_table.c"))
        fail("cannot write", "trace_table.c");
    return 0;
}
