/* The root class of the object model and the descriptors that
   `serialize` and `deserialize` walk. The compiler builds a descriptor and
   a table for every class. It lays both out with the C rules, so these
   declarations mirror what it writes. */

#ifndef ANTI_RT_OBJECT_H
#define ANTI_RT_OBJECT_H

#include <stddef.h>
#include <stdint.h>

#include "std.h"

/* DESIGN: a field record names the type of its field by a type id and
   never by a width. One number then serves every target, and the runtime
   knows the size of each type on the host it runs on. The low byte names
   the type. A pointer, a slice, an array and an enum hold the id of the
   type they are built on in the byte above. The id of `[]i32` is
   ANTI_TYPE_SLICE | ANTI_TYPE_I32 << 8. An array holds two more. The id
   of its element through every level of it stands in the third byte. The
   count of those elements stands from the fourth byte up, and is 0 where
   a length is symbolic. src/antic/lower_desc.c writes these numbers, and the unit
   test records_type_ids pins the two together. */
enum anti_type {
    ANTI_TYPE_NONE,     /* a bitfield, which no walk reads */
    ANTI_TYPE_BOOL,
    ANTI_TYPE_CHAR,
    ANTI_TYPE_I8,
    ANTI_TYPE_I16,
    ANTI_TYPE_I32,
    ANTI_TYPE_I64,
    ANTI_TYPE_CLONG,
    ANTI_TYPE_U8,
    ANTI_TYPE_U16,
    ANTI_TYPE_U32,
    ANTI_TYPE_U64,
    ANTI_TYPE_CULONG,
    ANTI_TYPE_CWCHAR,
    ANTI_TYPE_F32,
    ANTI_TYPE_F64,
    ANTI_TYPE_STR,
    ANTI_TYPE_PTR,
    ANTI_TYPE_FN,
    ANTI_TYPE_SLICE,
    ANTI_TYPE_ARRAY,
    ANTI_TYPE_STRUCT,
    ANTI_TYPE_UNION,
    ANTI_TYPE_ENUM,
    ANTI_TYPE_CLASS,
    ANTI_TYPE_OPTIONAL, /* a `?T` of a value: the value, then the flag. */
    ANTI_TYPE_HANDLE,   /* compared by identity, of the words above. */
    ANTI_TYPE_REGEX,    /* the handle of a compiled pattern. */
    ANTI_TYPE_TUPLE     /* carries its descriptor, one record per part. */
};

/* The type a type id names, and the type it is built on. An enum in the
   byte above is written as the integer it is built on. */
#define ANTI_TYPE_OF(id) ((int64_t)(id) & 0xFF)
#define ANTI_TYPE_ELEMENT(id) (((int64_t)(id) >> 8) & 0xFF)
/* The element of an array through every level of it, and their count. */
#define ANTI_TYPE_INNER(id) (((int64_t)(id) >> 16) & 0xFF)
#define ANTI_TYPE_COUNT(id) ((int64_t)((uint64_t)(id) >> 24))

/* The type id of a scalar type, with an enum replaced by its integer. */
int64_t anti_rt_type_scalar(int64_t type);

/* The bytes that a value of the type id takes on this host. A struct, a
   union, an array and a class give 0, since their id holds no size. */
size_t anti_rt_type_size(int64_t type);

struct anti_descriptor;

/* The most levels of an array a walk writes as nested JSON arrays. */
#define ANTI_ARRAY_LEVELS 16

/* The shape of an array value that a walk writes as nested JSON arrays:
   the length of each level, the outermost first, the count of levels,
   and the bytes, the type id and the descriptor of one element of the
   last level. */
struct anti_array_shape {
    int64_t lengths[ANTI_ARRAY_LEVELS];
    int64_t levels;
    size_t size;
    int64_t inner;
    const struct anti_descriptor *element;
};

/* Fill out with the shape of the array of type id type, whose record
   carries the descriptor d, and give its count of levels. That is 0
   where the record does not give them or there are more than
   ANTI_ARRAY_LEVELS. */
int64_t anti_rt_array_shape(int64_t type, const struct anti_descriptor *d,
                            struct anti_array_shape *out);

/* Whether the type id is a signed integer, an enum over one among them. */
int anti_rt_type_signed(int64_t type);

