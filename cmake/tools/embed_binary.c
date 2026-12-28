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

/* What one run embeds. */
typedef struct {
    const char *input;
    const char *output;
    const char *symbol;
    bool shader;
} Job;

static bool usage(void) {
    (void)fprintf(stderr, "usage: embed_binary --input FILE --output FILE --symbol NAME [--shader]\n");
    return false;
}

static bool read_options(int argc, char **argv, Job *job) {
    const struct {
        const char *flag;
        const char **value;
    } options[] = {{"--input", &job->input}, {"--output", &job->output}, {"--symbol", &job->symbol}};
    const size_t count = sizeof options / sizeof options[0];
    for (int i = 1; i < argc; ++i) {
        size_t k = 0;
        while (k < count && strcmp(argv[i], options[k].flag) != 0) {
            ++k;
        }
        if (k < count && i + 1 < argc) {
            *options[k].value = argv[++i];
        } else if (strcmp(argv[i], "--shader") == 0) {
            job->shader = true;
        } else {
            return usage();
        }
    }
    bool complete = job->input && job->output && job->symbol;
    return complete || usage();
}

static bool failed_on(const char *what, const char *path) {
    (void)fprintf(stderr, "embed_binary: %s %s\n", what, path);
    return false;
}

/* Reads an open file to its end into a new buffer, which the caller frees in any case. */
static bool read_bytes(FILE *in, const char *path, unsigned char **buf, size_t *size) {
    if (fseek(in, 0, SEEK_END) != 0) {
        return failed_on("fseek failed on", path);
    }
    long len = ftell(in);
    if (len < 0) {
        return failed_on("ftell failed on", path);
    }
    if (fseek(in, 0, SEEK_SET) != 0) {
        return failed_on("fseek failed on", path);
    }
    *size = (size_t)len;
    *buf = malloc(*size + 1u);
    if (!*buf) {
        (void)fprintf(stderr, "embed_binary: out of memory\n");
        return false;
    }
    return fread(*buf, 1, *size, in) == *size || failed_on("short read on", path);
}

/* Tells whether the file may be embedded: a shader that is DXIL must be signed. */
static bool accepted(const Job *job, const unsigned char *buf, size_t len) {
    size_t length = strlen(job->input);
    if (!job->shader || length < 5u || strcmp(job->input + length - 5u, ".dxil") != 0) {
        return true;
    }
    const char *refusal = dxil_refusal(buf, len);
    if (refusal) {
        (void)fprintf(stderr, "embed_binary: %s %s\n", job->input, refusal);
    }
    return !refusal;
}

/* Writes the C file under a name of its own and moves it into place whole. */
static bool write_output(const Job *job, const char *tmp_path, const unsigned char *buf, size_t len) {
    FILE *out = fopen(tmp_path, "wb");
    if (!out) {
        (void)fprintf(stderr, "embed_binary: cannot create %s: %s\n", tmp_path, strerror(errno));
        return false;
    }
    if (job->shader) {
        write_shader(out, job->symbol, buf, len);
    } else {
        write_asset(out, job->input, job->symbol, buf, len);
    }
    bool written = !ferror(out);
    if (fclose(out) != 0) {
        written = false;
    }
    if (!written) {
        (void)failed_on("write failed for", tmp_path);
    } else if (rename(tmp_path, job->output) != 0) {
        (void)fprintf(stderr, "embed_binary: rename %s -> %s failed: %s\n", tmp_path, job->output, strerror(errno));
        written = false;
    }
    if (!written) {
        remove(tmp_path);
    }
    return written;
}

static bool write_unit(const Job *job, const unsigned char *buf, size_t len) {
    if (!accepted(job, buf, len)) {
        return false;
    }
    size_t tmp_cap = strlen(job->output) + 64u;
    char *tmp_path = malloc(tmp_cap);
    if (!tmp_path) {
        return false;
    }
    snprintf(tmp_path, tmp_cap, "%s.%ld.tmp", job->output, (long)getpid());
    bool written = write_output(job, tmp_path, buf, len);
    free(tmp_path);
    return written;
}

int main(int argc, char **argv) {
    Job job = {0};
    if (!read_options(argc, argv, &job)) {
        return 2;
    }
    FILE *in = fopen(job.input, "rb");
    if (!in) {
        (void)fprintf(stderr, "embed_binary: cannot open %s: %s\n", job.input, strerror(errno));
        return 1;
    }
    unsigned char *buf = NULL;
    size_t len = 0;
    bool done = read_bytes(in, job.input, &buf, &len);
    fclose(in);
    done = done && write_unit(&job, buf, len);
    free(buf);
    return done ? 0 : 1;
}
