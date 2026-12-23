/* The table of the six targets, their names and the symbols of functions
   and of C names per object format. */

#include "target.h"

#include <inttypes.h>
#include <string.h>

#include "../rt/symbols.h"

/* These names are also the directory names of the runtime archive,
   lib/<name>/, so a name here must match the one in src/native/CMakeLists.txt. */
static const char *const names[TARGET_COUNT] = {
    [TARGET_LINUX_X86_64] = "linux-x86_64",
    [TARGET_LINUX_ARM64] = "linux-arm64",
    [TARGET_MACOS_X86_64] = "macos-x86_64",
    [TARGET_MACOS_ARM64] = "macos-arm64",
    [TARGET_WINDOWS_X86_64] = "windows-x86_64",
    [TARGET_WINDOWS_ARM64] = "windows-arm64",
};

/* DESIGN: one row per target, in the order of enum target. The triple of
   a row selects the object format, and llvm_triple of llvm_target.c
   writes it into the LLVM text. On macOS it appends the minimum version,
   which the linker passes as the platform version too. */
static const struct target_info infos[TARGET_COUNT] = {
    [TARGET_LINUX_X86_64] = {OS_LINUX, ARCH_X86_64, FORMAT_ELF,
                             CONVENTION_SYSV, "x86_64-unknown-linux-gnu",
                             ".o", ""},
    [TARGET_LINUX_ARM64] = {OS_LINUX, ARCH_ARM64, FORMAT_ELF,
                            CONVENTION_AAPCS64, "aarch64-unknown-linux-gnu",
                            ".o", ""},
    [TARGET_MACOS_X86_64] = {OS_MACOS, ARCH_X86_64, FORMAT_MACHO,
                             CONVENTION_SYSV, "x86_64-apple-macos", ".o", ""},
    [TARGET_MACOS_ARM64] = {OS_MACOS, ARCH_ARM64, FORMAT_MACHO,
                            CONVENTION_APPLE_ARM64, "arm64-apple-macos", ".o",
                            ""},
    [TARGET_WINDOWS_X86_64] = {OS_WINDOWS, ARCH_X86_64, FORMAT_COFF,
                               CONVENTION_WINDOWS_X64,
                               "x86_64-pc-windows-msvc", ".obj", ".exe"},
    [TARGET_WINDOWS_ARM64] = {OS_WINDOWS, ARCH_ARM64, FORMAT_COFF,
                              CONVENTION_WINDOWS_ARM64,
                              "aarch64-pc-windows-msvc", ".obj", ".exe"},
};

const char *target_name(enum target t)
{
    return names[t];
}

const struct target_info *target_info(enum target t)
{
    return &infos[t];
}

const char *target_format_name(enum object_format format)
{
    static const char *const formats[] = {
        [FORMAT_ELF] = "ELF", [FORMAT_MACHO] = "Mach-O", [FORMAT_COFF] = "COFF",
    };
    return formats[format];
}

const char *target_convention_name(enum convention convention)
{
    static const char *const conventions[] = {
        [CONVENTION_SYSV] = "System V AMD64",
        [CONVENTION_WINDOWS_X64] = "Windows x64",
        [CONVENTION_AAPCS64] = "AAPCS64",
        [CONVENTION_APPLE_ARM64] = "Apple ARM64",
        [CONVENTION_WINDOWS_ARM64] = "Windows ARM64",
    };
    return conventions[convention];
}

bool target_from_name(const char *name, enum target *t)
{
    int i;

    for (i = 0; i < TARGET_COUNT; i++) {
        if (strcmp(name, names[i]) == 0) {
            *t = (enum target)i;
            return true;
        }
    }
    return false;
}

/* DESIGN: the name of a copy of a generic carries its arguments, as in
   `List<*Person>.push`, and an assembler reads none of `<`, `>`, `,`,
   `*`, the space and the other marks of a type as part of a symbol. Each
   byte outside letters, digits, `_` and `.` becomes `$` and its two hex
   digits, `$` among them, so two names never give one symbol and every
   name the language had before the copies keeps its symbol. */
static void symbol_name(struct text *out, const char *name)
{
    const char *p;

    for (p = name; *p != '\0'; p++) {
        unsigned char ch = (unsigned char)*p;
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '_' || ch == '.') {
            text_appendf(out, "%c", ch);
        } else {
            text_appendf(out, "$%02x", ch);
        }
    }
}

/* DESIGN: module.name on ELF and Mach-O, as docs/decisions.md settles, with
   the dots of the module path kept. Mach-O prefixes every C-level symbol
   with '_'. On COFF the module path holds only letters, digits and '_':
   _A, each segment of the module path after its length, '_' and the
   function name. The lengths keep a '_' inside a name from producing the
   symbol of another pair. C reserves names that start with _A. On every
   format the function name is written by symbol_name, which keeps '.'
   and escapes the other bytes. */
void target_mangle(struct text *out, enum target t, const char *module,
                   const char *name)
{
    switch (infos[t].format) {
    case FORMAT_MACHO:
        text_appendf(out, "_%s.", module);
        break;
    case FORMAT_ELF:
        text_appendf(out, "%s.", module);
        break;
    case FORMAT_COFF:
        text_append(out, "_A");
        while (*module != '\0') {
            size_t n = strcspn(module, ".");
            text_appendf(out, "%zu%.*s", n, (int)n, module);
            module += n + (module[n] == '.');
        }
        text_append(out, "_");
        break;
    }
    symbol_name(out, name);
}

/* DESIGN: by `G-10` of docs/v2-spec.md the symbol of a copy carries the
   digest of its tree, as `List$3cint$3e.push$$1f2e3d4c`. ANTI_SYMBOL_MARK
   is a text that no escape of symbol_name gives, so the readers of
   src/rt/symbols.c take the mark out and name the function without it.
   The mark holds 8 hex digits, the two halves of the digest folded into
   one by xor. The name stands before it, so the digits tell apart only
   the versions of one generic that meet in one link, two as a rule. Two
   trees then share a mark once in 2^32 pairs. 16 digits would make every
   symbol of a copy 8 bytes longer for nothing a link can show. */
void target_mark_copy(struct text *out, uint64_t digest)
{
    text_appendf(out, ANTI_SYMBOL_MARK "%0*" PRIx32, ANTI_SYMBOL_DIGITS,
                 (uint32_t)(digest >> 32 ^ digest));
}

/* DESIGN: a C symbol is the name of the item, with the `_` that Mach-O
   puts in front. A function of a class carries the name `T.f`, and a dot
   is no C identifier, so the symbol of an exported one is `T_f`. */
void target_c_name(struct text *out, const char *name)
{
    size_t i;

    for (i = 0; name[i] != '\0'; i++) {
        text_appendf(out, "%c", name[i] == '.' ? '_' : name[i]);
    }
}

void target_c_symbol(struct text *out, enum target t, const char *name)
{
    if (infos[t].format == FORMAT_MACHO) {
        text_append(out, "_");
    }
    target_c_name(out, name);
}
