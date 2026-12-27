/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The embedding tool takes signed DXIL and any other shader file, and refuses DXIL that Direct3D 12
 * would refuse at run time. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#include <unistd.h>

#define main embed_binary_main
#include "embed_binary.c"
#undef main

static int embed(const char *input, const char *output, bool shader) {
    char *argv[] = {(char *)"embed_binary", (char *)"--input",  (char *)input,
                    (char *)"--output",     (char *)output,     (char *)"--symbol",
                    (char *)"blob",         (char *)"--shader", nullptr};
    return embed_binary_main(shader ? 8 : 7, argv);
}

/** Embeds the bytes as a shader, and checks that only an accepted file leaves a header. */
static void shader(const char *name, const void *bytes, size_t length, bool taken) {
    char output[64];
    Test_Check(Com_Format(output, sizeof output, "%s.h", name), "the text fits its buffer");
    Test_Check(remove(output) == 0 || errno == ENOENT, "the file is removed");
    tool_test_write(name, bytes, length);
    Test_Check((embed(name, output, true) == 0) == taken, name);
    Test_Check((access(output, F_OK) == 0) == taken, name);
}

static void holds(const char *path, const char *text) {
    char content[512] = {0};
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    Test_Check(fread(content, 1, sizeof content - 1, file) > 0 && fclose(file) == 0, path);
    Test_Check(strstr(content, text) != nullptr, text);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");

    static const unsigned char signed_dxil[] = "DXBC\1\1\1\1\1\1\1\1\1\1\1\1\1\1\1\1body";
    static const unsigned char unsigned_dxil[20] = {'D', 'X', 'B', 'C'};
    shader("signed.dxil", signed_dxil, sizeof signed_dxil - 1, true);
    shader("plain.spv", "body", 4, true);
    holds("plain.spv.h",
          "alignas(4) static const unsigned char blob[] = {0x62,0x6f,0x64,0x79,};\n");
    shader("other.dxil", "not a container at all", 22, false);
    shader("short.dxil", "DXBC", 4, false);
    shader("unsigned.dxil", unsigned_dxil, sizeof unsigned_dxil, false);

    tool_test_text("payload", "ABC");
    Test_Check(remove("payload.c") == 0 || errno == ENOENT,
               "the file is removed"); /* an earlier run's output must not stand in for this one */
    Test_Check(embed("payload", "payload.c", false) == 0, "an asset embeds");
    holds(
        "payload.c",
        "const uint8_t blob_data[] = {\n    0x41, 0x42, 0x43,\n};\nconst size_t blob_size = 3u;\n");
    return EXIT_SUCCESS;
}