/* Store the low bytes of value as an integer of the type id. */
void anti_rt_store_integer(void *bytes, int64_t type, uint64_t value);

struct anti_descriptor;

/* Whether the two compiled patterns a and b have the same text and the
   same mode. The hash of p takes its text and its mode, so it agrees. The
   default `==` and hash of a Regex call the two. Two NULL patterns are
   the same, and one NULL pattern differs from any other. */
int8_t anti_rt_pattern_same(const void *a, const void *b);

/* The hash of the mode and the text of the compiled pattern p, the two
   parts in the order of a value of parts of hash.h, and ANTI_HASH_START
   for a NULL p. */
uint64_t anti_rt_pattern_hash(const void *p);

/* The bytes of one element that a pointer or a slice of the type id
   reaches, or 0 when the id does not give them. d is the descriptor of
   a struct or a class element. */
size_t anti_rt_element_size(int64_t type, const struct anti_descriptor *d);

/* Whether serialize and deserialize walk the elements of a slice or the
   value behind a pointer of the type id. A class value and a slice have
   no walk there, nor does an element without a size. */
int anti_rt_element_walked(int64_t type, const struct anti_descriptor *d);

/* Whether the integer at bytes, of the type id type, is a value that the
   enum of the descriptor d declares. An integer whose record carries no
   descriptor is no enum, and every value fits it. */
int anti_rt_enum_holds(const struct anti_descriptor *d, int64_t type,
                       const void *bytes);

/* The type id of what a pointer or a slice of the type id reaches, as a
   walk reads it. An array there has the descriptor d of the array with
   all its levels, and its id is the one of a field of that array. Every
   other element has the id of the byte above the pointer. */
int64_t anti_rt_pointee_type(int64_t type, const struct anti_descriptor *d);

/* The bytes of what a pointer or a slice of the type id reaches: the
   size of the array of d for an array, and anti_rt_element_size for any
   other element. */
size_t anti_rt_pointee_size(int64_t type, const struct anti_descriptor *d);

struct anti_descriptor;
struct anti_object;

/* One field a class or a struct declares. A field of class or struct
   type carries the descriptor of that type, and so does a pointer or a
   slice of one. A walk then reaches the whole object. */
struct anti_field {
    const unsigned char *name;
    int64_t name_length;
    int64_t offset;
    int64_t type;       /* a type id of enum anti_type */
    int64_t owned;
    const struct anti_descriptor *descriptor;
};

/* DESIGN: the descriptor of a module holds its path, by 1 of "Answers
   of 2026-11-20" in docs/decisions.md. A program holds one per module,
   and every class descriptor points at the one of its module, so
   `serialize` writes `module.Class`. Since C-19 of docs/v2-spec.md the
   name in the descriptor of a class holds the path itself, so `serialize`
   no longer reads this record. */
struct anti_module {
    const unsigned char *path;
    int64_t path_length;
};

/* The record at entry 0 of the table of a class. */
struct anti_descriptor {
    /* The name of a class with its module path, `module.Class`, and the
       bare name of a struct, a tuple or a `?T`. */
    const unsigned char *name;
    int64_t name_length;
    const struct anti_descriptor *parent;
    int64_t size;
    int64_t depth;
    const struct anti_descriptor *const *ancestors;
    int64_t field_count;
    const struct anti_field *fields;
    /* The type arguments of a copy of a generic class, one record each,
       whose offset holds the size of the argument. None for every other
       class. */
    int64_t type_arg_count;
    const struct anti_field *type_args;
    /* The descriptor of the module that declares the class. NULL for a
       struct, a tuple and a `?T`. */
    const struct anti_module *module;
};

/* DESIGN: the four functions of the root take the entries after the
   descriptor, in this order, in the table of every class. The order is
   sema_root_fns of src/antic/sema_class.c, and the unit test
   records_root_entries pins the two together. The destruct entry of a
   class holds the teardown the compiler writes for it. */
enum anti_entry {
    ANTI_ENTRY_DESCRIPTOR,
    ANTI_ENTRY_TYPE_NAME,
    ANTI_ENTRY_TO_TEXT,
    ANTI_ENTRY_SERIALIZE,
    ANTI_ENTRY_DESTRUCT,
    ANTI_ENTRY_COUNT    /* the first entry of the class below the root */
};

