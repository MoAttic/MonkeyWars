/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Embeds a binary asset into a C translation unit as a const byte array and size. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

int main(int argc, char **argv) {
    const char *input = NULL;
    const char *output = NULL;
    const char *symbol = NULL;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--input") == 0 && i + 1 < argc) {
            input = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output = argv[++i];
        } else if (strcmp(argv[i], "--symbol") == 0 && i + 1 < argc) {
            symbol = argv[++i];
        } else {
            fprintf(stderr, "usage: embed_binary --input FILE --output FILE --symbol NAME\n");
            return 2;
        }
    }
    if (!input || !output || !symbol) {
        fprintf(stderr, "usage: embed_binary --input FILE --output FILE --symbol NAME\n");
        return 2;
    }

    FILE *in = fopen(input, "rb");
    if (!in) {
        fprintf(stderr, "embed_binary: cannot open %s: %s\n", input, strerror(errno));
        return 1;
    }
    if (fseek(in, 0, SEEK_END) != 0) {
        fprintf(stderr, "embed_binary: fseek failed on %s\n", input);
        fclose(in);
        return 1;
    }
    long len = ftell(in);
    if (len < 0) {
        fprintf(stderr, "embed_binary: ftell failed on %s\n", input);
        fclose(in);
        return 1;
    }
    rewind(in);

    unsigned char *buf = malloc((size_t)len + 1u);
    if (!buf) {
        fprintf(stderr, "embed_binary: out of memory\n");
        fclose(in);
        return 1;
    }
    if (len > 0 && fread(buf, 1, (size_t)len, in) != (size_t)len) {
        fprintf(stderr, "embed_binary: short read on %s\n", input);
        free(buf);
        fclose(in);
        return 1;
    }
    fclose(in);

    size_t tmp_cap = strlen(output) + 64u;
    char *tmp_path = malloc(tmp_cap);
    if (!tmp_path) {
        free(buf);
        return 1;
    }
    snprintf(tmp_path, tmp_cap, "%s.%ld.tmp", output, (long)getpid());

    FILE *out = fopen(tmp_path, "wb");
    if (!out) {
        fprintf(stderr, "embed_binary: cannot create %s: %s\n", tmp_path, strerror(errno));
        free(tmp_path);
        free(buf);
        return 1;
    }

    fprintf(out, "/* SPDX-License-Identifier: GPL-3.0-or-later */\n");
    fprintf(out, "/* Generated from %s; do not edit by hand. */\n", base_name(input));
    fprintf(out, "#include <stddef.h>\n");
    fprintf(out, "#include <stdint.h>\n\n");
    fprintf(out, "const uint8_t %s_data[] = {\n", symbol);

    for (size_t off = 0; off < (size_t)len; off += 16u) {
        fputs("    ", out);
        size_t end = off + 16u < (size_t)len ? off + 16u : (size_t)len;
        for (size_t j = off; j < end; ++j) {
            if (j > off) {
                fputs(", ", out);
            }
            fprintf(out, "0x%02x", buf[j]);
        }
        fputs(",\n", out);
    }
    if (len == 0) {
        fputs("    0x00,\n", out);
    }
    fprintf(out, "};\n");
    fprintf(out, "const size_t %s_size = %zuu;\n", symbol, (size_t)len);

    if (ferror(out) || fclose(out) != 0) {
        fprintf(stderr, "embed_binary: write failed for %s\n", tmp_path);
        remove(tmp_path);
        free(tmp_path);
        free(buf);
        return 1;
    }
    if (rename(tmp_path, output) != 0) {
        fprintf(stderr, "embed_binary: rename %s -> %s failed: %s\n", tmp_path, output, strerror(errno));
        remove(tmp_path);
        free(tmp_path);
        free(buf);
        return 1;
    }

    free(tmp_path);
    free(buf);
    return 0;
}
