/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Embeds a binary asset into a C translation unit as a const byte array and size. With --shader it writes the aligned
 * array a shader header holds, and refuses DXIL that Direct3D 12 would refuse when the game starts. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

/* A container is "DXBC" and then the sixteen signature bytes, which DXC leaves zero when its signer is missing. A
 * shorter file reads as zeros past its end. */
static const char *dxil_refusal(const unsigned char *bytes, size_t length) {
    if (length < 4u || memcmp(bytes, "DXBC", 4) != 0) {
        return "is not a DXIL container";
    }
    for (size_t at = 4u; at < 20u && at < length; ++at) {
        if (bytes[at] != 0) {
            return NULL;
        }
    }
    return "is unsigned DXIL, which Direct3D 12 refuses";
}

static void write_shader(FILE *out, const char *symbol, const unsigned char *buf, size_t len) {
    (void)fprintf(out, "/* Generated shader bytes. */\nalignas(4) static const unsigned char %s[] = {", symbol);
    for (size_t at = 0; at < len; ++at) {
        (void)fprintf(out, "0x%02x,", buf[at]);
    }
    (void)fputs("};\n", out);
}

static void write_asset(FILE *out, const char *input, const char *symbol, const unsigned char *buf, size_t len) {
    (void)fprintf(out, "/* SPDX-License-Identifier: GPL-3.0-or-later */\n");
    (void)fprintf(out, "/* Generated from %s; do not edit by hand. */\n", base_name(input));
    (void)fprintf(out, "#include <stddef.h>\n");
    (void)fprintf(out, "#include <stdint.h>\n\n");
    (void)fprintf(out, "const uint8_t %s_data[] = {\n", symbol);

    for (size_t off = 0; off < len; off += 16u) {
        (void)fputs("    ", out);
        size_t end = off + 16u < len ? off + 16u : len;
        for (size_t j = off; j < end; ++j) {
            if (j > off) {
                (void)fputs(", ", out);
            }
            (void)fprintf(out, "0x%02x", buf[j]);
        }
        (void)fputs(",\n", out);
    }
    if (len == 0) {
        (void)fputs("    0x00,\n", out);
    }
    (void)fprintf(out, "};\n");
    (void)fprintf(out, "const size_t %s_size = %zuu;\n", symbol, len);
}

int main(int argc, char **argv) {
    const char *input = NULL;
    const char *output = NULL;
    const char *symbol = NULL;
    bool shader = false;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--input") == 0 && i + 1 < argc) {
            input = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output = argv[++i];
        } else if (strcmp(argv[i], "--symbol") == 0 && i + 1 < argc) {
            symbol = argv[++i];
        } else if (strcmp(argv[i], "--shader") == 0) {
            shader = true;
        } else {
            (void)fprintf(stderr, "usage: embed_binary --input FILE --output FILE --symbol NAME [--shader]\n");
            return 2;
        }
    }
    if (!input || !output || !symbol) {
        (void)fprintf(stderr, "usage: embed_binary --input FILE --output FILE --symbol NAME [--shader]\n");
        return 2;
    }

    FILE *in = fopen(input, "rb");
    if (!in) {
        (void)fprintf(stderr, "embed_binary: cannot open %s: %s\n", input, strerror(errno));
        return 1;
    }
    if (fseek(in, 0, SEEK_END) != 0) {
        (void)fprintf(stderr, "embed_binary: fseek failed on %s\n", input);
        fclose(in);
        return 1;
    }
    long len = ftell(in);
    if (len < 0) {
        (void)fprintf(stderr, "embed_binary: ftell failed on %s\n", input);
        fclose(in);
        return 1;
    }
    if (fseek(in, 0, SEEK_SET) != 0) {
        (void)fprintf(stderr, "embed_binary: fseek failed on %s\n", input);
        fclose(in);
        return 1;
    }

    unsigned char *buf = malloc((size_t)len + 1u);
    if (!buf) {
        (void)fprintf(stderr, "embed_binary: out of memory\n");
        fclose(in);
        return 1;
    }
    if (len > 0 && fread(buf, 1, (size_t)len, in) != (size_t)len) {
        (void)fprintf(stderr, "embed_binary: short read on %s\n", input);
        free(buf);
        fclose(in);
        return 1;
    }
    fclose(in);

    size_t input_len = strlen(input);
    if (shader && input_len >= 5u && strcmp(input + input_len - 5u, ".dxil") == 0) {
        const char *refusal = dxil_refusal(buf, (size_t)len);
        if (refusal) {
            (void)fprintf(stderr, "embed_binary: %s %s\n", input, refusal);
            free(buf);
            return 1;
        }
    }

    size_t tmp_cap = strlen(output) + 64u;
    char *tmp_path = malloc(tmp_cap);
    if (!tmp_path) {
        free(buf);
        return 1;
    }
    snprintf(tmp_path, tmp_cap, "%s.%ld.tmp", output, (long)getpid());

    FILE *out = fopen(tmp_path, "wb");
    if (!out) {
        (void)fprintf(stderr, "embed_binary: cannot create %s: %s\n", tmp_path, strerror(errno));
        free(tmp_path);
        free(buf);
        return 1;
    }

    if (shader) {
        write_shader(out, symbol, buf, (size_t)len);
    } else {
        write_asset(out, input, symbol, buf, (size_t)len);
    }

    int write_failed = ferror(out);
    if (fclose(out) != 0) {
        write_failed = 1;
    }
    if (write_failed) {
        (void)fprintf(stderr, "embed_binary: write failed for %s\n", tmp_path);
        remove(tmp_path);
        free(tmp_path);
        free(buf);
        return 1;
    }
    if (rename(tmp_path, output) != 0) {
        (void)fprintf(stderr, "embed_binary: rename %s -> %s failed: %s\n", tmp_path, output, strerror(errno));
        remove(tmp_path);
        free(tmp_path);
        free(buf);
        return 1;
    }

    free(tmp_path);
    free(buf);
    return 0;
}
