/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Checks that tools/ci/requirements.txt is valid and is the one source of the build packages: every
 * apt-get install takes its list from tools/ci/requirements.sh, every role is used, every pin
 * matches the file that builds with it, and no known cruft package comes back. It only reads files
 * of the checkout and starts nothing. ci.yml looks the package names up in apt.
 *
 * Usage: requirements_check ROOT
 * The schema here is the one requirements.sh enforces: change both together. */
#include "host_checked.h"

#include <dirent.h>
#include <regex.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MOST = 1024, ITEM_ROOM = 256, PATH_ROOM = 1024, FIELDS = 3, GROUPS = 4, USAGE = 2 };
enum {
    ROLE,
    TOOL_NAME,
    APT_NAME,
    TOOLCHAIN_PIN,
    DEP_PIN,
    COMMENT,
    BLANK_OR_COMMENT,
    INSTALL,
    ANY_PACKAGES,
    OWN_PACKAGES,
    HELPER_PACKAGES,
    ASKED,
    JOB,
    THIRTY_TWO_BIT,
    CMAKE_DEP,
    MOTECH_URL,
    MOTECH_TAG,
    PATTERNS
};

#define LIST "tools/ci/requirements.txt"
#define HELPER "tools/ci/requirements.sh"
#define CI_WORKFLOW ".github/workflows/ci.yml"
#define RELEASE_WORKFLOW ".github/workflows/release.yml"
#define WIKI_WORKFLOW ".github/workflows/wiki.yml"
#define COUNT(array) (sizeof(array) / sizeof *(array))

static const char *const expressions[PATTERNS] = {
    "^[a-z][a-z0-9_-]*$",
    "^[A-Za-z0-9][A-Za-z0-9._+-]*$",
    "^[a-z0-9][a-z0-9+.-]+(:(i386|arm64))?$",
    "^[a-z][a-z-]*=[a-z0-9][a-z0-9.-]*$",
    "^[A-Za-z][A-Za-z0-9_]*=https://[^@]+@[0-9a-f]+$",
    "(^| +)#.*$",
    "^[[:space:]]*#",
    "(apt|apt-get|aptitude)( +-[^ ]+)* +install ",
    "(^|[^_])packages=",
    "(^|_| )packages=",
    "packages=\\$\\(sh .*requirements\\.sh\"? ",
    "requirements\\.sh\"? (apt|llvm)(( [a-z][a-z0-9_-]*)+)",
    "^  [a-z][a-z0-9-]*:$",
    ":i386$|-i386$|^lib32",
    "^ *rage_dep\\(([A-Za-z][A-Za-z0-9_]*) (https:[^ ]*) ([0-9a-f]*)",
    "^set\\(MOTECH_GIT_URL \"([^\"]*)\"",
    "^set\\(MOTECH_GIT_TAG \"([^\"]*)\""};

static regex_t patterns[PATTERNS];

typedef struct {
    char items[MOST][ITEM_ROOM];
    size_t count;
} Set;

typedef struct {
    char role[ITEM_ROOM];
    char kind[ITEM_ROOM];
    char item[ITEM_ROOM];
} Entry;

static Entry entries[MOST];
static size_t entry_count;
static int findings;

[[gnu::format(printf, 1, 2)]] static void bad(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)fputs("requirements: ", stderr);
    (void)vfprintf(stderr, format, args);
    (void)fputc('\n', stderr);
    va_end(args);
    findings++;
}

static bool matches(int pattern, const char *text) {
    return regexec(&patterns[pattern], text, 0, nullptr, 0) == 0;
}

static void copy(char *out, size_t room, const char *text, size_t length) {
    Host_Require(Com_Format(out, room, "%.*s", (int)length, text), "the text fits its buffer");
}

/** Copies the group of a match into out. */
static void group(const char *text, const regmatch_t *found, char out[ITEM_ROOM]) {
    copy(out, ITEM_ROOM, text + found->rm_so, (size_t)(found->rm_eo - found->rm_so));
}

