/* The reader of `anti.json` over the shapes of a program, by `J-3` and `J-5`
   of docs/v2-spec.md.

   DESIGN: a value is read into memory of its own and handed to its field when
   it is whole. The old value of an `own` field goes after that, so a field
   holds a whole value at every moment, and each level frees what it made when
   the level below fails. The memory of an object is zero before its `init`, so
   a field that nothing set yet holds nothing. An object whose text lacks a
   field that no default fills is not built at the level of that field, and the
   `destruct` there would read it. The object goes through `drop` of its shape,
   which runs the `destruct` of each base that is whole, by `C-11`. */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fault.h"
#include "shape.h"
#include "std.h"
#include "utf.h"

/* The alignment that `malloc` gives at least. */
#define PLAIN_ALIGN 16

/* Why a read fails. */
static const char no_pair[] = "the entry of a map is no pair";
static const char no_json[] = "this is no JSON";
static const char too_deep[] = "the text nests too deep";
static const char wrong_kind[] = "the text holds a value of another kind";
static const char bad_text[] = "the text is no valid UTF-8 without a NUL";
static const char twice[] = "the text names it twice";
static const char out_of_range[] = "the number is out of range";

/* The member that names the type of an object. */
static const unsigned char type_name[] = ANTI_JSON_TYPE;
#define TYPE_NAME_LENGTH ((int64_t)sizeof type_name - 1)

/* The first reason stands. */
static bool refuse(struct anti_json_reader *r, const char *reason)
{
    if (r->reason == NULL) {
        r->reason = reason;
    }
    return false;
}

/* Whether the value at `at` opens more levels than the open ones leave. It
   counts the brackets outside a text and calls nothing for a level, so no text
   fills the stack here. */
static bool nests_too_deep(const struct anti_json_reader *r,
                           struct anti_json at)
{
    int64_t depth = r->depth;

    while (at.at < at.end) {
        unsigned char c = *at.at;
        size_t length;
        if (c == '"') {
            if (!anti_rt_json_string(&at, NULL, 0, &length)) {
                return false;
            }
            continue;
        }
        if (c == '{' || c == '[') {
            if (++depth > ANTI_JSON_DEPTH) {
                return true;
            }
        } else if (c == '}' || c == ']') {
            depth--;
        }
        if (depth <= r->depth) {
            return false;
        }
        at.at++;
    }
    return false;
}

/* The reason for a value at `at` that anti_rt_json_skip does not pass. */
static bool refuse_syntax(struct anti_json_reader *r, struct anti_json at)
{
    anti_rt_json_space(&at);
    return refuse(r, nests_too_deep(r, at) ? too_deep : no_json);
}

/* Move past a value of any kind. */
static bool skip(struct anti_json_reader *r, struct anti_json *at)
{
    struct anti_json start = *at;

    return anti_rt_json_skip(at, (int)r->depth + 1) ||
           refuse_syntax(r, start);
}

/* What stands next when it is no value of the kind that a place takes: a value
   of another kind, or no JSON at all. */
static bool refuse_value(struct anti_json_reader *r)
{
    struct anti_json probe = r->scan;

    return skip(r, &probe) && refuse(r, wrong_kind);
}

/* Put length bytes in front of the path, and a dot between two names. */
static bool within(struct anti_json_reader *r, const void *part,
                   int64_t length)
{
    bool dot = r->path_length > 0 && r->path[0] != '[';
    size_t whole = (size_t)(r->path_length + length) + (dot ? 1 : 0);
    unsigned char *path = ANTI_FAULT(ALLOC, NULL, malloc(whole + 1));

    if (path == NULL) {
        anti_rt_out_of_memory((int64_t)whole);
    }
    memcpy(path, part, (size_t)length);
    if (dot) {
        path[length] = '.';
    }
    if (r->path_length > 0) {
        memcpy(path + whole - r->path_length, r->path,
               (size_t)r->path_length);
    }
    free(r->path);
    r->path = path;
    r->path_length = (int64_t)whole;
    return false;
}

static bool within_index(struct anti_json_reader *r, int64_t index)
{
    unsigned char part[24];
    size_t n = sizeof part;

    part[--n] = ']';
    do {
        part[--n] = (unsigned char)('0' + index % 10);
        index /= 10;
    } while (index > 0);
    part[--n] = '[';
    return within(r, part + n, (int64_t)(sizeof part - n));
}

/* The parts of a text */

static bool peek(struct anti_json_reader *r, unsigned char c)
{
    anti_rt_json_space(&r->scan);
    return r->scan.at < r->scan.end && *r->scan.at == c;
}

bool anti_rt_reader_open(struct anti_json_reader *r, bool object)
{
    uint64_t bit;
    int64_t word = r->depth / 64;

    if (!peek(r, object ? '{' : '[')) {
        return refuse_value(r);
    }
    if (r->depth >= ANTI_JSON_DEPTH) {
        return refuse(r, too_deep);
    }
    r->scan.at++;
    bit = (uint64_t)1 << (r->depth % 64);
    r->closers[word] = object ? r->closers[word] | bit
                              : r->closers[word] & ~bit;
    r->depth++;
    r->started = false;
    return true;
}

bool anti_rt_reader_more(struct anti_json_reader *r, bool *more)
{
    int64_t top = r->depth - 1;
    bool object;

    *more = false;
    if (top < 0) {
        return refuse(r, wrong_kind);
    }
    object = (r->closers[top / 64] >> (top % 64) & 1) != 0;
    if (anti_rt_json_take(&r->scan, object ? '}' : ']')) {
        r->depth = top;
        r->started = true;
        return true;
    }
    if (r->started && !anti_rt_json_take(&r->scan, ',')) {
        return refuse(r, no_json);
    }
    r->started = true;
    *more = true;
    return true;
}

