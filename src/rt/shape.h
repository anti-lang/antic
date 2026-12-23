/* The shapes that the compiler writes for `anti.json`, by `J-1` of
   docs/v2-spec.md, with the writer and the reader over them. */

#ifndef ANTI_RT_SHAPE_H
#define ANTI_RT_SHAPE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "json.h"
#include "object.h"
#include "str.h"

/* What a value of a shape is. src/antic/lower_shape.c writes these numbers and
   includes this file for them. */
enum anti_shape_kind {
    ANTI_SHAPE_NONE,        /* a type that J-4 refuses, which nothing reads */
    ANTI_SHAPE_BOOL,
    ANTI_SHAPE_CHAR,
    ANTI_SHAPE_SIGNED,      /* an integer of `size` bytes */
    ANTI_SHAPE_UNSIGNED,
    ANTI_SHAPE_FLOAT,
    ANTI_SHAPE_ENUM,        /* element is its integer, fields are its values */
    ANTI_SHAPE_STR,
    ANTI_SHAPE_POINTER,     /* element is what it points at */
    ANTI_SHAPE_INTERFACE,   /* a pointer to the interface `interface` */
    ANTI_SHAPE_FN,
    ANTI_SHAPE_SLICE,
    ANTI_SHAPE_ARRAY,       /* count elements */
    ANTI_SHAPE_TUPLE,       /* a field for each part */
    ANTI_SHAPE_OPTIONAL,    /* two fields, the value and its flag */
    ANTI_SHAPE_HANDLE,
    ANTI_SHAPE_UNION,
    ANTI_SHAPE_STRUCT,
    ANTI_SHAPE_CLASS
};

/* The flags of a shape. */
enum anti_shape_flag {
    ANTI_SHAPE_NULLABLE = 1,    /* a pointer that may be `none` */
    ANTI_SHAPE_ABSTRACT = 2,    /* a class of which there is no object */
    ANTI_SHAPE_CONSTRUCTS = 4   /* a level of the class has a `construct` */
};

/* The flags of a field. */
enum anti_shape_field_flag {
    ANTI_FIELD_OWN = 1,
    ANTI_FIELD_REQUIRED = 2,    /* no default fills it */
    ANTI_FIELD_BITS = 4         /* a bitfield, which `bits` of its type reads */
};

/* Whether a value at a place is `own`, by `M-8`: not at all, the memory of the
   value alone, or its elements as well. A field that says `own` has the last.
   An element that such a field deletes has the second, so an inner slice frees
   its bytes and leaves what they name. */
enum anti_own { ANTI_OWN_NONE, ANTI_OWN_MEMORY, ANTI_OWN_ELEMENTS };

/* How an element is `own` in a value that is own. */
static inline enum anti_own anti_own_inside(enum anti_own own)
{
    return own == ANTI_OWN_ELEMENTS ? ANTI_OWN_MEMORY : ANTI_OWN_NONE;
}

/* The member of an object that names its type. */
#define ANTI_JSON_TYPE "$type"

struct anti_shape;

/* A field of a class, a struct, a tuple or a `?T`, or a value of an enum. */
struct anti_shape_field {
    const unsigned char *name;
    int64_t name_length;
    int64_t offset;             /* the width of a bitfield */
    const struct anti_shape *shape;
    int64_t flags;
    int64_t number;             /* the value of an enum, the index of a bitfield */
};

/* DESIGN: a type has one record for each kind of value it is built of, and a
   record names the next one, so a slice of pointers to a class is three. The
   module that declares a struct or a class writes the shape of it. No module
   declares the others, so each module that needs one writes its own. Nothing
   but another shape and a copy of `anti.json` refers to one, so a program
   that calls neither `json.write` nor `json.read` holds none. */
