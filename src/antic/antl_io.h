#ifndef ANTIC_ANTL_IO_H
#define ANTIC_ANTL_IO_H

/* The inside of the library file, which its files share. antl_io.c
   holds the primitives of the format. antl.c holds the magic, the
   helpers the other files share and the top of the reader, antl_header
   and antl_read. antl_write.c writes the header, the type table, the
   items and the IR. antl_read.c reads the type table, the constants and
   the items, and antl_read_ir.c reads the IR. antl_tree.c writes and
   reads the section of the generics: their declarations and the checked
   tree of each body. antl_digest.c computes the digest of a generic from
   what those two put and take. antl_verify.c holds what the reader built to the
   rules a file must meet, and antl_verify_types.c its types. No other
   file includes this one. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "antl.h"
#include "attributes.h"

struct writer {
    struct text *out;
    size_t start;                   /* where the file starts in out */
    const struct interface *iface;
    bool strip_docs;
    const struct type **types;      /* the type table in index order */
    size_t type_count;
    size_t type_capacity;
    /* A count or an index did not fit in 32 bits. */
    bool failed;
    /* The symbols of other items that the bodies of the generics name,
       written once each in the section of the generics. */
    const struct symbol **externs;
    size_t extern_count;
    size_t extern_capacity;
    /* The trees of the bodies of the generics, collected before the type
       table is written, which antl_tree.c owns. */
    void *trees;
    /* The digest the bytes the writer puts go into, or NULL. */
    struct antl_digest *digest;
    /* One digest per generic of iface, which antl_put_generics fills, or
       NULL for a file nobody asks the digests of. */
    struct antl_digest *digests;
};

/* DESIGN: the digest of a generic, by the third answer of "Answers of
   2026-11-12" in docs/decisions.md. While the reader reads the
   declaration and the trees of a generic, every byte it takes goes into
   the FNV-1a hash of the generic. A reference into a table of the file
   would tie the hash to the indices of the file, so each one stands in
   the hash as what it names. A type stands as its qualified name, and a
   symbol of another item as the digest of its record. The definitions of
   the types follow the trees, by digest_definition of antl_digest.c. The
   doc text stays out. Two files then give the same digest for a generic
   whose declaration, trees and types are the same, whatever else either
   holds. hold
   counts the reads that stand in the hash by another text. The writer
   gives the generics of the module that is compiled the same digest,
   from the bytes it would write, since `G-10` of docs/v2-spec.md puts it
   in the symbol of each copy, and an object made from the source and one
   made from the library file name one copy by one symbol. */
struct antl_digest {
    uint64_t hash;
    unsigned hold;
    /* The types whose definitions antl_digest_finish adds, or NULL for a
       digest that takes their names alone. */
    struct antl_named *named;
};

/* A field whose default names the function name of the file. */
struct antl_fn_default {
    struct struct_field *field;
    struct name name;
    struct type *type;
};

struct reader {
    const uint8_t *data;
    size_t size;
    size_t pos;
    bool failed;
    char *error;
    size_t error_size;
    struct arena *arena;
    struct types *types;
    const struct interface *const *libraries;
    size_t library_count;
    struct interface *iface;
    struct type **table;
    uint32_t table_count;
    /* Per item of the interface: bit 5 of its marks, a generic function
       whose declaration the section of the generics holds. */
    bool *marked_generic;
    /* The fields whose default names a function of the file, which
       antl_read_fn_defaults resolves once the items are in. */
    struct antl_fn_default *fn_defaults;
    size_t fn_count;
    size_t fn_capacity;
    /* The digest the bytes the reader takes go into, or NULL. */
    struct antl_digest *digest;
    /* Whether the error is the one of antl_damaged. */
    bool damaged;
    /* The first record of the file whose item its later file gives
       otherwise, or name NULL. */
    struct antl_later {
        const char *module;
        const char *name;
        enum ir_record_kind kind;
        bool generic;
        bool lacks;                 /* the later file has none */
    } later;
};

/* Give each field of r->fn_fields the default that names its function
   among the items of the file. */