/* A text of JSON in memory of its own with a NUL after it, or NULL. The room
   holds it when it is not NULL and large enough.

   DESIGN: a `str` holds valid UTF-8 and no NUL byte. The scanner takes any
   byte from 0x20 on as it stands and gives a NUL for \u0000, so a text from
   outside that breaks either rule is refused here, at the place that holds
   it. */
static unsigned char *read_bytes(struct anti_json_reader *r,
                                 unsigned char *room, size_t size,
                                 size_t *length)
{
    struct anti_json probe = r->scan;
    unsigned char *bytes = room;

    if (!anti_rt_json_string(&probe, NULL, 0, length)) {
        refuse_value(r);
        return NULL;
    }
    if (room == NULL || *length >= size) {
        bytes = ANTI_FAULT(ALLOC, NULL, malloc(*length + 1));
        if (bytes == NULL) {
            anti_rt_out_of_memory((int64_t)*length);
        }
    }
    anti_rt_json_string(&r->scan, bytes, *length, length);
    bytes[*length] = 0;
    if (memchr(bytes, 0, *length) != NULL ||
        anti_rt_text_invalid(bytes, (int64_t)*length) >= 0) {
        if (bytes != room) {
            free(bytes);
        }
        refuse(r, bad_text);
        return NULL;
    }
    return bytes;
}

/* The text of an `own` place is memory that `delete` takes. Any other goes
   into the arena. */
static bool read_text(struct anti_json_reader *r, struct anti_text *out,
                      bool owned)
{
    size_t length;
    unsigned char *bytes = read_bytes(r, NULL, 0, &length);

    if (bytes == NULL) {
        return false;
    }
    out->len = (int64_t)length;
    out->ptr = bytes;
    if (!owned) {
        out->ptr = r->place(r->arena, bytes, (int64_t)length + 1);
        free(bytes);
    }
    return true;
}

bool anti_rt_reader_text(struct anti_json_reader *r, struct anti_text *out)
{
    return read_text(r, out, false);
}

bool anti_rt_reader_name(struct anti_json_reader *r, struct anti_text *out)
{
    return read_text(r, out, false) &&
           (anti_rt_json_take(&r->scan, ':') || refuse(r, no_json));
}

static bool number(struct anti_json_reader *r, const unsigned char **start,
                   int64_t *length)
{
    return (anti_rt_json_number(&r->scan, start, length) &&
            anti_rt_json_valid_number(*start, *length)) ||
           refuse_value(r);
}

/* Whether the bytes of a number write an integer. */
static bool is_whole(const unsigned char *start, int64_t length)
{
    return memchr(start, '.', (size_t)length) == NULL &&
           memchr(start, 'e', (size_t)length) == NULL &&
           memchr(start, 'E', (size_t)length) == NULL;
}

bool anti_rt_reader_whole(struct anti_json_reader *r, int64_t *out)
{
    const unsigned char *start;
    int64_t length;

    return number(r, &start, &length) &&
           (anti_rt_json_integer(start, length, out) ||
            refuse(r, is_whole(start, length) ? out_of_range
                                              : "the number is no integer"));
}

bool anti_rt_reader_natural(struct anti_json_reader *r, uint64_t *out)
{
    const unsigned char *start;
    int64_t length;

    return number(r, &start, &length) &&
           (anti_rt_json_unsigned(start, length, out) ||
            refuse(r, is_whole(start, length) ? out_of_range
                                              : "the number is no integer"));
}

/* The text of a float that JSON has no number for. */
static bool read_special(struct anti_json_reader *r, double *out)
{
    static const struct { const char *name; double value; } names[] = {
        {"\"nan\"", NAN}, {"\"inf\"", INFINITY}, {"\"-inf\"", -INFINITY}};
    size_t i;

    for (i = 0; i < sizeof names / sizeof *names; i++) {
        if (anti_rt_json_word(&r->scan, names[i].name)) {
            *out = names[i].value;
            return true;
        }
    }
    return refuse_value(r);
}

/* A float rounds once, to the width of its place. */
static bool read_float(struct anti_json_reader *r, void *at, bool single)
{
    const unsigned char *start;
    int64_t length;
    uint64_t bits;
    double value;

    if (peek(r, '"')) {
        if (!read_special(r, &value)) {
            return false;
        }
    } else if (!number(r, &start, &length)) {
        return false;
    } else if (single) {
        uint32_t low;
        float narrow;
        if (!anti_rt_read_float(start, length, 23, 8, &bits)) {
            return refuse(r, no_json);
        }
        low = (uint32_t)bits;
        memcpy(&narrow, &low, sizeof narrow);
        if (!isfinite(narrow)) {
            return refuse(r, out_of_range);
        }
        memcpy(at, &narrow, sizeof narrow);
        return true;
    } else {
        if (!anti_rt_read_float(start, length, 52, 11, &bits)) {
            return refuse(r, no_json);
        }
        memcpy(&value, &bits, sizeof value);
        if (!isfinite(value)) {
            return refuse(r, out_of_range);
        }
    }
    if (single) {
        float narrow = (float)value;
        memcpy(at, &narrow, sizeof narrow);
    } else {
        memcpy(at, &value, sizeof value);
    }
    return true;
}

bool anti_rt_reader_real(struct anti_json_reader *r, double *out)
{
    return read_float(r, out, false);
}

bool anti_rt_reader_truth(struct anti_json_reader *r, bool *out)
{
    if (anti_rt_json_word(&r->scan, "true")) {
        *out = true;
        return true;
    }
    if (anti_rt_json_word(&r->scan, "false")) {
        *out = false;
        return true;
    }
    return refuse_value(r);
}

bool anti_rt_reader_nothing(struct anti_json_reader *r)
{
    return anti_rt_json_word(&r->scan, "null");
}

/* DESIGN: a value that no field takes nests as deep as one that a field takes,
   so the levels that are open count. */
