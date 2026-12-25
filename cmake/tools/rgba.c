/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <png.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    png_image image = {.version = PNG_IMAGE_VERSION};
    if (!png_image_begin_read_from_file(&image, argv[1])) {
        (void)fprintf(stderr, "%s: %s\n", argv[1], image.message);
        return 1;
    }
    image.format = PNG_FORMAT_RGBA;
    size_t size = PNG_IMAGE_SIZE(image);
    unsigned char *rgba = malloc(size);
    if (!rgba || !png_image_finish_read(&image, NULL, rgba, 0, NULL)) {
        (void)fprintf(stderr, "%s: %s\n", argv[1], image.message);
        return 1;
    }
    FILE *out = fopen(argv[2], "ab");
    if (!out) {
        perror(argv[2]);
        return 1;
    }
    (void)fprintf(out, "static const uint8_t k_%s[%zu] = {\n", argv[3], size);
    for (size_t i = 0; i < size; i++) {
        if (i % 24 == 0) (void)fputs("    ", out);
        (void)fprintf(out, "%u,", rgba[i]);
        if (i % 24 == 23 || i + 1 == size) (void)fputc('\n', out);
    }
    free(rgba);
    (void)fputs("};\n\n", out);
    if (ferror(out) || fclose(out)) return 1;
    png_image_free(&image);
    /* The caller reads the size from stdout. */
    if (printf("%u;%u", image.width, image.height) < 0 || fflush(stdout)) return 1;
    return 0;
}
