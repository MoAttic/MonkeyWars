/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which tests a change reaches, for tools/ci/worker-gate.sh.
 *
 * Usage: affected_tests select ROOT BUILD CHANGED LISTING SELECTION
 *        affected_tests targets BUILD LISTING TARGETS
 * ROOT and BUILD are absolute paths, BUILD a configured Ninja tree. CHANGED names one changed file
 * a line, relative to ROOT. LISTING is the text of ctest -N -V. select writes SELECTION, the file
 * ctest -I reads, empty when no test is reached. targets writes to TARGETS, one a line, every ninja
 * output that a command of LISTING names.
 *
 * The link graph is build.ninja. A compiled file also reads what it includes, found in its text
 * under the include folders of its edge, so a header change is seen in a tree that never built.
 * Every branch of the preprocessor counts, so the answer can hold more than the compiler reads. An
 * include that a macro names is not followed. A changed CMake file of a folder reaches what that
 * folder builds, and one of the top folder or of cmake/ reaches every test. motech_guard is never
 * selected: the gate runs it as a step of its own. */
#include "host_checked.h"

#include <stdint.h>
#include <string.h>
#include <sys/stat.h>

enum { PATH_ROOM = 4096, USAGE = 2, NONE = -1 };
enum { UNSEEN, VISITING, CLEAN, DIRTY };

typedef struct {
    int *items;
    size_t count;
    size_t room;
} Ids;

typedef struct {
    char *name;
    bool quoted;
} Include;

/* A file or a ninja target, under its absolute path. */
typedef struct {
    char *path;
    Include *includes;
    size_t include_count;
    size_t seen; /* the include walk that last reached it */
    int edge;    /* the edge that builds it, or NONE */
    signed char state;
    signed char found; /* 0 not asked, 1 a file, 2 none */
    bool changed;
    bool used;
    bool scanned;
} Node;

typedef struct {
    Ids inputs;
    Ids outputs;
    char *flags; /* INCLUDES and FLAGS of a compile */
    bool compile;
} Edge;

typedef struct {
    const char *root;
    const char *build;
    Node *nodes;
    size_t node_count;
    size_t node_room;
    int *slots; /* open hash of node numbers plus one */
    size_t slot_count;
    Edge *edges;
    size_t edge_count;
    size_t edge_room;
    size_t walk;
} Graph;

static void *grown(void *old, size_t *room, size_t count, size_t size) {
    if (count < *room)
        return old;
    *room = *room == 0 ? 16 : *room * 2;
    void *grown_to = realloc(old, *room * size);
    Host_Require(grown_to != nullptr, "there is memory");
    return grown_to;
}

static char *copy_of(const char *text) {
    char *copy = strdup(text);
    Host_Require(copy != nullptr, "there is memory");
    return copy;
}

static void push(Ids *ids, int id) {
    ids->items = grown(ids->items, &ids->room, ids->count, sizeof *ids->items);
    ids->items[ids->count++] = id;
}

static bool starts(const char *text, const char *prefix) {
    return strncmp(text, prefix, strlen(prefix)) == 0;
}

/** True when path lies below folder. */
static bool below(const char *path, const char *folder) {
    return starts(path, folder) && path[strlen(folder)] == '/';
}

/** Removes "//", "/./" and "name/../" from an absolute path, in place. */
static void collapse(char *path) {
    size_t out = 0;
    const char *at = path;
    while (*at != '\0') {
        at += strspn(at, "/");
        const size_t length = strcspn(at, "/");
        if (length == 2 && at[0] == '.' && at[1] == '.') {
            while (out > 0) {
                out--;
                if (path[out] == '/')
                    break;
            }
        } else if (length > 1 || (length == 1 && at[0] != '.')) {
            path[out++] = '/';
            memmove(path + out, at, length);
            out += length;
        }
        at += length;
    }
    path[out] = '\0';
}