/* Every object starts with the address of its table, and entry 0 of a
   table is the descriptor of its class. */
struct anti_object {
    const struct anti_descriptor *const *table;
};

/* The descriptor of an object, or NULL when its table is not set. */
const struct anti_descriptor *anti_rt_descriptor(const void *object);

/* DESIGN: a table holds the descriptor and the functions of a class in
   one array of object pointers. ISO C does not define the conversion
   between an object pointer and a function pointer. Every target gives
   it, as POSIX dlsym needs. The function below is the one place the
   runtime makes it, so the extension stands in one file. */

/* A function of no signature. The caller casts it to the type the entry
   declares, which C defines between function pointer types. */
typedef void (*anti_rt_body)(void);

/* The function in entry `entry` of the table of object, or NULL when the
   object or its table is NULL. */
anti_rt_body anti_rt_entry_body(const void *object, int entry);

/* DESIGN: the deletes below take the descriptor of the class the program holds
   the object as. It names that class when the table of the object is
   zero. A null object is left alone. */

/* Run the teardown of the object, which runs the destruct body of each
   class of the chain and frees what the chain owns, and free the object. */
void anti_rt_delete(void *object, const struct anti_descriptor *type);

/* Run the teardown of the object and keep its memory. */
void anti_rt_destroy(void *object);

/* DESIGN: a pointer to an interface is the object and the table that its
   type has for the interface, by `C-15` of docs/v2-spec.md. Entry 0 of that
   table is the teardown of the type, NULL for a struct, and entry 1 its
   descriptor, so neither function reads the object to learn what it is. */
enum { ANTI_INTERFACE_TEARDOWN, ANTI_INTERFACE_TYPE };

/* Tear down the object behind a pointer to an interface and free its
   memory. A NULL object does nothing. */
void anti_rt_delete_interface(void *object, const void *const *table);

/* DESIGN: a `*anti.lang.Sink` as the runtime takes and calls it, in the
   layout of every pointer to an interface: the object and the table of its
   type, whose entry after the teardown and the type is `write`. */
struct anti_sink_table {
    const void *teardown;
    const struct anti_descriptor *type;
    void (*write)(void *self, struct anti_text bytes);
};

struct anti_sink {
    void *object;
    const struct anti_sink_table *table;
};

/* DESIGN: a generic collection reaches the type of its elements through
   the record of its type argument, which the descriptor of its copy
   holds. The functions below write one element
   as a walk of the fields treats a field of that type. */

/* The record of the type argument index of the class at depth of the
   chain of object, or NULL when it has none. */
const struct anti_field *anti_rt_type_arg(const void *object, int64_t depth,
                                          int64_t index);

/* 1 when the record arg of a type argument names `str`, and 0 for any
   other type or no record. A map whose key is `str` writes a JSON
   object, and the library asks here rather than read the record. */
int anti_rt_arg_is_str(const struct anti_field *arg);

/* Append the element at bytes to the anti.text.Builder out as JSON, as
   `serialize` writes a field of its type. A class writes the
   `serialize` of its own table. */
void anti_rt_element_serialize(void *out, void *bytes,
                               const struct anti_field *arg);

/* Write the element at bytes into the sink at out as `to_text` of a
   collection writes it, a class through its own `to_text`. */
void anti_rt_element_text(const struct anti_sink *out, void *bytes,
                          const struct anti_field *arg);

/* The descriptor of the root and its one ancestor, which every module
   of a program shares. */
extern const struct anti_descriptor anti_lang_Object_descriptor;
extern const struct anti_descriptor *const anti_lang_Object_ancestors[1];

/* The descriptor of the module anti.lang, which the root's descriptor
   and every class of anti.lang point at. */
extern const struct anti_module anti_rt_lang_module;

/* The four functions of anti.lang.Object. A class replaces any of them
   with a concrete function of the same name. */
struct anti_text anti_lang_Object_type_name(struct anti_object *self);
void anti_lang_Object_to_text(struct anti_object *self, struct anti_sink out);
void anti_lang_Object_serialize(struct anti_object *self, void *out);
void anti_lang_Object_destruct(struct anti_object *self);

#endif