struct anti_shape {
    int64_t kind;
    int64_t size;
    int64_t align;              /* what `align(N)` asks for, or 0 */
    int64_t count;
    int64_t flags;
    const struct anti_shape *element;
    int64_t field_count;
    const struct anti_shape_field *fields;
    /* The types that a copy of a collection, of `Atomic` or of `Locked`
       holds. */
    int64_t arg_count;
    const struct anti_shape *const *args;
    /* The rest is of a struct and a class alone. The name has the module path
       in front. */
    const unsigned char *name;
    int64_t name_length;
    const struct anti_descriptor *descriptor;
    const struct anti_shape *parent;
    /* Writes the defaults, and the tables of a class, and runs its
       `construct`. NULL for an abstract class, and for a struct whose defaults
       are zero. */
    void (*init)(void *object);
    /* Tears down an object that never got a field it needs. The last of its
       levels in the order of the bases that lacks one is the level number
       unbuilt, 1 for the class itself. The levels up to it run no `destruct`,
       and those above it are whole and run theirs. NULL where every field has
       a default. */
    void (*drop)(void *object, int64_t unbuilt);
    /* Reads the bitfield index into value, or writes it from there. */
    void (*bits)(void *object, int64_t index, int64_t *value, int64_t store);
    /* The table of `json.Custom`, or NULL. */
    const void *const *custom;
    /* The address that names an interface. */
    const void *interface;
    /* Why `J-4` refuses the type, for the pass over the whole program. */
    const unsigned char *refusal;
    int64_t refusal_length;
};

/* The table that a type has for an interface. */
struct anti_shape_table {
    const void *interface;
    const void *const *table;
};

/* DESIGN: the pass over the whole program lists the structs and the classes
   that the copies of `json.write` and `json.read` reach, with every class
   below one of them and every type behind an interface among them. A name in a
   text finds a type here alone, so a text never makes an object of a class
   that the program does not read. */
struct anti_shapes {
    int64_t count;
    const struct anti_shape *const *shapes;
    int64_t table_count;
    const struct anti_shape_table *tables;
};

extern const struct anti_shapes anti_rt_shapes;

/* The shape of a struct or a class by its descriptor, or NULL. */
const struct anti_shape *anti_rt_shape_of(const struct anti_descriptor *d);

/* The entries of a table of `json.Custom` after its teardown and its type. */
enum { ANTI_CUSTOM_WRITE = 2, ANTI_CUSTOM_READ };

/* `json.Writer`, whose fields this names in their order after the table. */
struct anti_json_writer {
    const void *table;
    struct anti_sink out;
    /* The value that a `write_json` of the library writes now, with its shape. */
    const void *object;
    const struct anti_shape *shape;
    bool started;               /* a value stands before the next one */
};

/* DESIGN: the reader stops at ANTI_JSON_DEPTH levels with an error of its own,
   whatever stack its caller has left. closers holds a bit for each open level,
   set for an object. */
#define ANTI_JSON_WORDS ((ANTI_JSON_DEPTH + 63) / 64)

/* `json.Reader`, in the same form. */
struct anti_json_reader {
    const void *table;
    struct anti_json scan;
    /* The arena of the read, and the function that copies bytes into it. */
    void *arena;
    unsigned char *(*place)(void *arena, const void *bytes, int64_t count);
    void *object;
    const struct anti_shape *shape;
    /* Why the read failed, a constant text, and where. */
    const char *reason;
    unsigned char *path;
    int64_t path_length;
    /* The error of a `read_json` of the program. */
    void *error;
    int64_t depth;
    uint64_t closers[ANTI_JSON_WORDS];
    bool started;
    bool owned;                 /* `own` stands on the field of the value */
};

/* DESIGN: `json.write`, `json.read` and `Locked` give the address of a variable
   that holds the pointer to the value. `T-13` allows no view of a pointer to a
   `T` that may be a class, and a pointer itself is plain data. */

/* Write the value that the pointer in `*from` leads to. A struct or a class
   carries `$type`. */
void anti_rt_writer_value(struct anti_json_writer *w, const void *const *from,
                          const struct anti_shape *shape);

/* The parts of a text that a `write_json` writes. Each puts the comma before
   itself where a value stands before it. */

