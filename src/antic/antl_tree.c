/* The section of the generics of the library file, written, collected and
   read by one walker per kind of record. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "antl_io.h"
#include "ir.h"
#include "ptrset.h"

/* DESIGN: the section of the generics. A library file stores each
   generic body as its checked syntax tree, with its names resolved, its
   types checked and its type parameters open. A module that uses the
   generic with concrete arguments lowers a copy of that tree, as it does
   for a generic of its own source. The IR gives every value a concrete
   type, so no single IR stands for an open body.

   The section follows the items. It holds a declaration per generic of
   the module, private ones among them. The symbols of other items that
   the bodies name follow, then one tree per body. A tree is written as
   tables of its local symbols, its anonymous functions, its blocks, its
   statements, its expressions and its written types. Each record names
   the others by index. A node that two places share stays shared. The
   bytes follow the source alone, so every host writes the same file.

   One walker per kind of record serves three passes. The first collects
   the records of a tree and gives every type it names an index in the
   type table, before that table is written. The second writes the
   records and the third reads them, so the reader takes every field the
   writer puts, in the same order. */

/* The file stores these enums as bytes. */
_Static_assert(EXPR_PATTERN == 26, "raise ANTL_VERSION, then update this");
_Static_assert(STMT_BLOCK == 15, "raise ANTL_VERSION, then update this");
_Static_assert(ITEM_CLASS == 6, "raise ANTL_VERSION, then update this");
/* A tree holds no module variable, which a copy names by its symbol, so
   the reader of an item refuses the kind. */
_Static_assert(ITEM_VAR == 7, "raise ANTL_VERSION, then update this");
_Static_assert(ITEM_INTERFACE == 8, "raise ANTL_VERSION, then update this");
_Static_assert(TYPEX_OPTIONAL == 7, "raise ANTL_VERSION, then update this");
_Static_assert(TYPE_NAME_COUNT == 30, "raise ANTL_VERSION, then update this");
_Static_assert(HANDLE_TRY == 3, "raise ANTL_VERSION, then update this");
_Static_assert(THREAD_CALL_WITH == 2, "raise ANTL_VERSION, then update this");
_Static_assert(VIS_PUB == 1, "raise ANTL_VERSION, then update this");
_Static_assert(FN_CONCRETE == 2, "raise ANTL_VERSION, then update this");
_Static_assert(EVAL_DONE == 2, "raise ANTL_VERSION, then update this");
_Static_assert(CONST_REPEAT == 10, "raise ANTL_VERSION, then update this");

/* A reference to a symbol: 0 for none, a local by its index plus 1, and
   a symbol of the extern table with this bit set. */
#define SYM_EXTERN 0x80000000u

/* A table of one kind of record of a tree. */
struct table {
    void **items;
    size_t count;
    size_t capacity;
    struct ptr_index index;
};

static uint32_t table_add(struct table *t, void *p)
{
    t->items = alloc_grow(t->items, &t->capacity, t->count, sizeof *t->items);
    t->items[t->count] = p;
    ptr_index_put(&t->index, p, (uint32_t)t->count);
    return (uint32_t)t->count++;
}

static void table_free(struct table *t)
{
    free(t->items);
    ptr_index_free(&t->index);
    memset(t, 0, sizeof *t);
}

enum { T_SYM, T_ITEM, T_BLOCK, T_STMT, T_EXPR, T_TYPEX, T_COUNT };

/* The body of one function: the function, its owner in the section and
   the tables of its tree. Item 0 is the function itself. */
struct tree {
    struct item *fn;
    uint8_t owner_kind;             /* 0 a generic function, 1 a member */
    uint32_t owner;                 /* the index of the generic */
    uint32_t member;                /* the index among the functions */
    struct table tables[T_COUNT];
    /* The externs the tree names, by index and once per use, which the
       writer notes while it digests the private functions. */
    uint32_t *named;
    size_t named_count;
    size_t named_capacity;
};

struct trees {
    struct tree *items;
    size_t count;
    size_t capacity;
    struct ptr_index externs;
};

enum io_mode { IO_COLLECT, IO_WRITE, IO_READ };

struct io {
    enum io_mode mode;
    struct writer *w;
    struct reader *r;
    struct tree *t;
    struct trees *all;
    /* The reader's extern table, and the digest of each record, which
       the writer has as well while it takes the digests. */
    struct symbol **externs;
    uint64_t *extern_digests;
    uint32_t extern_count;
    bool notes;                     /* the writer fills named of the tree */
};

static bool reading(const struct io *io)
{
    return io->mode == IO_READ;
}

static bool failed(const struct io *io)
{
    return io->mode == IO_READ ? io->r->failed : false;
}

static void bad(struct io *io)
{
    if (io->mode == IO_READ) {
        antl_damaged(io->r);
    } else {
        io->w->failed = true;
    }
}

/* Scalars */

