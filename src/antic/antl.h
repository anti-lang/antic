#ifndef ANTIC_ANTL_H
#define ANTIC_ANTL_H

/* The public face of the library file: its version, the depth limit of a
   tree and the five entry points. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arena.h"
#include "ir.h"
#include "sema.h"
#include "text.h"
#include "types.h"

/* A library file holds the interface of one module and the unoptimised IR
   of all its functions. Its bytes depend only on the source, so every
   host writes the same file. */

#define ANTL_VERSION 170

/* How deep the checked tree of a generic in a library file may nest,
   counted in its blocks, statements, expressions, written types and
   anonymous functions. The reader refuses a deeper tree. */
#define ANTL_TREE_DEPTH_MAX 1024

/* Append the library file of a checked and lowered module to out, with
   the package header of iface. strip_docs leaves the doc text out.
   Returns false when a count or an index does not fit in the 32 bits the
   file gives it, and out then holds no usable file. */
bool antl_write(struct text *out, const struct interface *iface,
                const struct ir_module *ir, bool strip_docs);

/* Add to ir, whose library file antl_write then writes, a record of each
   type, constant and default of another module that module uses.
   libraries are those it was checked against. */
void antl_note_uses(struct ir_module *ir, const struct module *module,
                    const struct interface *const *libraries, size_t count);

/* Give each generic of iface, the module that is compiled, the digest of
   its tree, which the reader of its library file computes for it as
   well, and add it to program. Returns false as antl_write does. */
bool antl_digest_generics(const struct interface *iface,
                          struct ir_module *program);

/* Append the start of the library file of iface up to its imports and doc
   text, which antl_header reads. A static library for C holds it as the
   copy of its package header. Returns false as antl_write does. */
bool antl_write_header(struct text *out, const struct interface *iface);

/* The bytes before the package header: the magic, the version, the length
   of the file and the checksum, both in eight bytes. */
#define ANTL_LENGTH_AT 8
#define ANTL_CHECKSUM_AT 16
#define ANTL_PREFIX_SIZE 24

/* Write the length size and the checksum of the size bytes at data, which
   start with the prefix of a library file, into that prefix. */
void antl_seal(uint8_t *data, size_t size);

/* The length that the prefix of the library file at data states, at most
   size. A copy of a package header in an object ends there. */
size_t antl_length(const uint8_t *data, size_t size);

/* Whether the size bytes at data start as a library file does, with its
   magic. The version is not read, so a file of another version starts
   as well, and antl_header names it. */
bool antl_starts(const uint8_t *data, size_t size);

/* Read the package header, the module name, the imports, the frameworks
   the module links and the module's doc text of a library file into out, with no items. Returns false and writes a
   message to error when the file is not a library file of this version, or
   its size bytes are not the ones antic wrote. */
bool antl_header(const uint8_t *data, size_t size, struct arena *arena,
                 struct interface *out, char *error, size_t error_size);

/* What the read of a library file reads against and writes into.
   libraries holds the interfaces read before, which include every import
   of the file. The file's types go into types, and its functions and
   globals are appended to program. The interface, its types and its
   names lie in arena, the memory pool of the caller, which frees them. */
struct antl_context {
    const struct interface *const *libraries;
    size_t library_count;
    struct types *types;
    struct arena *arena;
    struct ir_module *program;
};

/* Read the size bytes at data, a library file, against in.
   Returns NULL and writes a message to error when the file cannot be
   used. The program of in may then hold records of the file read before
   the failure, and the caller stops using it. */
struct interface *antl_read(const uint8_t *data, size_t size,
                            const struct antl_context *in, char *error,
                            size_t error_size);

#endif