void antl_read_fn_defaults(struct reader *r);

/* DESIGN: one limit bounds how deep the tables of a library file nest,
   TYPES_NEST_MAX of types.h, the limit of the checker as well. It covers
   every entry of the type table, by the depth its constructor gives it,
   the values its structs nest, the constants and the symbolic values of
   both tables and the aggregates of the IR. A constant or a symbolic
   value of a checked program stays inside it, so the reader takes every
   file the writer writes. The reader recurses no deeper than the limit
   when it follows an index on demand. A table whose entries point back is
   read without recursion, and it is refused when it nests deeper.
   types_nest measures the type table as it measures the types of the
   source. The checker, the layout and the passes walk the same nesting
   recursively. See docs/decisions.md. */

/* The type reference that stands for no type in the section of the
   generics. The type table itself never names one. */
#define ANTL_NO_TYPE UINT32_MAX

/* The form of a struct or a class in the type table. */
enum { ANTL_FORM_PLAIN, ANTL_FORM_GENERIC, ANTL_FORM_COPY };

/* antl_io.c */

/* Write v in one byte, in four and in eight, little-endian. */
void antl_put_u8(struct writer *w, uint8_t v);
void antl_put_u32(struct writer *w, uint32_t v);
void antl_put_u64(struct writer *w, uint64_t v);
/* Write a count or an index, which the file holds in 32 bits. A larger
   one marks the writer failed, and the file is refused. */
void antl_put_count(struct writer *w, size_t n);
/* Write length bytes of s after their count. */
void antl_put_bytes(struct writer *w, const char *s, size_t length);

/* Refuse the file with the message format gives, unless it is refused
   already. The first message stands. */
void antl_fail(struct reader *r, const char *format, ...)
    ATTRIBUTE_PRINTF(2, 3);
/* Refuse the file as damaged at the byte the reader stands at. */
void antl_damaged(struct reader *r);
/* Whether n more bytes remain. The file is damaged when they do not. */
bool antl_take(struct reader *r, size_t n);
/* Read one byte, four and eight, little-endian. Past the end of the
   file each gives 0 and refuses the file. */
uint8_t antl_get_u8(struct reader *r);
/* Read a byte that holds a flag, 0 or 1. Any other value refuses the
   file, since a reader that took 2 for 1 would write another file from
   what it read. */
bool antl_get_flag(struct reader *r);
uint32_t antl_get_u32(struct reader *r);
uint64_t antl_get_u64(struct reader *r);
/* Read a signed number of four bytes, two's complement. */
int32_t antl_get_i32(struct reader *r);
/* Read a number the compiler keeps in an int and never makes negative,
   such as a line, and refuse one above INT_MAX. */
int antl_get_int(struct reader *r);
/* Read a count of records that each take at least min bytes, and refuse
   one the rest of the file cannot hold. This keeps a damaged count from
   causing a huge allocation. */
uint32_t antl_get_count(struct reader *r, size_t min);
/* count zeroed elements of size bytes from the memory pool of the
   reader, and one more, so a count of 0 gives memory as well. The pool
   frees it with everything else it holds. */
void *antl_allocate(struct reader *r, size_t count, size_t size);
/* Read a string as a name, at most INT_MAX bytes. Its text is memory of
   the pool of the reader, and the pool frees it. */
struct name antl_get_name(struct reader *r);
/* Read a string that the reader uses as a C string, such as a module
   path, and refuse one with a NUL inside. Its text is memory of the pool
   as for antl_get_name. */
const char *antl_get_cstr(struct reader *r);

/* antl_digest.c */

/* Add length bytes to the digest d unless it holds them off. Each of
   these takes NULL where no digest is open. The primitives of
   antl_io.c add every byte they put and take. */
void antl_digest_bytes(struct antl_digest *d, const void *bytes,
                       size_t length);
/* Add v to d as eight bytes, little-endian, so every host gives the same
   digest. */