bool anti_rt_reader_skip(struct anti_json_reader *r)
{
    return skip(r, &r->scan);
}

/* The end of a value */

static size_t align_of(const struct anti_shape *s)
{
    return s->align > PLAIN_ALIGN ? (size_t)s->align : PLAIN_ALIGN;
}

/* Zeroed memory for count values, which `delete` takes. */
static void *room_for(const struct anti_shape *s, int64_t count)
{
    return anti_rt_alloc_aligned(count, s->size, (int64_t)align_of(s), 1);
}

/* Tear down the class values that stand in place at `at`. One that nothing
   made has no table. */
static void tear_down(void *at, const struct anti_shape *s)
{
    int64_t i;

    if (s->kind == ANTI_SHAPE_CLASS) {
        if (anti_rt_descriptor(at) != NULL) {
            anti_rt_destroy(at);
        }
    } else if (s->kind == ANTI_SHAPE_ARRAY) {
        for (i = s->count; i > 0; i--) {
            tear_down((unsigned char *)at + (i - 1) * s->element->size,
                      s->element);
        }
    }
}

static bool deletable(const struct anti_shape *s)
{
    return s->kind == ANTI_SHAPE_POINTER || s->kind == ANTI_SHAPE_INTERFACE ||
           s->kind == ANTI_SHAPE_SLICE || s->kind == ANTI_SHAPE_STR;
}

/* Whether s is a `byte`, whose memory may be the empty text. */
static bool is_byte(const struct anti_shape *s)
{
    return s->kind == ANTI_SHAPE_UNSIGNED && s->size == 1;
}

/* What the teardown of an `own` field does, by `M-8`, or `delete` for owned
   false. A field that holds nothing stays as it is. Memory of bytes goes back
   as a text does, by `M-6`, since `b""` is the empty text. A default may be
   memory that `alloc` did not give, which --memory-checks reports here, by
   `M-10`. */
static void delete_value(void *at, const struct anti_shape *s, bool owned)
{
    struct anti_text words;
    void *p;
    int64_t i;

    memcpy(&p, at, sizeof p);
    if (p == NULL) {
        return;
    }
    switch (s->kind) {
    case ANTI_SHAPE_STR:
        ANTI_RT_CHECK_FREE(p);
        anti_rt_delete_text(p);
        return;
    case ANTI_SHAPE_INTERFACE: {
        const void *const *table;
        memcpy(&table, (unsigned char *)at + sizeof p, sizeof table);
        anti_rt_delete_interface(p, table);
        return;
    }
    case ANTI_SHAPE_POINTER:
        if (s->element->kind == ANTI_SHAPE_CLASS) {
            anti_rt_delete(p, s->element->descriptor);
            return;
        }
        ANTI_RT_CHECK_FREE(p);
        if (is_byte(s->element)) {
            anti_rt_delete_text(p);
            return;
        }
        tear_down(p, s->element);
        free(p);
        return;
    case ANTI_SHAPE_SLICE:
        ANTI_RT_CHECK_FREE(p);
        if (is_byte(s->element)) {
            anti_rt_delete_text(p);
            return;
        }
        memcpy(&words, at, sizeof words);
        for (i = words.len; i > 0; i--) {
            unsigned char *e =
                (unsigned char *)p + (i - 1) * s->element->size;
            if (owned && deletable(s->element)) {
                delete_value(e, s->element, false);
            } else {
                tear_down(e, s->element);
            }
        }
        free(p);
        return;
    default:
        return;
    }
}

/* The values */

/* Whether some value of the shape has no default. */
static bool needs_text(const struct anti_shape *s)
{
    int64_t i;

    if (s->kind == ANTI_SHAPE_ARRAY) {
        return s->count > 0 && needs_text(s->element);
    }
    if (s->kind != ANTI_SHAPE_STRUCT && s->kind != ANTI_SHAPE_CLASS &&
        s->kind != ANTI_SHAPE_TUPLE) {
        return false;
    }
    for (; s != NULL && (s->flags & ANTI_SHAPE_CONSTRUCTS) == 0;
         s = s->parent) {
        for (i = 0; i < s->field_count; i++) {
            if ((s->fields[i].flags & ANTI_FIELD_REQUIRED) != 0 ||
                (s->kind == ANTI_SHAPE_TUPLE &&
                 needs_text(s->fields[i].shape))) {
                return true;
            }
        }
    }
    return false;
}

static void store(void *at, uint64_t value, int64_t size)
{
    uint8_t v8 = (uint8_t)value;
    uint16_t v16 = (uint16_t)value;
    uint32_t v32 = (uint32_t)value;

    memcpy(at,
           size == 1   ? (const void *)&v8
           : size == 2 ? (const void *)&v16
           : size == 4 ? (const void *)&v32
                       : (const void *)&value,
           (size_t)size);
}

/* Write the default of the shape into zeroed bytes. */
static void put_default(unsigned char *at, const struct anti_shape *s)
{
    int64_t i;

    switch (s->kind) {
    case ANTI_SHAPE_STRUCT:
    case ANTI_SHAPE_CLASS:
        if (s->init != NULL) {
            s->init(at);
        }
        return;
    case ANTI_SHAPE_ARRAY:
        for (i = 0; i < s->count; i++) {
            put_default(at + i * s->element->size, s->element);
        }
        return;
    case ANTI_SHAPE_TUPLE:
        for (i = 0; i < s->field_count; i++) {
            put_default(at + s->fields[i].offset, s->fields[i].shape);
        }
        return;
    case ANTI_SHAPE_ENUM:
        if (s->field_count > 0) {
            store(at, (uint64_t)s->fields[0].number, s->size);
        }
        return;
    default:
        return;
    }
}

