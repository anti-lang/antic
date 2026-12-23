/* The writer of `anti.json` over the shapes of a program, by `J-2` and `J-3`
   of docs/v2-spec.md. */

#include <math.h>
#include <string.h>

#include "fail.h"
#include "shape.h"
#include "std.h"
#include "utf.h"

const struct anti_shape *anti_rt_shape_of(const struct anti_descriptor *d)
{
    int64_t i;

    for (i = 0; i < anti_rt_shapes.count; i++) {
        if (anti_rt_shapes.shapes[i]->descriptor == d) {
            return anti_rt_shapes.shapes[i];
        }
    }
    return NULL;
}

static void put_bytes(struct anti_json_writer *w, const void *bytes,
                      int64_t length)
{
    struct anti_text text;

    text.ptr = bytes;
    text.len = length;
    if (length > 0) {
        w->out.table->write(w->out.object, text);
    }
}

static void put_chars(struct anti_json_writer *w, const char *text)
{
    put_bytes(w, text, (int64_t)strlen(text));
}

/* The comma before every value of an object or an array but the first. */
static void separate(struct anti_json_writer *w)
{
    if (w->started) {
        put_chars(w, ", ");
    }
    w->started = true;
}

/* Text with the escapes that JSON asks for. The bytes between two of them go
   out in one piece.

   DESIGN: a `str` may hold a part of a character, where a slice cut one. JSON
   is UTF-8, so U+FFFD stands for each byte that starts no character. It stands
   for a NUL as well, since the reader takes no text that holds one. Such
   a text reads back with U+FFFD in it. Two keys of a map that differ in such
   bytes alone become one, and the read then fails for the key that stands
   twice. */
static void put_text(struct anti_json_writer *w, const unsigned char *bytes,
                     int64_t length)
{
    static const char hex[] = "0123456789abcdef";
    int64_t from = 0;
    int64_t i;

    put_chars(w, "\"");
    for (i = 0; i < length; i++) {
        unsigned char c = bytes[i];
        char escape[7] = {'\\', 0, 0, 0, 0, 0, 0};
        if (c >= 0x80) {
            size_t count;
            (void)anti_rt_utf8_decode(bytes + i, (size_t)(length - i),
                                      &count);
            if (count > 0) {
                i += (int64_t)count - 1;
                continue;
            }
            c = 0;
        } else if (c >= 0x20 && c != '"' && c != '\\') {
            continue;
        }
        switch (c) {
        case 0: memcpy(escape, "\xef\xbf\xbd", 4); break;
        case '"': case '\\': escape[1] = (char)c; break;
        case '\n': escape[1] = 'n'; break;
        case '\r': escape[1] = 'r'; break;
        case '\t': escape[1] = 't'; break;
        default:
            escape[1] = 'u';
            escape[2] = '0';
            escape[3] = '0';
            escape[4] = hex[c >> 4];
            escape[5] = hex[c & 15];
        }
        put_bytes(w, bytes + from, i - from);
        put_chars(w, escape);
        from = i + 1;
    }
    put_bytes(w, bytes + from, length - from);
    put_chars(w, "\"");
}

void anti_rt_writer_open(struct anti_json_writer *w, bool object)
{
    separate(w);
    put_chars(w, object ? "{" : "[");
    w->started = false;
}

void anti_rt_writer_close(struct anti_json_writer *w, bool object)
{
    put_chars(w, object ? "}" : "]");
    w->started = true;
}

void anti_rt_writer_name(struct anti_json_writer *w, struct anti_text name)
{
    separate(w);
    put_text(w, name.ptr, name.len);
    put_chars(w, ": ");
    w->started = false;
}

void anti_rt_writer_text(struct anti_json_writer *w, struct anti_text text)
{
    separate(w);
    put_text(w, text.ptr, text.len);
}

