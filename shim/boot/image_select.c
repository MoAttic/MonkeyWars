// SPDX-License-Identifier: GPL-3.0-or-later
// Classify each unit once for both the image and the linker's data-only exclusion list.
#define _POSIX_C_SOURCE 200809L
#include "image_layout.h"
static bool function_free(const char *path) {
    char *text = read_text(path, true);
    if (!text)
        return false;
    bool code = strstr(text, "INCLUDE_ASM") || *text == '{' || strstr(text, "\n{");
    for (char *p = text; !code && (p = strchr(p, ')'));) {
        p++;
        while (isspace((unsigned char)*p))
            p++;
        code = *p == '{';
    }
    free(text);
    return !code;
}
static bool linked(NativeJson *sources, const char *name) {
    for (size_t i = 0; i < NativeJson_Size(sources); i++)
        if (!strcmp(str(NativeJson_At(sources, i)), name))
            return true;
    return false;
}
static bool legacy_audio(const char *name) {
    return !strncasecmp(name, "src/libaudio/", 13) ||
           !strcasecmp(name, "src/data/audio/audio/alsavepull.c") ||
           !strcasecmp(name, "src/engine/audio/audiomgr/audiomgr.c") ||
           !strcasecmp(name, "src/engine/audio/audiomgr/audiomgr_worker_dma_and_frame.c");
}

