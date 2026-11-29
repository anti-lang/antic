/* The C behind anti.lang.Object: the functions of the root, the walk
   that writes JSON and text, and delete, destroy, dup and give. */

#include <float.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "f16.h"
#include "fail.h"
#include "fault.h"
#include "hash.h"
#include "json.h"
#include "object.h"
#include "plugin.h"
#include "regex.h"
#include "std.h"
#include "utf.h"

/* DESIGN: of the default bodies of anti.lang.Object, serialize walks the
   field list of the descriptor. It is slow by design: a class that needs
   speed replaces it with a concrete function. The compiler writes equals
   and hash as code, and to_text and type_name give the class name. A
   build with --no-reflect has no field list, and antic refuses a call of
   the default serialize there. */

/* DESIGN: the descriptor of the root belongs to the runtime. Every
   module of a program refers to this one, so `p is *Object` compares the
   same address wherever it is written, and no two modules define it. */
static const unsigned char object_name[] = "Object";
static const unsigned char lang_path[] = "anti.lang";

const struct anti_module anti_rt_lang_module = {lang_path, 9};

const struct anti_descriptor *const anti_lang_Object_ancestors[1] = {
    &anti_lang_Object_descriptor
};

const struct anti_descriptor anti_lang_Object_descriptor = {
    object_name, 6, NULL, (int64_t)sizeof(struct anti_object), 0,
    anti_lang_Object_ancestors, 0, NULL, NULL, 0, 0, NULL, NULL, 0, NULL, 0, NULL,
    &anti_rt_lang_module
};

const struct anti_descriptor *anti_rt_descriptor(const void *object)
{
    const struct anti_object *o = object;

    return o == NULL || o->table == NULL ? NULL : o->table[0];
}

/* DESIGN: a pointer to an interface sub-object points into the middle of
   an object. The descriptor of that sub-object's table records how far,
   so every operation that reads the whole object starts here. A class
   pointer has zero there and comes back unchanged. */
void *anti_rt_object_of(void *object)
{
    const struct anti_descriptor *d = anti_rt_descriptor(object);

    return d == NULL ? object : (char *)object - d->offset;
}

/* The start of the object, once its table is known to be set. type is
   the class the program holds it as, and the trap names it. */
static void *checked_object(void *object, const struct anti_descriptor *type)
{
    const struct anti_object *o = object;

    if (o != NULL && o->table == NULL) {
        if (type == NULL) {
            type = &anti_lang_Object_descriptor;
        }
        anti_rt_table_unset(type->name, type->name_length);
    }
    return anti_rt_object_of(object);
}

struct anti_text anti_lang_Object_type_name(struct anti_object *self)
{
    const struct anti_descriptor *d = anti_rt_descriptor(self);
    struct anti_text text;

    text.ptr = d == NULL ? (const unsigned char *)"" : d->name;
    text.len = d == NULL ? 0 : d->name_length;
    return text;
}