/** The absolute form of a name the build folder reads. The .src link of the build tree is ROOT. */
static void absolute(const Graph *graph, const char *folder, const char *name,
                     char path[PATH_ROOM]) {
    char joined[PATH_ROOM];
    Host_Require(name[0] == '/' ? Com_Format(joined, sizeof joined, "%s", name)
                                : Com_Format(joined, sizeof joined, "%s/%s", folder, name),
                 "the path fits its buffer");
    collapse(joined);
    char view[PATH_ROOM];
    Host_Require(Com_Format(view, sizeof view, "%s/.src", graph->build),
                 "the path fits its buffer");
    const bool linked = below(joined, view);
    Host_Require(Com_Format(path, PATH_ROOM, "%s%s", linked ? graph->root : "",
                            linked ? joined + strlen(view) : joined),
                 "the path fits its buffer");
}

static size_t hash_of(const char *text) {
    uint64_t hash = 14695981039346656037ULL;
    for (; *text != '\0'; text++)
        hash = (hash ^ (unsigned char)*text) * 1099511628211ULL;
    return (size_t)hash;
}

/** The slot that holds path, or the free one it goes to. */
static size_t slot_of(const Graph *graph, const char *path) {
    size_t slot = hash_of(path) & (graph->slot_count - 1);
    while (graph->slots[slot] != 0 && strcmp(graph->nodes[graph->slots[slot] - 1].path, path) != 0)
        slot = (slot + 1) & (graph->slot_count - 1);
    return slot;
}

static void rehash(Graph *graph) {
    free(graph->slots);
    graph->slot_count = graph->slot_count == 0 ? 1024 : graph->slot_count * 2;
    graph->slots = calloc(graph->slot_count, sizeof *graph->slots);
    /* abort: clang-analyzer does not always follow Host_Require to its exit. */
    if (graph->slots == nullptr)
        abort();
    for (size_t i = 0; i < graph->node_count; i++)
        graph->slots[slot_of(graph, graph->nodes[i].path)] = (int)i + 1;
}

/** The node of an absolute path, or NONE. */
static int find_node(const Graph *graph, const char *path) {
    return graph->slot_count == 0 ? NONE : graph->slots[slot_of(graph, path)] - 1;
}

static int node_of(Graph *graph, const char *path) {
    if (2 * (graph->node_count + 1) > graph->slot_count)
        rehash(graph);
    const size_t slot = slot_of(graph, path);
    if (graph->slots[slot] != 0)
        return graph->slots[slot] - 1;
    graph->nodes = grown(graph->nodes, &graph->node_room, graph->node_count, sizeof *graph->nodes);
    if (graph->nodes == nullptr)
        abort();
    graph->nodes[graph->node_count] = (Node){.path = copy_of(path), .edge = NONE};
    graph->slots[slot] = (int)++graph->node_count;
    return (int)graph->node_count - 1;
}

static int named_node(Graph *graph, const char *name) {
    char path[PATH_ROOM];
    absolute(graph, graph->build, name, path);
    return node_of(graph, path);
}

/** The whole file, ended by a NUL, or nullptr when it cannot be read. */
static char *read_text(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return nullptr;
    char *text = nullptr;
    size_t room = 0;
    const ssize_t length = getdelim(&text, &room, '\0', file);
    Host_Require(fclose(file) == 0, "the file closes");
    if (length < 0 && text != nullptr)
        *text = '\0';
    return text;
}

static char *required_text(const char *path) {
    char *text = read_text(path);
    if (text == nullptr) {
        (void)fprintf(stderr, "affected-tests: %s cannot be read\n", path);
        exit(EXIT_FAILURE);
    }
    return text;
}

/** Joins the lines that ninja continues with a $ at their end, in place. */
static void join_lines(char *text) {
    char *out = text;
    bool continued = false;
    for (const char *at = text; *at != '\0'; at++) {
        if (continued && *at == ' ')
            continue;
        continued = at[0] == '$' && at[1] == '\n';
        if (continued) {
            at++;
            continue;
        }
        /* "$$" is a plain $, and its second one starts nothing. */
        if (at[0] == '$' && at[1] == '$')
            *out++ = *at++;
        *out++ = *at;
    }
    *out = '\0';
}