static bool has(const Set *set, const char *item) {
    for (size_t i = 0; i < set->count; i++)
        if (strcmp(set->items[i], item) == 0)
            return true;
    return false;
}

static void add(Set *set, const char *item) {
    Host_Require(set->count < MOST, "the set has room");
    copy(set->items[set->count++], ITEM_ROOM, item, strlen(item));
}

static void add_once(Set *set, const char *item) {
    if (!has(set, item))
        add(set, item);
}

/** The bytes of a file of the checkout, ended by NUL. The caller frees them. */
static char *read_file(const char *path, size_t *length) {
    FILE *file = fopen(path, "rb");
    Host_Require(file != nullptr && fseek(file, 0, SEEK_END) == 0, path);
    const long size = ftell(file);
    Host_Require(size >= 0 && fseek(file, 0, SEEK_SET) == 0, path);
    char *text = malloc((size_t)size + 1);
    Host_Require(text != nullptr && fread(text, 1, (size_t)size, file) == (size_t)size, path);
    Host_Require(fclose(file) == 0, path);
    text[size] = '\0';
    if (length != nullptr)
        *length = (size_t)size;
    return text;
}

/** Ends the line at *at in place and steps past it. Null at the end of the text. */
static char *next_line(char **at) {
    char *line = *at;
    if (*line == '\0')
        return nullptr;
    char *end = line + strcspn(line, "\n");
    *at = *end == '\0' ? end : end + 1;
    *end = '\0';
    return line;
}

/* 1. The schema. */

/** The apt.llvm.org package that carries a tool or runtime, with @ for the LLVM major. */
static const char *carrier(const char *tool) {
    static const char *const carriers[][2] = {
        {"clang", "clang-@"},           {"clang++", "clang-@"},
        {"clang-tidy", "clang-tidy-@"}, {"ld.lld", "lld-@"},
        {"llvm-ar", "llvm-@"},          {"llvm-ranlib", "llvm-@"},
        {"llvm-strip", "llvm-@"},       {"libclang-rt", "libclang-rt-@-dev"}};
    for (size_t i = 0; i < COUNT(carriers); i++)
        if (strcmp(tool, carriers[i][0]) == 0)
            return carriers[i][1];
    return nullptr;
}

/** The version or repository@commit pinned under name, or null. */
static const char *pin(const char *kind, const char *name) {
    const size_t length = strlen(name);
    for (size_t i = 0; i < entry_count; i++)
        if (strcmp(entries[i].kind, kind) == 0 && strncmp(entries[i].item, name, length) == 0 &&
            entries[i].item[length] == '=')
            return entries[i].item + length + 1;
    return nullptr;
}

static bool listed(const char *role, const char *kind, const char *item) {
    for (size_t i = 0; i < entry_count; i++)
        if (strcmp(entries[i].role, role) == 0 && strcmp(entries[i].kind, kind) == 0 &&
            strcmp(entries[i].item, item) == 0)
            return true;
    return false;
}

/** Why the item of a line is refused, or null. */
static const char *item_fault(const char *kind, const char *item) {
    if (strcmp(kind, "tool") == 0 || strcmp(kind, "module") == 0)
        return matches(TOOL_NAME, item) ? nullptr : "bad tool or module name";
    if (strcmp(kind, "apt") == 0)
        return matches(APT_NAME, item) ? nullptr : "bad package name";
    if (strcmp(kind, "llvm") == 0)
        return carrier(item) != nullptr ? nullptr : "unknown LLVM tool";
    if (strcmp(kind, "toolchain") == 0) {
        if (!matches(TOOLCHAIN_PIN, item))
            return "expected name=version";
    } else if (strcmp(kind, "dep") == 0) {
        if (!matches(DEP_PIN, item) || strlen(strrchr(item, '@') + 1) != 40)
            return "expected name=repository@commit";
    } else {
        return "unknown kind";
    }
    char name[ITEM_ROOM];
    copy(name, sizeof name, item, strcspn(item, "="));
    return pin(kind, name) == nullptr ? nullptr : "pinned twice";
}