// Pin lookups distinguish game code in the SDK address range from library implementations.
typedef struct {
    char *name;
    unsigned long value;
    char *address, *comment;
} Pin;
typedef struct {
    Pin *pins;
    size_t count;
    NativeJson *game, *library;
    regex_t body, assembly;
} Policy;
static int by_name(const void *a, const void *b) {
    return strcmp(((const Pin *)a)->name, ((const Pin *)b)->name);
}
static void function_patterns(Policy *p);
static void load_policy(Policy *p, NativeJson *project, const char *version) {
    p->game = NativeJson_Member(project, "game_in_sdk_range");
    NativeJson *library = NativeJson_Member(project, "sdk_library");
    if (NativeJson_Size(library)) {
        const char *evidence = str(NativeJson_Member(library, "evidence"));
        if (!evidence[strspn(evidence, " \n\t\r")])
            fail("missing evidence", "sdk_library");
        p->library = array(library, "functions");
    }
    char *path = malloc(strlen(version) + sizeof("versions//symbol_addrs.txt"));
    if (!path)
        fail("allocation failed", "pins");
    NativeJson *functions = NativeJson_Object();
    for (int alias = 0; alias <= 1; alias++) {
        sprintf(path, "versions/%s/%s", version, alias ? "aliases.txt" : "symbol_addrs.txt");
        FILE *file = fopen(path, "r");
        if (!file && alias && errno == ENOENT)
            break;
        if (!file)
            fail("cannot open", path);
        char *line = NULL;
        size_t cap = 0;
        while (getline(&line, &cap, file) >= 0) {
            char *name = line + strspn(line, " \t");
            char *end = name;
            while (isalnum((unsigned char)*end) || *end == '_')
                end++;
            char *eq = end + strspn(end, " \t");
            if (end == name || *eq != '=')
                continue;
            char *start = eq + 1 + strspn(eq + 1, " \t");
            if (strncmp(start, "0x", 2))
                continue;
            char *after;
            unsigned long value = strtoul(start, &after, 16);
            if (after[strspn(after, " \t")] != ';')
                continue;
            *end = 0;
            char key[32];
            snprintf(key, sizeof(key), "%lx", value);
            if (!alias && strstr(after, "type:func") &&
                !NativeJson_Set(functions, key, NativeJson_Bool(true)))
                fail("cannot record function", name);
            if (alias && strncmp(name, "D_", 2) &&
                ((value >= 0x802ae000UL && value < 0x802c8000UL) ||
                 NativeJson_Contains(functions, key)))
                continue;
            if (p->count % 256 == 0) {
                p->pins = realloc(p->pins, (p->count + 256) * sizeof(*p->pins));
                if (!p->pins)
                    fail("allocation failed", path);
            }
            char *comment = strchr(after, ';') + 1;
            comment += strspn(comment, " \t");
            comment[strcspn(comment, "\r\n")] = 0;
            p->pins[p->count++] =
                (Pin){strdup(name), value, strndup(start, after - start), strdup(comment)};
        }
        if (ferror(file) || fclose(file))
            fail("cannot read", path);
        free(line);
    }
    NativeJson_Free(functions);
    free(path);
    if (p->count)
        qsort(p->pins, p->count, sizeof(*p->pins), by_name);
    for (size_t i = 1; i < p->count; i++)
        if (!strcmp(p->pins[i - 1].name, p->pins[i].name) &&
            p->pins[i - 1].value != p->pins[i].value)
            fail("conflicting pinned address", p->pins[i].name);
    function_patterns(p);
}
static void function_patterns(Policy *p) {
    if (regcomp(
            &p->body,
            "(^|\n)[a-zA-Z_][^;{}=(\n]*[^a-zA-Z0-9_]([a-zA-Z_][a-zA-Z0-9_]*)[[:space:]]*\\([^;{}"
            "]*\\)[[:space:]]*\\{",
            REG_EXTENDED) ||
        regcomp(&p->assembly,
                "INCLUDE_ASM\\([^)]*,[[:space:]]*([a-zA-Z_][a-zA-Z0-9_]*)[[:space:]]*\\)",
                REG_EXTENDED))
        fail("invalid expression", "function declarations");
}
static bool in_sdk(Policy *p, char *name) {
    if (!strncmp(name, "D_", 2))
        return false;
    Pin key = {.name = name};
    Pin *found = p->count ? bsearch(&key, p->pins, p->count, sizeof(key), by_name) : NULL;
    unsigned long address = 0;
    if (found)
        address = found->value;
    else {
        char *token = strstr(name, "func_8");
        if (token && strspn(token + 5, "0123456789ABCDEF") >= 8)
            sscanf(token + 5, "%8lx", &address);
    }
    return address >= 0x802ae000UL && address < 0x802c8000UL;
}
static void strip_comments(char *text) {
    char *out = text;
    while (*text) {
        if (!strncmp(text, "//", 2))
            text += strcspn(text, "\n");
        else if (!strncmp(text, "/*", 2)) {
            char *end = strstr(text + 2, "*/");
            if (!end)
                break;
            text = end + 2;
        } else
            *out++ = *text++;
    }
    *out = 0;
}
static bool sdk_unit(Policy *p, const char *path) {
    char *text = read_text(path, false);
    strip_comments(text);
    bool sdk = false, game = false, other = false;
    for (int pass = 0; pass < 2 && !sdk; pass++) {
        regex_t *pattern = pass ? &p->assembly : &p->body;
        regmatch_t m[3];
        char *cursor = text;
        while (!regexec(pattern, cursor, 3, m, 0)) {
            regmatch_t name = m[pass ? 1 : 2];
            char *symbol = cursor + name.rm_so;
            cursor[name.rm_eo] = 0;
            if (NativeJson_Member(p->game, symbol) || linked(p->library, symbol))
                game = true;
            else {
                other = true;
                if (in_sdk(p, symbol)) {
                    sdk = true;
                    break;
                }
            }
            cursor += m[0].rm_eo;
        }
    }
    free(text);
    if (game && !other)
        return false;
    for (const char *s = path; (s = strchr(s, '/')); s++)
        if (!strncasecmp(s, "/sdk/", 5))
            return true;
    return sdk;
}
static void free_policy(Policy *policy) {
    for (size_t i = 0; i < policy->count; i++) {
        free(policy->pins[i].name);
        free(policy->pins[i].address);
        free(policy->pins[i].comment);
    }
    free(policy->pins);
    regfree(&policy->body);
    regfree(&policy->assembly);
}
static int compare(const void *a, const void *b) {
    return strcmp(((const Placement *)a)->name, ((const Placement *)b)->name);
}
static void archive_plan(Policy *policy, NativeJson *project, Placement *rows, size_t n,
                         FILE *inputs, FILE *out, bool no_audio) {
    NativeJson *sources = array(project, "sources");
    char *line = NULL;
    size_t cap = 0;
    while (getline(&line, &cap, inputs) >= 0) {
        line[strcspn(line, "\r\n")] = 0;
        if (!*line || linked(sources, line) || (no_audio && legacy_audio(line)))
            continue;
        Placement key = {.name = line};
        Placement *row = n ? bsearch(&key, rows, n, sizeof(key), compare) : NULL;
        if (row && row->data_only)
            continue;
        if (!sdk_unit(policy, line))
            fprintf(out, "%s\n", line);
    }
    free(line);
    if (ferror(inputs) || fclose(inputs) || ferror(out) || fclose(out))
        fail("cannot process", "archive plan");
}