/* Open an object, or an array for object false. */
void anti_rt_writer_open(struct anti_json_writer *w, bool object);
/* Close the object or the array that was opened last. */
void anti_rt_writer_close(struct anti_json_writer *w, bool object);
/* The name of a member and its colon. */
void anti_rt_writer_name(struct anti_json_writer *w, struct anti_text name);
/* A text in quotes, with the escapes of JSON. */
void anti_rt_writer_text(struct anti_json_writer *w, struct anti_text text);
/* A signed integer. */
void anti_rt_writer_whole(struct anti_json_writer *w, int64_t value);
/* An unsigned integer. */
void anti_rt_writer_natural(struct anti_json_writer *w, uint64_t value);
/* A float, by `J-3`. */
void anti_rt_writer_real(struct anti_json_writer *w, double value);
/* `true` or `false`. */
void anti_rt_writer_truth(struct anti_json_writer *w, bool value);
/* `null`. */
void anti_rt_writer_nothing(struct anti_json_writer *w);

/* The shape of the type argument index of the collection at object, which w
   writes now. Any other object ends the program, since its elements have no
   shape here. */
const struct anti_shape *anti_rt_writer_arg(struct anti_json_writer *w,
                                            const void *object,
                                            int64_t index);
/* Write one element of it. */
void anti_rt_writer_element(struct anti_json_writer *w, const void *at,
                            const struct anti_shape *shape);
/* Write the value that a library type holds, where the pointer in `*from`
   leads. */
void anti_rt_writer_inside(struct anti_json_writer *w, const void *const *from,
                           const struct anti_shape *shape);

/* Make a new value of the shape from the whole text, in memory that `delete`
   takes, and put its address into `*made`. False leaves the reason in r. */
bool anti_rt_reader_value(struct anti_json_reader *r, struct anti_text text,
                          const struct anti_shape *shape, void **made);

/* The parts of a text that a `read_json` reads. Each that gives false leaves
   the reason in r. */

/* Open an object, or an array for object false. */
bool anti_rt_reader_open(struct anti_json_reader *r, bool object);
/* Whether a member or an element follows, in *more. One that says no has taken
   the end of the object or the array. */
bool anti_rt_reader_more(struct anti_json_reader *r, bool *more);
/* The name of a member and its colon. The bytes stand in the arena. */
bool anti_rt_reader_name(struct anti_json_reader *r, struct anti_text *out);
/* A text, whose bytes stand in the arena. */
bool anti_rt_reader_text(struct anti_json_reader *r, struct anti_text *out);
/* A signed integer. */
bool anti_rt_reader_whole(struct anti_json_reader *r, int64_t *out);
/* An unsigned integer. */
bool anti_rt_reader_natural(struct anti_json_reader *r, uint64_t *out);
/* A float, by `J-3`. */
bool anti_rt_reader_real(struct anti_json_reader *r, double *out);
/* `true` or `false`. */
bool anti_rt_reader_truth(struct anti_json_reader *r, bool *out);
/* Take `null` where it stands next. False is no failure. */
bool anti_rt_reader_nothing(struct anti_json_reader *r);
/* Pass a value of any kind. */
bool anti_rt_reader_skip(struct anti_json_reader *r);

/* The shape of the type argument index of the collection at object, which r
   fills now, or NULL with the reason for any other object. */
const struct anti_shape *anti_rt_reader_arg(struct anti_json_reader *r,
                                            const void *object, int64_t index);
/* Whether `own` stands on the field of the collection that r fills now. Any
   element that r reads changes it. */
bool anti_rt_reader_owns(const struct anti_json_reader *r);
/* Read the element at index into the bytes at `at`, which need hold nothing. A
   read that fails leaves nothing there. */
bool anti_rt_reader_element(struct anti_json_reader *r, void *at,
                            const struct anti_shape *shape, bool owned,
                            int64_t index);
/* Read the entry at index of a map, a member of an object for a `str` key and
   an array of the two otherwise. A read that fails leaves nothing there. */
bool anti_rt_reader_entry(struct anti_json_reader *r, void *key,
                          const struct anti_shape *key_shape, void *value,
                          const struct anti_shape *value_shape, bool owned,
                          int64_t index);
/* Read the value that a library type holds, where the pointer in `*into`
   leads, over the one of before. */
bool anti_rt_reader_inside(struct anti_json_reader *r, void *const *into,
                           const struct anti_shape *shape);
/* Whether the shape is that of a `str`, whose maps are objects. */
bool anti_rt_shape_is_text(const struct anti_shape *shape);
/* The collection holds the element already. Gives false with the reason. */
bool anti_rt_reader_twice(struct anti_json_reader *r);

#endif
