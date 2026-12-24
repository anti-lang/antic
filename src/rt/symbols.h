/* The readers of the symbol table and the line table that
   anti.lang.StackTrace.symbolize uses. They read bytes that a caller
   holds, an image in memory or a file read whole. They call nothing of
   the system, so one test reads the tables of every target on one
   host. */

#ifndef ANTI_RT_SYMBOLS_H
#define ANTI_RT_SYMBOLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What a lookup found. Each text points into the bytes the reader was
   given, and stays valid while they do. */
struct anti_found {
    const char *function;
    size_t function_length;
    /* Mach-O alone: the address of the symbol, before the slide. */
    uint64_t start;
    /* The directory of the file, or a length of 0. A table that names the
       directory of the build or a path from the root gives none, so no path
       of the machine that built the program comes out. */
    const char *directory;
    size_t directory_length;
    const char *file;
    size_t file_length;
    int64_t line;
};

/* The name of an Anti function from its COFF symbol, which
   `_A4anti4lang_StackTrace.capture` spells for
   `anti.lang.StackTrace.capture`. Returns the length it writes to out, or
   0 when name is not of that form or needs more than room bytes. */
size_t anti_rt_coff_demangle(const char *name, size_t length, char *out,
                             size_t room);

/* The start of the digest in the symbol of a copy of a generic, and the
   count of its hex digits. antic writes the two and the reverse below
   takes them out. */
#define ANTI_SYMBOL_MARK "$$"
#define ANTI_SYMBOL_DIGITS 8

/* DESIGN: antic writes a byte of a function name that an assembler
   cannot read as `$` and two lowercase hex digits, so the symbol of
   `List<int>.push` is `List$3cint$3e.push`. It escapes every byte outside
   letters, digits, `_` and `.`, and `$` is outside them, so a `$` of a
   name is `$24` in its symbol. Every `$` of an escaped name therefore
   starts an escape, and the escaped form of a name is one text only.
   The reverse takes a name back only where it is such a form: its bytes
   are letters, digits, `_`, `.` and `$`, every `$` stands before two
   lowercase hex digits of a byte the escape would write, it holds one
   escape at least, and it holds a `.`, which parts the module from the
   name in every Anti symbol and which no C identifier holds. Any other
   name, a `$` of a C symbol among them, stays as it is.

   The symbol of a copy of a generic also carries the digest of the tree
   the copy was made from, ANTI_SYMBOL_MARK and ANTI_SYMBOL_DIGITS
   lowercase hex digits after the name. It tells two versions of one
   generic apart for the linker alone, so the reverse takes it out.

   Write to out the name that the symbol name of length bytes spells.
   Returns its length, or 0 when name is no escaped Anti name or the
   result needs more than room bytes. The result is never longer than
   name. */
size_t anti_rt_symbol_unescape(const char *name, size_t length, char *out,
                               size_t room);

/* One function of a walk over a symbol table. It carries the name
   without the prefix a format adds, the address and the size. The size
   is 0 where the table names none, and a walk that returns true
   stops. */
typedef bool (*anti_function_fn)(void *context, const char *name,
                                 uint64_t vaddr, uint64_t size);

/* Every function of the symbol table of an ELF file. `anti build`
   reads them for the map of a symbols archive. */
bool anti_rt_elf_functions(const uint8_t *file, size_t size,
                           anti_function_fn fn, void *context);

/* The function of an ELF file that holds vaddr, from its symbol table. */
bool anti_rt_elf_function(const uint8_t *file, size_t size, uint64_t vaddr,
                          struct anti_found *out);
/* The file and the line of vaddr, from the line table of an ELF file.
   It gives true with the file NULL when the table names no file for the
   line, so a caller tests the file as well. */
bool anti_rt_elf_line(const uint8_t *file, size_t size, uint64_t vaddr,
                      struct anti_found *out);
/* The address of the symbol name in an ELF file. */
bool anti_rt_elf_symbol(const uint8_t *file, size_t size, const char *name,
                        uint64_t *vaddr);

/* The bytes from vaddr to the end of the readable PT_LOAD segment that
   holds it, or 0 when none holds it. headers holds the count program
   headers of a mapped 64-bit ELF module. Each is 56 bytes, little-endian,
   as the dynamic loader gives them. */
uint64_t anti_rt_elf_loaded_room(const uint8_t *headers, size_t count,
                                 uint64_t vaddr);