/** Why a line is refused, or null. A good line with an entry is added to the entries. */
static const char *line_fault(char *line) {
    if (strchr(line, '\r') != nullptr)
        return "CR line ending";
    for (const char *at = line; *at != '\0'; at++)
        if (*at < ' ' || *at > '~')
            return "a tab or a character outside ASCII";
    regmatch_t comment;
    if (regexec(&patterns[COMMENT], line, 1, &comment, 0) == 0)
        line[comment.rm_so] = '\0';
    const char *fields[FIELDS];
    size_t count = 0;
    char *rest = nullptr;
    for (const char *field = strtok_r(line, " ", &rest); field != nullptr;
         field = strtok_r(nullptr, " ", &rest)) {
        if (count < FIELDS)
            fields[count] = field;
        count++;
    }
    if (count == 0)
        return nullptr;
    if (count != FIELDS)
        return "expected role kind item";
    if (!matches(ROLE, fields[0]))
        return "bad role";
    if (listed(fields[0], fields[1], fields[2]))
        return "listed twice";
    const char *fault = item_fault(fields[1], fields[2]);
    if (fault != nullptr)
        return fault;
    Host_Require(entry_count < MOST, "the list has room");
    Entry *entry = &entries[entry_count++];
    copy(entry->role, ITEM_ROOM, fields[0], strlen(fields[0]));
    copy(entry->kind, ITEM_ROOM, fields[1], strlen(fields[1]));
    copy(entry->item, ITEM_ROOM, fields[2], strlen(fields[2]));
    return nullptr;
}

/** Reads the list into the entries. False when it does not parse, so nothing else can be judged. */
static bool parse_list(void) {
    size_t length = 0;
    char *text = read_file(LIST, &length);
    const int before = findings;
    if (length == 0 || text[length - 1] != '\n')
        bad("%s: no line ending on the last line", LIST);
    char *at = text;
    int number = 1;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at), number++) {
        const char *fault = line_fault(line);
        if (fault != nullptr)
            bad("%s: line %d: %s", LIST, number, fault);
    }
    free(text);
    if (pin("toolchain", "llvm") == nullptr)
        bad("%s: no llvm toolchain pin", LIST);
    return findings == before;
}

/** Adds each package of one role to out, once, in list order. */
static void resolve(const char *kind, const char *role, Set *out) {
    bool found = false;
    for (size_t i = 0; i < entry_count; i++) {
        if (strcmp(entries[i].kind, kind) != 0 || strcmp(entries[i].role, role) != 0)
            continue;
        found = true;
        char package[ITEM_ROOM];
        /* An llvm entry names a tool: its package carries the pinned major in place of @. */
        const char *carried = strcmp(kind, "llvm") == 0 ? carrier(entries[i].item) : nullptr;
        const char *major = carried == nullptr ? nullptr : strchr(carried, '@');
        if (major != nullptr)
            Host_Require(Com_Format(package, sizeof package, "%.*s%s%s", (int)(major - carried),
                                    carried, pin("toolchain", "llvm"), major + 1),
                         "the text fits its buffer");
        else
            copy(package, sizeof package, entries[i].item, strlen(entries[i].item));
        add_once(out, package);
    }
    if (!found)
        bad("%s: no %s entry for %s", LIST, kind, role);
}

/* 3. Every apt-get install takes $packages from the helper. */