/** The next word of a build statement into word. ':' is a word of its own. */
static bool next_word(const char **at, char word[PATH_ROOM]) {
    const char *from = *at + strspn(*at, " ");
    size_t length = 0;
    if (*from == ':')
        word[length++] = *from++;
    while (length == 0 || word[0] != ':') {
        if (*from == '\0' || *from == ' ' || *from == ':')
            break;
        if (*from == '$' && from[1] != '\0')
            from++;
        Host_Require(length + 1 < PATH_ROOM, "the word fits its buffer");
        word[length++] = *from++;
    }
    word[length] = '\0';
    *at = from;
    return length > 0;
}

/** One "build outputs: rule inputs | implicit || order only" line. */
static void add_edge(Graph *graph, const char *line) {
    graph->edges = grown(graph->edges, &graph->edge_room, graph->edge_count, sizeof *graph->edges);
    const int number = (int)graph->edge_count++;
    Edge *edge = &graph->edges[number];
    *edge = (Edge){0};
    char word[PATH_ROOM];
    const char *at = line;
    while (next_word(&at, word) && strcmp(word, ":") != 0) {
        if (strcmp(word, "|") == 0)
            continue;
        const int output = named_node(graph, word);
        graph->nodes[output].edge = number;
        push(&edge->outputs, output);
    }
    Host_Require(next_word(&at, word), "a build statement names its rule");
    edge->compile = strstr(word, "_COMPILER__") != nullptr;
    /* Only a link waits for a program it starts, so only there an order only input matters. */
    const bool link = strstr(word, "_LINKER__") != nullptr;
    while (next_word(&at, word)) {
        if (strcmp(word, "|@") == 0 || (strcmp(word, "||") == 0 && !link))
            break;
        if (word[0] != '|')
            push(&edge->inputs, named_node(graph, word));
    }
}

static void add_variable(Graph *graph, const char *line) {
    Edge *edge = &graph->edges[graph->edge_count - 1];
    line += strspn(line, " ");
    if (!edge->compile || (!starts(line, "INCLUDES = ") && !starts(line, "FLAGS = ")))
        return;
    const char *value = strchr(line, '=') + 2;
    const char *before = edge->flags == nullptr ? "" : edge->flags;
    const size_t size = strlen(before) + strlen(value) + 2;
    char *flags = malloc(size);
    Host_Require(flags != nullptr, "there is memory");
    Host_Require(Com_Format(flags, size, "%s %s", before, value), "the flags fit their buffer");
    free(edge->flags);
    edge->flags = flags;
}

