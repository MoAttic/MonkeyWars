/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The compiler gate over a faked compiler. The Host_Run linked here answers each case, so no program
 * starts. */
#include "tool_test.h"

#define main rw_game_gate_main
#include "rw_game_gate.c"
#undef main

static const char *const refusals[] = {nullptr,
                                       "pointer-to-int-cast",
                                       "void-pointer-to-int-cast",
                                       "int-to-pointer-cast",
                                       "int-to-void-pointer-cast",
                                       "unsequenced",
                                       "null-dereference",
                                       "unused-result",
                                       "pointer-to-int-cast",
                                       "pointer-to-int-cast"};
static int silent;       /* the defect case that compiles */
static int unnamed;      /* the defect case refused for another reason */
static bool broken;      /* the clean case fails */
static unsigned cases;   /* one bit for each case compiled */
static char first[1024]; /* the words of the first command */

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(out != nullptr && errors != nullptr, "both streams are kept");
    int count = 0;
    while (arguments[count] != nullptr)
        count++;
    const int number = atoi(arguments[count - 1] + strlen("-DGATE_CASE="));
    Test_Check(number >= 0 && number < 10, "a known case");
    if (cases == 0) {
        size_t used = 0;
        for (int i = 0; i < count; i++) {
            Test_Check(Com_Format(first + used, sizeof first - used, "[%s]", arguments[i]), "fits");
            used += strlen(first + used);
        }
    }
    cases |= 1u << (unsigned)number;
    if (number == 0)
        return !broken;
    if (number == silent)
        return true;
    Test_Check(fprintf(errors, "error: [-Werror,-W%s]\n",
                       number == unnamed ? "other" : refusals[number]) > 0,
               "a refusal is written");
    return false;
}

static int gate(const char *pointer, const char *windows, const char **said) {
    char flags[] = "flags=-g  \"-DNAME=a b\"", options[] = "options=-Werror=unused-result|-Wall";
    char pointers[16], system[16];
    Test_Check(Com_Format(pointers, sizeof pointers, "pointer=%s", pointer) &&
                   Com_Format(system, sizeof system, "windows=%s", windows),
               "fits");
    char *argv[] = {(char *)"rw_game_gate", (char *)"compiler=cc", (char *)"id=Clang",
                    (char *)"target=x-y",   flags,                 options,
                    pointers,               system,                (char *)"source=gate.c",
                    (char *)"object=gate.o", nullptr};
    int status = 0;
    cases = 0;
    *said = tool_test_errors(rw_game_gate_main, 10, argv, "said", &status);
    return status;
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    const char *said = nullptr;

    Test_Check(gate("8", "0", &said) == 0 && cases == 0x2ffu, "the eight cases and the 64 bit one");
    Test_Check(strcmp(first, "[cc][--target=x-y][-g][-DNAME=a b][-std=c23][-O2]"
                             "[-Werror=unused-result][-Wall][-c][gate.c][-o][gate.o][-DGATE_CASE=0]") ==
                   0,
               "the command holds the flags and options of rw_game");
    Test_Check(gate("8", "1", &said) == 0 && cases == 0x3ffu, "Windows adds its case");
    Test_Check(gate("4", "1", &said) == 0 && cases == 0x0ffu, "32 bit has no wide case");

    broken = true;
    Test_Check(gate("8", "0", &said) != 0 && strstr(said, "clean case does not compile"), "clean");
    broken = false;
    silent = 6;
    Test_Check(gate("8", "0", &said) != 0 && strstr(said, "case 6 compiles"), "a silenced warning");
    silent = 0;
    unnamed = 3;
    Test_Check(gate("8", "0", &said) != 0 && strstr(said, "case 3 fails without"), "another error");

    char *short_of[] = {(char *)"rw_game_gate", (char *)"compiler=cc", nullptr};
    int status = 0;
    said = tool_test_errors(rw_game_gate_main, 2, short_of, "said", &status);
    Test_Check(status == 2 && strstr(said, "id is required"), "every value is required");
    return 0;
}