/** The words an install line installs, each followed by one space. */
static void packages_of(const char *line, char *out, size_t room) {
    const char *start = line;
    for (const char *at = strstr(line, "install "); at != nullptr; at = strstr(at + 1, "install "))
        start = at + strlen("install ");
    size_t end = strcspn(start, ";}");
    for (size_t i = 0; i < end; i++)
        if (start[i] == '>') {
            end = i;
            break;
        }
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < end;) {
        size_t length = 0;
        while (i + length < end && start[i + length] != ' ')
            length++;
        if (length > 0 && start[i] != '-') {
            Host_Require(Com_Format(out + used, room - used, "%.*s ", (int)length, start + i),
                         "the install line fits its buffer");
            used += length + 1;
        }
        i += length + 1;
    }
}

static bool starts_with(const char *text, const char *head) {
    return strncmp(text, head, strlen(head)) == 0;
}

static bool ends_with(const char *text, const char *tail) {
    const size_t length = strlen(text), size = strlen(tail);
    return length >= size && strcmp(text + length - size, tail) == 0;
}

static void judge_install(const char *path, const char *line, const char *bootstrap) {
    char names[4096];
    packages_of(line, names, sizeof names);
    if (strcmp(names, "$packages ") == 0 || strcmp(names, "$fetch_packages ") == 0)
        return;
    /* The MonkeyWars deb under test. */
    if (starts_with(names, "\"$pkgs\"/monkeywars_*_") && ends_with(names, ".deb "))
        return;
    /* The first step of a workflow job runs before the checkout and repeats the bootstrap role. */
    if (strcmp(names, bootstrap) == 0 && starts_with(path, ".github/"))
        return;
    bad("%s: inline package list: %s", path, names);
}

static void check_installs(const char *path, const char *bootstrap) {
    size_t length = 0;
    char *text = read_file(path, &length);
    if (memchr(text, '\0', length) != nullptr) { /* A binary file holds no script. */
        free(text);
        return;
    }
    char *joined = malloc(length + 1);
    Host_Require(joined != nullptr, "memory for the joined lines");
    size_t used = 0;
    bool assigns = false, own = false;
    char *at = text;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
        assigns = assigns || matches(ANY_PACKAGES, line);
        if (!own)
            own = matches(OWN_PACKAGES, line) && !matches(HELPER_PACKAGES, line);
        if (matches(BLANK_OR_COMMENT, line))
            continue;
        size_t size = strlen(line);
        memcpy(joined + used, line, size);
        used += size;
        if (size > 0 && line[size - 1] == '\\') {
            joined[used - 1] = ' ';
            continue;
        }
        joined[used] = '\0';
        if (strstr(joined, "install ") != nullptr && matches(INSTALL, joined))
            judge_install(path, joined, bootstrap);
        used = 0;
    }
    if (assigns && own)
        bad("%s: a package list that does not come from %s", path, HELPER);
    free(joined);
    free(text);
}

/** Whether a file of the checkout can hold an install command. */
static bool scanned(const char *path) {
    if (starts_with(path, "tools/ci/test_"))
        return false;
    if (ends_with(path, ".sh") || starts_with(path, "ci/") || starts_with(path, "packaging/"))
        return true;
    return starts_with(path, ".github/") && ends_with(path, ".yml");
}

/** Folders at the root that .gitignore keeps out of the checkout, and the agent transcripts. */
static bool skipped(const char *path) {
    static const char *const folders[] = {"build", "out",        ".cache",
                                          ".tmp",  "recordings", "transcripts"};
    for (size_t i = 0; i < COUNT(folders); i++)
        if (strcmp(path, folders[i]) == 0)
            return true;
    return false;
}

static size_t walk(const char *folder, const char *bootstrap) {
    DIR *stream = opendir(folder[0] == '\0' ? "." : folder);
    Host_Require(stream != nullptr, folder);
    size_t count = 0;
    for (const struct dirent *entry = readdir(stream); entry != nullptr; entry = readdir(stream)) {
        const char *name = entry->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strcmp(name, ".git") == 0)
            continue;
        char path[PATH_ROOM];
        struct stat found;
        Host_Require(
            Com_Format(path, sizeof path, "%s%s%s", folder, folder[0] == '\0' ? "" : "/", name),
            "the text fits its buffer");
        Host_Require(lstat(path, &found) == 0, path);
        if (S_ISDIR(found.st_mode)) {
            if (!skipped(path))
                count += walk(path, bootstrap);
        } else if (S_ISREG(found.st_mode) && scanned(path)) {
            check_installs(path, bootstrap);
            count++;
        }
    }
    Host_Require(closedir(stream) == 0, folder);
    return count;
}

