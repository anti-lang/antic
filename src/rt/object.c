/* The C behind anti.lang.Object: the functions of the root, the walk
   that writes the text of an element, and delete and give. */

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "fail.h"
#include "fault.h"
#include "hash.h"
#include "object.h"
#include "std.h"
#include "utf.h"

/* DESIGN: the default bodies of `to_text` and `type_name` give the class name
   with its module path. */

/* DESIGN: the descriptor of the root belongs to the runtime. Every
   module of a program refers to this one, so a class compares the
   same address wherever it is written, and no two modules define it. */
static const unsigned char object_name[] = "anti.lang.Object";

const struct anti_descriptor *const anti_lang_Object_ancestors[1] = {
    &anti_lang_Object_descriptor
};

const struct anti_descriptor anti_lang_Object_descriptor = {
    object_name, 16, NULL, (int64_t)sizeof(struct anti_object), 0,
    anti_lang_Object_ancestors, 0, NULL, 0, NULL
};

const struct anti_descriptor *anti_rt_descriptor(const void *object)
{
    const struct anti_object *o = object;

    return o == NULL || o->table == NULL ? NULL : o->table[0];
}

/* The object, once its table is known to be set. type is the class the
   program holds it as, and the trap names it. */
static void *checked_object(void *object, const struct anti_descriptor *type)
{
    const struct anti_object *o = object;

    if (o != NULL && o->table == NULL) {
        if (type == NULL) {
            type = &anti_lang_Object_descriptor;
        }
        anti_rt_table_unset(type->name, type->name_length);
    }
    return object;
}

struct anti_text anti_lang_Object_type_name(struct anti_object *self)
{
    const struct anti_descriptor *d = anti_rt_descriptor(self);
    struct anti_text text;

    text.ptr = d == NULL ? (const unsigned char *)"" : d->name;
    text.len = d == NULL ? 0 : d->name_length;
    return text;
}

void anti_lang_Object_to_text(struct anti_object *self, struct anti_sink out)
{
    out.table->write(out.object, anti_lang_Object_type_name(self));
}

int64_t anti_rt_type_scalar(int64_t type)
{
    return ANTI_TYPE_OF(type) == ANTI_TYPE_ENUM ? ANTI_TYPE_ELEMENT(type)
                                               : ANTI_TYPE_OF(type);
}

/* DESIGN: the size of each type is the size on the host the program runs
   on, which is the host its objects live on. The record holds none. */
size_t anti_rt_type_size(int64_t type)
{
    switch (anti_rt_type_scalar(type)) {
    case ANTI_TYPE_BOOL:
    case ANTI_TYPE_I8:
    case ANTI_TYPE_U8: return 1;
    case ANTI_TYPE_I16:
    case ANTI_TYPE_U16: return 2;
    case ANTI_TYPE_CHAR:
    case ANTI_TYPE_I32:
    case ANTI_TYPE_U32:
    case ANTI_TYPE_F32: return 4;
    case ANTI_TYPE_I64:
    case ANTI_TYPE_U64:
    case ANTI_TYPE_F64: return 8;
    case ANTI_TYPE_CLONG: return sizeof(long);
    case ANTI_TYPE_CULONG: return sizeof(unsigned long);
    case ANTI_TYPE_CWCHAR: return sizeof(wchar_t);
    case ANTI_TYPE_PTR:
    case ANTI_TYPE_FN: return sizeof(void *);
    case ANTI_TYPE_STR:
    case ANTI_TYPE_SLICE: return sizeof(struct anti_text);
    default: return 0;
    }
}

int anti_rt_type_signed(int64_t type)
{
    switch (anti_rt_type_scalar(type)) {
    case ANTI_TYPE_I8:
    case ANTI_TYPE_I16:
    case ANTI_TYPE_I32:
    case ANTI_TYPE_I64:
    case ANTI_TYPE_CLONG: return 1;
    default: return 0;
    }
}

/* The value of the low bits of v as two's complement, extended to 64
   bits through arithmetic that C defines. A conversion to a signed type
   of a value outside its range is left to the implementation. */
static uint64_t sign_extended(uint64_t v, int bits)
{
    uint64_t sign = (uint64_t)1 << (bits - 1);

    return (v ^ sign) - sign;
}