static void release_loads(NativeJson *project, NativeJson *facts) {
    NativeJson *data = NativeJson_Member(project, "data"), *loads = array(project, "loads");
    NativeJson *objects = array(facts, "objects");
    set(project, "release_image_sha256",
        NativeJson_String(str(NativeJson_Member(facts, "release_image_sha256"))));
    for (size_t i = 0; i < NativeJson_Size(objects); i++) {
        NativeJson *row = NativeJson_Copy(NativeJson_At(objects, i));
        const char *name = str(NativeJson_Member(row, "symbol"));
        const char *guest = str(NativeJson_Member(row, "guest"));
        bool overlay = NativeJson_GetBool(NativeJson_Member(row, "overlay"));
        bool typed = NativeJson_Contains(row, "typed_sha256");
        bool recipe = NativeJson_Contains(row, "recipe");
        if (!overlay) {
            if (typed && NativeJson_Contains(data, name))
                fail("typed image replacement already bound", name);
            set(data, name, NativeJson_String(guest));
            NativeJson_Erase(row, "guest");
        }
        NativeJson_Erase(row, "overlay");
        if (!NativeJson_Contains(row, "kind"))
            set(row, "kind", NativeJson_String("raw"));
        if (!recipe)
            set(row, "verified_cart", NativeJson_Bool(true));
        if (!NativeJson_Contains(row, "evidence")) {
            const char *evidence;
            if (recipe)
                evidence = "US rev 1 byte pattern specified by the named startup recipe";
            else if (typed)
                evidence =
                    overlay ? "US rev 1 collision setup records use 32-bit fields through the pager"
                            : "US rev 1 cartridge converted by the declared initializer layout";
            else
                evidence =
                    overlay
                        ? "US rev 1 overlay byte object matches its complete cartridge range"
                        : "US rev 1 image extent equals the cartridge over the whole byte object";
            set(row, "replaces_image", NativeJson_Bool(true));
            set(row, "evidence", NativeJson_String(evidence));
        }
        append(loads, row);
    }
}
static void exclude_names(NativeJson *exclude, NativeJson *names) {
    for (size_t i = 0; i < NativeJson_Size(names); i++)
        set(exclude, str(NativeJson_At(names, i)), NativeJson_Bool(true));
}
static void release_bindings(NativeJson *project, NativeJson *facts, Policy *policy, char *rules) {
    NativeJson *exclude = NativeJson_Object(), *bindings = NativeJson_Object();
    exclude_names(exclude, array(facts, "exclude"));
    exclude_names(exclude, policy->library);
    for (char *line = strtok(rules, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char *eq = strchr(line, '=');
        if (!eq || eq == line || !eq[1])
            fail("invalid binding", line);
        *eq = 0;
        set(bindings, line, NativeJson_String(eq + 1));
        set(exclude, line, NativeJson_Bool(true));
    }
    // Retire every virtual and physical spelling of an excluded function.
    NativeJson *addresses = NativeJson_Object();
    char key[32];
    for (size_t i = 0; i < policy->count; i++) {
        Pin pin = policy->pins[i];
        if (NativeJson_Contains(exclude, pin.name)) {
            snprintf(key, sizeof(key), "%lx", pin.value);
            set(addresses, key, NativeJson_Bool(true));
        }
    }
    for (size_t i = 0; i < policy->count; i++) {
        Pin pin = policy->pins[i];
        snprintf(key, sizeof(key), "%lx", pin.value | 0x80000000UL);
        if (NativeJson_Contains(addresses, key))
            set(exclude, pin.name, NativeJson_Bool(true));
    }
    NativeJson_Free(addresses);
    NativeJson *names = NativeJson_Array();
    for (size_t i = 0; i < NativeJson_Size(exclude); i++) {
        const char *name = NativeJson_KeyAt(exclude, i, NULL);
        append(names, NativeJson_String(name));
        NativeJson_Erase(NativeJson_Member(project, "bindings"), name);
        NativeJson_Erase(NativeJson_Member(project, "stops"), name);
    }
    NativeJson_Free(exclude);
    set(project, "audio_release_replacements", bindings);
    set(project, "audio_release_excluded", names);
}
static int release_project(char **args) {
    NativeJson *project = document(args[1]), *facts = document(args[2]);
    const char *version = str(NativeJson_Member(project, "version"));
    if (strcmp(version, str(NativeJson_Member(facts, "version"))))
        fail("unsupported release version", version);
    char *rules = read_text(args[3], false);
    if (chdir(args[0]))
        fail("cannot enter", args[0]);
    Policy policy = {0};
    load_policy(&policy, project, version);
    NativeJson *sources = array(project, "sources"), *selected = NativeJson_Array();
    for (size_t i = 0; i < NativeJson_Size(sources); i++) {
        const char *unit = str(NativeJson_At(sources, i));
        if (!legacy_audio(unit))
            append(selected, NativeJson_String(unit));
    }
    set(project, "sources", selected);
    release_loads(project, facts);
    release_bindings(project, facts, &policy, rules);
    free_policy(&policy);
    free(rules);
    NativeJson_Erase(project, "sdk_library");
    NativeJson_Erase(project, "audio_abi");
    char *text = NativeJson_Dump(project, 2, NULL);
    if (!text || puts(text) < 0 || fflush(stdout))
        fail("cannot write", "release manifest");
    free(text);
    NativeJson_Free(project);
    NativeJson_Free(facts);
    return 0;
}
// The three host commands share the selector's source policy, pins and JSON reader.
#include "trace_table.h"

#include "linkall.h"

#include "link_bindings.h"
int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "bindings"))
        return generate_bindings(argv + 2);
    if (argc > 2 && !strcmp(argv[1], "autogen"))
        return autogen(argv + 2);
    if (argc >= 7 && !strcmp(argv[1], "trace"))
        return trace_table(argv + 2);
    if (argc == 6 && !strcmp(argv[1], "release"))
        return release_project(argv + 2);
    if (argc < 7 || argc > 8 || (argc == 8 && strcmp(argv[7], "--no-sdk-audio")))
        fail("expected source manifest data-list inputs plan boot", "optional --no-sdk-audio");
    NativeJson *project = document(argv[2]);
    NativeJson *sources = array(project, "sources");
    const char *version = str(NativeJson_Member(project, "version"));
    bool no_audio = argc == 8;
    if (no_audio)
        for (size_t i = 0; i < NativeJson_Size(sources); i++) {
            const char *source = str(NativeJson_At(sources, i));
            if (legacy_audio(source))
                fail("legacy audio unit in explicit boot closure", source);
        }
    FILE *inputs = fopen(argv[4], "r"), *plan = fopen(argv[5], "w");
    if (!inputs || !plan)
        fail("cannot open", "archive lists");
    FILE *boot = fopen(argv[6], "w");
    if (!boot)
        fail("cannot write", argv[6]);
    FILE *data = fopen(argv[3], "w");
    if (!data)
        fail("cannot write", argv[3]);
    if (chdir(argv[1]))
        fail("cannot enter", argv[1]);
    Policy policy = {0};
    load_policy(&policy, project, version);
    NativeJson *selected = NativeJson_Array();
    for (size_t i = 0; i < NativeJson_Size(sources); i++) {
        const char *name = str(NativeJson_At(sources, i));
        if (sdk_unit(&policy, name))
            continue;
        fprintf(boot, "%s\n", name);
        append(selected, NativeJson_String(name));
    }
    if (ferror(boot) || fclose(boot))
        fail("cannot write", argv[6]);
    NativeJson *layout = document("layout.json");
    Placement *rows;
    size_t n = placements(layout, version, &rows);
    bool first = true;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < n; i++) {
            Placement p = rows[i];
            if (p.overlay != pass || (!p.current && p.any_overlay) ||
                (no_audio && legacy_audio(p.name)))
                continue;
            if (function_free(p.name)) {
                if (linked(selected, p.name))
                    continue;
                rows[i].data_only = true;
                fprintf(data, "%s\n", p.name);
            } else if (!p.initialized)
                continue;
            printf("%s%s", first ? "" : ";", p.name);
            first = false;
        }
    archive_plan(&policy, project, rows, n, inputs, plan, no_audio);
    free_policy(&policy);
    NativeJson_Free(selected);
    free(rows);
    NativeJson_Free(project);
    NativeJson_Free(layout);
    if (ferror(data) || fclose(data) || fflush(stdout) || ferror(stdout))
        fail("cannot write", "image lists");
    return 0;
}