/** Each workflow job installs the bootstrap role before its checkout. */
static void check_bootstrap(const char *path, const char *bootstrap) {
    char command[4096];
    Host_Require(Com_Format(command, sizeof command, "install -y --no-install-recommends %.*s",
                            (int)strlen(bootstrap) - 1, bootstrap),
                 "the text fits its buffer");
    char *text = read_file(path, nullptr);
    size_t jobs = 0, first = 0;
    char *at = text;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
        jobs += starts_with(line, "    runs-on:") ? 1 : 0;
        first += ends_with(line, command) ? 1 : 0;
    }
    if (jobs != first)
        bad("%s: %zu jobs but %zu bootstrap installs", path, jobs, first);
    free(text);
}

/* 4. Every role that is asked for exists, and every role of the file is asked for. */

/** Adds "KIND ROLE" for every call of the helper in the line. */
static void asked_line(const char *line, Set *out) {
    regmatch_t found[GROUPS];
    for (const char *at = line; regexec(&patterns[ASKED], at, GROUPS, found, 0) == 0;
         at += found[0].rm_eo) {
        char kind[ITEM_ROOM], roles[ITEM_ROOM];
        group(at, &found[1], kind);
        group(at, &found[2], roles);
        char *rest = nullptr;
        for (const char *role = strtok_r(roles, " ", &rest); role != nullptr;
             role = strtok_r(nullptr, " ", &rest)) {
            char item[ITEM_ROOM];
            Host_Require(Com_Format(item, sizeof item, "%s %s", kind, role),
                         "the text fits its buffer");
            add_once(out, item);
        }
    }
}

static void asked(const char *path, Set *out) {
    char *text = read_file(path, nullptr);
    char *at = text;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at))
        asked_line(line, out);
    free(text);
}

static void check_roles(void) {
    static const char *const callers[] = {CI_WORKFLOW, RELEASE_WORKFLOW, WIKI_WORKFLOW,
                                          "tools/ci/install-llvm.sh", "tools/ci/install-smoke.sh"};
    static Set wanted, roles, documented;
    wanted.count = roles.count = documented.count = 0;
    for (size_t i = 0; i < COUNT(callers); i++)
        asked(callers[i], &wanted);
    add_once(&wanted, "apt bootstrap");
    for (size_t i = 0; i < entry_count; i++) {
        if (strcmp(entries[i].kind, "apt") != 0 && strcmp(entries[i].kind, "llvm") != 0)
            continue;
        char item[ITEM_ROOM];
        Host_Require(Com_Format(item, sizeof item, "%s %s", entries[i].kind, entries[i].role),
                     "the text fits its buffer");
        add_once(&roles, item);
    }
    for (size_t i = 0; i < wanted.count; i++)
        if (!has(&roles, wanted.items[i]))
            bad("role asked for but not listed: %s", wanted.items[i]);
    for (size_t i = 0; i < roles.count; i++)
        if (!has(&wanted, roles.items[i]))
            bad("role listed but never installed: %s", roles.items[i]);
    asked("docs/Building.md", &documented);
    if (documented.count == 0)
        bad("docs/Building.md does not install from %s", HELPER);
    for (size_t i = 0; i < documented.count; i++)
        if (!has(&roles, documented.items[i]))
            bad("docs/Building.md names an unknown role: %s", documented.items[i]);
}

/* 5. What each job must and must not install, resolved through the list. */