static bool read_value(struct anti_json_reader *r, unsigned char *at,
                       const struct anti_shape *s, enum anti_own own,
                       bool fresh);

/* An integer of bits bits, refused where they cannot hold it. */
static bool read_integer(struct anti_json_reader *r, uint64_t *out, bool sign,
                         int bits)
{
    if (sign) {
        int64_t high = bits >= 64 ? INT64_MAX
                                  : ((int64_t)1 << (bits - 1)) - 1;
        int64_t value;
        if (!anti_rt_reader_whole(r, &value)) {
            return false;
        }
        *out = (uint64_t)value;
        return (value <= high && value >= -high - 1) ||
               refuse(r, out_of_range);
    }
    if (!anti_rt_reader_natural(r, out)) {
        return false;
    }
    return bits >= 64 || *out >> bits == 0 || refuse(r, out_of_range);
}

static bool read_char(struct anti_json_reader *r, void *at)
{
    unsigned char room[8];
    size_t length;
    size_t used;
    uint32_t c = 0;
    struct anti_json probe = r->scan;
    unsigned char *bytes;

    /* U+0000 is a `char` and stands in no `str`. */
    if (anti_rt_json_string(&probe, room, sizeof room, &length) &&
        length == 1 && room[0] == 0) {
        r->scan = probe;
        memcpy(at, &c, sizeof c);
        return true;
    }
    bytes = read_bytes(r, room, sizeof room, &length);
    if (bytes == NULL) {
        return false;
    }
    c = anti_rt_utf8_decode(bytes, length, &used);
    if (bytes != room) {
        free(bytes);
    }
    if (used == 0 || used != length) {
        return refuse(r, "the text holds no single character");
    }
    memcpy(at, &c, sizeof c);
    return true;
}

static bool read_enum(struct anti_json_reader *r, void *at,
                      const struct anti_shape *s)
{
    struct anti_json start;
    bool same;
    int64_t i;

    if (!peek(r, '"')) {
        return refuse_value(r);
    }
    start = r->scan;
    for (i = 0; i < s->field_count; i++) {
        r->scan = start;
        if (!anti_rt_json_key(&r->scan, s->fields[i].name,
                              (size_t)s->fields[i].name_length, &same)) {
            return refuse(r, no_json);
        }
        if (same) {
            store(at, (uint64_t)s->fields[i].number, s->size);
            return true;
        }
    }
    r->scan = start;
    return refuse(r, "the text names no value of the enum");
}

static int hex_digit(unsigned char c)
{
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
}

static bool read_union(struct anti_json_reader *r, unsigned char *at,
                       const struct anti_shape *s)
{
    size_t length;
    unsigned char *bytes = read_bytes(r, NULL, 0, &length);
    bool ok;
    size_t i;

    if (bytes == NULL) {
        return false;
    }
    ok = length == 2 * (size_t)s->size;
    for (i = 0; ok && i < length; i++) {
        ok = hex_digit(bytes[i]) >= 0;
    }
    for (i = 0; ok && i < (size_t)s->size; i++) {
        at[i] = (unsigned char)(hex_digit(bytes[2 * i]) * 16 +
                                hex_digit(bytes[2 * i + 1]));
    }
    free(bytes);
    return ok || refuse(r, "the text holds not the bytes of the union");
}

/* The elements of an array or the parts of a tuple. count is the most that the
   place holds. */
static bool read_array(struct anti_json_reader *r, unsigned char *at,
                       const struct anti_shape *s, bool fresh)
{
    int64_t i = 0;
    bool more;

    if (!anti_rt_reader_open(r, false)) {
        return false;
    }
    for (;;) {
        if (!anti_rt_reader_more(r, &more)) {
            return false;
        }
        if (!more) {
            break;
        }
        if (i == s->count) {
            return refuse(r, "the text holds more elements than the array");
        }
        if (!read_value(r, at + i * s->element->size, s->element,
                        ANTI_OWN_NONE, fresh)) {
            return within_index(r, i);
        }
        i++;
    }
    if (!fresh || i == s->count) {
        return true;
    }
    if (needs_text(s->element)) {
        return refuse(r, "the text lacks an element that has no default");
    }
    for (; i < s->count; i++) {
        put_default(at + i * s->element->size, s->element);
    }
    return true;
}

static bool read_tuple(struct anti_json_reader *r, unsigned char *at,
                       const struct anti_shape *s, bool fresh)
{
    static const char parts[] =
        "the text holds another number of parts than the tuple";
    int64_t i;
    bool more;

    if (!anti_rt_reader_open(r, false)) {
        return false;
    }
    for (i = 0; i < s->field_count; i++) {
        if (!anti_rt_reader_more(r, &more)) {
            return false;
        }
        if (!more) {
            return refuse(r, parts);
        }
        if (!read_value(r, at + s->fields[i].offset, s->fields[i].shape,
                        ANTI_OWN_NONE, fresh)) {
            return within_index(r, i);
        }
    }
    return anti_rt_reader_more(r, &more) && (!more || refuse(r, parts));
}

/* How many elements the array that comes next holds, or -1. */
static int64_t count_elements(struct anti_json_reader *r)
{
    struct anti_json probe = r->scan;
    int64_t count = 0;

    if (!anti_rt_json_take(&probe, '[')) {
        refuse_value(r);
        return -1;
    }
    if (anti_rt_json_take(&probe, ']')) {
        return 0;
    }
    do {
        if (!skip(r, &probe)) {
            within_index(r, count);
            return -1;
        }
        count++;
    } while (anti_rt_json_take(&probe, ','));
    return count;
}

/* The count bytes at items, in the arena at a multiple of align. spare bytes
   follow them. */
static const unsigned char *in_arena(struct anti_json_reader *r,
                                     const unsigned char *items, int64_t count,
                                     int64_t spare, size_t align)
{
    unsigned char *to = r->place(r->arena, items, count + spare);
    size_t over = (size_t)((uintptr_t)to % align);

    if (over == 0) {
        return to;
    }
    memmove(to + (align - over), to, (size_t)count);
    return to + (align - over);
}

