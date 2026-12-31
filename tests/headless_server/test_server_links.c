/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Reads the ELF file of monkeywars_server: the shared libraries it needs are the C library,
 * its math library and the loader alone, and no function that opens a window, a GPU or a sound device is in it, not
 * even one that would load its library by name.
 */
#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_check.h"

#if UINTPTR_MAX > UINT32_MAX
typedef Elf64_Ehdr ElfHeader;
typedef Elf64_Shdr ElfSection;
typedef Elf64_Dyn ElfDynamic;
typedef Elf64_Sym ElfSymbol;
enum { ELF_CLASS = ELFCLASS64 };
#else
typedef Elf32_Ehdr ElfHeader;
typedef Elf32_Shdr ElfSection;
typedef Elf32_Dyn ElfDynamic;
typedef Elf32_Sym ElfSymbol;
enum { ELF_CLASS = ELFCLASS32 };
#endif

/* This test and the server are built with the same sanitizer options, and clang links libresolv into every program
 * that carries the AddressSanitizer runtime. A program without that runtime may not need it. */
#if __has_feature(address_sanitizer)
#define SANITIZER_RUNTIME_NEEDS "libresolv.so.",
#else
#define SANITIZER_RUNTIME_NEEDS
#endif

/** What the program may need at run time. */
static const char *const allowed[] = {SANITIZER_RUNTIME_NEEDS "libc.so.", "libm.so.", "ld-linux"};

/** The starts of names that belong to a window, a GPU or a sound device. */
static const char *const banned[] = {
    "SDL_CreateWindow", "SDL_VideoInit", "SDL_InitSubSystem", "SDL_OpenAudioDevice",
    "SDL_CreateGPU",    "SDL_GL_",       "SDL_Vulkan_",       "X11_",
    "Wayland_",         "wl_",           "vkCreate",          "PIPEWIRE_",
    "PULSEAUDIO_",      "ALSA_",         "Sys_VideoInit",     "Sys_GpuDevice",
    "UI_Draw",          "S_OutOpen",     "IN_SdlEvent"};

typedef struct File {
    unsigned char *bytes;
    size_t size;
} File;

/**
 * Reads a file whole.
 * @param path Its path.
 * @return The bytes.
 */
static File read_file(const char *path) {
    FILE *stream = fopen(path, "rb");
    Test_Check(stream != nullptr, "the program opens");
    Test_Check(fseek(stream, 0, SEEK_END) == 0, "the program has an end");
    const long size = ftell(stream);
    Test_Check(size > (long)sizeof(ElfHeader) && fseek(stream, 0, SEEK_SET) == 0,
               "the program holds an ELF header");
    uint8_t *const bytes = malloc((size_t)size);
    Test_Check(bytes && fread(bytes, 1, (size_t)size, stream) == (size_t)size,
               "the program reads");
    File file = {.bytes = bytes, .size = (size_t)size};
    Test_Check(fclose(stream) == 0, "the program closes");
    return file;
}

/**
 * Reads one entry of a section of records.
 * @param file The file.
 * @param section The section.
 * @param index Place of the entry.
 * @param out Receives it.
 * @param size Its size.
 */
static void read_entry(const File *file, const ElfSection *section, size_t index, void *out,
                       size_t size) {
    const size_t offset = (size_t)section->sh_offset + index * size;
    Test_Check(offset + size <= file->size, "a record lies inside the file");
    memcpy(out, file->bytes + offset, size);
}

/**
 * Reads a name of a string section.
 * @param file The file.
 * @param strings The string section.
 * @param at Offset of the name.
 * @return The name.
 */
static const char *name_at(const File *file, const ElfSection *strings, size_t at) {
    const size_t offset = (size_t)strings->sh_offset + at;
    Test_Check(at < strings->sh_size && offset < file->size, "a name lies inside the file");
    return (const char *)file->bytes + offset;
}

/**
 * Tells whether a name starts with one of a list.
 * @param name The name.
 * @param list The starts.
 * @param count How many.
 * @return True for a match.
 */
static bool starts_with_any(const char *name, const char *const *list, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (strncmp(name, list[i], strlen(list[i])) == 0)
            return true;
    return false;
}

/**
 * Checks the libraries a dynamic section names.
 * @param file The file.
 * @param section The dynamic section.
 * @param strings Its names.
 * @return How many libraries it needs.
 */
static int check_needed(const File *file, const ElfSection *section, const ElfSection *strings) {
    int needed = 0;
    for (size_t i = 0; i < section->sh_size / sizeof(ElfDynamic); ++i) {
        ElfDynamic entry;
        read_entry(file, section, i, &entry, sizeof entry);
        if (entry.d_tag != DT_NEEDED)
            continue;
        const char *name = name_at(file, strings, (size_t)entry.d_un.d_val);
        (void)printf("needs %s\n", name);
        Test_Check(starts_with_any(name, allowed, sizeof allowed / sizeof allowed[0]),
                   "the server needs libc, libm and the loader alone");
        ++needed;
    }
    return needed;
}

/**
 * Checks the names of a symbol section.
 * @param file The file.
 * @param section The symbol section.
 * @param strings Its names.
 * @return How many functions it names.
 */
static size_t check_symbols(const File *file, const ElfSection *section,
                            const ElfSection *strings) {
    size_t functions = 0;
    bool clean = true;
    for (size_t i = 0; i < section->sh_size / sizeof(ElfSymbol); ++i) {
        ElfSymbol symbol;
        read_entry(file, section, i, &symbol, sizeof symbol);
        const char *name = name_at(file, strings, symbol.st_name);
        functions += ELF64_ST_TYPE(symbol.st_info) == STT_FUNC;
        if (starts_with_any(name, banned, sizeof banned / sizeof banned[0])) {
            (void)fprintf(stderr, "the server holds %s\n", name);
            clean = false;
        }
    }
    Test_Check(clean, "no window, GPU or sound device function is in the server");
    return functions;
}

/**
 * Runs the checks.
 * @param argc Argument count.
 * @param argv argv[1] is the program.
 * @return 0 when all pass.
 */
int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_server_links <monkeywars_server>");
    const File file = read_file(argv[1]);
    ElfHeader header;
    memcpy(&header, file.bytes, sizeof header);
    Test_Check(memcmp(header.e_ident, ELFMAG, SELFMAG) == 0 &&
                   header.e_ident[EI_CLASS] == ELF_CLASS,
               "the program is an ELF file of this machine");
    const ElfSection table = {.sh_offset = header.e_shoff};
    int needed = 0;
    size_t functions = 0;
    for (size_t i = 0; i < header.e_shnum; ++i) {
        ElfSection section, strings;
        read_entry(&file, &table, i, &section, sizeof section);
        if (section.sh_type != SHT_DYNAMIC && section.sh_type != SHT_SYMTAB)
            continue;
        Test_Check(section.sh_link < header.e_shnum, "a section names its strings");
        read_entry(&file, &table, section.sh_link, &strings, sizeof strings);
        if (section.sh_type == SHT_DYNAMIC)
            needed += check_needed(&file, &section, &strings);
        else
            functions += check_symbols(&file, &section, &strings);
    }
    (void)printf("%d libraries, %zu functions\n", needed, functions);
    Test_Check(needed > 0, "the libraries were read");
    Test_Check(functions > 1000, "the functions were read, so the program is not stripped");
    free(file.bytes);
    return 0;
}