/** The packages the steps of one job install. */
static void job_packages(const char *path, const char *job, Set *out) {
    char head[ITEM_ROOM];
    Host_Require(Com_Format(head, sizeof head, "  %s:", job), "the text fits its buffer");
    static Set calls;
    calls.count = 0;
    out->count = 0;
    char *text = read_file(path, nullptr);
    char *at = text;
    bool on = false;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
        if (strcmp(line, head) == 0)
            on = true;
        else if (on && matches(JOB, line))
            break;
        else if (on)
            asked_line(line, &calls);
    }
    free(text);
    for (size_t i = 0; i < calls.count; i++) {
        char kind[ITEM_ROOM];
        const char *role = strchr(calls.items[i], ' ') + 1;
        copy(kind, sizeof kind, calls.items[i], (size_t)(role - 1 - calls.items[i]));
        resolve(kind, role, out);
    }
}

static void check_jobs(void) {
    static const struct {
        const char *path, *job;
        bool glslang, zlib, narrow;
        const char *needs[3], *why[3];
    } jobs[] = {
        {CI_WORKFLOW,
         "test",
         true,
         true,
         true,
         {"clang-tidy-23", "libclang-rt-23-dev", "mesa-vulkan-drivers"},
         {"tools/ci/tidy_gate.c", "tools/ci/sanitize-gate.sh", "the slice tests"}},
        {CI_WORKFLOW,
         "build-linux-arm64",
         false,
         true,
         true,
         {"libgles-dev:arm64", "qemu-user"},
         {"the OpenGL ES 2.0 device", "tools/ci/linux-arm64.sh"}},
        {RELEASE_WORKFLOW, "build-linux", true, true, true, {nullptr}, {nullptr}},
        {RELEASE_WORKFLOW,
         "build-linux-i386",
         true,
         true,
         false,
         {"xvfb", "mesa-vulkan-drivers:i386"},
         {"the X11 dialog test", "the install tests"}},
        {RELEASE_WORKFLOW, "build-windows", true, true, false, {nullptr}, {nullptr}},
        {RELEASE_WORKFLOW, "build-windows-x86", true, false, false, {nullptr}, {nullptr}},
    };
    char *shaders = read_file("cmake/shaders.cmake", nullptr);
    if (strstr(shaders, "find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)") == nullptr)
        bad("cmake/shaders.cmake no longer needs glslangValidator");
    free(shaders);
    static Set installed;
    for (size_t i = 0; i < COUNT(jobs); i++) {
        job_packages(jobs[i].path, jobs[i].job, &installed);
        if (jobs[i].glslang && !has(&installed, "glslang-tools"))
            bad("job %s does not install glslang-tools (glslangValidator, cmake/shaders.cmake)",
                jobs[i].job);
        if (jobs[i].zlib && !has(&installed, "zlib1g-dev"))
            bad("job %s does not install zlib1g-dev (the ROM fixture tool, cmake/install.cmake)",
                jobs[i].job);
        for (size_t n = 0; n < COUNT(jobs[i].needs) && jobs[i].needs[n] != nullptr; n++)
            if (!has(&installed, jobs[i].needs[n]))
                bad("job %s does not install %s (%s)", jobs[i].job, jobs[i].needs[n],
                    jobs[i].why[n]);
        for (size_t n = 0; jobs[i].narrow && n < installed.count; n++)
            if (matches(THIRTY_TWO_BIT, installed.items[n]))
                bad("job %s installs %s (32-bit packages in a 64-bit build)", jobs[i].job,
                    installed.items[n]);
    }
}

/* 6. Cruft that must not return: transitional names, a second compiler and unused packages. */
static void check_cruft(void) {
    static const char *const cruft[] = {
        "lsb-release",  "pkg-config",   "libfontconfig1-dev", "libgl1-mesa-dev", "gcc", "g++",
        "gcc-multilib", "g++-multilib", "build-essential",    "clang",           "lld", "llvm",
        "time",         "sudo"};
    for (size_t i = 0; i < entry_count; i++)
        for (size_t n = 0; n < COUNT(cruft); n++)
            if (strcmp(entries[i].kind, "apt") == 0 && strcmp(entries[i].item, cruft[n]) == 0)
                bad("%s: %s is cruft", LIST, cruft[n]);
}