static bool read_slice(struct anti_json_reader *r, void *at,
                       const struct anti_shape *s, enum anti_own own)
{
    const struct anti_shape *e = s->element;
    bool owned = own != ANTI_OWN_NONE;
    struct anti_text made = {NULL, 0};
    unsigned char *items = NULL;
    int64_t count = count_elements(r);
    /* The arena gives bytes at any address, so the block of a slice that goes
       there holds what moves it to the alignment of its elements. */
    int64_t spare = owned || e->size == 0
                        ? 0 : ((int64_t)align_of(e) + e->size - 2) / e->size;
    int64_t i;
    bool more;

    if (count < 0 || !anti_rt_reader_open(r, false)) {
        return false;
    }
    if (count > 0) {
        items = room_for(e, count + spare);
    }
    made.ptr = items;
    made.len = count;
    for (i = 0; i < count; i++) {
        if (!anti_rt_reader_more(r, &more)) {
            break;
        }
        if (!read_value(r, items + i * e->size, e, anti_own_inside(own),
                        true)) {
            within_index(r, i);
            break;
        }
    }
    if (i < count || !anti_rt_reader_more(r, &more)) {
        delete_value(&made, s, own == ANTI_OWN_ELEMENTS);
        return false;
    }
    if (owned) {
        delete_value(at, s, true);
    } else if (items != NULL) {
        made.ptr = in_arena(r, items, count * e->size, spare * e->size,
                            align_of(e));
        free(items);
    }
    memcpy(at, &made, sizeof made);
    return true;
}

static bool below(const struct anti_shape *s, const struct anti_shape *top)
{
    const struct anti_descriptor *d = s->descriptor;
    const struct anti_descriptor *t = top->descriptor;

    return s->kind == ANTI_SHAPE_CLASS && d->depth >= t->depth &&
           d->ancestors[t->depth] == t;
}

/* Whether the text at `at` is the name. */
static bool is_name(const struct anti_json *at, const unsigned char *name,
                    int64_t length)
{
    struct anti_json probe = *at;
    bool same;

    return anti_rt_json_key(&probe, name, (size_t)length, &same) && same;
}

/* Where the value of the member `$type` of the object that comes next stands.
   Most texts have it first. */
static bool find_type(struct anti_json_reader *r, struct anti_json *at)
{
    struct anti_json probe = r->scan;

    if (!anti_rt_json_take(&probe, '{')) {
        return refuse_value(r);
    }
    if (anti_rt_json_take(&probe, '}')) {
        return refuse(r, "the object has no `$type`");
    }
    do {
        struct anti_json value;
        bool same;
        if (!anti_rt_json_key(&probe, type_name, TYPE_NAME_LENGTH, &same) ||
            !anti_rt_json_take(&probe, ':')) {
            return refuse(r, no_json);
        }
        anti_rt_json_space(&probe);
        value = probe;
        if (same) {
            size_t length;
            if (!anti_rt_json_string(&value, NULL, 0, &length)) {
                return refuse(r, "the `$type` is no name");
            }
            *at = probe;
            return true;
        }
        if (!skip(r, &probe)) {
            return false;
        }
    } while (anti_rt_json_take(&probe, ','));
    return refuse(r, anti_rt_json_take(&probe, '}')
                         ? "the object has no `$type`" : no_json);
}

/* The field of the chain of s that the name at `at` names, with its number
   among them, and the level that declares it. */
static const struct anti_shape_field *
find_field(const struct anti_shape *s, const struct anti_json *at,
           int64_t *number_of, const struct anti_shape **level)
{
    int64_t i;

    *number_of = 0;
    for (; s != NULL; s = s->parent) {
        for (i = 0; i < s->field_count; i++) {
            if (is_name(at, s->fields[i].name, s->fields[i].name_length)) {
                *number_of += i;
                *level = s;
                return &s->fields[i];
            }
        }
        *number_of += s->field_count;
    }
    return NULL;
}

/* One bit for each field of a chain. Most types have no more than 64. */
struct seen {
    uint64_t few;
    uint64_t *many;
};

static uint64_t *word_of(struct seen *seen, int64_t i)
{
    return seen->many != NULL ? &seen->many[i / 64] : &seen->few;
}

static bool has(struct seen *seen, int64_t i)
{
    return (*word_of(seen, i) >> (i % 64) & 1) != 0;
}

static int64_t fields_of(const struct anti_shape *s)
{
    int64_t count = 0;

    for (; s != NULL; s = s->parent) {
        count += s->field_count;
    }
    return count;
}

static bool read_field(struct anti_json_reader *r, unsigned char *object,
                       const struct anti_shape *level,
                       const struct anti_shape_field *f, bool fresh)
{
    if ((f->flags & ANTI_FIELD_BITS) != 0) {
        uint64_t value;
        int64_t raw;
        if (!read_integer(r, &value, f->shape->kind == ANTI_SHAPE_SIGNED,
                          (int)f->offset)) {
            return false;
        }
        raw = (int64_t)value;
        level->bits(object, f->number, &raw, 1);
        return true;
    }
    return read_value(r, object + f->offset, f->shape,
                      (f->flags & ANTI_FIELD_OWN) != 0 ? ANTI_OWN_ELEMENTS
                                                       : ANTI_OWN_NONE,
                      fresh && (f->flags & ANTI_FIELD_REQUIRED) != 0);
}

/* The members of the object that comes next, up to its end. */
static bool read_members(struct anti_json_reader *r, unsigned char *object,
                         const struct anti_shape *s, bool named, bool fresh,
                         struct seen *seen)
{
    const struct anti_shape *level;
    bool typed = false;
    bool more;