struct anti_text anti_lang_Object_to_text(struct anti_object *self)
{
    return anti_lang_Object_type_name(self);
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
    case ANTI_TYPE_U16:
    case ANTI_TYPE_F16: return 2;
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

uint64_t anti_rt_load_integer(const void *bytes, int64_t type)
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

void anti_rt_store_integer(void *bytes, int64_t type, uint64_t value)
{
    switch (anti_rt_type_size(type)) {
    case 1: {
        uint8_t v = (uint8_t)value;
        memcpy(bytes, &v, sizeof v);
        return;
    }
    case 2: {
        uint16_t v = (uint16_t)value;
        memcpy(bytes, &v, sizeof v);
        return;
    }
    case 4: {
        uint32_t v = (uint32_t)value;
        memcpy(bytes, &v, sizeof v);
        return;
    }
    default:
        memcpy(bytes, &value, sizeof value);
        return;
    }
}

int8_t anti_rt_pattern_same(const void *a, const void *b)
{
    const struct anti_pattern *x = a;
    const struct anti_pattern *y = b;

    if (x == y) {
        return 1;
    }
    if (x == NULL || y == NULL) {
        return 0;
    }
    return x->bytes == y->bytes && x->length == y->length &&
           (x->length == 0 ||
            memcmp(x->text, y->text, (size_t)x->length) == 0);
}

uint64_t anti_rt_pattern_hash(const void *p)
{
    const struct anti_pattern *x = p;
    uint64_t h = ANTI_HASH_START;

    if (x == NULL) {
        return h;
    }
    h = anti_rt_hash_mix(h ^ anti_rt_hash_mix((uint64_t)x->bytes));
    return anti_rt_hash_mix(h ^ anti_rt_hash_bytes(x->text, x->length));
}

/* The record of the case that the tag of the variant at bytes names,
   among the records of its descriptor d, or NULL. */
static const struct anti_field *variant_case(const unsigned char *bytes,
                                             const struct anti_descriptor *d)
{
    uint64_t tag;
    int64_t i;

    if (d == NULL || d->field_count < 1) {
        return NULL;
    }
    tag = anti_rt_load_integer(bytes + d->fields[0].offset, d->fields[0].type);
    for (i = 1; i < d->field_count; i++) {
        if ((uint64_t)d->fields[i].owned == tag) {
            return &d->fields[i];
        }
    }
    return NULL;
}

/* Whether the `?T` of descriptor d at bytes holds a value. A descriptor
   without its list, under `--no-reflect`, gives 0. */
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
        inner == ANTI_TYPE_VARIANT || inner == ANTI_TYPE_OPTIONAL ||
        inner == ANTI_TYPE_TUPLE) {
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

/* DESIGN: the compiler writes the default `equals` and `hash` of every
   class as code, and a class that replaces one fills its entry. The root
   functions stay for C code, which calls them by name, and each calls
   the entry of the object's own table. The runtime keeps no walk of the
   fields for either, and its walk serves serialize, deserialize and
   reflect alone. */
int8_t anti_lang_Object_equals(struct anti_object *self,
                               struct anti_object *other)
{
    int8_t (*equals)(struct anti_object *, struct anti_object *);

    if (self == other) {
        return 1;
    }
    if (self == NULL || other == NULL) {
        return 0;
    }
    equals = (int8_t(*)(struct anti_object *, struct anti_object *))
        anti_rt_entry_body(self, ANTI_ENTRY_EQUALS);
    return equals != NULL && equals(self, other) != 0;
}

uint64_t anti_lang_Object_hash(struct anti_object *self)
{
    uint64_t (*hash)(struct anti_object *);

    if (self == NULL) {
        return 0;
    }
    hash = (uint64_t(*)(struct anti_object *))anti_rt_entry_body(
        self, ANTI_ENTRY_HASH);
    return hash != NULL ? hash(self) : 0;
}

/* Append the bytes of a C string. */
static void put(struct anti_builder *b, const char *text)
{
    anti_rt_builder_append(b, (const unsigned char *)text,
                           (int64_t)strlen(text));
}

/* DESIGN: serialize writes every number itself and calls no printf. A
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

void anti_rt_json_write_text(struct anti_builder *b,
                             const unsigned char *bytes, int64_t len)
{
    put(b, "\"");
    put_escaped(b, bytes, len);
    put(b, "\"");
}

/* DESIGN: the string is read twice by the scanner of src/rt/json.c, once
   to count the bytes it gives before the end or the fault, and once into
   the room the first read measured. So json.unquote reads escapes as
   Object.deserialize does, and a fault leaves the bytes before it in
   the builder, as "Standard library phase" in docs/decisions.md says. */
int32_t anti_rt_json_unquote(struct anti_builder *b,
                             const unsigned char *bytes, int64_t len)
{
    struct anti_json s;
    size_t count;
    bool read;
    int64_t at = b->length;

    if (bytes == NULL || len <= 0) {
        return 0;
    }
    s.at = bytes;
    s.end = bytes + len;
    read = anti_rt_json_string(&s, NULL, 0, &count);
    if (read) {
        anti_rt_json_space(&s);
        read = s.at == s.end;
    }
    if (count > 0) {
        anti_rt_builder_fill(b, at, 0, (int64_t)count);
        s.at = bytes;
        anti_rt_json_string(&s, b->room + at, count, &count);
    }
    return read ? 1 : 0;
}

size_t anti_rt_element_size(int64_t type, const struct anti_descriptor *d)
{
    int64_t element = ANTI_TYPE_ELEMENT(type);

    if (element == ANTI_TYPE_STRUCT || element == ANTI_TYPE_CLASS ||
        element == ANTI_TYPE_VARIANT || element == ANTI_TYPE_OPTIONAL ||
        element == ANTI_TYPE_TUPLE) {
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

/* DESIGN: the record of an integer carries a descriptor where the
   integer is an enum, and the descriptor holds one record per value the
   enum declares, the value in the word of `own`, as a load of the base
   gives it. A reader writes a value there only where a record holds it,
   by T363 of docs/audit/tests-findings.md, since a release build loads
   an enum with the range of its values. */
int anti_rt_enum_holds(const struct anti_descriptor *d, int64_t type,
                       const void *bytes)
{
    uint64_t value;
    int64_t i;

    if (d == NULL) {
        return 1;
    }
    value = anti_rt_load_integer(bytes, type);
    for (i = 0; i < d->field_count; i++) {
        if ((uint64_t)d->fields[i].owned == value) {
            return 1;
        }
    }
    return 0;
}

static void serialize_into(struct anti_builder *b, const void *object,
                           const struct anti_descriptor *d);
static void serialize_object(struct anti_builder *b, const void *object);
static void put_value(struct anti_builder *b, const void *bytes,
                      int64_t type, const struct anti_descriptor *d,
                      int64_t owned);

/* Level k of the array of shape a at bytes, as a JSON array. */
/* DESIGN: a float of serialize is a number of JSON, which has no
   spelling of an infinity. An infinity is written as 1e999 with its
   sign, a JSON number whose exact value no float holds, which the
   reader of src/rt/text.c rounds to the infinity again, by the
   [provisional] entry on infinities under "Object model" in
   docs/decisions.md. A round trip then gives the same text and the same
   value, T164 of docs/audit/tests-findings.md. single writes the digits
   of an f32. */
static void put_float(struct anti_builder *b, double value, int single)
{
    if (value > DBL_MAX || value < -DBL_MAX) {
        put(b, value > 0 ? "1e999" : "-1e999");
        return;
    }
    anti_rt_builder_float(b, value, -1, 0, single);
}

static void put_level(struct anti_builder *b, const void *bytes,
                      const struct anti_array_shape *a, int64_t k)
{
    size_t block = a->size;
    int64_t i;

    for (i = k + 1; i < a->levels; i++) {
        block *= (size_t)a->lengths[i];
    }
    put(b, "[");
    for (i = 0; i < a->lengths[k]; i++) {
        const char *at = (const char *)bytes + (size_t)i * block;
        put(b, i == 0 ? "" : ",");
        if (k + 1 == a->levels) {
            put_value(b, at, a->inner, a->element, 0);
        } else {
            put_level(b, at, a, k + 1);
        }
    }
    put(b, "]");
}

/* The fields of the struct d describes, as a JSON object. */
static void put_struct(struct anti_builder *b, const void *bytes,
                       const struct anti_descriptor *d)
{
    int64_t i;

    put(b, "{");
    for (i = 0; i < d->field_count; i++) {
        const struct anti_field *f = &d->fields[i];
        put(b, i == 0 ? "" : ",");
        anti_rt_json_write_text(b, f->name, f->name_length);
        put(b, ":");
        put_value(b, (const char *)bytes + f->offset, f->type, f->descriptor,
                  f->owned);
    }
    put(b, "}");
}

/* A slice. One that the object owns is written as its elements, and any
   other as null, as a pointer is. */
static void put_slice(struct anti_builder *b, const void *bytes,
                      int64_t type, const struct anti_descriptor *d,
                      int64_t owned)
{
    struct anti_text s;
    size_t size = anti_rt_pointee_size(type, d);
    int64_t i;

    memcpy(&s, bytes, sizeof s);
    if (!owned || s.ptr == NULL || !anti_rt_element_walked(type, d)) {
        put(b, "null");
        return;
    }
    put(b, "[");
    for (i = 0; i < s.len; i++) {
        put(b, i == 0 ? "" : ",");
        put_value(b, s.ptr + (size_t)i * size, anti_rt_pointee_type(type, d),
                  d, 0);
    }
    put(b, "]");
}

/* One value of the type id at bytes. d is the descriptor of the struct
   or the class that the type reaches. owned says that a pointer or a
   slice owns what it points at. A type no walk reads is null. */
static void put_value(struct anti_builder *b, const void *bytes,
                      int64_t type, const struct anti_descriptor *d,
                      int64_t owned)
{
    int64_t t = anti_rt_type_scalar(type);

    switch (t) {
    case ANTI_TYPE_BOOL:
        put(b, *(const unsigned char *)bytes != 0 ? "true" : "false");
        return;
    case ANTI_TYPE_CHAR: {
        uint32_t c;
        unsigned char utf8[4];
        memcpy(&c, bytes, sizeof c);
        anti_rt_json_write_text(b, utf8,
                                (int64_t)anti_rt_utf8_encode(c, utf8));
        return;
    }
    /* An f16 is written as the f32 a read gives, which reads back to
       the same sixteen bits. */
    case ANTI_TYPE_F16: {
        uint16_t h;
        memcpy(&h, bytes, sizeof h);
        put_float(b, (double)anti_rt_f16_widen(h), 1);
        return;
    }
    case ANTI_TYPE_F32: {
        float v;
        memcpy(&v, bytes, sizeof v);
        put_float(b, (double)v, 1);
        return;
    }
    case ANTI_TYPE_F64: {
        double v;
        memcpy(&v, bytes, sizeof v);
        put_float(b, v, 0);
        return;
    }
    case ANTI_TYPE_STR: {
        struct anti_text s;
        memcpy(&s, bytes, sizeof s);
        anti_rt_json_write_text(b, s.ptr, s.len);
        return;
    }
    case ANTI_TYPE_PTR:
    case ANTI_TYPE_FN: {
        void *value;
        memcpy(&value, bytes, sizeof value);
        if (value == NULL) {
            put(b, "null");
        } else if (owned && ANTI_TYPE_ELEMENT(type) == ANTI_TYPE_CLASS) {
            serialize_object(b, anti_rt_object_of(value));
        } else if (owned && t == ANTI_TYPE_PTR &&
                   anti_rt_element_walked(type, d)) {
            put_value(b, value, anti_rt_pointee_type(type, d), d, 0);
        } else {
            /* It refers to something outside the object. */
            put(b, "null");
        }
        return;
    }
    case ANTI_TYPE_SLICE:
        put_slice(b, bytes, type, d, owned);
        return;
    case ANTI_TYPE_STRUCT:
        if (d != NULL) {
            put_struct(b, bytes, d);
        } else {
            put(b, "null");
        }
        return;
    case ANTI_TYPE_CLASS:
        serialize_object(b, bytes);
        return;
    /* A variant is an object whose one member names the case and holds
       its fields, `{"Circle":{"r":2}}`, and a `?T` is its value or null. */
    case ANTI_TYPE_VARIANT: {
        const struct anti_field *c = variant_case(bytes, d);
        if (c == NULL) {
            put(b, "null");
            return;
        }
        put(b, "{");
        anti_rt_json_write_text(b, c->name, c->name_length);
        put(b, ":");
        if (c->descriptor != NULL) {
            put_struct(b, (const char *)bytes + c->offset, c->descriptor);
        } else {
            put(b, "{}");
        }
        put(b, "}");
        return;
    }
    /* A tuple is a JSON array of its parts, and an array one of its
       elements through every level of it, in order. */
    case ANTI_TYPE_TUPLE: {
        int64_t i;
        if (d == NULL) {
            put(b, "null");
            return;
        }
        put(b, "[");
        for (i = 0; i < d->field_count; i++) {
            const struct anti_field *f = &d->fields[i];
            put(b, i == 0 ? "" : ",");
            put_value(b, (const char *)bytes + f->offset, f->type,
                      f->descriptor, 0);
        }
        put(b, "]");
        return;
    }
    case ANTI_TYPE_ARRAY: {
        struct anti_array_shape shape;
        int64_t levels = anti_rt_array_shape(type, d, &shape);
        if (shape.size == 0 || levels == 0 || ANTI_TYPE_COUNT(type) == 0) {
            put(b, "null");
            return;
        }
        put_level(b, bytes, &shape, 0);
        return;
    }
    /* A `?T` of a union is written as `null`, as a union is, whatever it
       holds, by item 12 of "Answers of 2026-11-19". */
    case ANTI_TYPE_OPTIONAL:
        if (!optional_has(bytes, d) ||
            ANTI_TYPE_OF(d->fields[0].type) == ANTI_TYPE_UNION) {
            put(b, "null");
        } else {
            put_value(b, (const char *)bytes + d->fields[0].offset,
                      d->fields[0].type, d->fields[0].descriptor, 0);
        }
        return;
    default:
        if (anti_rt_type_size(t) == 0) {
            put(b, "null");
        } else if (anti_rt_type_signed(t)) {
            put_signed(b, (int64_t)anti_rt_load_integer(bytes, t));
        } else {
            put_integer(b, anti_rt_load_integer(bytes, t), false);
        }
        return;
    }
}

/* The object as a JSON object: the class name under "type", then one
   member per field of the chain, the root's first. */
static void serialize_into(struct anti_builder *b, const void *object,
                           const struct anti_descriptor *d)
{
    const struct anti_descriptor *up;
    int64_t depth;
    int64_t i;

    if (object == NULL || d == NULL) {
        put(b, "null");
        return;
    }
    /* `type` names the module and the class, by 1 of "Answers of
       2026-11-20" in docs/decisions.md. A descriptor of C without a
       module gives the bare name. */
    put(b, "{\"type\":\"");
    if (d->module != NULL) {
        put_escaped(b, d->module->path, d->module->path_length);
        put(b, ".");
    }
    put_escaped(b, d->name, d->name_length);
    put(b, "\"");
    /* The ancestor list is indexed by depth, so the root comes first and
       the class itself last. */
    for (depth = 0; depth <= d->depth; depth++) {
        up = d->ancestors == NULL ? NULL : d->ancestors[depth];
        if (up == NULL) {
            continue;
        }
        for (i = 0; i < up->field_count; i++) {
            const struct anti_field *f = &up->fields[i];
            put(b, ",");
            anti_rt_json_write_text(b, f->name, f->name_length);
            put(b, ":");
            put_value(b, (const char *)object + f->offset, f->type,
                      f->descriptor, f->owned);
        }
    }
    put(b, "}");
}

/* DESIGN: the default `serialize` writes the JSON that `anti.json`
   defines. Each field goes out by the type its record names. A bool is
   true or false, a char a string of one character and a str a string.
   An inline struct or class is an object, and so is what an `own`
   pointer points at. An `own` slice is an array of its elements. A
   pointer, a slice and a function pointer the object does not own are
   null, since each refers to something outside the object. An array is
   a JSON array through every level of it. A union, a bitfield and an
   `own` slice of class values or of slices are null, and a class that
   wants them replaces the body. */
void anti_lang_Object_serialize(struct anti_object *self, void *out)
{
    serialize_into(out, self, anti_rt_descriptor(self));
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

int anti_rt_arg_is_str(const struct anti_field *arg)
{
    return arg != NULL && ANTI_TYPE_OF(arg->type) == ANTI_TYPE_STR;
}

/* The number of elements of an array argument. Its record holds the
   size of the whole array and the descriptor of a struct or a class
   element. */
static int64_t array_length(const struct anti_field *arg)
{
    size_t size = anti_rt_element_size(arg->type, arg->descriptor);

    return size == 0 ? 0 : arg->offset / (int64_t)size;
}

/* DESIGN: a class value, in place or behind an `own` pointer, as an
   element or as a field, is written by the `serialize` of its table, so a
   class that replaces it, a collection among them, writes its own form.
   One that does not reaches the default through the root's entry. The
   entry is called as the type of anti_lang_Object_serialize, which every
   serialize of a class has. A call through another function type is
   undefined, and UndefinedBehaviorSanitizer stops it. The entry takes
   self without const, as every entry does, and writes nothing to the
   object. */
static void serialize_object(struct anti_builder *b, const void *object)
{
    void (*write)(struct anti_object *, void *) =
        (void (*)(struct anti_object *, void *))anti_rt_entry_body(
            object, ANTI_ENTRY_SERIALIZE);

    if (write == NULL) {
        put(b, "null");
        return;
    }
    write((struct anti_object *)object, b);
}

void anti_rt_element_serialize(void *out, void *bytes,
                               const struct anti_field *arg)
{
    struct anti_builder *b = out;
    int64_t t;
    int64_t i;

    if (arg == NULL) {
        put(b, "null");
        return;
    }
    t = anti_rt_type_scalar(arg->type);
    if (t == ANTI_TYPE_CLASS) {
        serialize_object(b, bytes);
        return;
    }
    /* An array of arrays carries the descriptor of its levels, as a
       field of its type does, and is written as that field is, by Q1 of
       "Answers of 2026-11-10" in docs/decisions.md. */
    if (t == ANTI_TYPE_ARRAY &&
        ANTI_TYPE_ELEMENT(arg->type) != ANTI_TYPE_ARRAY) {
        size_t size = anti_rt_element_size(arg->type, arg->descriptor);
        /* An array whose elements no walk reads is null, as a field of
           its type is, T218 of docs/audit/tests-findings.md. */
        if (array_length(arg) == 0) {
            put(b, "null");
            return;
        }
        put(b, "[");
        for (i = 0; i < array_length(arg); i++) {
            char *at = (char *)bytes + (size_t)i * size;
            put(b, i == 0 ? "" : ",");
            if (ANTI_TYPE_ELEMENT(arg->type) == ANTI_TYPE_CLASS) {
                serialize_object(b, at);
            } else {
                put_value(b, at, ANTI_TYPE_ELEMENT(arg->type),
                          arg->descriptor, 0);
            }
        }
        put(b, "]");
        return;
    }
    put_value(b, bytes, arg->type, arg->descriptor, 0);
}

static void show_value(struct anti_builder *b, void *bytes, int64_t type,
                       const struct anti_descriptor *d, int64_t size);

/* A class value in place, written by the `to_text` of its table. */
static void show_object(struct anti_builder *b, void *object)
{
    struct anti_text (*text)(struct anti_object *) =
        (struct anti_text(*)(struct anti_object *))anti_rt_entry_body(
            object, ANTI_ENTRY_TO_TEXT);
    struct anti_text shown;

    if (text == NULL) {
        put(b, "none");
        return;
    }
    shown = text(object);
    anti_rt_builder_append(b, shown.ptr, shown.len);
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

/* DESIGN: the text of an element, as `to_text` of a collection writes
   it. A number, a bool and `none` stand as they are, and a str and a
   char as a quoted JSON string. A class writes its own `to_text`, in
   place or through a pointer. A struct is `{"x": 1, "y": 2}`, and an
   array and a slice are `[1, 2]`. A pointer to anything else writes what
   it points at, and a type that no walk reads is `?`. size is the bytes
   of an array element, which its type id does not give, or 0. A field
   passes 0, and its type id and descriptor give the lengths of its
   levels, as serialize reads them. */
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
            show_object(b, anti_rt_object_of(value));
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
            anti_rt_json_write_text(b, f->name, f->name_length);
            put(b, ": ");
            show_value(b, (char *)bytes + f->offset, f->type, f->descriptor,
                       0);
        }
        put(b, "}");
        return;
    case ANTI_TYPE_NONE:
    case ANTI_TYPE_UNION:
    case ANTI_TYPE_HANDLE:
    case ANTI_TYPE_REGEX:
        put(b, "?");
        return;
    default:
        put_value(b, bytes, type, d, 0);
        return;
    }
}

void anti_rt_element_text(void *out, void *bytes, const struct anti_field *arg)
{
    if (arg == NULL) {
        put(out, "?");
        return;
    }
    /* An array of arrays stands as a field of its type does, through
       the lengths of the levels its descriptor holds. */
    show_value(out, bytes, arg->type, arg->descriptor,
               anti_rt_type_scalar(arg->type) == ANTI_TYPE_ARRAY &&
                       ANTI_TYPE_ELEMENT(arg->type) == ANTI_TYPE_ARRAY
                   ? 0
                   : arg->offset);
}

/* The root frees nothing. The teardown the compiler writes for a class
   runs each destruct body of its chain and destroys what it owns. */
void anti_lang_Object_destruct(struct anti_object *self)
{
    (void)self;
}

/* DESIGN: the nine hooks of the root do nothing. A class that wants one
   replaces it with a concrete function of the same name. src/rt/hooks.c
   compares the entry with the body here before it dispatches, so a class
   that replaced none pays a load and a compare. */
void anti_lang_Object_created(struct anti_object *self)
{
    (void)self;
}

void anti_lang_Object_destroyed(struct anti_object *self)
{
    (void)self;
}

void anti_lang_Object_copied(struct anti_object *self,
                             struct anti_object *from)
{
    (void)self;
    (void)from;
}

void anti_lang_Object_dispatched(struct anti_object *self)
{
    (void)self;
}

void anti_lang_Object_joined(struct anti_object *self)
{
    (void)self;
}

void anti_lang_Object_enter(struct anti_object *self, struct anti_text name)
{
    (void)self;
    (void)name;
}

void anti_lang_Object_leave(struct anti_object *self, struct anti_text name)
{
    (void)self;
    (void)name;
}

void anti_lang_Object_failed(struct anti_object *self, struct anti_text name,
                             struct anti_object *e)
{
    (void)self;
    (void)name;
    (void)e;
}

void anti_lang_Object_changed(struct anti_object *self,
                              const struct anti_field *field)
{
    (void)self;
    (void)field;
}

/* The union carries a table entry across between the two kinds of
   pointer. */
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

const void *anti_rt_body_entry(anti_rt_body body)
{
    union entry_cast cast;

    cast.body = body;
    return cast.entry;
}

/* The bytes of the object. The copy the compiler writes for a class
   replaces this body in its table and copies what the object owns. */
void anti_lang_Object_copy(struct anti_object *self, struct anti_object *to)
{
    const struct anti_descriptor *d = anti_rt_descriptor(self);

    if (d != NULL) {
        memcpy(to, self, (size_t)d->size);
    }
}

/* DESIGN: delete, destroy and dup call the teardown and the copy that
   the compiler writes for every class. The destruct and copy entries of
   the table hold them. Ownership therefore never depends on the field
   list, which --no-reflect drops. A copy keeps the place a pointer to an
   interface points at, in the new object. Memory that runs out for the
   copy ends the program, by decision 4 of "Decisions of 2026-10-11". */
void *anti_rt_dup(void *object, const struct anti_descriptor *type)
{
    char *start = checked_object(object, type);
    const struct anti_descriptor *d = anti_rt_descriptor(start);
    void (*copy)(struct anti_object *, struct anti_object *) =
        (void (*)(struct anti_object *, struct anti_object *))
            anti_rt_entry_body(start, ANTI_ENTRY_COPY);
    char *made;

    if (d == NULL || copy == NULL) {
        return NULL;
    }
    made = ANTI_FAULT(ALLOC, NULL, malloc((size_t)d->size));
    if (made == NULL) {
        anti_rt_out_of_memory(d->size);
    }
    copy((struct anti_object *)start, (struct anti_object *)made);
    anti_rt_plugin_created(((struct anti_object *)made)->table);
    return made + ((char *)object - start);
}

/* DESIGN: the address of anti_rt_give_nothing is the mark, and nothing
   reads or writes the object. It is not const, because a teardown takes
   its allocator as a struct anti_object *, which anti_rt_give hands to
   the entries of a real one, and a const mark would need a cast that
   drops the qualifier at every use. */
struct anti_object anti_rt_give_nothing = {NULL};

void anti_rt_give(struct anti_object *from, void *p)
{
    void (*give)(struct anti_object *, void *);

    if (from == &anti_rt_give_nothing) {
        return;
    }
    if (from == NULL) {
        free(p);
        return;
    }
    give = (void (*)(struct anti_object *, void *))anti_rt_entry_body(
        from, ANTI_ENTRY_FREE);
    give(from, p);
}

void anti_rt_destroy_from(void *object, const struct anti_descriptor *type,
                          struct anti_object *from)
{
    void *start = checked_object(object, type);
    void (*teardown)(struct anti_object *, struct anti_object *) =
        (void (*)(struct anti_object *, struct anti_object *))
            anti_rt_entry_body(start, ANTI_ENTRY_DESTRUCT);

    if (teardown != NULL) {
        teardown(start, from);
    }
}

/* DESIGN: the object counts off its library after the teardown and the
   free returned, since both run code of the library: the `destroyed`
   hook, every `destruct` and the teardown of the fields. An unload on
   another thread refuses until then. The table is read first, because
   the free takes the object away. */
void anti_rt_delete_from(void *object, const struct anti_descriptor *type,
                         struct anti_object *from)
{
    void *start = checked_object(object, type);
    const void *table;

    if (start == NULL) {
        return;
    }
    table = ((struct anti_object *)start)->table;
    anti_rt_destroy_from(start, type, from);
    anti_rt_give(from, start);
    anti_rt_plugin_destroyed(table);
}

void anti_rt_destroy(void *object, const struct anti_descriptor *type)
{
    anti_rt_destroy_from(object, type, NULL);
}

void anti_rt_delete(void *object, const struct anti_descriptor *type)
{
    anti_rt_delete_from(object, type, NULL);
}

void *anti_rt_copy_buffer(const void *from, int64_t bytes)
{
    void *made;

    if (from == NULL || bytes <= 0) {
        return NULL;
    }
    made = ANTI_FAULT(ALLOC, NULL, malloc((size_t)bytes));
    if (made == NULL) {
        anti_rt_out_of_memory(bytes);
    }
    memcpy(made, from, (size_t)bytes);
    return made;
}