static void io_u8(struct io *io, uint8_t *v)
{
    if (io->mode == IO_WRITE) {
        antl_put_u8(io->w, *v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_u8(io->r);
    }
}

static void io_bool(struct io *io, bool *v)
{
    uint8_t b = *v ? 1 : 0;

    io_u8(io, &b);
    if (reading(io)) {
        if (b > 1) {
            bad(io);
        }
        *v = b == 1;
    }
}

static void io_u32(struct io *io, uint32_t *v)
{
    if (io->mode == IO_WRITE) {
        antl_put_u32(io->w, *v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_u32(io->r);
    }
}

/* A number that is never negative, such as a line or a count of loops.
   The writer refuses a negative one, and the reader one above INT_MAX. */
static void io_int(struct io *io, int *v)
{
    if (io->mode == IO_WRITE) {
        if (*v < 0) {
            bad(io);
        }
        antl_put_u32(io->w, (uint32_t)*v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_int(io->r);
    }
}

static void io_i32(struct io *io, int32_t *v)
{
    if (io->mode == IO_WRITE) {
        antl_put_u32(io->w, (uint32_t)*v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_i32(io->r);
    }
}

static void io_u64(struct io *io, uint64_t *v)
{
    if (io->mode == IO_WRITE) {
        antl_put_u64(io->w, *v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_u64(io->r);
    }
}

static void io_i64(struct io *io, int64_t *v)
{
    if (io->mode == IO_WRITE) {
        antl_put_u64(io->w, (uint64_t)*v);
    } else if (io->mode == IO_READ) {
        *v = antl_get_i64(io->r);
    }
}

static void io_size(struct io *io, size_t *v)
{
    uint32_t u = (uint32_t)*v;

    if (io->mode == IO_WRITE && *v > UINT32_MAX) {
        bad(io);
    }
    io_u32(io, &u);
    if (reading(io)) {
        *v = u;
    }
}

/* A character of a format specification, which is ASCII. A byte above
   127 would give a char whose value depends on its signedness. */
static void io_char(struct io *io, char *v)
{
    uint8_t b = (uint8_t)*v;

    if (!reading(io) && (*v < 0 || b > 127)) {
        bad(io);
    }
    io_u8(io, &b);
    if (reading(io)) {
        if (b > 127) {
            bad(io);
            b = 0;
        }
        *v = (char)b;
    }
}

/* An enumeration, one byte, no larger than max. */
#define IO_ENUM(io, place, max)                                           \
    do {                                                                  \
        uint8_t enum_byte_ = (uint8_t)(place);                            \
        io_u8((io), &enum_byte_);                                         \
        if (reading(io)) {                                                \
            if (enum_byte_ > (max)) {                                     \
                bad(io);                                                  \
            }                                                             \
            (place) = enum_byte_;                                         \
        }                                                                 \
    } while (0)

/* A token kind, as the operator of a node. */
static void io_token(struct io *io, enum token_kind *v)
{
    IO_ENUM(io, *v, TOKEN_KIND_COUNT - 1);
}

static void io_pos(struct io *io, struct pos *p)
{
    io_int(io, &p->line);
    io_int(io, &p->column);
}

static void io_bytes(struct io *io, const char **text, size_t *length)
{
    if (io->mode == IO_WRITE) {
        antl_put_bytes(io->w, *text, *length);
    } else if (io->mode == IO_READ) {
        struct name n = antl_get_name(io->r);
        *text = n.text;
        *length = n.length;
    }
}

static void io_name(struct io *io, struct name *n)
{
    io_bytes(io, &n->text, &n->length);
}

static void io_text(struct io *io, struct token_text *t)
{
    io_bytes(io, &t->bytes, &t->length);
}

/* Types, symbolic values and constants */

static void io_ctype(struct io *io, const struct type **t)
{
    switch (io->mode) {
    case IO_COLLECT:
        if (*t != NULL) {
            antl_visit_type(io->w, *t);
        }
        break;
    case IO_WRITE:
        antl_put_type_or_none(io->w, *t);
        break;
    case IO_READ:
        *t = antl_type_or_none(io->r);
        break;
    }
}

/* A type the tree may change after reading. Writing reads it alone. */
static void io_type(struct io *io, struct type **t)
{
    const struct type *v = *t;

    if (io->mode == IO_READ) {
        *t = antl_type_or_none(io->r);
        return;
    }
    io_ctype(io, &v);
}

/* A constant with its type, or none. */
static void io_value(struct io *io, const struct const_value **v)
{
    struct const_value *made;
    bool present = *v != NULL;
    struct type *type = *v != NULL ? (*v)->type : NULL;

    io_bool(io, &present);
    if (!present) {
        if (reading(io)) {
            *v = NULL;
        }
        return;
    }
    io_type(io, &type);
    switch (io->mode) {
    case IO_COLLECT:
        antl_visit_value(io->w, *v);
        break;
    case IO_WRITE:
        antl_put_value(io->w, *v);
        break;
    case IO_READ:
        if (type == NULL) {
            bad(io);
            return;
        }
        made = antl_allocate(io->r, 1, sizeof *made);
        if (!antl_read_value(io->r, type, made, 0)) {
            bad(io);
        }
        *v = made;
        break;
    }
}

/* References within a tree */

static void collect(struct io *io, int kind, void *p);

/* A reference to a record of table kind: 0 for none, its index plus 1. */
static void io_ref(struct io *io, int kind, void **p)
{
    struct table *t = &io->t->tables[kind];
    uint32_t index = 0;

    switch (io->mode) {
    case IO_COLLECT:
        if (*p != NULL && !ptr_index_get(&t->index, *p, &index)) {
            collect(io, kind, *p);
        }
        break;
    case IO_WRITE:
        if (*p != NULL) {
            if (!ptr_index_get(&t->index, *p, &index)) {
                bad(io);
            }
            index++;
        }
        antl_put_u32(io->w, index);
        break;
    case IO_READ:
        index = antl_get_u32(io->r);
        if (index == 0) {
            *p = NULL;
        } else if (index > t->count) {
            bad(io);
            *p = NULL;
        } else {
            *p = t->items[index - 1];
        }
        break;
    }
}

static void io_expr(struct io *io, struct expr **e)
{
    void *p = *e;

    io_ref(io, T_EXPR, &p);
    *e = p;
}

/* The const forms of the references. One walk reads and writes, and a
   read fills the reference, so the table of references holds mutable
   pointers and the const of the field goes at the cast. */
static void io_cexpr(struct io *io, const struct expr **e)
{
    void *p = (void *)*e;

    io_ref(io, T_EXPR, &p);
    *e = p;
}

static void io_stmt(struct io *io, struct stmt **s)
{
    void *p = *s;

    io_ref(io, T_STMT, &p);
    *s = p;
}

static void io_block(struct io *io, struct block **b)
{
    void *p = *b;

    io_ref(io, T_BLOCK, &p);
    *b = p;
}

static void io_typex(struct io *io, struct type_expr **x)
{
    void *p = *x;

    io_ref(io, T_TYPEX, &p);
    *x = p;
}

static void io_item(struct io *io, struct item **it)
{
    void *p = *it;

    io_ref(io, T_ITEM, &p);
    *it = p;
}

static void io_citem(struct io *io, const struct item **it)
{
    void *p = (void *)*it;

    io_ref(io, T_ITEM, &p);
    *it = p;
}

/* Symbols */

/* Whether sym belongs to the tree. That is a local, a parameter, a
   constant of a block, a type parameter or an anonymous function. The copy
   makes each of these anew. */
static bool local_symbol(const struct symbol *sym)
{
    if (sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM) {
        return true;
    }
    if (sym->kind == SYMBOL_CONST && sym->stmt != NULL) {
        return true;
    }
    if (sym->kind == SYMBOL_STRUCT && sym->type != NULL &&
        sym->type->kind == TYPE_PARAM) {
        return true;
    }
    return sym->kind == SYMBOL_FN && sym->item != NULL &&
           sym->item->enclosing != NULL;
}

static void add_extern(struct io *io, const struct symbol *sym);

static void note_named(struct tree *t, uint32_t index)
{
    t->named = alloc_grow(t->named, &t->named_capacity, t->named_count,
                          sizeof *t->named);
    t->named[t->named_count++] = index;
}

/* Add the reference index of a symbol to the digest d. A symbol of the
   tree stands as its place in the tree, and one of another item as the
   digest of its record, by the DESIGN of struct antl_digest. */
static void digest_symbol(const struct io *io, struct antl_digest *d,
                          uint32_t index)
{
    if (d != NULL) {
        antl_digest_u64(d, (index & SYM_EXTERN) != 0
                               ? io->extern_digests[index & ~SYM_EXTERN]
                               : index);
    }
}

static void io_sym(struct io *io, struct symbol **s)
{
    struct table *t = &io->t->tables[T_SYM];
    uint32_t index = 0;

    switch (io->mode) {
    case IO_COLLECT:
        if (*s == NULL) {
            break;
        }
        if (local_symbol(*s)) {
            if (!ptr_index_get(&t->index, *s, &index)) {
                collect(io, T_SYM, *s);
            }
        } else {
            add_extern(io, *s);
        }
        break;
    case IO_WRITE:
        if (*s != NULL) {
            if (local_symbol(*s)) {
                if (!ptr_index_get(&t->index, *s, &index)) {
                    bad(io);
                }
                index++;
            } else if (ptr_index_get(&io->all->externs, *s, &index)) {
                if (io->notes) {
                    note_named(io->t, index);
                }
                index |= SYM_EXTERN;
            } else {
                bad(io);
            }
        }
        antl_digest_hold(io->w->digest);
        antl_put_u32(io->w, index);
        antl_digest_release(io->w->digest);
        digest_symbol(io, io->w->digest, index);
        break;
    case IO_READ:
        antl_digest_hold(io->r->digest);
        index = antl_get_u32(io->r);
        antl_digest_release(io->r->digest);
        if (index == 0) {
            *s = NULL;
            digest_symbol(io, io->r->digest, index);
        } else if ((index & SYM_EXTERN) != 0) {
            index &= ~SYM_EXTERN;
            if (index >= io->extern_count) {
                bad(io);
                *s = NULL;
            } else {
                *s = io->externs[index];
                digest_symbol(io, io->r->digest, index | SYM_EXTERN);
            }
        } else if (index > t->count) {
            bad(io);
            *s = NULL;
        } else {
            *s = t->items[index - 1];
            digest_symbol(io, io->r->digest, index);
        }
        break;
    }
}

/* Lists */

/* The bytes each field takes in the file, which give the least size of
   an element of a list below. A reference is the index of a record, a
   symbol or a type. A name and a text are their count, which the bytes
   follow. */
enum {
    W_BYTE = 1,
    W_U32 = 4,
    W_REF = 4,
    W_NAME = 4,
    W_POS = 8
};

/* A count, and in the reader an array of that many zeroed elements.
   least is the fewest bytes one element takes in the file, the sum of
   the widths of the fields the walker reads for each. The reader
   refuses a count the rest of the file cannot hold before it allocates.
   A field added to an element only raises its size, so the sum stays a
   bound. */
static void io_count(struct io *io, void **array, size_t *count, size_t size,
                     size_t least)
{
    if (!reading(io)) {
        io_size(io, count);
        return;
    }
    *count = antl_get_count(io->r, least);
    *array = *count == 0 ? NULL : antl_allocate(io->r, *count, size);
    if (failed(io)) {
        *count = 0;
    }
}

static void io_exprs(struct io *io, struct expr ***list, size_t *count)
{
    void *array = *list;
    size_t i;

    io_count(io, &array, count, sizeof **list, W_REF);
    *list = array;
    for (i = 0; i < *count && !failed(io); i++) {
        io_expr(io, &(*list)[i]);
    }
}

static void io_inits(struct io *io, struct field_init **list, size_t *count)
{
    void *array = *list;
    size_t i;

    io_count(io, &array, count, sizeof **list, W_NAME + W_POS + W_REF);
    *list = array;
    for (i = 0; i < *count && !failed(io); i++) {
        io_name(io, &(*list)[i].name);
        io_pos(io, &(*list)[i].pos);
        io_expr(io, &(*list)[i].value);
    }
}

static void io_bindings(struct io *io, struct binding **list, size_t *count)
{
    void *array = *list;
    size_t i;

    io_count(io, &array, count, sizeof **list,
             W_NAME + W_POS + W_REF + W_BYTE);
    *list = array;
    for (i = 0; i < *count && !failed(io); i++) {
        io_name(io, &(*list)[i].name);
        io_pos(io, &(*list)[i].pos);
        io_sym(io, &(*list)[i].symbol);
    }
}

static void io_arms(struct io *io, struct switch_arm **list, size_t *count)
{
    void *array = *list;
    size_t i;

    io_count(io, &array, count, sizeof **list,
             W_U32 + W_POS + W_REF);
    *list = array;
    for (i = 0; i < *count && !failed(io); i++) {
        struct switch_arm *a = &(*list)[i];
        io_exprs(io, &a->values, &a->value_count);
        io_pos(io, &a->pos);
        io_stmt(io, &a->body);
    }
}

static void io_handler(struct io *io, struct handler *h)
{
    IO_ENUM(io, h->kind, HANDLE_TRY);
    io_name(io, &h->name);
    io_pos(io, &h->pos);
    io_pos(io, &h->at);
    io_block(io, &h->body);
    io_sym(io, &h->symbol);
}

static void io_iteration(struct io *io, struct iteration *it)
{
    io_sym(io, &it->cursor);
    io_expr(io, &it->start);
    io_expr(io, &it->step);
    io_expr(io, &it->changed);
    io_expr(io, &it->change_file);
    io_expr(io, &it->change_file_length);
    io_expr(io, &it->change_line);
}

/* Records */

static void io_typex_body(struct io *io, struct type_expr *x)
{
    void *array;
    size_t i;

    IO_ENUM(io, x->kind, TYPEX_OPTIONAL);
    io_pos(io, &x->pos);
    IO_ENUM(io, x->builtin, TYPE_NAME_C_WCHAR);
    io_name(io, &x->module);
    io_name(io, &x->name);
    io_typex(io, &x->element);
    io_bool(io, &x->nullable);
    io_expr(io, &x->length);
    array = x->params;
    io_count(io, &array, &x->param_count, sizeof *x->params, W_REF);
    x->params = array;
    for (i = 0; i < x->param_count && !failed(io); i++) {
        io_typex(io, &x->params[i]);
    }
    io_typex(io, &x->result);
    io_bool(io, &x->may_fail);
    io_bool(io, &x->never);
    io_bool(io, &x->worker);
    io_type(io, &x->type);
}

static void io_sym_body(struct io *io, struct symbol *s)
{
    IO_ENUM(io, s->kind, SYMBOL_GLOBAL);
    io_name(io, &s->name);
    io_pos(io, &s->pos);
    io_type(io, &s->type);
    io_citem(io, &s->item);
    io_stmt(io, &s->stmt);
    io_value(io, &s->value);
    IO_ENUM(io, s->state, EVAL_DONE);
    io_bool(io, &s->address_taken);
    io_bool(io, &s->read_only);
    io_name(io, &s->copy_of);
    io_bool(io, &s->walked_part);
    io_bool(io, &s->worker);
    io_bool(io, &s->may_fail);
    io_bool(io, &s->caught);
    io_bool(io, &s->holds_view);
    io_bool(io, &s->captured);
    io_citem(io, &s->frame);
    io_int(io, &s->depth);
}

static void io_params(struct io *io, struct param **list, size_t *count)
{
    void *array = *list;
    size_t i;

    io_count(io, &array, count, sizeof **list,
             W_NAME + W_POS + 2 * W_REF + 3 * W_BYTE);
    *list = array;
    for (i = 0; i < *count && !failed(io); i++) {
        struct param *p = &(*list)[i];
        io_name(io, &p->name);
        io_pos(io, &p->pos);
        io_typex(io, &p->type);
        io_sym(io, &p->symbol);
        io_bool(io, &p->keep);
    }
}

/* An anonymous function. */
static void io_item_body(struct io *io, struct item *it)
{
    void *array;
    size_t i;

    IO_ENUM(io, it->kind, ITEM_CLASS);
    io_pos(io, &it->pos);
    io_name(io, &it->name);
    io_pos(io, &it->name_pos);
    io_params(io, &it->params, &it->param_count);
    io_typex(io, &it->result);
    io_bool(io, &it->may_fail);
    io_pos(io, &it->may_fail_pos);
    io_bool(io, &it->never);
    io_bool(io, &it->worker);
    io_block(io, &it->body);
    io_sym(io, &it->symbol);
    io_bool(io, &it->has_self);
    io_sym(io, &it->self);
    io_item(io, &it->enclosing);
    array = it->captures;
    io_count(io, &array, &it->capture_count, sizeof *it->captures,
             W_REF);
    it->captures = array;
    /* The writer reads the tree and changes none of it, so only the
       reader sets the room of the list it made. */
    if (reading(io)) {
        it->capture_capacity = it->capture_count;
    }
    for (i = 0; i < it->capture_count && !failed(io); i++) {
        io_sym(io, &it->captures[i]);
    }
}

static void io_block_body(struct io *io, struct block *b)
{
    void *array = b->stmts;
    size_t i;

    io_pos(io, &b->pos);
    io_pos(io, &b->end);
    io_count(io, &array, &b->count, sizeof *b->stmts, W_REF);
    b->stmts = array;
    for (i = 0; i < b->count && !failed(io); i++) {
        io_stmt(io, &b->stmts[i]);
    }
}

static void io_format(struct io *io, struct expr *e)
{
    void *array = e->as.format.parts;
    size_t i;

    io_count(io, &array, &e->as.format.count, sizeof *e->as.format.parts,
             2 * W_NAME + 4 * W_REF + 3 * W_BYTE + 2 * W_U32 + W_POS);
    e->as.format.parts = array;
    for (i = 0; i < e->as.format.count && !failed(io); i++) {
        struct format_part *p = &e->as.format.parts[i];
        io_text(io, &p->text);
        io_expr(io, &p->value);
        io_char(io, &p->spec.align);
        io_bool(io, &p->spec.zero);
        io_i32(io, &p->spec.width);
        io_i32(io, &p->spec.precision);
        io_char(io, &p->spec.kind);
        io_pos(io, &p->pos);
        io_text(io, &p->source);
        io_sym(io, &p->bound);
        io_expr(io, &p->text_call);
        io_expr(io, &p->value_call);
    }
    io_bool(io, &e->as.format.raw);
    io_bool(io, &e->as.format.body);
    io_expr(io, &e->as.format.closure);
    io_expr(io, &e->as.format.text);
    io_expr(io, &e->as.format.writer);
}

static void io_call(struct io *io, struct expr *e)
{
    void *array;
    size_t i;

    io_expr(io, &e->as.call.callee);
    io_exprs(io, &e->as.call.args, &e->as.call.arg_count);
    io_type(io, &e->as.call.dispatch);
    io_name(io, &e->as.call.entry);
    io_bool(io, &e->as.call.reversed);
    io_bool(io, &e->as.call.of_operator);
    io_handler(io, &e->as.call.handler);
    io_expr(io, &e->as.call.out);
    io_type(io, &e->as.call.builds);
    io_bool(io, &e->as.call.on_heap);
    io_bool(io, &e->as.call.tested);
    io_cexpr(io, &e->as.call.pattern);
    io_bool(io, &e->as.call.hashes);
    io_exprs(io, &e->as.call.hash_calls, &e->as.call.hash_count);
    IO_ENUM(io, e->as.call.thread, THREAD_CALL_WITH);
    array = e->as.call.copy_args;
    io_count(io, &array, &e->as.call.copy_count,
             sizeof *e->as.call.copy_args, W_REF);
    e->as.call.copy_args = array;
    for (i = 0; i < e->as.call.copy_count && !failed(io); i++) {
        io_type(io, &e->as.call.copy_args[i]);
    }
}

static void io_expr_body(struct io *io, struct expr *e)
{
    IO_ENUM(io, e->kind, EXPR_PATTERN);
    io_pos(io, &e->pos);
    io_text(io, &e->spelling);
    io_type(io, &e->type);
    io_sym(io, &e->symbol);
    /* A node the checker built checked, as the receiver of a nested
       hash call, which a copy hands to the checker again as it stands. */
    io_bool(io, &e->prechecked);
    io_bool(io, &e->to_context);
    io_type(io, &e->to_optional);
    io_type(io, &e->param_type);
    switch (e->kind) {
    case EXPR_INT:
        io_u64(io, &e->as.integer);
        break;
    case EXPR_CHAR:
        io_u32(io, &e->as.character);
        break;
    case EXPR_BOOL:
        io_bool(io, &e->as.boolean);
        break;
    case EXPR_FLOAT:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_PATTERN:
        io_text(io, &e->as.text);
        break;
    case EXPR_NAME:
        io_name(io, &e->as.name);
        break;
    case EXPR_UNARY:
        io_token(io, &e->as.unary.op);
        io_expr(io, &e->as.unary.operand);
        break;
    case EXPR_BINARY:
        io_token(io, &e->as.binary.op);
        io_expr(io, &e->as.binary.left);
        io_expr(io, &e->as.binary.right);
        io_bool(io, &e->as.binary.equals);
        io_exprs(io, &e->as.binary.eq_calls, &e->as.binary.eq_count);
        break;
    case EXPR_CAST:
        io_expr(io, &e->as.cast.operand);
        io_typex(io, &e->as.cast.type);
        io_bool(io, &e->as.cast.checked);
        break;
    case EXPR_CALL:
        io_call(io, e);
        break;
    case EXPR_INDEX:
        io_expr(io, &e->as.index.base);
        io_expr(io, &e->as.index.index);
        break;
    case EXPR_SLICE:
        io_expr(io, &e->as.slice.base);
        io_expr(io, &e->as.slice.low);
        io_expr(io, &e->as.slice.high);
        break;
    case EXPR_FIELD:
        io_expr(io, &e->as.field.base);
        io_name(io, &e->as.field.name);
        io_bool(io, &e->as.field.checked);
        io_u32(io, &e->as.field.enum_value);
        io_bool(io, &e->as.field.promoted);
        io_bool(io, &e->as.field.element);
        break;
    case EXPR_STRUCT_LIT:
        io_name(io, &e->as.struct_lit.module);
        io_name(io, &e->as.struct_lit.name);
        io_inits(io, &e->as.struct_lit.fields, &e->as.struct_lit.field_count);
        io_bool(io, &e->as.struct_lit.called);
        break;
    case EXPR_TUPLE:
        io_exprs(io, &e->as.tuple.elements, &e->as.tuple.count);
        break;
    case EXPR_SLICE_LIT:
        io_typex(io, &e->as.slice_lit.element);
        io_inits(io, &e->as.slice_lit.fields, &e->as.slice_lit.field_count);
        break;
    case EXPR_ARRAY_LIT:
        io_exprs(io, &e->as.array_lit.elements, &e->as.array_lit.count);
        break;
    case EXPR_ARRAY_REPEAT:
        io_expr(io, &e->as.array_repeat.value);
        io_expr(io, &e->as.array_repeat.count);
        break;
    case EXPR_ALLOC:
        io_typex(io, &e->as.alloc.type);
        io_expr(io, &e->as.alloc.count);
        io_expr(io, &e->as.alloc.value);
        break;
    case EXPR_DELETE:
        io_expr(io, &e->as.delete_operand);
        break;
    case EXPR_SIZE_OF:
        io_typex(io, &e->as.size_of);
        break;
    case EXPR_FORMAT:
        io_format(io, e);
        break;
    case EXPR_FN:
        io_item(io, &e->as.fn);
        break;
    case EXPR_NONE:
    case EXPR_HERE:
        break;
    }
}

static void io_stmt_body(struct io *io, struct stmt *s)
{
    void *array;
    size_t i;

    IO_ENUM(io, s->kind, STMT_BLOCK);
    io_pos(io, &s->pos);
    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        io_name(io, &s->as.let.name);
        io_pos(io, &s->as.let.name_pos);
        io_typex(io, &s->as.let.type);
        io_expr(io, &s->as.let.value);
        io_sym(io, &s->as.let.symbol);
        io_block(io, &s->as.let.otherwise);
        io_bindings(io, &s->as.let.names, &s->as.let.name_count);
        break;
    case STMT_EXPR:
        io_expr(io, &s->as.expr);
        break;
    case STMT_ASSIGN:
        io_token(io, &s->as.assign.op);
        io_expr(io, &s->as.assign.target);
        io_expr(io, &s->as.assign.value);
        break;
    case STMT_IF:
        array = s->as.if_chain.branches;
        io_count(io, &array, &s->as.if_chain.count,
                 sizeof *s->as.if_chain.branches, 2 * W_REF);
        s->as.if_chain.branches = array;
        for (i = 0; i < s->as.if_chain.count && !failed(io); i++) {
            io_expr(io, &s->as.if_chain.branches[i].cond);
            io_block(io, &s->as.if_chain.branches[i].body);
        }
        io_block(io, &s->as.if_chain.else_body);
        break;
    case STMT_WHILE:
        io_expr(io, &s->as.loop.cond);
        io_block(io, &s->as.loop.body);
        break;
    case STMT_FOR:
        io_bindings(io, &s->as.for_loop.names, &s->as.for_loop.name_count);
        io_bool(io, &s->as.for_loop.pattern);
        io_sym(io, &s->as.for_loop.element);
        io_expr(io, &s->as.for_loop.low);
        io_expr(io, &s->as.for_loop.high);
        io_expr(io, &s->as.for_loop.over);
        io_expr(io, &s->as.for_loop.step);
        io_pos(io, &s->as.for_loop.step_pos);
        io_i64(io, &s->as.for_loop.step_value);
        io_bool(io, &s->as.for_loop.by_pointer);
        io_text(io, &s->as.for_loop.over_text);
        io_block(io, &s->as.for_loop.body);
        io_iteration(io, &s->as.for_loop.hooks);
        break;
    case STMT_DEFER:
        io_stmt(io, &s->as.deferred);
        break;
    case STMT_FAIL:
        io_expr(io, &s->as.fail.value);
        io_sym(io, &s->as.fail.make);
        io_type(io, &s->as.fail.error);
        io_sym(io, &s->as.fail.capture);
        break;
    case STMT_SWITCH:
        io_expr(io, &s->as.switch_stmt.value);
        io_arms(io, &s->as.switch_stmt.arms, &s->as.switch_stmt.count);
        io_stmt(io, &s->as.switch_stmt.otherwise);
        io_bool(io, &s->as.switch_stmt.if_let);
        break;
    case STMT_ASSERT:
        io_expr(io, &s->as.assertion.cond);
        io_text(io, &s->as.assertion.message);
        io_text(io, &s->as.assertion.text);
        break;
    case STMT_RETURN:
        io_expr(io, &s->as.return_value);
        break;
    case STMT_YIELD:
        io_expr(io, &s->as.yielded);
        break;
    case STMT_BLOCK:
        io_block(io, &s->as.block);
        break;
    case STMT_BREAK:
    case STMT_CONTINUE:
        break;
    }
}

/* The collecting pass: add p to its table and walk what it names. */
static void collect(struct io *io, int kind, void *p)
{
    table_add(&io->t->tables[kind], p);
    switch (kind) {
    case T_SYM:
        io_sym_body(io, p);
        break;
    case T_ITEM:
        io_item_body(io, p);
        break;
    case T_BLOCK:
        io_block_body(io, p);
        break;
    case T_STMT:
        io_stmt_body(io, p);
        break;
    case T_EXPR:
        io_expr_body(io, p);
        break;
    case T_TYPEX:
        io_typex_body(io, p);
        break;
    default:
        break;
    }
}

/* The symbols of other items */

/* DESIGN: a body names items that are not part of its tree. They are
   functions, constants and types of its own module or of another, and
   the functions of a struct or a class. Each is written once, with its
   kind, its name, its type and the module it lives in. Lowering calls it
   by the last two. A reader takes the symbol of the library it names
   when that library carries it. A generic, a function of a generic and
   a function of a class of another module are then the ones the program
   knows.
   It makes the symbol from the record for a private item, which only
   the module of the generic sees. The object of a module keeps each of
   its functions global for the other modules, so the call links. */
enum extern_lookup { LOOK_NONE, LOOK_MEMBER, LOOK_GENERIC };

static const char *home_of(const struct io *io, const struct symbol *sym)
{
    return sym->home != NULL ? sym->home->module : io->w->iface->module;
}

static void add_extern(struct io *io, const struct symbol *sym)
{
    struct writer *w = io->w;
    const struct item *it = sym->item;
    uint32_t index;

    if (ptr_index_get(&io->all->externs, sym, &index)) {
        return;
    }
    w->externs = alloc_grow(w->externs, &w->extern_capacity,
                            w->extern_count, sizeof *w->externs);
    ptr_index_put(&io->all->externs, sym, (uint32_t)w->extern_count);
    w->externs[w->extern_count++] = sym;
    if (sym->type != NULL) {
        antl_visit_type(w, sym->type);
    }
    if (sym->value != NULL) {
        antl_visit_value(w, sym->value);
    }
    if (it != NULL && it->owner != NULL && it->owner->symbol != NULL &&
        it->owner->symbol->type != NULL) {
        antl_visit_type(w, it->owner->symbol->type);
    }
}

static void put_extern(struct writer *w, struct io *io,
                       const struct symbol *sym)
{
    /* A module variable carries no record of its item, and its reader
       finds it by its name and its home. */
    const struct item *it =
        sym->item != NULL && sym->item->kind == ITEM_VAR ? NULL : sym->item;
    const char *home = home_of(io, sym);
    uint8_t lookup = LOOK_NONE;

    if (it != NULL && it->owner != NULL && it->owner->symbol != NULL &&
        it->owner->symbol->type != NULL) {
        lookup = LOOK_MEMBER;
    } else if (it != NULL && sym->kind == SYMBOL_FN &&
               it->type_param_count > 0) {
        lookup = LOOK_GENERIC;
    }
    antl_put_u8(w, (uint8_t)sym->kind);
    antl_put_bytes(w, sym->name.text, sym->name.length);
    antl_digest_hold(w->digest);
    antl_put_type_ref(w, sym->type);
    antl_digest_release(w->digest);
    antl_put_bytes(w, home, strlen(home));
    antl_put_u8(w, (uint8_t)((unsigned)sym->exported |
                             (unsigned)sym->variadic << 1 |
                             (unsigned)sym->may_fail << 2 |
                             (unsigned)sym->worker << 3));
    antl_put_u8(w, lookup);
    if (lookup == LOOK_MEMBER) {
        antl_put_type_ref(w, it->owner->symbol->type);
    }
    /* A function of the root is a symbol of the runtime. */
    antl_put_bytes(w, it != NULL && it->runtime != NULL ? it->runtime : "",
                   it != NULL && it->runtime != NULL ? strlen(it->runtime)
                                                     : 0);
    /* The reader knows the type after these. */
    antl_digest_type(w->digest, sym->type);
    antl_put_u8(w, it != NULL);
    if (it != NULL) {
        antl_put_bytes(w, it->name.text, it->name.length);
        antl_put_u8(w, (uint8_t)((unsigned)it->contract |
                                 (unsigned)it->is_operator << 2 |
                                 (unsigned)it->has_self << 3 |
                                 (unsigned)it->may_fail << 4 |
                                 (unsigned)it->is_abstract << 5 |
                                 (unsigned)it->never << 6));
        antl_put_u8(w, (uint8_t)it->vis);
    }
    antl_put_u8(w, sym->kind == SYMBOL_CONST && sym->value != NULL);
    if (sym->kind == SYMBOL_CONST && sym->value != NULL) {
        antl_put_value(w, sym->value);
    }
}

/* The generic function or type named name among the generics of iface. */
static struct item *generic_named(const struct interface *iface,
                                  const struct name *name, bool fn)
{
    size_t i;

    for (i = 0; iface != NULL && i < iface->generic_count; i++) {
        struct item *it = iface->generics[i];
        if ((it->kind == ITEM_FN) == fn && types_same_name(&it->name, name)) {
            return it;
        }
    }
    return NULL;
}

/* The function record of an extern symbol: its name, its marks and
   its visibility. runtime is its C symbol, empty for one that
   is not of the root. */
static void read_extern_fn(struct reader *r, struct symbol *sym,
                           const char *runtime)
{
    struct item *it = antl_allocate(r, 1, sizeof *it);
    uint8_t flags;

    it->kind = ITEM_FN;
    it->name = antl_get_name(r);
    flags = antl_get_u8(r);
    it->contract = (enum fn_contract)(flags & 3);
    it->is_operator = (flags >> 2 & 1) != 0;
    it->has_self = (flags >> 3 & 1) != 0;
    it->may_fail = (flags >> 4 & 1) != 0;
    it->is_abstract = (flags >> 5 & 1) != 0;
    it->never = (flags >> 6 & 1) != 0;
    it->vis = (enum visibility)antl_get_u8(r);
    it->pub = types_in_table(it, false);
    if ((flags & 3) > FN_CONCRETE || flags > 127 || it->vis > VIS_PUB) {
        antl_damaged(r);
    }
    if (runtime[0] != '\0') {
        it->runtime = runtime;
    }
    it->symbol = sym;
    sym->item = it;
}

/* DESIGN: by "Answers of 2026-11-12" in docs/decisions.md, every
   function a program uses is found in the library file of its module. A
   generic of this file that calls a function of another library, which
   the file of that library lacks, stops the read here, as a struct and a
   generic it lacks stop it. Only the record of a function of this file's
   own module stands for it, since the library leaves out the private
   functions that only the module sees. A function of the root lives in
   the runtime and in no library file. */
static bool must_be_found(const struct reader *r, const struct symbol *sym,
                          const struct interface *lib)
{
    return lib != r->iface && sym->kind == SYMBOL_FN &&
           (sym->item == NULL || sym->item->runtime == NULL);
}

/* The symbol of the function of a class of lib whose symbol is named
   name, as `T.f` or `T.Q.f`, or NULL. The record of a function of a
   class read from a library file names no owner, so it stands as an item
   does. */
static const struct symbol *class_has(const struct interface *lib,
                                      const struct name *name)
{
    size_t i;
    size_t j;

    for (i = 0; i < lib->item_count; i++) {
        const struct symbol *s = lib->items[i];
        if (s->kind != SYMBOL_STRUCT || s->type == NULL) {
            continue;
        }
        for (j = 0; j < s->type->member_count; j++) {
            const struct item *m = s->type->members[j];
            if (m->symbol != NULL &&
                types_same_name(&m->symbol->name, name)) {
                return m->symbol;
            }
        }
    }
    return NULL;
}

/* DESIGN: by the third answer of "Answers of 2026-11-12" in
   docs/decisions.md, a generic of this file that calls a function of
   another library was checked against the signature the record of the
   function carries, the one of the file of that library at the build.
   A copy the program makes of it calls the function of the later file,
   so a later signature that differs stops the read, as R127 stops a C
   function with two. The signatures are compared as types_signature
   writes them. Returns false when the read stops. */
static bool same_function(struct reader *r, const struct symbol *sym,
                          const struct symbol *found,
                          const struct interface *lib)
{
    struct text was = {0};
    struct text is = {0};
    bool self = sym->item != NULL && sym->item->has_self;
    bool same;

    if (found == NULL || found == sym || !must_be_found(r, sym, lib) ||
        found->type == NULL || sym->type == NULL) {
        return true;
    }
    types_signature(&was, sym->type, self);
    types_signature(&is, found->type, self);
    same = strcmp(text_cstr(&was), text_cstr(&is)) == 0;
    if (!same) {
        antl_fail(r, "needs function `%s.%.*s` as `%s`, and the library "
                     "holds it as `%s`",
                  lib->module, (int)sym->name.length, sym->name.text,
                  text_cstr(&was), text_cstr(&is));
    }
    text_free(&was);
    text_free(&is);
    return same;
}

/* The library's own symbol for the extern sym of lib, where it carries
   one, found as lookup says: a member of owner, a generic or an item. */
static struct symbol *library_symbol(struct reader *r, struct symbol *sym,
                                     const struct interface *lib,
                                     uint8_t lookup, const struct type *owner)
{
    size_t i;

    if (lookup == LOOK_MEMBER) {
        for (i = 0; i < owner->member_count; i++) {
            const struct item *m = owner->members[i];
            if (m->symbol != NULL &&
                types_same_name(&m->symbol->name, &sym->name)) {
                return same_function(r, sym, m->symbol, lib) ? m->symbol
                                                             : NULL;
            }
        }
        if (must_be_found(r, sym, lib)) {
            antl_fail(r, "needs function `%s.%.*s`", lib->module,
                      (int)sym->name.length, sym->name.text);
            return NULL;
        }
        return sym;
    }
    if (lookup == LOOK_GENERIC) {
        struct item *g = generic_named(lib, &sym->name, true);
        if (g == NULL) {
            antl_fail(r, "needs generic `%s.%.*s`", lib->module,
                      (int)sym->name.length, sym->name.text);
            return NULL;
        }
        return same_function(r, sym, g->symbol, lib) ? g->symbol : NULL;
    }
    for (i = 0; lib != r->iface && i < lib->item_count; i++) {
        struct symbol *s = lib->items[i];
        if (s->kind == sym->kind && types_same_name(&s->name, &sym->name)) {
            return same_function(r, sym, s, lib) ? s : NULL;
        }
    }
    if (must_be_found(r, sym, lib)) {
        const struct symbol *member = class_has(lib, &sym->name);
        if (member == NULL) {
            antl_fail(r, "needs function `%s.%.*s`", lib->module,
                      (int)sym->name.length, sym->name.text);
            return NULL;
        }
        if (!same_function(r, sym, member, lib)) {
            return NULL;
        }
    }
    return sym;
}

static struct symbol *read_extern(struct reader *r)
{
    struct symbol *sym = antl_allocate(r, 1, sizeof *sym);
    uint8_t kind = antl_get_u8(r);
    uint32_t type_index;
    struct name home;
    uint8_t marks;
    uint8_t lookup;
    const char *runtime;
    const struct interface *lib;
    struct type *owner = NULL;

    sym->name = antl_get_name(r);
    antl_digest_hold(r->digest);
    type_index = antl_get_u32(r);
    antl_digest_release(r->digest);
    home = antl_get_name(r);
    marks = antl_get_u8(r);
    lookup = antl_get_u8(r);
    if (r->failed || kind > SYMBOL_GLOBAL || type_index >= r->table_count ||
        marks > 15 || lookup > LOOK_GENERIC) {
        antl_damaged(r);
        return NULL;
    }
    if (lookup == LOOK_MEMBER) {
        owner = antl_type_ref(r, r->table_count);
    }
    /* The C symbol of a function of the root is a C string, so a NUL
       inside it is refused. */
    runtime = antl_get_cstr(r);
    sym->kind = (enum symbol_kind)kind;
    sym->type = r->table[type_index];
    antl_digest_type(r->digest, sym->type);
    sym->exported = (marks & 1) != 0;
    sym->variadic = (marks >> 1 & 1) != 0;
    sym->may_fail = (marks >> 2 & 1) != 0;
    sym->worker = (marks >> 3 & 1) != 0;
    sym->state = EVAL_DONE;
    lib = antl_name_equals(&home, r->iface->module) ? r->iface
                                                    : antl_library(r, &home);
    if (lib == NULL && !r->failed) {
        antl_fail(r, "needs module of `%.*s.%.*s`", (int)home.length,
                  home.text, (int)sym->name.length, sym->name.text);
        return NULL;
    }
    sym->home = lib;
    if (antl_get_flag(r)) {
        read_extern_fn(r, sym, runtime);
    }
    if (antl_get_flag(r)) {
        struct const_value *value = antl_allocate(r, 1, sizeof *value);
        if (!antl_read_value(r, sym->type, value, 0)) {
            antl_damaged(r);
        }
        sym->value = value;
    }
    if (!r->failed && !antl_verify_extern(sym)) {
        antl_damaged(r);
    }
    if (r->failed) {
        return NULL;
    }
    return library_symbol(r, sym, lib, lookup, owner);
}

/* The declarations of the generics */

/* DESIGN: the declaration of a generic follows the type table. A
   function carries its name, its position, its level, its type and its
   marks: `may fail` and `-> never`. The checker reads them
   from the declaration when it looks for the hook of a type. The names
   and defaults of its parameters and its type parameters follow. A
   struct or a class carries its type and the marks of its
   declaration. Both then carry the digest of the private functions their
   bodies reach, see reached_digests. The entry of the type holds its
   fields, its functions and its parameters. A `pub` generic stands among
   the items as well, and the reader gives that symbol the declaration. */
static void put_declaration(struct writer *w, const struct item *it,
                            uint64_t reached)
{
    size_t i;

    antl_put_u8(w, (uint8_t)it->kind);
    antl_put_bytes(w, it->name.text, it->name.length);
    antl_put_u32(w, (uint32_t)it->pos.line);
    antl_put_u32(w, (uint32_t)it->pos.column);
    antl_put_u8(w, (uint8_t)it->vis);
    antl_put_type_ref(w, it->symbol->type);
    if (it->kind == ITEM_FN) {
        antl_put_u8(w, (uint8_t)((unsigned)it->may_fail |
                                 (unsigned)it->never << 1));
        antl_put_count(w, it->param_count);
        for (i = 0; i < it->param_count; i++) {
            antl_put_bytes(w, it->params[i].name.text,
                           it->params[i].name.length);
        }
        antl_put_param_defaults(w, it->symbol);
        antl_put_keeps(w, it->symbol);
        antl_put_count(w, it->type_param_count);
        for (i = 0; i < it->type_param_count; i++) {
            antl_put_type_ref(w, it->type_params[i].type);
        }
    } else {
        antl_put_u8(w, (uint8_t)((unsigned)it->is_abstract |
                                 (unsigned)it->packed << 1));
    }
    antl_put_u64(w, reached);
    /* The doc text stays out of the digest, which --strip-docs would
       change. */
    antl_digest_hold(w->digest);
    antl_put_bytes(w, it->doc.text, w->strip_docs ? 0 : it->doc.length);
    antl_digest_release(w->digest);
}

/* Give the parameter types of it their declaration, and the item its own
   list of them. */
static void own_params(struct reader *r, struct item *it, struct type **types,
                       size_t count)
{
    size_t i;

    it->type_params = antl_allocate(r, count, sizeof *it->type_params);
    for (i = 0; i < count; i++) {
        struct type *p = types[i];
        if (p->declared_by != NULL) {
            /* One parameter belongs to one generic. */
            antl_damaged(r);
            return;
        }
        it->type_params[i] = *p->param;
        p->param = &it->type_params[i];
        p->declared_by = it;
        if (p->walked != NULL) {
            p->walked->declared_by = it;
        }
        if (p->indexed != NULL) {
            p->indexed->declared_by = it;
        }
    }
    it->type_param_count = count;
}

/* The symbol the items section gave a `pub` generic of the module. */
static struct symbol *listed(struct reader *r, const struct name *name,
                             enum symbol_kind kind)
{
    size_t i;

    for (i = 0; i < r->iface->item_count; i++) {
        struct symbol *sym = r->iface->items[i];
        if (sym->kind == kind &&
            types_same_name(&sym->name, name)) {
            return sym;
        }
    }
    return NULL;
}

/* The symbol of the declaration it of type: the one the items section
   listed for a public generic, or a new one. NULL when the
   listed symbol has another type. */
static struct symbol *declared_symbol(struct reader *r, struct item *it,
                                      struct type *type)
{
    enum symbol_kind kind = it->kind == ITEM_FN ? SYMBOL_FN : SYMBOL_STRUCT;
    /* The items section lists a public generic, and the
       declaration joins the symbol listed there. */
    struct symbol *sym = listed(r, &it->name, kind);

    if (it->vis == VIS_PRIVATE || sym == NULL) {
        sym = antl_allocate(r, 1, sizeof *sym);
        sym->kind = kind;
        sym->name = it->name;
        sym->type = type;
        sym->home = r->iface;
        sym->state = EVAL_DONE;
    } else if (sym->type != type) {
        antl_damaged(r);
        return NULL;
    }
    sym->item = it;
    it->symbol = sym;
    return sym;
}

/* The function half of a declaration: its marks, the names, defaults and
   ownership of its parameters and its type parameters. False when the
   record does not describe a function of type. */
static bool read_fn_declaration(struct reader *r, struct item *it,
                                struct symbol *sym, const struct type *type)
{
    uint8_t marks = antl_get_u8(r);
    uint32_t n;
    struct type **params;
    size_t i;

    it->may_fail = (marks & 1) != 0;
    it->never = (marks >> 1 & 1) != 0;
    sym->may_fail = it->may_fail;
    n = antl_get_count(r, 4);
    it->params = antl_allocate(r, n, sizeof *it->params);
    for (i = 0; i < n && !r->failed; i++) {
        it->params[i].name = antl_get_name(r);
    }
    it->param_count = n;
    if (type->kind != TYPE_FN || marks > 3) {
        antl_damaged(r);
        return false;
    }
    if (sym->params == NULL) {
        struct name *names = antl_allocate(r, type->param_count,
                                           sizeof *names);
        for (i = 0; i < n && i < type->param_count; i++) {
            names[i] = it->params[i].name;
        }
        for (; i < type->param_count; i++) {
            names[i].text = "out";
            names[i].length = 3;
        }
        sym->params = names;
    }
    antl_read_param_defaults(r, sym);
    antl_read_keeps(r, sym);
    if (sym->keep_count > type->param_count) {
        antl_damaged(r);
    }
    n = antl_get_count(r, 4);
    params = antl_allocate(r, n, sizeof *params);
    for (i = 0; i < n && !r->failed; i++) {
        params[i] = antl_type_ref(r, r->table_count);
        if (!r->failed && (params[i]->kind != TYPE_PARAM ||
                           params[i]->param == NULL)) {
            antl_damaged(r);
        }
    }
    if (n == 0) {
        antl_damaged(r);
    }
    if (!r->failed) {
        own_params(r, it, params, n);
    }
    return true;
}

/* The type half of a declaration: the marks of a struct or a class,
   which takes the parameters and the members of type. False
   when type is no generic of that kind. */
static bool read_type_declaration(struct reader *r, struct item *it,
                                  struct type *type)
{
    uint8_t marks = antl_get_u8(r);
    size_t i;

    it->is_abstract = (marks & 1) != 0;
    it->packed = (marks >> 1 & 1) != 0;
    if (marks > 3 || type->type_param_count == 0 ||
        type->kind != (it->kind == ITEM_STRUCT  ? TYPE_STRUCT
                       : it->kind == ITEM_CLASS ? TYPE_CLASS
                                                : TYPE_INTERFACE)) {
        antl_damaged(r);
        return false;
    }
    own_params(r, it, type->type_params, type->type_param_count);
    it->members = type->members;
    it->member_count = type->member_count;
    for (i = 0; i < it->member_count; i++) {
        it->members[i]->owner = it;
    }
    return true;
}

static struct item *read_declaration(struct reader *r)
{
    struct item *it = antl_allocate(r, 1, sizeof *it);
    struct symbol *sym;
    uint8_t kind = antl_get_u8(r);
    struct type *type;
    bool read;

    it->name = antl_get_name(r);
    it->pos.line = antl_get_int(r);
    it->pos.column = antl_get_int(r);
    it->name_pos = it->pos;
    it->vis = (enum visibility)antl_get_u8(r);
    type = antl_type_ref(r, r->table_count);
    if (r->failed || it->vis > VIS_PUB ||
        (kind != ITEM_FN && kind != ITEM_STRUCT && kind != ITEM_CLASS &&
         kind != ITEM_INTERFACE)) {
        antl_damaged(r);
        return NULL;
    }
    it->kind = (enum item_kind)kind;
    it->pub = it->vis == VIS_PUB;
    sym = declared_symbol(r, it, type);
    if (sym == NULL) {
        return NULL;
    }
    read = kind == ITEM_FN ? read_fn_declaration(r, it, sym, type)
                           : read_type_declaration(r, it, type);
    if (!read) {
        return NULL;
    }
    it->reached = antl_get_u64(r);
    {
        /* The doc text stays out of the digest, which --strip-docs
           would change. */
        struct name doc;
        antl_digest_hold(r->digest);
        doc = antl_get_name(r);
        antl_digest_release(r->digest);
        it->doc.text = doc.text;
        it->doc.length = doc.length;
        sym->doc = it->doc;
    }
    return r->failed ? NULL : it;
}

/* The bodies */

/* The function a tree belongs to and the facts of its declaration that
   the tables do not hold: its parameters, `self`, its result and its
   body. */
static void io_root(struct io *io, struct item *fn)
{
    size_t count = fn->param_count;
    size_t i;

    io_size(io, &count);
    if (reading(io) && count != fn->param_count) {
        bad(io);
        return;
    }
    for (i = 0; i < count && !failed(io); i++) {
        io_typex(io, &fn->params[i].type);
        io_sym(io, &fn->params[i].symbol);
        io_bool(io, &fn->params[i].keep);
    }
    io_bool(io, &fn->has_self);
    io_sym(io, &fn->self);
    io_typex(io, &fn->result);
    io_bool(io, &fn->never);
    io_block(io, &fn->body);
    io_pos(io, &fn->may_fail_pos);
}

/* The owner of the tree of a function that belongs to no generic. */
#define NO_OWNER UINT32_MAX

static void collect_tree(struct writer *w, struct trees *all,
                         struct item *fn, uint8_t owner_kind, uint32_t owner,
                         uint32_t member)
{
    struct io io;
    struct tree *t;

    all->items = alloc_grow(all->items, &all->capacity, all->count,
                            sizeof *all->items);
    t = &all->items[all->count++];
    memset(t, 0, sizeof *t);
    t->fn = fn;
    t->owner_kind = owner_kind;
    t->owner = owner;
    t->member = member;
    memset(&io, 0, sizeof io);
    io.mode = IO_COLLECT;
    io.w = w;
    io.t = t;
    io.all = all;
    /* The function is item 0 of its tree. */
    table_add(&t->tables[T_ITEM], fn);
    io_root(&io, fn);
}

void antl_visit_generics(struct writer *w)
{
    const struct interface *iface = w->iface;
    struct trees *all = alloc_zeroed(1, sizeof *all);
    size_t i;
    size_t j;

    w->trees = all;
    for (i = 0; i < iface->generic_count; i++) {
        struct item *it = iface->generics[i];
        antl_visit_type(w, it->symbol->type);
        for (j = 0; j < it->type_param_count; j++) {
            antl_visit_type(w, it->type_params[j].type);
        }
        if (it->kind == ITEM_FN) {
            antl_visit_defaults(w, it->symbol);
        }
    }
    for (i = 0; i < iface->generic_count; i++) {
        struct item *it = iface->generics[i];
        const struct type *t = it->symbol->type;
        uint32_t index = 0;
        if (it->kind == ITEM_FN) {
            if (it->body != NULL) {
                collect_tree(w, all, it, 0, (uint32_t)i, 0);
            }
            continue;
        }
        /* The functions of the type in the order its entry carries them. */
        for (j = 0; j < t->member_count; j++) {
            struct item *m = t->members[j];
            if (m->kind != ITEM_FN || m->symbol == NULL) {
                continue;
            }
            if (m->body != NULL) {
                collect_tree(w, all, m, 1, (uint32_t)i, index);
            }
            index++;
        }
    }
}

/* Add the declaration of m, a function or a constant of the body of a
   generic type, to the digest d. Its name ends at a byte no name holds. */
static void digest_member(struct antl_digest *d, const struct item *m)
{
    antl_digest_bytes(d, m->name.text, m->name.length);
    antl_digest_bytes(d, "", 1);
    antl_digest_u64(d, (uint64_t)m->kind | (uint64_t)m->vis << 8 |
                           (uint64_t)m->has_self << 11 |
                           (uint64_t)m->contract << 12);
    antl_digest_type(d, m->symbol->type);
    antl_digest_keeps(d, m->symbol);
}

/* DESIGN: the uses of a parameter are part of the digest of its generic, by
   `G-7` of docs/v2-spec.md. They follow from the generics its body hands
   `T` to as well, whose modules may change while its own tree stays the
   same. */
static void digest_uses(struct antl_digest *d, const struct item *it)
{
    size_t i;

    for (i = 0; i < it->type_param_count; i++) {
        antl_digest_u64(d, it->type_params[i].type->uses);
    }
}

/* The digest of what the type table holds of the generic type t beside its
   definition, which digest_definition of antl_digest.c takes: the
   interfaces it names, and the declarations of its functions and of the
   constants the file carries. The functions come first, as they do in the
   file, so the writer and the reader take one order. */
static void digest_type_entry(struct antl_digest *d, const struct type *t)
{
    size_t i;

    antl_digest_u64(d, t->implement_count);
    for (i = 0; i < t->implement_count; i++) {
        antl_digest_type(d, t->implements[i]);
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->symbol != NULL) {
            digest_member(d, m);
        }
    }
    /* The constants start after a byte that starts no name. */
    antl_digest_bytes(d, "", 1);
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (antl_carried_value(t, m)) {
            digest_member(d, m);
        }
    }
}

static void write_tree(struct writer *w, struct trees *all, struct tree *t,
                       uint64_t *extern_digests, bool notes,
                       struct antl_digest *digest)
{
    struct io io;
    size_t k;
    size_t i;

    memset(&io, 0, sizeof io);
    io.mode = IO_WRITE;
    io.w = w;
    io.t = t;
    io.all = all;
    io.extern_digests = extern_digests;
    io.notes = notes;
    antl_put_u8(w, t->owner_kind);
    antl_put_u32(w, t->owner);
    antl_put_u32(w, t->member);
    w->digest = digest;
    antl_digest_u64(w->digest, t->member);
    for (k = 0; k < T_COUNT; k++) {
        /* Item 0 is the function, which the reader has. */
        antl_put_count(w, t->tables[k].count - (k == T_ITEM ? 1 : 0));
    }
    io_root(&io, t->fn);
    for (i = 0; i < t->tables[T_SYM].count; i++) {
        io_sym_body(&io, t->tables[T_SYM].items[i]);
    }
    for (i = 1; i < t->tables[T_ITEM].count; i++) {
        io_item_body(&io, t->tables[T_ITEM].items[i]);
    }
    for (i = 0; i < t->tables[T_BLOCK].count; i++) {
        io_block_body(&io, t->tables[T_BLOCK].items[i]);
    }
    for (i = 0; i < t->tables[T_STMT].count; i++) {
        io_stmt_body(&io, t->tables[T_STMT].items[i]);
    }
    for (i = 0; i < t->tables[T_EXPR].count; i++) {
        io_expr_body(&io, t->tables[T_EXPR].items[i]);
    }
    for (i = 0; i < t->tables[T_TYPEX].count; i++) {
        io_typex_body(&io, t->tables[T_TYPEX].items[i]);
    }
    w->digest = NULL;
}

static void trees_free(struct trees *all)
{
    size_t i;
    size_t k;

    for (i = 0; i < all->count; i++) {
        for (k = 0; k < T_COUNT; k++) {
            table_free(&all->items[i].tables[k]);
        }
        free(all->items[i].named);
    }
    free(all->items);
    ptr_index_free(&all->externs);
    free(all);
}

/* Write the record of each extern of w, and its digest into digests
   where the caller asks for them. */
static void put_externs(struct writer *w, struct io *io, uint64_t *digests)
{
    size_t i;

    for (i = 0; i < w->extern_count; i++) {
        struct antl_digest each = {IR_HASH_START, 0, NULL};
        w->digest = &each;
        put_extern(w, io, w->externs[i]);
        w->digest = NULL;
        digests[i] = each.hash;
    }
}

/* Whether it, or the generic it is a copy of, is private to its module. */
static bool is_private_item(const struct item *it)
{
    return (it->copied_from != NULL ? it->copied_from : it)->vis ==
           VIS_PRIVATE;
}

/* The item of sym when sym is a function of the module of iface that no
   other module can name, by its own level or by that of its type, and
   NULL for every other symbol. */
static const struct item *private_function(const struct interface *iface,
                                           const struct symbol *sym)
{
    const struct item *it = sym->kind == SYMBOL_FN ? sym->item : NULL;
    const struct item *owner = it != NULL ? it->owner : NULL;

    if (it == NULL || it->body == NULL || it->home_module != NULL ||
        (owner != NULL && owner->home_module != NULL) ||
        (sym->home != NULL && strcmp(sym->home->module, iface->module) != 0)) {
        return NULL;
    }
    return is_private_item(it) || (owner != NULL && is_private_item(owner))
               ? it
               : NULL;
}

/* The digest of the private functions that the trees of the generic
   number owner reach, in turn, in the order the trees name them. trees
   finds the tree of a function and digests holds the one of each. 0 when
   they reach none. */
static uint64_t reached_from(const struct writer *w, const struct trees *all,
                             const struct ptr_index *trees, uint32_t owner,
                             const struct antl_digest *digests)
{
    struct antl_digest d = {IR_HASH_START, 0, NULL};
    size_t *queue = alloc_zeroed(all->count, sizeof *queue);
    bool *seen = alloc_zeroed(all->count, sizeof *seen);
    size_t own;
    size_t count = 0;
    size_t i;
    size_t j;

    for (i = 0; i < all->count; i++) {
        if (all->items[i].owner == owner) {
            queue[count++] = i;
            seen[i] = true;
        }
    }
    own = count;
    for (i = 0; i < count; i++) {
        const struct tree *t = &all->items[queue[i]];
        for (j = 0; j < t->named_count; j++) {
            const struct item *it =
                private_function(w->iface, w->externs[t->named[j]]);
            uint32_t at;
            if (it != NULL && ptr_index_get(trees, it, &at) && !seen[at]) {
                seen[at] = true;
                queue[count++] = at;
                antl_digest_u64(&d, digests[at].hash);
            }
        }
    }
    free(queue);
    free(seen);
    return count > own ? d.hash : 0;
}

/* DESIGN: a copy of a generic behaves by the private functions its body
   reaches as well, so two versions of one of them are two versions of
   the generic, by `G-10` of docs/v2-spec.md. The library file therefore
   carries, for each generic, the digest of the trees of the private
   functions that its trees reach, those that these reach among them. A
   private function is one that no other module can name, and the walk
   ends at a function another module can, which is an item of its own.
   The digest stands in the declaration, so the reader takes it into the
   digest of the generic with no tree of a private function in the file.
   Such a function has one body in the object of its module, which every
   copy calls.

   The trees go through the walker of the generics into bytes that are
   thrown away. Returns one digest per generic of iface, which the caller
   frees, 0 for a generic that reaches no private function. */
static uint64_t *reached_digests(const struct interface *iface)
{
    uint64_t *out = alloc_zeroed(iface->generic_count + 1, sizeof *out);
    struct writer w;
    struct text bytes = {0};
    struct trees *all;
    struct ptr_index trees = {0};
    struct antl_digest *digests;
    uint64_t *extern_digests;
    struct io io;
    bool any = false;
    size_t i;

    memset(&w, 0, sizeof w);
    w.out = &bytes;
    w.iface = iface;
    antl_visit_generics(&w);
    all = w.trees;
    for (i = 0; i < all->count; i++) {
        ptr_index_put(&trees, all->items[i].fn, (uint32_t)i);
    }
    /* A tree adds the functions it names to the externs, so the loop
       reaches those in turn. */
    for (i = 0; i < w.extern_count; i++) {
        const struct item *it = private_function(iface, w.externs[i]);
        uint32_t at;
        if (it == NULL) {
            continue;
        }
        any = true;
        if (!ptr_index_get(&trees, it, &at)) {
            ptr_index_put(&trees, it, (uint32_t)all->count);
            /* The walker writes nothing here, as for io_cexpr. */
            collect_tree(&w, all, (struct item *)it, 0, NO_OWNER, 0);
        }
    }
    if (any) {
        digests = alloc_zeroed(all->count, sizeof *digests);
        extern_digests = alloc_zeroed(w.extern_count, sizeof *extern_digests);
        memset(&io, 0, sizeof io);
        io.mode = IO_WRITE;
        io.w = &w;
        io.all = all;
        put_externs(&w, &io, extern_digests);
        for (i = 0; i < all->count; i++) {
            antl_digest_start(&digests[i]);
            write_tree(&w, all, &all->items[i], extern_digests, true,
                       &digests[i]);
            antl_digest_finish(&digests[i]);
        }
        for (i = 0; i < iface->generic_count; i++) {
            out[i] = reached_from(&w, all, &trees, (uint32_t)i, digests);
        }
        free(digests);
        free(extern_digests);
    }
    /* A generic that was read keeps the one of its file. */
    for (i = 0; i < iface->generic_count; i++) {
        if (iface->generics[i]->reached != 0) {
            out[i] = iface->generics[i]->reached;
        }
    }
    trees_free(all);
    ptr_index_free(&trees);
    free((void *)w.types);
    free((void *)w.externs);
    text_free(&bytes);
    return out;
}

void antl_put_generics(struct writer *w)
{
    const struct interface *iface = w->iface;
    struct trees *all = w->trees;
    uint64_t *extern_digests =
        alloc_zeroed(w->extern_count + 1, sizeof *extern_digests);
    uint64_t *reached = reached_digests(iface);
    struct io io;
    size_t i;

    antl_put_count(w, iface->generic_count);
    for (i = 0; i < iface->generic_count; i++) {
        const struct item *it = iface->generics[i];
        if (w->digests != NULL) {
            w->digest = &w->digests[i];
            antl_digest_start(w->digest);
        }
        put_declaration(w, it, reached[i]);
        digest_uses(w->digest, it);
        if (it->kind != ITEM_FN && w->digest != NULL) {
            digest_type_entry(w->digest, it->symbol->type);
        }
        w->digest = NULL;
    }
    memset(&io, 0, sizeof io);
    io.mode = IO_WRITE;
    io.w = w;
    io.all = all;
    antl_put_count(w, w->extern_count);
    put_externs(w, &io, extern_digests);
    antl_put_count(w, all->count);
    for (i = 0; i < all->count; i++) {
        write_tree(w, all, &all->items[i], extern_digests, false,
                   w->digests != NULL ? &w->digests[all->items[i].owner]
                                      : NULL);
    }
    for (i = 0; w->digests != NULL && i < iface->generic_count; i++) {
        antl_digest_finish(&w->digests[i]);
    }
    free(extern_digests);
    free(reached);
    trees_free(all);
    w->trees = NULL;
}

/* The function of a generic type that a tree belongs to. */
static struct item *tree_owner(struct reader *r, uint8_t kind, uint32_t owner,
                               uint32_t member)
{
    struct interface *iface = r->iface;
    struct item *it;

    if (kind > 1 || owner >= iface->generic_count) {
        antl_damaged(r);
        return NULL;
    }
    it = iface->generics[owner];
    if ((kind == 0) != (it->kind == ITEM_FN) ||
        (kind == 1 && member >= it->member_count)) {
        antl_damaged(r);
        return NULL;
    }
    return kind == 0 ? it : it->members[member];
}

/* DESIGN: the reader gives each table of a tree one array of its
   records, in the order of the file. The verifier then finds the mark of
   a record from its address alone. */
static void read_tree(struct reader *r, struct symbol **externs,
                      uint64_t *extern_digests, uint32_t extern_count,
                      struct antl_digest *digests)
{
    static const size_t sizes[T_COUNT] = {
        sizeof(struct symbol), sizeof(struct item), sizeof(struct block),
        sizeof(struct stmt), sizeof(struct expr), sizeof(struct type_expr)
    };
    /* The fewest bytes a record of each table takes in the file: the
       fields its walker reads before any that depend on its kind. A
       symbol has its kind, name, position, type, item, statement and
       the byte of its value. An anonymous function has its kind, two
       positions, its name, the count of its parameters and its result.
       A block has two positions and a count, a statement its kind, a
       position and a flag. An expression has its kind, its position,
       its spelling, its type, its symbol and two flags. A written type
       has its kind, its position, a token and three names. */
    static const size_t least[T_COUNT] = {
        W_BYTE + W_NAME + W_POS + 3 * W_REF + W_BYTE,
        W_BYTE + 2 * W_POS + W_NAME + W_U32 + W_REF,
        2 * W_POS + W_U32,
        W_BYTE + W_POS + W_BYTE,
        W_BYTE + W_POS + W_NAME + 2 * W_REF + 2 * W_BYTE,
        W_BYTE + W_POS + W_BYTE + 3 * W_NAME
    };
    struct tree t;
    struct io io;
    struct item *fn;
    struct antl_tree nodes;
    void *records[T_COUNT];
    uint32_t counts[T_COUNT];
    uint8_t kind = antl_get_u8(r);
    uint32_t owner = antl_get_u32(r);
    uint32_t member = antl_get_u32(r);
    size_t k;
    size_t i;

    if (r->failed) {
        return;
    }
    fn = tree_owner(r, kind, owner, member);
    if (fn == NULL || fn->body != NULL) {
        antl_damaged(r);
        return;
    }
    r->digest = &digests[owner];
    antl_digest_u64(r->digest, member);
    memset(&t, 0, sizeof t);
    memset(counts, 0, sizeof counts);
    memset(records, 0, sizeof records);
    t.fn = fn;
    for (k = 0; k < T_COUNT && !r->failed; k++) {
        struct table *table = &t.tables[k];
        counts[k] = antl_get_count(r, least[k]);
        records[k] = antl_allocate(r, counts[k], sizes[k]);
        /* Item 0 is the function, which the reader has. */
        table->count = counts[k] + (k == T_ITEM ? 1 : 0);
        table->items = alloc_zeroed(table->count + 1, sizeof *table->items);
        for (i = 0; i < counts[k]; i++) {
            table->items[i + (k == T_ITEM ? 1 : 0)] =
                (char *)records[k] + i * sizes[k];
        }
        if (k == T_ITEM) {
            table->items[0] = fn;
        }
    }
    memset(&io, 0, sizeof io);
    io.mode = IO_READ;
    io.r = r;
    io.t = &t;
    io.externs = externs;
    io.extern_digests = extern_digests;
    io.extern_count = extern_count;
    if (!r->failed) {
        io_root(&io, fn);
    }
    for (i = 0; i < t.tables[T_SYM].count && !r->failed; i++) {
        io_sym_body(&io, t.tables[T_SYM].items[i]);
    }
    for (i = 1; i < t.tables[T_ITEM].count && !r->failed; i++) {
        io_item_body(&io, t.tables[T_ITEM].items[i]);
    }
    for (i = 0; i < t.tables[T_BLOCK].count && !r->failed; i++) {
        io_block_body(&io, t.tables[T_BLOCK].items[i]);
    }
    for (i = 0; i < t.tables[T_STMT].count && !r->failed; i++) {
        io_stmt_body(&io, t.tables[T_STMT].items[i]);
    }
    for (i = 0; i < t.tables[T_EXPR].count && !r->failed; i++) {
        io_expr_body(&io, t.tables[T_EXPR].items[i]);
    }
    for (i = 0; i < t.tables[T_TYPEX].count && !r->failed; i++) {
        io_typex_body(&io, t.tables[T_TYPEX].items[i]);
    }
    if (fn->self != NULL) {
        fn->has_self = true;
    }
    if (!r->failed) {
        nodes.fn = fn;
        nodes.syms = records[T_SYM];
        nodes.sym_count = counts[T_SYM];
        nodes.fns = records[T_ITEM];
        nodes.fn_count = counts[T_ITEM];
        nodes.blocks = records[T_BLOCK];
        nodes.block_count = counts[T_BLOCK];
        nodes.stmts = records[T_STMT];
        nodes.stmt_count = counts[T_STMT];
        nodes.exprs = records[T_EXPR];
        nodes.expr_count = counts[T_EXPR];
        nodes.typexes = records[T_TYPEX];
        nodes.typex_count = counts[T_TYPEX];
        if (!antl_verify_tree(r, &nodes)) {
            antl_damaged(r);
        }
    }
    for (k = 0; k < T_COUNT; k++) {
        free(t.tables[k].items);
    }
}

/* DESIGN: the uses follow from the generics of other modules as well. A file
   whose trees copy a parameter that it keeps in place is damaged, or a later
   file of another module copies what an earlier one did not. The message says
   what is wrong in both cases. */
static void check_uses(struct reader *r)
{
    const struct interface *iface = r->iface;
    const struct type *p =
        sema_use_unnamed(iface->generics, iface->generic_count);

    if (p != NULL) {
        const struct name *of = &p->declared_by->name;
        antl_fail(r, "keeps `%.*s` of `%.*s` in place, and its body or a "
                     "generic it uses does not",
                  (int)p->name.length, p->name.text, (int)of->length,
                  of->text);
    }
}

void antl_read_generics(struct reader *r)
{
    struct interface *iface = r->iface;
    uint32_t count = antl_get_count(r, 12);
    struct symbol **externs;
    uint64_t *extern_digests;
    struct antl_digest *digests;
    struct antl_digest each;
    uint32_t extern_count;
    uint32_t trees;
    uint32_t i;

    /* DESIGN: the digest of each generic, by the DESIGN of struct
       antl_digest. It takes the declaration, what the type table holds
       of a generic type and each tree of the generic, in the order of
       the file. */
    iface->generics = antl_allocate(r, count, sizeof *iface->generics);
    digests = antl_allocate(r, count, sizeof *digests);
    for (i = 0; i < count && !r->failed; i++) {
        struct item *it;
        r->digest = &digests[i];
        antl_digest_start(r->digest);
        it = read_declaration(r);
        if (it != NULL) {
            digest_uses(r->digest, it);
            if (it->kind != ITEM_FN && it->symbol != NULL &&
                it->symbol->type != NULL) {
                digest_type_entry(r->digest, it->symbol->type);
            }
            iface->generics[iface->generic_count++] = it;
        }
        r->digest = NULL;
    }
    /* Every generic function among the items has its declaration. */
    for (i = 0; i < iface->item_count && !r->failed; i++) {
        const struct symbol *sym = iface->items[i];
        if (r->marked_generic[i] !=
            (sym->kind == SYMBOL_FN && sym->item != NULL)) {
            antl_damaged(r);
        }
    }
    extern_count = antl_get_count(r, 12);
    externs = antl_allocate(r, extern_count, sizeof *externs);
    extern_digests = antl_allocate(r, extern_count, sizeof *extern_digests);
    for (i = 0; i < extern_count && !r->failed; i++) {
        each.hash = IR_HASH_START;
        each.hold = 0;
        each.named = NULL;
        r->digest = &each;
        externs[i] = read_extern(r);
        r->digest = NULL;
        extern_digests[i] = each.hash;
    }
    trees = antl_get_count(r, 33);
    for (i = 0; i < trees && !r->failed; i++) {
        read_tree(r, externs, extern_digests, extern_count, digests);
        r->digest = NULL;
    }
    for (i = 0; i < count; i++) {
        /* A damaged file leaves types half built, which nothing reads. */
        if (r->failed) {
            antl_digest_drop(&digests[i]);
        } else {
            iface->generics[i]->digest = antl_digest_finish(&digests[i]);
        }
    }
    if (!r->failed) {
        check_uses(r);
    }
}