static uint64_t load_integer(const void *bytes, int64_t type)
{
    int sign = anti_rt_type_signed(type);

    switch (anti_rt_type_size(type)) {
    case 1: {
        uint8_t v;
        memcpy(&v, bytes, sizeof v);
        return sign ? sign_extended(v, 8) : v;
    }
    case 2: {
        uint16_t v;
        memcpy(&v, bytes, sizeof v);
        return sign ? sign_extended(v, 16) : v;
    }
    case 4: {
        uint32_t v;
        memcpy(&v, bytes, sizeof v);
        return sign ? sign_extended(v, 32) : v;
    }
    default: {
        uint64_t v;
        memcpy(&v, bytes, sizeof v);
        return v;
    }
    }
}

/* Whether the `?T` of descriptor d at bytes holds a value. A descriptor
   without its list gives 0. */
static int optional_has(const unsigned char *bytes,
                        const struct anti_descriptor *d)
{
    return d != NULL && d->field_count >= 2 && bytes[d->fields[1].offset] != 0;
}

/* The descriptor of the element of the array of type id type, through
   every level of it. An array of arrays carries a descriptor of its own
   in d, and its last record carries the one of the element. An array of
   one level carries the one of the element itself. */
static const struct anti_descriptor *
element_descriptor(int64_t type, const struct anti_descriptor *d)
{
    if (ANTI_TYPE_ELEMENT(type) != ANTI_TYPE_ARRAY) {
        return d;
    }
    return d != NULL && d->field_count > 0
               ? d->fields[d->field_count - 1].descriptor
               : NULL;
}

/* The bytes of one element of the array of type id type through every
   level of it, or 0 where the record does not give them. */
static size_t element_size(int64_t type, const struct anti_descriptor *d)
{
    int64_t inner = ANTI_TYPE_INNER(type);

    d = element_descriptor(type, d);

    if (inner == ANTI_TYPE_STRUCT || inner == ANTI_TYPE_CLASS ||
        inner == ANTI_TYPE_OPTIONAL || inner == ANTI_TYPE_TUPLE) {
        return d != NULL ? (size_t)d->size : 0;
    }
    return anti_rt_type_size(inner);
}

int64_t anti_rt_array_shape(int64_t type, const struct anti_descriptor *d,
                            struct anti_array_shape *out)
{
    int64_t i;

    out->levels = 0;
    out->size = element_size(type, d);
    out->inner = ANTI_TYPE_INNER(type);
    out->element = element_descriptor(type, d);
    if (ANTI_TYPE_ELEMENT(type) != ANTI_TYPE_ARRAY) {
        out->lengths[0] = ANTI_TYPE_COUNT(type);
        out->levels = out->lengths[0] > 0 ? 1 : 0;
        return out->levels;
    }
    if (d == NULL || d->field_count == 0 ||
        d->field_count > ANTI_ARRAY_LEVELS) {
        return 0;
    }
    for (i = 0; i < d->field_count; i++) {
        out->lengths[i] = d->fields[i].owned;
    }
    out->levels = d->field_count;
    return out->levels;
}

/* Append the bytes of a C string. */
static void put(struct anti_builder *b, const char *text)
{
    anti_rt_builder_append(b, (const unsigned char *)text,
                           (int64_t)strlen(text));
}

/* DESIGN: the text of a number calls no printf. A
   float takes the fewest digits that read back as the same value. They
   come from src/rt/text.c, so the text is the same on every target. */