    if (!anti_rt_reader_open(r, true)) {
        return false;
    }
    for (;;) {
        const struct anti_shape_field *f;
        struct anti_json name;
        size_t length;
        int64_t i;
        if (!anti_rt_reader_more(r, &more)) {
            return false;
        }
        if (!more) {
            return true;
        }
        anti_rt_json_space(&r->scan);
        name = r->scan;
        if (!anti_rt_json_string(&r->scan, NULL, 0, &length) ||
            !anti_rt_json_take(&r->scan, ':')) {
            return refuse(r, no_json);
        }
        if (named && is_name(&name, type_name, TYPE_NAME_LENGTH)) {
            if (typed) {
                refuse(r, twice);
                return within(r, type_name, TYPE_NAME_LENGTH);
            }
            typed = true;
            anti_rt_json_space(&r->scan);
            if (!is_name(&r->scan, s->name, s->name_length)) {
                refuse(r, "the text names another type");
                return within(r, type_name, TYPE_NAME_LENGTH);
            }
            anti_rt_json_string(&r->scan, NULL, 0, &length);
            continue;
        }
        f = find_field(s, &name, &i, &level);
        if (f == NULL) {
            if (!anti_rt_reader_skip(r)) {
                return false;
            }
            continue;
        }
        if (has(seen, i)) {
            refuse(r, twice);
            return within(r, f->name, f->name_length);
        }
        if (!read_field(r, object, level, f, fresh)) {
            return within(r, f->name, f->name_length);
        }
        *word_of(seen, i) |= (uint64_t)1 << (i % 64);
    }
}

/* The first field that no default fills and that the text left out. *unbuilt
   takes the number of levels from s up to the last one that lacks such a
   field, 0 where none does. */
static const struct anti_shape_field *missing(const struct anti_shape *s,
                                              struct seen *seen,
                                              int64_t *unbuilt)
{
    const struct anti_shape_field *found = NULL;
    int64_t first = 0;
    int64_t level = 1;
    int64_t i;

    *unbuilt = 0;
    for (; s != NULL && (s->flags & ANTI_SHAPE_CONSTRUCTS) == 0;
         s = s->parent) {
        for (i = 0; i < s->field_count; i++) {
            if ((s->fields[i].flags & ANTI_FIELD_REQUIRED) != 0 &&
                !has(seen, first + i)) {
                found = found != NULL ? found : &s->fields[i];
                *unbuilt = level;
            }
        }
        first += s->field_count;
        level++;
    }
    return found;
}

/* Fill the struct or the object at `at` from the object that comes next. fresh
   says that the reader just made it, so a field without a default must be
   named. *unbuilt takes the levels that lack one, as `drop` of a shape counts
   them, whether or not the read failed there. */
static bool fill(struct anti_json_reader *r, unsigned char *at,
                 const struct anti_shape *s, bool named, bool fresh,
                 int64_t *unbuilt)
{
    struct seen seen = {0, NULL};
    const struct anti_shape_field *f = NULL;
    int64_t count;
    bool ok;

    *unbuilt = 0;
    if (s->custom != NULL) {
        void *object = r->object;
        const struct anti_shape *shape = r->shape;
        int64_t depth = r->depth;
        void *error;
        r->object = at;
        r->shape = s;
        error = ((void *(*)(void *, struct anti_json_reader *))
                     s->custom[ANTI_CUSTOM_READ])(at, r);
        r->object = object;
        r->shape = shape;
        if (error == NULL) {
            /* DESIGN: a `read_json` that catches a failure of the reader leaves
               the text at the place of the failure, so the read still fails. */
            return r->reason == NULL &&
                   (r->depth == depth ||
                    refuse(r, "`read_json` read a part of an object or an "
                              "array alone"));
        }
        if (r->reason == NULL && r->error == NULL) {
            r->error = error;
        } else {
            anti_rt_delete(error, NULL);
        }
        return refuse(r, "");
    }
    count = fields_of(s);
    if (count > 64) {
        size_t bytes = (size_t)(count + 63) / 64 * sizeof *seen.many;
        seen.many = ANTI_FAULT(ALLOC, NULL, calloc(1, bytes));
        if (seen.many == NULL) {
            anti_rt_out_of_memory((int64_t)bytes);
        }
    }
    ok = read_members(r, at, s, named, fresh, &seen);
    if (fresh) {
        f = missing(s, &seen, unbuilt);
    }
    if (ok && f != NULL) {
        refuse(r, "the text lacks it, and it has no default");
        ok = within(r, f->name, f->name_length);
    }
    free(seen.many);
    return ok;
}

/* Tear down the object at `at` that the reader made, without its memory. */
static void undo(void *at, const struct anti_shape *s, int64_t unbuilt)
{
    if (s->kind != ANTI_SHAPE_CLASS) {
        return;
    }
    if (unbuilt == 0 || s->drop == NULL) {
        anti_rt_destroy(at);
    } else {
        s->drop(at, unbuilt);
    }
}

/* A new struct or object of the shape s. */
static void *make(struct anti_json_reader *r, const struct anti_shape *s,
                  bool named)
{
    unsigned char *at = room_for(s, 1);
    int64_t unbuilt;

    /* `own` on a pointer deletes what it points at, and no element of a
       collection there. */
    r->owned = false;
    put_default(at, s);
    if (!fill(r, at, s, named, true, &unbuilt)) {
        undo(at, s, unbuilt);
        free(at);
        return NULL;
    }
    return at;
}

/* The type below the class s, or behind the interface s, that `$type` names.
   *table takes its table for the interface. */