void antl_digest_u64(struct antl_digest *d, uint64_t v);
/* Open and close bytes that stand in the digest by another text. */
void antl_digest_hold(struct antl_digest *d);
void antl_digest_release(struct antl_digest *d);
/* Add the qualified name of t to the digest d, in place of the index of
   t, and note the types it names where d takes their definitions. */
void antl_digest_type(struct antl_digest *d, const struct type *t);
/* Start the digest d of a generic, which takes the definitions of the
   types it names, and add those at its end. Finish or drop frees what d
   holds, and drop adds nothing. */
void antl_digest_start(struct antl_digest *d);
uint64_t antl_digest_finish(struct antl_digest *d);
void antl_digest_drop(struct antl_digest *d);
/* Add the `keep` marks of the function sym. */
void antl_digest_keeps(struct antl_digest *d, const struct symbol *sym);
/* The digest of the definition of t, a struct, a class or an enum that a
   library file declares, with those of the types it names. */
uint64_t antl_type_digest(struct type *t);
/* The digest of the record of that kind for the item name of lib, or 0
   where lib has no such item. */
uint64_t antl_record_digest(const struct interface *lib,
                            enum ir_record_kind kind, const char *name,
                            uint32_t param);

/* antl.c */


/* The four bytes a library file starts with. */
extern const uint8_t antl_magic[4];
/* Whether the name n is the C string s. */
bool antl_name_equals(const struct name *n, const char *s);
/* The interface of module among the libraries the reader was given, or
   NULL. */
const struct interface *antl_library(const struct reader *r,
                                     const struct name *module);

/* antl_write.c */

/* Give t and every type inside it an index in the type table. */
void antl_visit_type(struct writer *w, const struct type *t);
/* Give the types that v, the default values of the parameters of sym
   and the symbolic value s name their indices. */
void antl_visit_value(struct writer *w, const struct const_value *v);
void antl_visit_defaults(struct writer *w, const struct symbol *sym);
void antl_visit_symbolic(struct writer *w, const struct symbolic *s);
/* Write the index of t, which antl_visit_type gave it. The second form
   writes ANTL_NO_TYPE for a NULL t. */
void antl_put_type_ref(struct writer *w, const struct type *t);
void antl_put_type_or_none(struct writer *w, const struct type *t);
/* Write a constant, a symbolic value, and the default values of the
   parameters of sym. */
void antl_put_value(struct writer *w, const struct const_value *v);
void antl_put_symbolic(struct writer *w, const struct symbolic *s);
void antl_put_param_defaults(struct writer *w, const struct symbol *sym);
void antl_put_facts(struct writer *w, const struct symbol *sym);
/* Whether the file carries m, a constant of the body of t, by its name,
   its type and its value. */
bool antl_carried_value(const struct type *t, const struct item *m);
/* The function of the module that the default of f names, or NULL. */
const struct symbol *antl_default_fn(const struct struct_field *f);
/* The `keep` marks of the function sym. */
void antl_put_keeps(struct writer *w, const struct symbol *sym);

/* antl_read.c */

/* The type name that the library file of lib declares as one of its
   module, a private one among them, or NULL. */
struct type *antl_declared_type(const struct interface *lib,
                                const struct name *name);
/* The type of the index the file holds next, which lies below limit. */
struct type *antl_type_ref(struct reader *r, uint32_t limit);
/* The same below the count of the type table, or NULL for ANTL_NO_TYPE. */
struct type *antl_type_or_none(struct reader *r);
/* Read a constant of type t into v. depth counts the values around it,
   0 for one that stands alone. Its parts are memory of the pool. */
bool antl_read_value(struct reader *r, struct type *t, struct const_value *v,
                     int depth);
/* Read a symbolic value whose types lie below limit, at depth as for
   antl_read_value. It is memory of the pool. */
const struct symbolic *antl_read_symbolic(struct reader *r, uint32_t limit,
                                          int depth);
/* Read the default values of the parameters of sym, into memory of the
   pool. */
void antl_read_param_defaults(struct reader *r, struct symbol *sym);
/* The facts of sym, whose type is in place and whose types have their
   fields. */