static void read_graph(Graph *graph) {
    char path[PATH_ROOM];
    Host_Require(Com_Format(path, sizeof path, "%s/build.ninja", graph->build),
                 "the path fits its buffer");
    char *text = required_text(path);
    join_lines(text);
    bool in_build = false;
    char *rest = nullptr;
    for (char *line = strtok_r(text, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        if (starts(line, "build ")) {
            add_edge(graph, line + strlen("build "));
            in_build = true;
        } else if (in_build && line[0] == ' ') {
            add_variable(graph, line);
        } else if (line[0] != '#') {
            in_build = false;
        }
    }
    free(text);
}

/** The name an #include line holds, or false. */
static bool include_of(const char *line, Include *include) {
    line += strspn(line, " \t");
    if (*line++ != '#')
        return false;
    line += strspn(line, " \t");
    if (!starts(line, "include"))
        return false;
    line += strlen("include");
    line += strspn(line, " \t");
    if (*line != '"' && *line != '<')
        return false;
    include->quoted = *line++ == '"';
    const size_t length = strcspn(line, include->quoted ? "\"" : ">");
    if (line[length] == '\0')
        return false;
    include->name = strndup(line, length);
    Host_Require(include->name != nullptr, "there is memory");
    return true;
}

static void scan(Node *node) {
    node->scanned = true;
    char *text = read_text(node->path);
    if (text == nullptr)
        return;
    size_t room = 0;
    char *rest = nullptr;
    for (char *line = strtok_r(text, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        Include include;
        if (!include_of(line, &include))
            continue;
        node->includes = grown(node->includes, &room, node->include_count, sizeof *node->includes);
        node->includes[node->include_count++] = include;
    }
    free(text);
}

/** True when an include can name this path: changed, built, or a file on disk. */
static bool exists(Graph *graph, int id) {
    Node *node = &graph->nodes[id];
    if (node->changed || node->edge != NONE)
        return true;
    if (node->found == 0) {
        struct stat status;
        node->found = stat(node->path, &status) == 0 && S_ISREG(status.st_mode) ? 1 : 2;
    }
    return node->found == 1;
}

/** Only ROOT and BUILD can change: the dependencies of BUILD/_deps are pinned. */
static bool followed(const Graph *graph, const char *path) {
    char deps[PATH_ROOM];
    Host_Require(Com_Format(deps, sizeof deps, "%s/_deps", graph->build),
                 "the path fits its buffer");
    return (below(path, graph->root) || below(path, graph->build)) && !below(path, deps);
}

static int resolve(Graph *graph, const char *folder, const char *name) {
    char path[PATH_ROOM];
    absolute(graph, folder, name, path);
    if (!followed(graph, path))
        return NONE;
    const int id = node_of(graph, path);
    return exists(graph, id) ? id : NONE;
}

/* The include folders and forced includes of one compile. */
typedef struct {
    char **folders;
    size_t folder_count;
    size_t folder_room;
    Ids forced;
} Search;

static void add_folder(const Graph *graph, Search *search, const char *name) {
    char path[PATH_ROOM];
    absolute(graph, graph->build, name, path);
    search->folders = (char **)grown((void *)search->folders, &search->folder_room,
                                     search->folder_count, sizeof *search->folders);
    search->folders[search->folder_count++] = copy_of(path);
}

static void read_search(Graph *graph, const char *flags, Search *search) {
    char *words = copy_of(flags == nullptr ? "" : flags);
    char *rest = nullptr;
    for (const char *word = strtok_r(words, " ", &rest); word != nullptr;
         word = strtok_r(nullptr, " ", &rest)) {
        const bool forced = strcmp(word, "-include") == 0;
        if (forced || strcmp(word, "-isystem") == 0 || strcmp(word, "-iquote") == 0 ||
            strcmp(word, "-I") == 0) {
            const char *value = strtok_r(nullptr, " ", &rest);
            if (value != nullptr && forced)
                push(&search->forced, named_node(graph, value));
            else if (value != nullptr)
                add_folder(graph, search, value);
        } else if (starts(word, "-I")) {
            add_folder(graph, search, word + 2);
        }
    }
    free(words);
}

static void forget_search(Search *search) {
    for (size_t i = 0; i < search->folder_count; i++)
        free(search->folders[i]);
    free((void *)search->folders);
    free(search->forced.items);
}

static int find_include(Graph *graph, const Search *search, const char *from,
                        const Include *include) {
    if (include->quoted) {
        char folder[PATH_ROOM];
        Host_Require(Com_Format(folder, sizeof folder, "%s", from), "the path fits its buffer");
        *strrchr(folder, '/') = '\0';
        const int beside = resolve(graph, folder, include->name);
        if (beside != NONE)
            return beside;
    }
    for (size_t i = 0; i < search->folder_count; i++) {
        const int id = resolve(graph, search->folders[i], include->name);
        if (id != NONE)
            return id;
    }
    return NONE;
}

static void reach(Graph *graph, Ids *queue, int id) {
    if (graph->nodes[id].seen == graph->walk)
        return;
    graph->nodes[id].seen = graph->walk;
    push(queue, id);
}

/** Every file a compile reads becomes an input of its edge when it is changed or built. */
static void add_includes(Graph *graph, size_t number) {
    Search search = {0};
    read_search(graph, graph->edges[number].flags, &search);
    Ids queue = {0};
    graph->walk++;
    for (size_t i = 0; i < graph->edges[number].inputs.count; i++)
        reach(graph, &queue, graph->edges[number].inputs.items[i]);
    for (size_t i = 0; i < search.forced.count; i++)
        reach(graph, &queue, search.forced.items[i]);
    for (size_t next = 0; next < queue.count; next++) {
        const int id = queue.items[next];
        if (graph->nodes[id].changed || graph->nodes[id].edge != NONE)
            push(&graph->edges[number].inputs, id);
        if (!graph->nodes[id].scanned && followed(graph, graph->nodes[id].path))
            scan(&graph->nodes[id]);
        for (size_t i = 0; i < graph->nodes[id].include_count; i++) {
            /* A copy: find_include adds nodes, which moves the table. */
            const Include include = graph->nodes[id].includes[i];
            const int found = find_include(graph, &search, graph->nodes[id].path, &include);
            if (found != NONE)
                reach(graph, &queue, found);
        }
    }
    free(queue.items);
    forget_search(&search);
}

/** True when the node is changed or anything it is built from is. */
static bool is_dirty(Graph *graph, int id) {
    Node *node = &graph->nodes[id];
    if (node->state != UNSEEN)
        return node->state == DIRTY;
    node->state = VISITING;
    bool dirty = node->changed;
    if (node->edge != NONE) {
        const Edge *edge = &graph->edges[node->edge];
        for (size_t i = 0; i < edge->inputs.count; i++) {
            graph->nodes[edge->inputs.items[i]].used = true;
            dirty = is_dirty(graph, edge->inputs.items[i]) || dirty;
        }
    }
    node->state = dirty ? DIRTY : CLEAN;
    return dirty;
}

/* The changed files and what a CMake file among them reaches. */
typedef struct {
    Ids files;
    bool every;
} Change;

static bool is_build_file(const char *name) {
    const char *slash = strrchr(name, '/');
    const char *base = slash == nullptr ? name : slash + 1;
    const size_t length = strlen(base);
    return strcmp(base, "CMakeLists.txt") == 0 || strcmp(base, "CMakePresets.json") == 0 ||
           (length > 6 && strcmp(base + length - 6, ".cmake") == 0);
}

/** Every output the folder of a changed CMake file builds counts as changed. */
static void change_folder(Graph *graph, const char *name, Change *change) {
    const char *slash = strrchr(name, '/');
    if (slash == nullptr || starts(name, "cmake/")) {
        change->every = true;
        (void)fprintf(stderr, "affected-tests: %s changes the whole build: every test\n", name);
        return;
    }
    char folder[PATH_ROOM];
    Host_Require(
        Com_Format(folder, sizeof folder, "%s/%.*s", graph->build, (int)(slash - name), name),
        "the path fits its buffer");
    for (size_t i = 0; i < graph->node_count; i++)
        if (graph->nodes[i].edge != NONE && below(graph->nodes[i].path, folder)) {
            graph->nodes[i].changed = true;
        }
}

static void read_changes(Graph *graph, const char *list, Change *change) {
    char *text = required_text(list);
    char *rest = nullptr;
    for (const char *name = strtok_r(text, "\n", &rest); name != nullptr;
         name = strtok_r(nullptr, "\n", &rest)) {
        char path[PATH_ROOM];
        absolute(graph, graph->root, name, path);
        const int id = node_of(graph, path);
        graph->nodes[id].changed = true;
        push(&change->files, id);
        if (is_build_file(name)) {
            graph->nodes[id].used = true;
            change_folder(graph, name, change);
        }
    }
    free(text);
}

/* One test of the listing and the words of its command. ctest names a program that is not built
 * yet on a line of its own and leaves it out of the command. */
typedef struct {
    char *command;
    const char *program; /* that program, or nullptr */
    long number;
    const char *name;
} Test;

/** The next word of a test command: a bare one, or one between double quotes. */
static bool next_argument(const char **at, char word[PATH_ROOM]) {
    const char *from = *at + strspn(*at, " ");
    if (*from == '\0')
        return false;
    const bool quoted = *from == '"';
    from += quoted;
    size_t length = 0;
    while (*from != '\0' && *from != (quoted ? '"' : ' ')) {
        if (*from == '\\' && from[1] != '\0')
            from++;
        Host_Require(length + 1 < PATH_ROOM, "the argument fits its buffer");
        word[length++] = *from++;
    }
    word[length] = '\0';
    *at = from + (quoted && *from == '"');
    return true;
}

/** True when a changed file is below the folder, itself below ROOT and no part of BUILD. */
static bool holds_change(const Graph *graph, const Change *change, const char *folder) {
    if (!below(folder, graph->root) || below(folder, graph->build) ||
        strcmp(folder, graph->build) == 0)
        return false;
    for (size_t i = 0; i < change->files.count; i++)
        if (below(graph->nodes[change->files.items[i]].path, folder)) {
            graph->nodes[change->files.items[i]].used = true;
            return true;
        }
    return false;
}

static bool word_reaches(Graph *graph, const Change *change, const char *word) {
    /* NAME=value arguments carry the path after the '='. */
    const char *value =
        word[0] == '/' || strchr(word, '=') == nullptr ? word : strchr(word, '=') + 1;
    if (value[0] != '/')
        return false;
    char path[PATH_ROOM];
    absolute(graph, graph->build, value, path);
    const int id = find_node(graph, path);
    if (id != NONE) {
        graph->nodes[id].used = true;
        if (is_dirty(graph, id))
            return true;
    }
    return holds_change(graph, change, path);
}

static bool test_reaches(Graph *graph, const Change *change, const Test *test) {
    bool reaches =
        change->every || (test->program != nullptr && word_reaches(graph, change, test->program));
    const char *command = test->command;
    char word[PATH_ROOM];
    /* Every word is read, so that each changed file a test names counts as reached. */
    while (next_argument(&command, word))
        reaches = word_reaches(graph, change, word) || reaches;
    return reaches;
}

/** Calls each for every test of a ctest -N -V listing. The number of tests. */
static size_t each_test(char *listing, void (*each)(const Test *, void *), void *context) {
    static const char marker[] = "Test command: ";
    static const char absent[] = "Could not find executable ";
    Test test = {0};
    size_t count = 0;
    char *rest = nullptr;
    for (char *line = strtok_r(listing, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        if (starts(line, absent)) {
            test.program = line + strlen(absent);
            continue;
        }
        char *command = strstr(line, marker);
        if (command != nullptr) {
            test.command = command + strlen(marker);
            continue;
        }
        const char *at = line + strspn(line, " ");
        if (!starts(at, "Test "))
            continue;
        at += strlen("Test ");
        at += strspn(at, " ");
        if (*at != '#')
            continue;
        char *end = nullptr;
        test.number = strtol(at + 1, &end, 10);
        if (!starts(end, ": "))
            continue;
        test.name = end + 2;
        if (test.command == nullptr) {
            (void)fprintf(stderr, "affected-tests: ctest names no command for %s\n", test.name);
            exit(EXIT_FAILURE);
        }
        each(&test, context);
        test.command = nullptr;
        test.program = nullptr;
        count++;
    }
    return count;
}

typedef struct {
    Graph *graph;
    const Change *change;
    Ids selected;
} Selecting;

static void select_test(const Test *test, void *context) {
    Selecting *selecting = context;
    if (strcmp(test->name, "motech_guard") != 0 &&
        test_reaches(selecting->graph, selecting->change, test))
        push(&selecting->selected, (int)test->number);
}

/** The form ctest -I reads from a file: start,end,stride and then single tests. The first test is
 * the range, so it is not named again. */
static void write_selection(const char *path, const Ids *selected) {
    FILE *file = fopen(path, "w");
    Host_Require(file != nullptr, "the selection opens");
    for (size_t i = 0; i < selected->count; i++) {
        const int number = selected->items[i];
        Host_Require(i == 0 ? fprintf(file, "%d,%d,", number, number) > 0
                            : fprintf(file, ",%d", number) > 0,
                     "the selection is written");
    }
    Host_Require(fclose(file) == 0, "the file closes");
}

static void report_unreached(const Graph *graph, const Change *change) {
    for (size_t i = 0; i < change->files.count; i++) {
        const Node *node = &graph->nodes[change->files.items[i]];
        if (!node->used && !change->every)
            (void)fprintf(stderr, "affected-tests: no test reaches %s\n",
                          node->path + strlen(graph->root) + 1);
    }
}

static int select_tests(Graph *graph, char *const argv[]) {
    read_graph(graph);
    Change change = {0};
    read_changes(graph, argv[4], &change);
    for (size_t i = 0; i < graph->edge_count && change.files.count > 0; i++)
        if (graph->edges[i].compile)
            add_includes(graph, i);
    Selecting selecting = {.graph = graph, .change = &change};
    char *listing = required_text(argv[5]);
    const size_t tests = each_test(listing, select_test, &selecting);
    int status = EXIT_SUCCESS;
    if (tests == 0) {
        (void)fprintf(stderr, "affected-tests: %s lists no test\n", argv[5]);
        status = EXIT_FAILURE;
    } else {
        write_selection(argv[6], &selecting.selected);
        report_unreached(graph, &change);
        (void)printf("affected-tests: %zu of %zu tests, %zu changed files\n",
                     selecting.selected.count, tests, change.files.count);
    }
    free(listing);
    free(selecting.selected.items);
    free(change.files.items);
    return status;
}

typedef struct {
    Graph *graph;
    FILE *out;
} Targeting;

/** Writes the ninja output a word of a command names, once. */
static void write_target(const Targeting *targeting, const char *word) {
    Graph *graph = targeting->graph;
    const char *value =
        word[0] == '/' || strchr(word, '=') == nullptr ? word : strchr(word, '=') + 1;
    if (value[0] != '/')
        return;
    char path[PATH_ROOM];
    absolute(graph, graph->build, value, path);
    const int id = find_node(graph, path);
    if (id == NONE || graph->nodes == nullptr || graph->nodes[id].edge == NONE ||
        graph->nodes[id].used)
        return;
    graph->nodes[id].used = true;
    Host_Require(fprintf(targeting->out, "%s\n",
                         below(path, graph->build) ? path + strlen(graph->build) + 1 : path) > 0,
                 "the target is written");
}

static void write_targets(const Test *test, void *context) {
    const Targeting *targeting = context;
    if (test->program != nullptr)
        write_target(targeting, test->program);
    const char *command = test->command;
    char word[PATH_ROOM];
    while (next_argument(&command, word))
        write_target(targeting, word);
}

static int list_targets(Graph *graph, const char *listing_path, const char *targets_path) {
    read_graph(graph);
    char *listing = required_text(listing_path);
    Targeting targeting = {.graph = graph, .out = fopen(targets_path, "w")};
    Host_Require(targeting.out != nullptr, "the targets open");
    (void)each_test(listing, write_targets, &targeting);
    Host_Require(fclose(targeting.out) == 0, "the file closes");
    free(listing);
    return EXIT_SUCCESS;
}

static void forget_graph(Graph *graph) {
    for (size_t i = 0; i < graph->node_count; i++) {
        for (size_t k = 0; k < graph->nodes[i].include_count; k++)
            free(graph->nodes[i].includes[k].name);
        free(graph->nodes[i].includes);
        free(graph->nodes[i].path);
    }
    for (size_t i = 0; i < graph->edge_count; i++) {
        free(graph->edges[i].inputs.items);
        free(graph->edges[i].outputs.items);
        free(graph->edges[i].flags);
    }
    free(graph->nodes);
    free(graph->edges);
    free(graph->slots);
}

int main(int argc, char **argv) {
    const bool selects = argc == 7 && strcmp(argv[1], "select") == 0;
    const bool targets = argc == 5 && strcmp(argv[1], "targets") == 0;
    if (!selects && !targets) {
        (void)fprintf(stderr, "usage: affected_tests select ROOT BUILD CHANGED LISTING SELECTION\n"
                              "       affected_tests targets BUILD LISTING TARGETS\n");
        return USAGE;
    }
    Graph graph = {.root = selects ? argv[2] : "", .build = selects ? argv[3] : argv[2]};
    const int status =
        selects ? select_tests(&graph, argv) : list_targets(&graph, argv[3], argv[4]);
    forget_graph(&graph);
    return status;
}