/* The bytes of the ELF file that load at vaddr, by the count program headers,
   and into room how many the file has there. NULL for an address that no
   byte of the file loads at. */
const uint8_t *anti_rt_elf_file_bytes(const uint8_t *file, size_t size,
                                      const uint8_t *headers, size_t count,
                                      uint64_t vaddr, size_t *room);
/* Whether the ELF file has the count program headers of a module in memory.
   A file that another build put at the path of a library differs there. */
bool anti_rt_elf_same_headers(const uint8_t *file, size_t size,
                              const uint8_t *headers, size_t count);

/* The address of the __TEXT segment of a 64-bit Mach-O header, which is
   where the header lies when the image runs. size bounds every read of a
   file, and a mapped image passes SIZE_MAX, where the size the header
   gives its commands bounds the walk. */
bool anti_rt_macho_text(const uint8_t *header, size_t size, uint64_t *vmaddr);

/* The symbol table of a Mach-O image or file. */
struct anti_macho_table {
    const uint8_t *symbols;         /* the nlist_64 records */
    uint32_t count;
    const char *strings;
    uint32_t strings_size;
};

/* The symbol table of the Mach-O header. A mapped image reads it at the
   address its segment has after slide, and a file at its offset, where
   size bounds every read. */
bool anti_rt_macho_table(const uint8_t *header, size_t size, bool mapped,
                         intptr_t slide, struct anti_macho_table *out);
/* Every function of a Mach-O symbol table, as anti_rt_elf_functions gives
   the functions of an ELF file. */
bool anti_rt_macho_functions(const struct anti_macho_table *t,
                             anti_function_fn fn, void *context);

/* The function that holds vaddr, an address before the slide. */
bool anti_rt_macho_function(const struct anti_macho_table *t, uint64_t vaddr,
                            struct anti_found *out);
/* The starts of the functions of a Mach-O image, which a strip keeps. */
struct anti_macho_starts {
    const uint8_t *bytes;
    size_t size;
    uint64_t text;                  /* the address of the segment __TEXT */
};

/* The starts of the image in memory that begins at header. The size is 0
   where it has none. */
void anti_rt_macho_starts(const uint8_t *header, intptr_t slide,
                          struct anti_macho_starts *out);
/* Whether a function starts after start and at vaddr or before it. The
   symbol of start then names another function than the one of vaddr, whose
   own symbol a strip took away. An image without starts gives true. */
bool anti_rt_macho_function_between(const struct anti_macho_starts *s,
                                    uint64_t start, uint64_t vaddr);
/* The address of the symbol name, without the `_` that Mach-O adds. */
bool anti_rt_macho_symbol(const struct anti_macho_table *t, const char *name,
                          uint64_t *vaddr);
/* The object file that the debug map names for vaddr, the symbol of the
   function that holds it and the start of that function. */
bool anti_rt_macho_debug_map(const struct anti_macho_table *t, uint64_t vaddr,
                             const char **object, const char **symbol,
                             uint64_t *start);
/* The start of the name of a symbol in each dev object that antic writes for
   macOS. The digest of the object follows in hex.

   DESIGN: the debug map names an object by its path alone, and the next
   build writes that path again. The linker copies this symbol of the object
   into the debug map, so a program knows the object it was linked with. */
#define ANTI_OBJECT_ID "anti.object."
/* The name of that symbol in the part of the debug map for object, a path
   that anti_rt_macho_debug_map gave, or NULL where the object has none. */
const char *anti_rt_macho_object_id(const struct anti_macho_table *t,
                                    const char *object);
/* Whether the Mach-O object file holds the symbol id. */
bool anti_rt_macho_object_has(const uint8_t *file, size_t size,
                              const char *id);
/* Resolve the relocations of the line table of a Mach-O object file in
   place, so it holds the addresses of the object. */
void anti_rt_macho_relocate(uint8_t *file, size_t size);
/* The file and the line of offset bytes into the function symbol, from
   the line table of a Mach-O object file. symbol is the name of the
   symbol table, with the `_` that Mach-O adds. It gives true with the
   file NULL when the table names no file for the line, as
   anti_rt_elf_line does. */
bool anti_rt_macho_object_line(const uint8_t *file, size_t size,
                               const char *symbol, uint64_t offset,
                               struct anti_found *out);

#endif