void antl_read_facts(struct reader *r, struct symbol *sym);
/* Read the marks that antl_put_keeps wrote into sym. The caller compares
   their count with the parameters once it has the type of sym. */
void antl_read_keeps(struct reader *r, struct symbol *sym);
/* Read the type table into the table of the reader, its types made in
   the types of the reader, and the items into its interface. Both lie in
   the memory pool of the reader. */
void antl_read_types(struct reader *r);
void antl_read_items(struct reader *r);

/* antl_read_ir.c */

/* Read the IR of the file into program, each record moved to the indices
   of the program. */
void antl_read_ir(struct reader *r, struct ir_module *program);
/* Read the generics of other modules the file was built against, and note
   the first whose later file gives another. */
void antl_read_generic_copies(struct reader *r);
/* Refuse the file for that generic, where nothing else refused it or it
   seemed damaged. */
void antl_later_version(struct reader *r);

/* antl_tree.c */

/* Give every type that the generics of the interface name an index, and
   collect the symbols of other items their bodies name. Runs before the
   type table is written. */
void antl_visit_generics(struct writer *w);
/* Write the section of the generics. */
void antl_put_generics(struct writer *w);
/* Read the section of the generics into the interface, and link each
   generic of its items to its declaration. */
void antl_read_generics(struct reader *r);

/* antl_verify.c */

/* Whether align is one a declaration may have: 0, or a power of two up to
   TYPES_ALIGN_MAX. */
bool antl_align_fits(uint64_t align);

/* The records of the tree of one body as the reader made them, each
   table one array in the order of the file. fn is the function the tree
   belongs to, which stands outside the tables. */
struct antl_tree {
    struct item *fn;
    struct symbol *syms;
    size_t sym_count;
    struct item *fns;               /* the anonymous functions */
    size_t fn_count;
    struct block *blocks;
    size_t block_count;
    struct stmt *stmts;
    size_t stmt_count;
    struct expr *exprs;
    size_t expr_count;
    struct type_expr *typexes;
    size_t typex_count;
};

/* Whether the tree t keeps the rules the checker keeps for a tree it
   checked. The copy pass and lowering rely on each of them. */
bool antl_verify_tree(struct reader *r, const struct antl_tree *t);
/* Whether sym, a symbol of another item that a tree names, is one the
   checker makes: its kind agrees with its type and its value. */
bool antl_verify_extern(const struct symbol *sym);
/* Whether t is a type a module variable may have: a value type, no class
   value in it and no pointer that is not `?*T`. */
bool antl_verify_variable_type(const struct type *t);
/* Whether the constant c of the IR has a type the back end lays out as
   the value it holds. Its items are held one by one as they are read. */
bool antl_verify_const(const struct ir_const *c);

/* antl_verify_types.c */

/* Whether the types of e and of what it holds agree as lowering reads
   them. antl_verify.c has found every part of e that the kind of e
   needs. */
bool antl_verify_expr_types(const struct expr *e);
/* Whether the function type t of an item agrees with the function f of the
   IR, which has the parameters of the item. */
bool antl_verify_signature(const struct type *t, const struct ir_function *f);
/* The same for the values of the statement s in a function of type fn. */
bool antl_verify_stmt_types(const struct stmt *s, const struct type *fn);
/* Whether the arms of the `switch` s, whose values the walk has taken, hold
   every value of an enum where it has no `else`. Control does not go on after
   such a `switch` whose every arm ends its path. */
bool antl_verify_covers(const struct stmt *s);
/* Whether result, as written or NULL for none, names what a function of
   type fn gives. */
bool antl_verify_result(const struct type_expr *result,
                        const struct type *fn);
/* Whether value, NULL for none, is what a `yield` in the handler of call
   gives in the place of the result of call. place is the pointer to an
   interface that the result becomes there, or NULL. */
bool antl_verify_yield_types(const struct expr *value,
                             const struct expr *call,
                             const struct type *place);
/* Whether the items of the aggregate constant c are those of its type,
   which m holds. */
bool antl_verify_const_type(const struct ir_module *m,
                            const struct ir_const *c);

#endif