static void put_digits(struct anti_json_writer *w, uint64_t magnitude,
                       bool negative)
{
    unsigned char digits[21];
    size_t n = sizeof digits;

    do {
        digits[--n] = (unsigned char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    if (negative) {
        digits[--n] = '-';
    }
    separate(w);
    put_bytes(w, digits + n, (int64_t)(sizeof digits - n));
}

void anti_rt_writer_whole(struct anti_json_writer *w, int64_t value)
{
    put_digits(w, value < 0 ? 0 - (uint64_t)value : (uint64_t)value,
               value < 0);
}

void anti_rt_writer_natural(struct anti_json_writer *w, uint64_t value)
{
    put_digits(w, value, false);
}

/* JSON has no number for a NaN and the infinities, so each is a text. */
static void put_float(struct anti_json_writer *w, double value, bool single)
{
    unsigned char room[32];
    int64_t length = anti_rt_float_text(room, value, -1, 0, single);

    separate(w);
    if (isfinite(value)) {
        put_bytes(w, room, length);
    } else {
        put_text(w, room, length);
    }
}

void anti_rt_writer_real(struct anti_json_writer *w, double value)
{
    put_float(w, value, false);
}

void anti_rt_writer_truth(struct anti_json_writer *w, bool value)
{
    separate(w);
    put_chars(w, value ? "true" : "false");
}

void anti_rt_writer_nothing(struct anti_json_writer *w)
{
    separate(w);
    put_chars(w, "null");
}

/* An integer of size bytes at `at`, extended to 64 bits. */
static uint64_t load(const void *at, int64_t size, bool sign)
{
    uint8_t v8;
    uint16_t v16;
    uint32_t v32;
    uint64_t v = 0;

    switch (size) {
    case 1:
        memcpy(&v8, at, sizeof v8);
        v = v8;
        break;
    case 2:
        memcpy(&v16, at, sizeof v16);
        v = v16;
        break;
    case 4:
        memcpy(&v32, at, sizeof v32);
        v = v32;
        break;
    default:
        memcpy(&v, at, sizeof v);
        return v;
    }
    if (sign) {
        uint64_t top = (uint64_t)1 << (size * 8 - 1);
        v = (v ^ top) - top;
    }
    return v;
}

/* U+0000 in a text of JSON. */
#define ZERO_CHAR "\\u0000"

static void put_value(struct anti_json_writer *w, const void *at,
                      const struct anti_shape *s, enum anti_own own);

static void put_number(struct anti_json_writer *w, uint64_t value, bool sign)
{
    if (sign && value > INT64_MAX) {
        put_digits(w, 0 - value, true);
    } else {
        put_digits(w, value, false);
    }
}

/* The name of the value, or the number of one that no name has, which a
   program makes with a conversion alone. */
static void put_enum(struct anti_json_writer *w, const void *at,
                     const struct anti_shape *s)
{
    bool sign = s->element->kind == ANTI_SHAPE_SIGNED;
    uint64_t value = load(at, s->size, sign);
    int64_t i;

    for (i = 0; i < s->field_count; i++) {
        if ((uint64_t)s->fields[i].number == value) {
            separate(w);
            put_text(w, s->fields[i].name, s->fields[i].name_length);
            return;
        }
    }
    put_number(w, value, sign);
}

static void put_row(struct anti_json_writer *w, const unsigned char *at,
                    int64_t count, const struct anti_shape *element,
                    enum anti_own own)
{
    int64_t i;

    anti_rt_writer_open(w, false);
    for (i = 0; i < count; i++) {
        put_value(w, at + i * element->size, element, own);
    }
    anti_rt_writer_close(w, false);
}

static void put_hex(struct anti_json_writer *w, const unsigned char *at,
                    int64_t size)
{
    static const char hex[] = "0123456789abcdef";
    int64_t i;

    separate(w);
    put_chars(w, "\"");
    for (i = 0; i < size; i++) {
        char pair[2];
        pair[0] = hex[at[i] >> 4];
        pair[1] = hex[at[i] & 15];
        put_bytes(w, pair, 2);
    }
    put_chars(w, "\"");
}

/* The fields of the chain of s, those of the base first. */
static void put_fields(struct anti_json_writer *w, const unsigned char *at,
                       const struct anti_shape *s)
{
    int64_t i;

    if (s->parent != NULL) {
        put_fields(w, at, s->parent);
    }
    for (i = 0; i < s->field_count; i++) {
        const struct anti_shape_field *f = &s->fields[i];
        struct anti_text name;
        name.ptr = f->name;
        name.len = f->name_length;
        anti_rt_writer_name(w, name);
        if ((f->flags & ANTI_FIELD_BITS) != 0) {
            int64_t value = 0;
            s->bits((void *)at, f->number, &value, 0);
            put_number(w, (uint64_t)value,
                       f->shape->kind == ANTI_SHAPE_SIGNED);
        } else {
            put_value(w, at + f->offset, f->shape,
                      (f->flags & ANTI_FIELD_OWN) != 0 ? ANTI_OWN_ELEMENTS
                                                       : ANTI_OWN_NONE);
        }
    }
}

/* The struct or the object at `at`, whose type is s itself. */
static void put_object(struct anti_json_writer *w, const void *at,
                       const struct anti_shape *s, bool named)
{
    static const struct anti_text type = {
        (const unsigned char *)ANTI_JSON_TYPE, sizeof ANTI_JSON_TYPE - 1};
    const void *object = w->object;
    const struct anti_shape *shape = w->shape;

    if (s->custom != NULL) {
        w->object = at;
        w->shape = s;
        ((void (*)(void *, struct anti_json_writer *))
             s->custom[ANTI_CUSTOM_WRITE])((void *)at, w);
        w->object = object;
        w->shape = shape;
        return;
    }
    anti_rt_writer_open(w, true);
    if (named) {
        struct anti_text name;
        name.ptr = s->name;
        name.len = s->name_length;
        anti_rt_writer_name(w, type);
        anti_rt_writer_text(w, name);
    }
    put_fields(w, at, s);
    anti_rt_writer_close(w, true);
}

/* The type of an object behind a pointer to s, which may be one below s. The
   pass over the whole program lists it, so a missing one is a defect of
   antic. */
static const struct anti_shape *of_descriptor(const struct anti_descriptor *d)
{
    const struct anti_shape *s = anti_rt_shape_of(d);

    if (s == NULL) {
        anti_rt_fail_abort("anti: json: `%.*s` has no shape in this program",
                           anti_rt_print_width(d->name_length),
                           (const char *)d->name);
    }
    return s;
}

static void put_pointer(struct anti_json_writer *w, const void *at,
                        const struct anti_shape *s, bool owned)
{
    const void *p;

    memcpy(&p, at, sizeof p);
    if (p == NULL || !owned) {
        anti_rt_writer_nothing(w);
    } else if (s->kind == ANTI_SHAPE_INTERFACE) {
        const void *const *table;
        memcpy(&table, (const char *)at + sizeof p, sizeof table);
        put_object(w, p, of_descriptor(table[ANTI_INTERFACE_TYPE]), true);
    } else if (s->element->kind == ANTI_SHAPE_CLASS) {
        put_object(w, p, of_descriptor(anti_rt_descriptor(p)), true);
    } else {
        put_value(w, p, s->element, ANTI_OWN_NONE);
    }
}

/* own says how the place of the value is `own`, by `M-8`. */
static void put_value(struct anti_json_writer *w, const void *at,
                      const struct anti_shape *s, enum anti_own own)
{
    const unsigned char *bytes = at;
    int64_t i;

    switch (s->kind) {
    case ANTI_SHAPE_BOOL:
        anti_rt_writer_truth(w, *bytes != 0);
        return;
    case ANTI_SHAPE_CHAR: {
        unsigned char utf8[4];
        uint32_t c;
        memcpy(&c, at, sizeof c);
        separate(w);
        /* A `char` may be U+0000, its default, and a `str` holds none. */
        if (c == 0) {
            put_chars(w, "\"" ZERO_CHAR "\"");
            return;
        }
        put_text(w, utf8, (int64_t)anti_rt_utf8_encode(c, utf8));
        return;
    }
    case ANTI_SHAPE_SIGNED:
    case ANTI_SHAPE_UNSIGNED: {
        bool sign = s->kind == ANTI_SHAPE_SIGNED;
        put_number(w, load(at, s->size, sign), sign);
        return;
    }
    case ANTI_SHAPE_FLOAT:
        if (s->size == (int64_t)sizeof(float)) {
            float single;
            memcpy(&single, at, sizeof single);
            put_float(w, (double)single, true);
        } else {
            double value;
            memcpy(&value, at, sizeof value);
            put_float(w, value, false);
        }
        return;
    case ANTI_SHAPE_ENUM:
        put_enum(w, at, s);
        return;
    case ANTI_SHAPE_STR: {
        struct anti_text text;
        memcpy(&text, at, sizeof text);
        anti_rt_writer_text(w, text);
        return;
    }
    case ANTI_SHAPE_POINTER:
    case ANTI_SHAPE_INTERFACE:
        put_pointer(w, at, s, own != ANTI_OWN_NONE);
        return;
    case ANTI_SHAPE_SLICE: {
        struct anti_text slice;
        memcpy(&slice, at, sizeof slice);
        put_row(w, slice.ptr, slice.len, s->element, anti_own_inside(own));
        return;
    }
    case ANTI_SHAPE_ARRAY:
        put_row(w, at, s->count, s->element, ANTI_OWN_NONE);
        return;
    case ANTI_SHAPE_TUPLE:
        anti_rt_writer_open(w, false);
        for (i = 0; i < s->field_count; i++) {
            put_value(w, bytes + s->fields[i].offset, s->fields[i].shape,
                      ANTI_OWN_NONE);
        }
        anti_rt_writer_close(w, false);
        return;
    case ANTI_SHAPE_OPTIONAL:
        if (bytes[s->fields[1].offset] != 0) {
            put_value(w, bytes + s->fields[0].offset, s->fields[0].shape,
                      ANTI_OWN_NONE);
            return;
        }
        break;
    case ANTI_SHAPE_UNION:
        put_hex(w, at, s->size);
        return;
    case ANTI_SHAPE_STRUCT:
        put_object(w, at, s, false);
        return;
    case ANTI_SHAPE_CLASS:
        put_object(w, at, s, true);
        return;
    default:
        break;
    }
    anti_rt_writer_nothing(w);
}

void anti_rt_writer_value(struct anti_json_writer *w, const void *const *from,
                          const struct anti_shape *shape)
{
    const void *at = *from;

    if (shape->kind == ANTI_SHAPE_CLASS) {
        put_object(w, at, of_descriptor(anti_rt_descriptor(at)), true);
    } else if (shape->kind == ANTI_SHAPE_STRUCT) {
        put_object(w, at, shape, true);
    } else {
        put_value(w, at, shape, ANTI_OWN_NONE);
    }
}

const struct anti_shape *anti_rt_writer_arg(struct anti_json_writer *w,
                                             const void *object,
                                             int64_t index)
{
    if (w->object != object || w->shape == NULL ||
        index >= w->shape->arg_count) {
        anti_rt_fail_abort("anti: json: `write_json` of a library type is "
                           "called by `json.write` alone");
    }
    return w->shape->args[index];
}

void anti_rt_writer_element(struct anti_json_writer *w, const void *at,
                      const struct anti_shape *shape)
{
    /* Whoever owns the elements, a pointer among them is written. J-4 refuses
       the others. */
    put_value(w, at, shape, ANTI_OWN_MEMORY);
}

void anti_rt_writer_inside(struct anti_json_writer *w, const void *const *from,
                           const struct anti_shape *shape)
{
    anti_rt_writer_element(w, *from, shape);
}

bool anti_rt_shape_is_text(const struct anti_shape *shape)
{
    return shape->kind == ANTI_SHAPE_STR;
}