/* 7. The toolchain pins match every file that repeats them. */

static const char *toolchain(const char *name) {
    const char *version = pin("toolchain", name);
    if (version == nullptr)
        bad("%s: no %s toolchain pin", LIST, name);
    return version == nullptr ? "(unpinned)" : version;
}

static void same(const char *path, const char *head, const char *version, const char *tail) {
    char expected[ITEM_ROOM];
    Host_Require(Com_Format(expected, sizeof expected, "%s%s%s", head, version, tail),
                 "the text fits its buffer");
    char *text = read_file(path, nullptr);
    if (strstr(text, expected) == nullptr)
        bad("%s: does not say %s, the pin of %s", path, expected, LIST);
    free(text);
}

/** Every "PREFIX/x" or "PREFIX;x" of the file names the version, and at least one does. */
static void one_version(const char *path, const char *prefix, const char *version) {
    char expression[ITEM_ROOM];
    Host_Require(Com_Format(expression, sizeof expression, "%s[;/][a-z]*-?[0-9][0-9.]*", prefix),
                 "the text fits its buffer");
    regex_t pattern;
    Host_Require(regcomp(&pattern, expression, REG_EXTENDED) == 0, expression);
    char *text = read_file(path, nullptr);
    char *at = text;
    size_t named = 0;
    bool other = false;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
        regmatch_t found;
        for (const char *rest = line; regexec(&pattern, rest, 1, &found, 0) == 0;
             rest += found.rm_eo) {
            char match[ITEM_ROOM];
            group(rest, &found, match);
            const char *value = match + strlen(prefix) + 1;
            named++;
            if (strcmp(value, version) != 0) {
                bad("%s: %s is %s but %s pins %s", path, prefix, value, LIST, version);
                other = true;
            }
        }
    }
    if (named == 0 && !other)
        bad("%s: names no %s, but %s pins %s", path, prefix, LIST, version);
    regfree(&pattern);
    free(text);
}

static void check_pins(void) {
    const char *llvm = toolchain("llvm");
    same("CMakeLists.txt", "set(RAGE_REQUIRED_CLANG_MAJOR ", llvm, "");
    same("tools/ci/install-llvm.sh", "version=", llvm, "");
    same("tools/ci/require-llvm.sh", "RAGE_LLVM_MAJOR=", llvm, "");
    same("packaging/android/android_build.c", "#define LLVM_MAJOR \"", llvm, "\"");
    same("cmake/toolchains/android-ndk.cmake", "set(RAGE_ANDROID_LLVM_MAJOR ", llvm, ")");
    const char *ndk = toolchain("android-ndk");
    same("packaging/android/android_build.c", "#define NDK_REVISION \"", ndk, "\"");
    same("cmake/toolchains/android-ndk.cmake", "set(RAGE_ANDROID_NDK_REVISION ", ndk, ")");
    const char *platform = toolchain("android-platform");
    const char *tools = toolchain("android-build-tools");
    static const char *const builders[] = {RELEASE_WORKFLOW, "tools/ci/android.sh"};
    for (size_t i = 0; i < COUNT(builders); i++) {
        one_version(builders[i], "ndk", ndk);
        one_version(builders[i], "platforms", platform);
        one_version(builders[i], "build-tools", tools);
    }
    char key[ITEM_ROOM];
    Host_Require(
        Com_Format(key, sizeof key, "%s-bt%s-ndk%s",
                   starts_with(platform, "android-") ? platform + strlen("android-") : platform,
                   tools, ndk),
        "the text fits its buffer");
    same(RELEASE_WORKFLOW, "key: android-sdk-v1-p", key, "");
}