static const struct anti_shape *type_named(struct anti_json_reader *r,
                                           const struct anti_shape *s,
                                           const void *const **table)
{
    const struct anti_shape *found = NULL;
    struct anti_json name;
    int64_t i;

    if (s->custom != NULL) {
        /* Its form names no class, so no text gives one below it. antic refuses
           such a type, and the text gets no object of it either way. */
        if ((s->flags & ANTI_SHAPE_ABSTRACT) != 0) {
            refuse(r, "an abstract class has no object");
            return NULL;
        }
        return s;
    }
    if (!find_type(r, &name)) {
        return NULL;
    }
    for (i = 0; s->kind == ANTI_SHAPE_INTERFACE && found == NULL &&
                i < anti_rt_shapes.table_count; i++) {
        const struct anti_shape_table *t = &anti_rt_shapes.tables[i];
        if (t->interface == s->interface) {
            const struct anti_shape *one =
                anti_rt_shape_of(t->table[ANTI_INTERFACE_TYPE]);
            if (one != NULL && is_name(&name, one->name, one->name_length)) {
                found = one;
                *table = t->table;
            }
        }
    }
    for (i = 0; s->kind == ANTI_SHAPE_CLASS && found == NULL &&
                i < anti_rt_shapes.count; i++) {
        const struct anti_shape *one = anti_rt_shapes.shapes[i];
        if (below(one, s) && is_name(&name, one->name, one->name_length)) {
            found = one;
        }
    }
    if (found == NULL) {
        refuse(r, "the text names no type that fits here");
    } else if ((found->flags & ANTI_SHAPE_ABSTRACT) != 0) {
        refuse(r, "the text names an abstract class");
        found = NULL;
    }
    if (found == NULL) {
        within(r, type_name, TYPE_NAME_LENGTH);
    }
    return found;
}

static bool read_pointer(struct anti_json_reader *r, unsigned char *at,
                         const struct anti_shape *s, bool owned)
{
    const struct anti_shape *e =
        s->kind == ANTI_SHAPE_INTERFACE ? s : s->element;
    const void *const *table = NULL;
    void *value = NULL;

    if (anti_rt_json_word(&r->scan, "null")) {
        if ((s->flags & ANTI_SHAPE_NULLABLE) == 0) {
            return refuse(r, "`null` stands for a pointer that is never "
                             "`none`");
        }
    } else if (!owned) {
        return refuse(r, "a pointer without `own` takes `null` alone");
    } else if (e->kind == ANTI_SHAPE_CLASS ||
               e->kind == ANTI_SHAPE_INTERFACE) {
        const struct anti_shape *made = type_named(r, e, &table);
        if (made == NULL) {
            return false;
        }
        value = make(r, made, true);
        if (value == NULL) {
            return false;
        }
    } else {
        value = room_for(e, 1);
        if (!read_value(r, value, e, ANTI_OWN_NONE, true)) {
            tear_down(value, e);
            free(value);
            return false;
        }
    }
    if (owned) {
        delete_value(at, s, true);
    }
    memcpy(at, &value, sizeof value);
    if (s->kind == ANTI_SHAPE_INTERFACE) {
        memcpy(at + sizeof value, &table, sizeof table);
    }
    return true;
}

/* A class value or a struct in place. A class value without a table is one
   that nothing made yet. */
static bool read_in_place(struct anti_json_reader *r, unsigned char *at,
                          const struct anti_shape *s, bool fresh)
{
    bool class_value = s->kind == ANTI_SHAPE_CLASS;
    int64_t unbuilt;

    fresh = class_value ? anti_rt_descriptor(at) == NULL : fresh;
    if (fresh) {
        memset(at, 0, (size_t)s->size);
        put_default(at, s);
    }
    if (fill(r, at, s, class_value, fresh, &unbuilt)) {
        return true;
    }
    if (fresh && class_value) {
        undo(at, s, unbuilt);
        memset(at, 0, (size_t)s->size);
    }
    return false;
}

/* Read the value that comes next into `at`. own says how the place
   is `own`, and fresh that nothing set it, whose bytes are zero. A failed
   read leaves a value there that a teardown takes. */
static bool read_value(struct anti_json_reader *r, unsigned char *at,
                       const struct anti_shape *s, enum anti_own own,
                       bool fresh)
{
    bool owned = own != ANTI_OWN_NONE;
    uint64_t value;

    switch (s->kind) {
    case ANTI_SHAPE_BOOL: {
        bool truth;
        if (!anti_rt_reader_truth(r, &truth)) {
            return false;
        }
        *at = truth;
        return true;
    }
    case ANTI_SHAPE_CHAR:
        return read_char(r, at);
    case ANTI_SHAPE_SIGNED:
    case ANTI_SHAPE_UNSIGNED:
        if (!read_integer(r, &value, s->kind == ANTI_SHAPE_SIGNED,
                          (int)s->size * 8)) {
            return false;
        }
        store(at, value, s->size);
        return true;
    case ANTI_SHAPE_FLOAT:
        return read_float(r, at, s->size == (int64_t)sizeof(float));
    case ANTI_SHAPE_ENUM:
        return read_enum(r, at, s);
    case ANTI_SHAPE_STR: {
        struct anti_text text;
        if (!read_text(r, &text, owned)) {
            return false;
        }
        if (owned) {
            delete_value(at, s, true);
        }
        memcpy(at, &text, sizeof text);
        return true;
    }
    case ANTI_SHAPE_POINTER:
    case ANTI_SHAPE_INTERFACE:
        return read_pointer(r, at, s, owned);
    case ANTI_SHAPE_FN:
    case ANTI_SHAPE_HANDLE:
        if (!anti_rt_json_word(&r->scan, "null")) {
            return refuse_value(r);
        }
        memset(at, 0, (size_t)s->size);
        return true;
    case ANTI_SHAPE_SLICE:
        return read_slice(r, at, s, own);
    case ANTI_SHAPE_ARRAY:
        return read_array(r, at, s, fresh);
    case ANTI_SHAPE_TUPLE:
        return read_tuple(r, at, s, fresh);
    case ANTI_SHAPE_OPTIONAL:
        if (anti_rt_json_word(&r->scan, "null")) {
            at[s->fields[1].offset] = 0;
            return true;
        }
        /* The value of before is none of the new one. */
        memset(at, 0, (size_t)s->size);
        if (!read_value(r, at + s->fields[0].offset, s->fields[0].shape,
                        ANTI_OWN_NONE, true)) {
            return false;
        }
        at[s->fields[1].offset] = 1;
        return true;
    case ANTI_SHAPE_UNION:
        return read_union(r, at, s);
    case ANTI_SHAPE_STRUCT:
    case ANTI_SHAPE_CLASS:
        r->owned = own == ANTI_OWN_ELEMENTS;
        return read_in_place(r, at, s, fresh);
    default:
        return refuse(r, "no text holds a value of this type");
    }
}