/* An integer in decimal, from its magnitude and its sign. */
static void put_integer(struct anti_builder *b, uint64_t magnitude,
                        bool negative)
{
    unsigned char digits[21];
    int n = (int)sizeof digits;

    do {
        digits[--n] = (unsigned char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    if (negative) {
        digits[--n] = '-';
    }
    anti_rt_builder_append(b, digits + n, (int64_t)sizeof digits - n);
}

static void put_signed(struct anti_builder *b, int64_t value)
{
    put_integer(b, value < 0 ? 0 - (uint64_t)value : (uint64_t)value,
                value < 0);
}

/* The len bytes at bytes, with the escapes that JSON requires and
   without the quotes. */
static void put_escaped(struct anti_builder *b, const unsigned char *bytes,
                        int64_t len)
{
    static const char hex[] = "0123456789abcdef";
    int64_t i;

    for (i = 0; i < len; i++) {
        unsigned char c = bytes[i];
        if (c == '"' || c == '\\') {
            anti_rt_builder_append(b, (const unsigned char *)"\\", 1);
            anti_rt_builder_append(b, &c, 1);
        } else if (c == '\n') {
            put(b, "\\n");
        } else if (c == '\r') {
            put(b, "\\r");
        } else if (c == '\t') {
            put(b, "\\t");
        } else if (c < 0x20) {
            unsigned char escape[6] = {'\\', 'u', '0', '0', 0, 0};
            escape[4] = (unsigned char)hex[c >> 4];
            escape[5] = (unsigned char)hex[c & 15];
            anti_rt_builder_append(b, escape, 6);
        } else {
            anti_rt_builder_append(b, &c, 1);
        }
    }
}

/* The len bytes at bytes in quotes. */
static void put_quoted(struct anti_builder *b, const unsigned char *bytes,
                       int64_t len)
{
    put(b, "\"");
    put_escaped(b, bytes, len);
    put(b, "\"");
}

size_t anti_rt_element_size(int64_t type, const struct anti_descriptor *d)
{
    int64_t element = ANTI_TYPE_ELEMENT(type);

    if (element == ANTI_TYPE_STRUCT || element == ANTI_TYPE_CLASS ||
        element == ANTI_TYPE_OPTIONAL || element == ANTI_TYPE_TUPLE) {
        return d != NULL ? (size_t)d->size : 0;
    }
    return anti_rt_type_size(element);
}

/* DESIGN: the field record of a pointer or a slice of arrays carries the
   descriptor of the array with all its levels, by T338 of
   docs/audit/tests-findings.md and item 10 of "Answers of 2026-11-19" in
   docs/decisions.md. The element is then read as a field of that array,
   whose id the levels give: the length of each, and the id of the element
   in the last record. */
int64_t anti_rt_pointee_type(int64_t type, const struct anti_descriptor *d)
{
    int64_t inner;
    int64_t count = 1;
    int64_t i;

    if (ANTI_TYPE_ELEMENT(type) != ANTI_TYPE_ARRAY) {
        return ANTI_TYPE_ELEMENT(type);
    }
    if (d == NULL || d->field_count == 0 ||
        d->field_count > ANTI_ARRAY_LEVELS) {
        return ANTI_TYPE_ARRAY;
    }
    for (i = 0; i < d->field_count; i++) {
        count *= d->fields[i].owned;
    }
    inner = d->fields[d->field_count - 1].type;
    inner = ANTI_TYPE_OF(inner) == ANTI_TYPE_ENUM ? ANTI_TYPE_ELEMENT(inner)
                                                  : ANTI_TYPE_OF(inner);
    return ANTI_TYPE_ARRAY | ANTI_TYPE_ARRAY << 8 | inner << 16 |
           (int64_t)((uint64_t)count << 24);
}

size_t anti_rt_pointee_size(int64_t type, const struct anti_descriptor *d)
{
    if (ANTI_TYPE_ELEMENT(type) == ANTI_TYPE_ARRAY) {
        return d != NULL ? (size_t)d->size : 0;
    }
    return anti_rt_element_size(type, d);
}

int anti_rt_element_walked(int64_t type, const struct anti_descriptor *d)
{
    int64_t element = ANTI_TYPE_ELEMENT(type);

    return element != ANTI_TYPE_CLASS && element != ANTI_TYPE_SLICE &&
           anti_rt_pointee_size(type, d) > 0;
}

/* Elements of a generic collection */

const struct anti_field *anti_rt_type_arg(const void *object, int64_t depth,
                                          int64_t index)
{
    const struct anti_descriptor *d = anti_rt_descriptor(object);
    const struct anti_descriptor *up;

    if (d == NULL || depth < 0 || depth > d->depth || d->ancestors == NULL) {
        return NULL;
    }
    up = d->ancestors[depth];
    if (up == NULL || index < 0 || index >= up->type_arg_count) {
        return NULL;
    }
    return &up->type_args[index];
}

static void show_value(struct anti_builder *b, void *bytes, int64_t type,
                       const struct anti_descriptor *d, int64_t size);

static void builder_write(void *self, struct anti_text bytes)
{
    anti_rt_builder_append(self, bytes.ptr, bytes.len);
}

/* A builder of the runtime as a sink. No class of a program is its type.
   antic never sees this table, so it may bind a call through a `*Sink` to the
   one `write` it knows. `Collected` of anti.lang is in every program that
   holds such a call, and its `write` makes the same append on the same
   layout, so a call bound to it writes here as well. */
static const struct anti_sink_table builder_sink = {
    NULL, &anti_lang_Object_descriptor, builder_write
};

/* A class value in place, written by the `to_text` of its table. */
static void show_object(struct anti_builder *b, void *object)
{
    void (*text)(struct anti_object *, struct anti_sink) =
        (void (*)(struct anti_object *, struct anti_sink))anti_rt_entry_body(
            object, ANTI_ENTRY_TO_TEXT);
    struct anti_sink out;

    if (text == NULL) {
        put(b, "none");
        return;
    }
    out.object = b;
    out.table = &builder_sink;
    text(object, out);
}

/* count elements of the type id in a row, as `[a, b]`. */
static void show_row(struct anti_builder *b, char *at, int64_t count,
                     int64_t type, const struct anti_descriptor *d)
{
    size_t size = anti_rt_element_size(type << 8, d);
    int64_t i;

    put(b, "[");
    for (i = 0; i < count && size > 0; i++) {
        put(b, i == 0 ? "" : ", ");
        show_value(b, at + (size_t)i * size, type, d, (int64_t)size);
    }
    put(b, "]");
}

/* Level k of the array of shape a at bytes, as `[a, b]` through every
   level of it. */
static void show_level(struct anti_builder *b, char *bytes,
                       const struct anti_array_shape *a, int64_t k)
{
    size_t block = a->size;
    int64_t i;

    for (i = k + 1; i < a->levels; i++) {
        block *= (size_t)a->lengths[i];
    }
    put(b, "[");
    for (i = 0; i < a->lengths[k]; i++) {
        char *at = bytes + (size_t)i * block;
        put(b, i == 0 ? "" : ", ");
        if (k + 1 == a->levels) {
            show_value(b, at, a->inner, a->element, (int64_t)a->size);
        } else {
            show_level(b, at, a, k + 1);
        }
    }
    put(b, "]");
}

/* The name that the descriptor d of an enum gives value, the first of two
   with one value, or its number. sign says whether the integer of the enum is
   signed. */
static void show_enum(struct anti_builder *b, int64_t value, bool sign,
                      const struct anti_descriptor *d)
{
    int64_t i;

    for (i = 0; i < d->field_count; i++) {
        if (d->fields[i].offset == value) {
            anti_rt_builder_append(b, d->fields[i].name,
                                   d->fields[i].name_length);
            return;
        }
    }
    sign = sign && value < 0;
    put_integer(b, sign ? 0 - (uint64_t)value : (uint64_t)value, sign);
}

/* DESIGN: the text of an element, as `to_text` of a collection writes
   it. A number, a bool and `none` stand as they are, and a str and a
   char as a quoted JSON string. A class writes its own `to_text`, in
   place or through a pointer. A struct is `{"x": 1, "y": 2}`, and an
   array and a slice are `[1, 2]`. A pointer to anything else writes what
   it points at, and a type that no walk reads is `?`. size is the bytes
   of an array element, which its type id does not give, or 0. A field
   passes 0, and its type id and descriptor give the lengths of its
   levels. A tuple is a row of its parts, and a `?T` its value or
   `none`. An integer with a descriptor is an enum, which is its name. */
static void show_value(struct anti_builder *b, void *bytes, int64_t type,
                       const struct anti_descriptor *d, int64_t size)
{
    int64_t t = anti_rt_type_scalar(type);
    int64_t i;

    switch (t) {
    case ANTI_TYPE_CLASS:
        show_object(b, bytes);
        return;
    case ANTI_TYPE_PTR:
    case ANTI_TYPE_FN: {
        void *value;
        memcpy(&value, bytes, sizeof value);
        if (value == NULL) {
            put(b, "none");
        } else if (t == ANTI_TYPE_PTR &&
                   ANTI_TYPE_ELEMENT(type) == ANTI_TYPE_CLASS) {
            show_object(b, value);
        } else if (t == ANTI_TYPE_PTR && anti_rt_element_walked(type, d)) {
            show_value(b, value, anti_rt_pointee_type(type, d), d, 0);
        } else {
            put(b, "?");
        }
        return;
    }
    case ANTI_TYPE_SLICE: {
        struct anti_text s;
        size_t one = anti_rt_pointee_size(type, d);
        memcpy(&s, bytes, sizeof s);
        if (one == 0) {
            put(b, "?");
        } else if (ANTI_TYPE_ELEMENT(type) == ANTI_TYPE_ARRAY) {
            /* Each element is an array of the levels that d holds, which
               its type id does not give, so each stands as a pointer to
               one writes it, and the stride is the size of d. */
            put(b, "[");
            for (i = 0; i < s.len; i++) {
                put(b, i == 0 ? "" : ", ");
                show_value(b, (char *)s.ptr + (size_t)i * one,
                           anti_rt_pointee_type(type, d), d, 0);
            }
            put(b, "]");
        } else {
            show_row(b, (char *)s.ptr, s.len, anti_rt_pointee_type(type, d), d);
        }
        return;
    }
    case ANTI_TYPE_ARRAY: {
        size_t one = anti_rt_element_size(type, d);
        struct anti_array_shape shape;
        if (size == 0) {
            if (anti_rt_array_shape(type, d, &shape) == 0 || shape.size == 0) {
                put(b, "?");
            } else {
                show_level(b, bytes, &shape, 0);
            }
        } else if (one == 0) {
            put(b, "?");
        } else {
            show_row(b, bytes, size / (int64_t)one, ANTI_TYPE_ELEMENT(type), d);
        }
        return;
    }
    case ANTI_TYPE_STRUCT:
        if (d == NULL) {
            put(b, "?");
            return;
        }
        put(b, "{");
        for (i = 0; i < d->field_count; i++) {
            const struct anti_field *f = &d->fields[i];
            put(b, i == 0 ? "" : ", ");
            put_quoted(b, f->name, f->name_length);
            put(b, ": ");
            show_value(b, (char *)bytes + f->offset, f->type, f->descriptor,
                       0);
        }
        put(b, "}");
        return;
    case ANTI_TYPE_NONE:
    case ANTI_TYPE_UNION:
    case ANTI_TYPE_HANDLE:
        put(b, "?");
        return;
    case ANTI_TYPE_BOOL:
        put(b, *(const unsigned char *)bytes != 0 ? "true" : "false");
        return;
    case ANTI_TYPE_CHAR: {
        uint32_t c;
        unsigned char utf8[4];
        memcpy(&c, bytes, sizeof c);
        put_quoted(b, utf8, (int64_t)anti_rt_utf8_encode(c, utf8));
        return;
    }
    case ANTI_TYPE_F32: {
        float v;
        memcpy(&v, bytes, sizeof v);
        anti_rt_builder_float(b, (double)v, -1, 0, 1);
        return;
    }
    case ANTI_TYPE_F64: {
        double v;
        memcpy(&v, bytes, sizeof v);
        anti_rt_builder_float(b, v, -1, 0, 0);
        return;
    }
    case ANTI_TYPE_STR: {
        struct anti_text s;
        memcpy(&s, bytes, sizeof s);
        put_quoted(b, s.ptr, s.len);
        return;
    }
    case ANTI_TYPE_TUPLE:
        if (d == NULL) {
            put(b, "?");
            return;
        }
        put(b, "[");
        for (i = 0; i < d->field_count; i++) {
            const struct anti_field *f = &d->fields[i];
            put(b, i == 0 ? "" : ", ");
            show_value(b, (char *)bytes + f->offset, f->type, f->descriptor,
                       0);
        }
        put(b, "]");
        return;
    case ANTI_TYPE_OPTIONAL:
        if (!optional_has(bytes, d)) {
            put(b, "none");
        } else {
            show_value(b, (char *)bytes + d->fields[0].offset,
                       d->fields[0].type, d->fields[0].descriptor, 0);
        }
        return;
    default:
        if (d != NULL) {
            show_enum(b, (int64_t)load_integer(bytes, t),
                      anti_rt_type_signed(t), d);
        } else if (anti_rt_type_signed(t)) {
            put_signed(b, (int64_t)load_integer(bytes, t));
        } else {
            put_integer(b, load_integer(bytes, t), false);
        }
        return;
    }
}

void anti_rt_element_text(const struct anti_sink *out, void *bytes,
                          const struct anti_field *arg)
{
    struct anti_builder b = {0};

    if (arg == NULL) {
        put(&b, "?");
    } else {
        /* An array of arrays stands as a field of its type does, through
           the lengths of the levels its descriptor holds. */
        show_value(&b, bytes, arg->type, arg->descriptor,
                   anti_rt_type_scalar(arg->type) == ANTI_TYPE_ARRAY &&
                           ANTI_TYPE_ELEMENT(arg->type) == ANTI_TYPE_ARRAY
                       ? 0
                       : arg->offset);
    }
    out->table->write(out->object, anti_rt_builder_text(&b));
    free(b.room);
}

/* The root frees nothing. The teardown the compiler writes for a class
   runs each destruct body of its chain and destroys what it owns. */
void anti_lang_Object_destruct(struct anti_object *self)
{
    (void)self;
}

/* The union carries a table entry across from the one kind of pointer to
   the other. */
union entry_cast {
    const void *entry;
    anti_rt_body body;
};

anti_rt_body anti_rt_entry_body(const void *object, int entry)
{
    const struct anti_object *o = object;
    union entry_cast cast;

    if (o == NULL || o->table == NULL) {
        return NULL;
    }
    cast.entry = o->table[entry];
    return cast.body;
}

/* DESIGN: delete calls the teardown that the compiler writes for every
   class, which the destruct entry of the table holds. Ownership therefore
   never depends on the field list. */

void anti_rt_destroy(void *object)
{
    void (*teardown)(struct anti_object *) =
        (void (*)(struct anti_object *))anti_rt_entry_body(
            object, ANTI_ENTRY_DESTRUCT);

    if (teardown != NULL) {
        teardown(object);
    }
}

/* The object that a program of --memory-checks links holds what follows, and
   the runtime library does not. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#include <stdio.h>

#include "platform.h"

/* The functions of AddressSanitizer that the check calls, as its interface
   declares them. */
int __sanitizer_get_ownership(const volatile void *p);
void __sanitizer_print_stack_trace(void);
void __sanitizer_report_error_summary(const char *summary);
void __asan_describe_address(void *address);
const char *__asan_locate_address(void *address, char *name, size_t name_size,
                                  void **region, size_t *region_size);

/* AddressSanitizer keeps the state of a block this many bytes before it, and
   these two states name a block that is in use and one that is freed. */
enum { ASAN_STATE_BEFORE = 16, ASAN_IN_USE = 2, ASAN_FREED = 3 };

/* The report of a bad free of p, whose bytes before it read as the state of
   a block. AddressSanitizer would take p for one. */
static _Noreturn void report_bad_free(void *p)
{
    fprintf(stderr,
            "=================================================================\n"
            "ERROR: AddressSanitizer: attempting free on address which was "
            "not malloc()-ed: %p\n",
            p);
    __sanitizer_print_stack_trace();
    __asan_describe_address(p);
    __sanitizer_report_error_summary("SUMMARY: AddressSanitizer: bad-free");
    _Exit(1);
}

/* Whether p is the start of a block of the heap, a freed one included. It is
   no part of its caller, whose last call clang makes a jump only where no
   address of its frame is given away. */
ANTI_RT_NOINLINE static int starts_a_block(void *p)
{
    char name[1];
    void *region = NULL;
    size_t size = 0;

    return strcmp(__asan_locate_address(p, name, sizeof name, &region, &size),
                  "heap") == 0 &&
           region == p;
}

/* Whether the byte that holds the state of a block that starts at p reads as
   one. */
ANTI_RT_UNCHECKED static int reads_as_a_block(const void *p)
{
    unsigned char state = ((const unsigned char *)p)[-ASAN_STATE_BEFORE];

    return state == ASAN_IN_USE || state == ASAN_FREED;
}

/* DESIGN: the call stands before each `free` of a program of
   --memory-checks, the DESIGN of MEMCHECK_FREE in src/antic/memcheck.h, and
   before the teardown of an object that the runtime deletes. The allocator
   says whether p is the start of a live block, which is the answer for every
   right program. A block that is freed already gets the report of its reader
   or of `free` itself. Any other address, outside the heap or inside a block,
   is reported here. `free` writes the state before it looks at it, so a
   literal ends in a report of that write. In a class value inside an object
   it takes a field for the state and frees a part of the object. `realloc`
   reads the state first and gives the same report, so the check hands p to
   it, unless the byte there reads as a state.
   The check gives what `realloc` would, which no caller reads, so clang makes
   the call a jump and the frame of the caller stands right under it. */
void *anti_rt_check_free(void *p)
{
    if (p == NULL || p == (const void *)anti_rt_empty ||
        __sanitizer_get_ownership(p) != 0 || starts_a_block(p)) {
        return NULL;
    }
    if (reads_as_a_block(p)) {
        report_bad_free(p);
    }
    return realloc(p, 1);
}
#endif
#endif

void anti_rt_delete_interface(void *object, const void *const *table)
{
    union entry_cast cast;

    if (object == NULL) {
        return;
    }
    ANTI_RT_CHECK_FREE(object);
    cast.entry = table[ANTI_INTERFACE_TEARDOWN];
    if (cast.body != NULL) {
        ((void (*)(struct anti_object *))cast.body)(object);
    }
    free(object);
}

void anti_rt_delete(void *object, const struct anti_descriptor *type)
{
    void *start = checked_object(object, type);

    if (start == NULL) {
        return;
    }
    ANTI_RT_CHECK_FREE(start);
    anti_rt_destroy(start);
    free(start);
}
