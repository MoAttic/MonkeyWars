/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The compiler gate of rw_game: tests/fixtures/rw_game_gate.c compiles with the options of rw_game in
 * its clean case, and every defect case is refused by the named -Werror flag. A switch that silences
 * warnings stops the build.
 *
 *   rw_game_gate compiler=<cc> id=<compiler id> target=<triple or empty> flags=<CMAKE_C_FLAGS>
 *                options=<options of rw_game, joined by |> pointer=<bytes> windows=<0|1>
 *                source=<fixture> object=<scratch object> */
#include "host_checked.h"
#include "host_run.h"

#include <string.h>
#include <unistd.h>

enum { WORDS = 512, SAID = 65536 };

enum { COMPILER, ID, TARGET, FLAGS, OPTIONS, POINTER, WINDOWS, SOURCE, OBJECT, KEYS };
static const char *const keys[KEYS] = {"compiler", "id",      "target", "flags",  "options",
                                       "pointer",  "windows", "source", "object"};

static char *value[KEYS];
static char *command[WORDS];
static int length;

static void word(char *text) {
    if (*text == '\0')
        return;
    Host_Require(length < WORDS - 2, "the command fits");
    command[length++] = text;
}

/** Splits text in place at each separator that stands outside quotes, and takes the quotes off. */
static void split(char *text, char separator) {
    char *out = text, *start = text;
    char quote = '\0';
    for (const char *at = text; *at != '\0'; at++) {
        if (quote != '\0' ? *at == quote : (*at == '"' || *at == '\'')) {
            quote = quote != '\0' ? '\0' : *at;
        } else if (quote == '\0' && *at == separator) {
            *out++ = '\0';
            word(start);
            start = out;
        } else {
            *out++ = *at;
        }
    }
    *out = '\0';
    word(start);
}

/** Compiles one case, which the named diagnostic must refuse. NULL names the clean case. */
static bool gate_case(int number, const char *diagnostic) {
    char define[32];
    Host_Require(Com_Format(define, sizeof define, "-DGATE_CASE=%d", number), "a define fits");
    command[length] = define;
    command[length + 1] = nullptr;
    FILE *errors = tmpfile(), *out = tmpfile();
    Host_Require(errors != nullptr && out != nullptr, "the output files open");
    const bool compiled = Host_Run(command, out, errors);
    static char said[SAID];
    Host_Require(fseek(errors, 0, SEEK_SET) == 0, "the errors rewind");
    said[fread(said, 1, sizeof said - 1, errors)] = '\0';
    Host_Require(fclose(errors) == 0 && fclose(out) == 0, "the output files close");
    if (diagnostic == nullptr) {
        if (compiled)
            return true;
        (void)fprintf(stderr, "rw_game gate: the clean case does not compile\n%s", said);
        return false;
    }
    if (compiled) {
        (void)fprintf(stderr, "rw_game gate: case %d compiles, -Werror=%s is not active\n%s", number,
                      diagnostic, said);
        return false;
    }
    char gcc[64], clang[64];
    Host_Require(Com_Format(gcc, sizeof gcc, "-Werror=%s", diagnostic) &&
                     Com_Format(clang, sizeof clang, "-Werror,-W%s", diagnostic),
                 "a flag fits");
    if (strstr(said, gcc) != nullptr || strstr(said, clang) != nullptr)
        return true;
    (void)fprintf(stderr, "rw_game gate: case %d fails without -Werror=%s\n%s", number, diagnostic,
                  said);
    return false;
}

int main(int argc, char **argv) {
    for (int key = 0; key < KEYS; key++)
        value[key] = nullptr;
    for (int i = 1; i < argc; i++) {
        char *equals = strchr(argv[i], '=');
        for (int key = 0; equals != nullptr && key < KEYS; key++)
            if ((size_t)(equals - argv[i]) == strlen(keys[key]) &&
                strncmp(argv[i], keys[key], strlen(keys[key])) == 0)
                value[key] = equals + 1;
    }
    for (int key = 0; key < KEYS; key++) {
        if (value[key] == nullptr || (*value[key] == '\0' && key != TARGET && key != FLAGS)) {
            (void)fprintf(stderr, "rw_game gate: %s is required\n", keys[key]);
            return 2;
        }
    }
    length = 0;
    word(value[COMPILER]);
    static char target[256];
    if (*value[TARGET] != '\0') {
        Host_Require(Com_Format(target, sizeof target, "--target=%s", value[TARGET]), "a target fits");
        word(target);
    }
    split(value[FLAGS], ' ');
    /* GCC finds a null dereference only when it optimizes, so the object is really built. */
    word((char *)"-std=c23");
    word((char *)"-O2");
    split(value[OPTIONS], '|');
    word((char *)"-c");
    word(value[SOURCE]);
    word((char *)"-o");
    word(value[OBJECT]);

    const bool gcc = strcmp(value[ID], "GNU") == 0;
    const bool wide = strcmp(value[POINTER], "8") == 0;
    const char *from_void = "void-pointer-to-int-cast", *to_void = "int-to-void-pointer-cast";
    const char *unsequenced = "unsequenced";
    if (gcc) {
        from_void = "pointer-to-int-cast";
        to_void = "int-to-pointer-cast";
        unsequenced = "sequence-point";
    }
    bool held = gate_case(0, nullptr) && gate_case(1, "pointer-to-int-cast") &&
                gate_case(2, from_void) &&
                gate_case(3, "int-to-pointer-cast") &&
                gate_case(4, to_void) &&
                gate_case(5, unsequenced) &&
                gate_case(6, "null-dereference") && gate_case(7, "unused-result");
    if (held && wide)
        held = gate_case(9, "pointer-to-int-cast");
    if (held && wide && strcmp(value[WINDOWS], "1") == 0)
        held = gate_case(8, "pointer-to-int-cast");
    (void)unlink(value[OBJECT]);
    return held ? EXIT_SUCCESS : EXIT_FAILURE;
}