/* 8. The source pins match CMake, both ways. MoTech keeps its pin in two variables. */
static void check_sources(void) {
    static const char *const files[] = {"cmake/deps.cmake", "cmake/sdl3.cmake",
                                        "cmake/shaders.cmake", "cmake/install.cmake",
                                        "cmake/moa.cmake", "CMakeLists.txt"};
    static Set built, pinned;
    built.count = pinned.count = 0;
    regmatch_t found[GROUPS];
    for (size_t i = 0; i < COUNT(files); i++) {
        char *text = read_file(files[i], nullptr);
        char *at = text;
        for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
            if (regexec(&patterns[CMAKE_DEP], line, GROUPS, found, 0) != 0)
                continue;
            char name[ITEM_ROOM], url[ITEM_ROOM], commit[ITEM_ROOM], item[ITEM_ROOM];
            group(line, &found[1], name);
            group(line, &found[2], url);
            group(line, &found[3], commit);
            Host_Require(Com_Format(item, sizeof item, "%s=%s@%s", name, url, commit),
                         "the text fits its buffer");
            add(&built, item);
        }
        free(text);
    }
    char url[ITEM_ROOM] = "", tag[ITEM_ROOM] = "", item[ITEM_ROOM];
    char *text = read_file("cmake/motech.cmake", nullptr);
    char *at = text;
    for (char *line = next_line(&at); line != nullptr; line = next_line(&at)) {
        if (regexec(&patterns[MOTECH_URL], line, GROUPS, found, 0) == 0)
            group(line, &found[1], url);
        if (regexec(&patterns[MOTECH_TAG], line, GROUPS, found, 0) == 0)
            group(line, &found[1], tag);
    }
    free(text);
    Host_Require(Com_Format(item, sizeof item, "MoTech=%s@%s", url, tag),
                 "the text fits its buffer");
    add(&built, item);
    for (size_t i = 0; i < entry_count; i++)
        if (strcmp(entries[i].kind, "dep") == 0)
            add(&pinned, entries[i].item);
    for (size_t i = 0; i < built.count; i++)
        if (!has(&pinned, built.items[i]))
            bad("CMake pins a source %s does not: %s", LIST, built.items[i]);
    for (size_t i = 0; i < pinned.count; i++)
        if (!has(&built, pinned.items[i]))
            bad("%s pins a source CMake does not: %s", LIST, pinned.items[i]);
}

static void check_checkout(void) {
    if (!parse_list())
        return;
    static Set first;
    first.count = 0;
    resolve("apt", "bootstrap", &first);
    if (first.count == 0)
        return;
    char bootstrap[4096];
    size_t used = 0;
    for (size_t i = 0; i < first.count; i++) {
        Host_Require(Com_Format(bootstrap + used, sizeof bootstrap - used, "%s ", first.items[i]),
                     "the text fits its buffer");
        used += strlen(bootstrap + used);
    }
    if (walk("", bootstrap) == 0)
        bad("no script or workflow was found to check");
    check_bootstrap(CI_WORKFLOW, bootstrap);
    check_bootstrap(RELEASE_WORKFLOW, bootstrap);
    check_bootstrap(WIKI_WORKFLOW, bootstrap);
    check_roles();
    check_jobs();
    check_cruft();
    check_pins();
    check_sources();
}

int main(int argc, char **argv) {
    if (argc != 2) {
        (void)fputs("usage: requirements_check ROOT\n", stderr);
        return USAGE;
    }
    Host_Require(chdir(argv[1]) == 0, "the checkout opens");
    for (int i = 0; i < PATTERNS; i++)
        Host_Require(regcomp(&patterns[i], expressions[i], REG_EXTENDED) == 0, expressions[i]);
    entry_count = 0;
    findings = 0;
    check_checkout();
    for (int i = 0; i < PATTERNS; i++)
        regfree(&patterns[i]);
    if (findings != 0)
        return EXIT_FAILURE;
    (void)puts("requirements: ok");
    return EXIT_SUCCESS;
}