/* The whole value from the text that r stands before, or NULL. */
static void *read_top(struct anti_json_reader *r,
                      const struct anti_shape *shape)
{
    const void *const *table;
    struct anti_json name;
    void *made;

    if (shape->kind == ANTI_SHAPE_CLASS) {
        shape = type_named(r, shape, &table);
        return shape != NULL ? make(r, shape, true) : NULL;
    }
    if (shape->kind == ANTI_SHAPE_STRUCT) {
        return shape->custom != NULL || find_type(r, &name)
                   ? make(r, shape, true) : NULL;
    }
    made = room_for(shape, 1);
    if (read_value(r, made, shape, ANTI_OWN_NONE, true)) {
        return made;
    }
    tear_down(made, shape);
    free(made);
    return NULL;
}

bool anti_rt_reader_value(struct anti_json_reader *r, struct anti_text text,
                          const struct anti_shape *shape, void **made)
{
    static const unsigned char nothing[1] = "";
    void *value;

    r->scan.at = text.ptr != NULL ? text.ptr : nothing;
    r->scan.end = r->scan.at + text.len;
    r->owned = false;
    value = read_top(r, shape);
    if (value == NULL) {
        return false;
    }
    anti_rt_json_space(&r->scan);
    if (r->scan.at == r->scan.end) {
        *made = value;
        return true;
    }
    tear_down(value, shape);
    free(value);
    return refuse(r, "more text follows the value");
}

/* The elements of a collection */

const struct anti_shape *anti_rt_reader_arg(struct anti_json_reader *r,
                                            const void *object, int64_t index)
{
    if (r->object != object || r->shape == NULL ||
        index >= r->shape->arg_count) {
        refuse(r, "`read_json` of a library type is called by `json.read` "
                  "alone");
        return NULL;
    }
    return r->shape->args[index];
}

bool anti_rt_reader_owns(const struct anti_json_reader *r)
{
    return r->owned;
}

/* Give back what a read put into the bytes at `at`. */
static void drop_value(void *at, const struct anti_shape *shape, bool owned)
{
    if (owned && deletable(shape)) {
        delete_value(at, shape, false);
    } else {
        tear_down(at, shape);
    }
}

/* Read a value into bytes that need hold nothing. A read that fails leaves
   nothing there. */
static bool take_value(struct anti_json_reader *r, void *at,
                       const struct anti_shape *shape, bool owned)
{
    bool drop = owned && deletable(shape);

    memset(at, 0, (size_t)shape->size);
    if (read_value(r, at, shape, drop ? ANTI_OWN_MEMORY : ANTI_OWN_NONE,
                   true)) {
        return true;
    }
    drop_value(at, shape, drop);
    return false;
}

bool anti_rt_reader_element(struct anti_json_reader *r, void *at,
                               const struct anti_shape *shape, bool owned,
                               int64_t index)
{
    return take_value(r, at, shape, owned) || within_index(r, index);
}

/* The next element of a pair, which an array of two holds. */
static bool pair_part(struct anti_json_reader *r, void *at,
                      const struct anti_shape *shape, bool owned,
                      int64_t index)
{
    bool more;

    if (!anti_rt_reader_more(r, &more)) {
        return false;
    }
    if (!more) {
        return refuse(r, no_pair);
    }
    return anti_rt_reader_element(r, at, shape, owned, index);
}

bool anti_rt_reader_entry(struct anti_json_reader *r, void *key,
                          const struct anti_shape *key_shape, void *value,
                          const struct anti_shape *value_shape, bool owned,
                          int64_t index)
{
    bool more;
    bool ok;

    if (key_shape->kind == ANTI_SHAPE_STR) {
        struct anti_text name;
        if (!read_text(r, &name, owned)) {
            return false;
        }
        memcpy(key, &name, sizeof name);
        ok = anti_rt_json_take(&r->scan, ':') || refuse(r, no_json);
        ok = ok && (take_value(r, value, value_shape, owned) ||
                    within(r, name.ptr, name.len));
        if (!ok) {
            drop_value(key, key_shape, owned);
        }
        return ok;
    }
    if (!anti_rt_reader_open(r, false) ||
        !pair_part(r, key, key_shape, owned, 0)) {
        return within_index(r, index);
    }
    if (!pair_part(r, value, value_shape, owned, 1)) {
        drop_value(key, key_shape, owned);
        return within_index(r, index);
    }
    if (anti_rt_reader_more(r, &more) && (!more || refuse(r, no_pair))) {
        return true;
    }
    drop_value(value, value_shape, owned);
    drop_value(key, key_shape, owned);
    return within_index(r, index);
}

bool anti_rt_reader_inside(struct anti_json_reader *r, void *const *into,
                           const struct anti_shape *shape)
{
    return read_value(r, *into, shape, ANTI_OWN_NONE, false);
}

bool anti_rt_reader_twice(struct anti_json_reader *r)
{
    return refuse(r, twice);
}
