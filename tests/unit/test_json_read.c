/* The reader and the writer of `anti.json`, src/rt/json_read.c and
   src/rt/json_write.c, against damaged and hostile text. An Anti program links
   the runtime of the archive, which carries no sanitizer. This program does in
   the sanitizer builds. The input of each case is a heap copy without a NUL,
   so AddressSanitizer reports a read past its end and the memory that a failed
   read keeps. Every object counts its `init` and its teardown.
   The shapes are stand-ins for what antic writes into a program. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../binary_stdio.h"
#include "../../src/rt/shape.h"
#include "../../src/rt/std.h"
#include "body_entry.h"
#include "check.h"

int check_failures;

/* The values, laid out as antic lays them out. */

struct point {
    int64_t x;
    int64_t y;
};

struct opt_int {
    int64_t value;
    uint8_t has;
};

struct pair {
    int64_t n;
    struct anti_text s;
};

struct face {
    void *object;
    const void *const *table;
};

struct numbers {
    struct anti_object base;
    int8_t small;
    uint8_t octet;
    int64_t n;
    uint64_t wide;
    double f;
    float single;
    uint8_t flag;
    uint32_t letter;
    uint8_t color;
    uint32_t bits;              /* `low: i32 : 3` and `high: u32 : 5` */
};

struct drawing {
    struct anti_object base;
    struct point at;
    struct opt_int size;
    struct pair pair;
    int32_t grid[2][3];
    unsigned char raw[4];
    void *handle;
};

struct node {
    struct anti_object base;
    int64_t value;
    struct anti_text name;      /* own */
    struct anti_text note;
    struct node *next;          /* own, nullable */
    struct anti_text kids;      /* own []*Node */
    struct anti_text words;     /* own []str */
    struct anti_text items;     /* []int */
    int64_t *boxed;             /* own ?*int */
    struct node *plain;         /* ?*Node */
    struct face face;           /* own ?*Named */
};

/* A class below Node. */
struct leaf {
    struct node up;
    int64_t extra;
};

/* A class with a field that no default fills. */
struct needy {
    struct anti_object base;
    struct node *first;         /* own, nullable */
    int64_t id;
    struct node *need;          /* own, and never `none` */
};

struct holder {
    struct anti_object base;
    struct needy inner;
};

/* A class that reads and writes a form of its own. */
struct custom {
    struct anti_object base;
    int64_t sum;
};

#define WIDE 70

struct wide {
    struct anti_object base;
    int64_t v[WIDE];
};

/* The scalars */

#define SCALAR(k, bytes) {.kind = (k), .size = (bytes)}

static const struct anti_shape bool_s = SCALAR(ANTI_SHAPE_BOOL, 1);
static const struct anti_shape char_s = SCALAR(ANTI_SHAPE_CHAR, 4);
static const struct anti_shape i8_s = SCALAR(ANTI_SHAPE_SIGNED, 1);
static const struct anti_shape i32_s = SCALAR(ANTI_SHAPE_SIGNED, 4);
static const struct anti_shape i64_s = SCALAR(ANTI_SHAPE_SIGNED, 8);
static const struct anti_shape u8_s = SCALAR(ANTI_SHAPE_UNSIGNED, 1);
static const struct anti_shape u32_s = SCALAR(ANTI_SHAPE_UNSIGNED, 4);
static const struct anti_shape u64_s = SCALAR(ANTI_SHAPE_UNSIGNED, 8);
static const struct anti_shape f32_s = SCALAR(ANTI_SHAPE_FLOAT, 4);
static const struct anti_shape f64_s = SCALAR(ANTI_SHAPE_FLOAT, 8);
static const struct anti_shape str_s =
    SCALAR(ANTI_SHAPE_STR, sizeof(struct anti_text));
static const struct anti_shape union_s = SCALAR(ANTI_SHAPE_UNION, 4);
static const struct anti_shape handle_s =
    SCALAR(ANTI_SHAPE_HANDLE, sizeof(void *));

#define TEXT(s) (const unsigned char *)(s), (int64_t)(sizeof(s) - 1)
#define COUNT(a) (int64_t)(sizeof(a) / sizeof(a)[0])
#define FIELD(name, type, member, shape, flags) \
    {TEXT(name), (int64_t)offsetof(type, member), shape, flags, 0}

static const struct anti_shape_field color_values[] = {
    {TEXT("Red"), 0, NULL, 0, 1},
    {TEXT("Green"), 0, NULL, 0, 2},
};
static const struct anti_shape color_s = {
    .kind = ANTI_SHAPE_ENUM, .size = 1, .element = &u8_s,
    .field_count = COUNT(color_values), .fields = color_values};

/* The types of more than one value */

static const struct anti_shape_field point_fields[] = {
    FIELD("x", struct point, x, &i64_s, 0),
    FIELD("y", struct point, y, &i64_s, ANTI_FIELD_REQUIRED),
};
static const struct anti_shape point_s = {
    .kind = ANTI_SHAPE_STRUCT, .size = sizeof(struct point),
    .field_count = 2, .fields = point_fields, .name = TEXT("app.Point")};

static const struct anti_shape_field opt_fields[] = {
    FIELD("value", struct opt_int, value, &i64_s, 0),
    FIELD("has", struct opt_int, has, &bool_s, 0),
};
static const struct anti_shape opt_s = {
    .kind = ANTI_SHAPE_OPTIONAL, .size = sizeof(struct opt_int),
    .field_count = 2, .fields = opt_fields};

static const struct anti_shape_field pair_fields[] = {
    FIELD("0", struct pair, n, &i64_s, 0),
    FIELD("1", struct pair, s, &str_s, 0),
};
static const struct anti_shape pair_s = {
    .kind = ANTI_SHAPE_TUPLE, .size = sizeof(struct pair),
    .field_count = 2, .fields = pair_fields};

static const struct anti_shape row_s = {
    .kind = ANTI_SHAPE_ARRAY, .size = 12, .count = 3, .element = &i32_s};
static const struct anti_shape grid_s = {
    .kind = ANTI_SHAPE_ARRAY, .size = 24, .count = 2, .element = &row_s};
static const struct anti_shape texts_s = {
    .kind = ANTI_SHAPE_SLICE, .size = sizeof(struct anti_text),
    .element = &str_s};
static const struct anti_shape ints_s = {
    .kind = ANTI_SHAPE_SLICE, .size = sizeof(struct anti_text),
    .element = &i64_s};
static const struct anti_shape box_s = {
    .kind = ANTI_SHAPE_POINTER, .size = sizeof(void *),
    .flags = ANTI_SHAPE_NULLABLE, .element = &i64_s};

/* The classes */

enum { NUMBERS, DRAWING, SHY, NODE, LEAF, NEEDY, HOLDER, CUSTOM, WIDE_ONE,
       CLASSES };

static const void *tables[CLASSES][ANTI_ENTRY_COUNT];
static int64_t prepared;
static int64_t torn_down;
static int64_t destructs;

extern const struct anti_shape *const shapes[CLASSES];

static void prepare(void *object, int which)
{
    ((struct anti_object *)object)->table =
        (const struct anti_descriptor *const *)tables[which];
    prepared++;
}

#define INIT(name, which)               \
    static void name(void *object)      \
    {                                   \
        prepare(object, which);         \
    }

INIT(init_drawing, DRAWING)
INIT(init_leaf, LEAF)
INIT(init_needy, NEEDY)
INIT(init_custom, CUSTOM)
INIT(init_wide, WIDE_ONE)

static void init_numbers(void *object)
{
    prepare(object, NUMBERS);
    ((struct numbers *)object)->color = 1;
    ((struct numbers *)object)->letter = 'a';
}

static void init_node(void *object)
{
    prepare(object, NODE);
    ((struct node *)object)->value = 42;
}

/* The inner object needs a text, so its place holds nothing. */
static void init_holder(void *object)
{
    prepare(object, HOLDER);
}

static void number_bits(void *object, int64_t index, int64_t *value,
                        int64_t store)
{
    struct numbers *n = object;

    if (index == 0 && store != 0) {
        n->bits = (n->bits & ~7u) | ((uint32_t)*value & 7u);
    } else if (index == 0) {
        *value = (int64_t)((n->bits & 7u) ^ 4u) - 4;
    } else if (store != 0) {
        n->bits = (n->bits & ~(31u << 3)) | ((uint32_t)*value & 31u) << 3;
    } else {
        *value = (int64_t)(n->bits >> 3 & 31u);
    }
}

/* What antic writes for the teardown of the fields of a class. */
static void tear_fields(void *object, const struct anti_shape *s)
{
    int64_t i;

    for (; s != NULL; s = s->parent) {
        for (i = s->field_count; i > 0; i--) {
            const struct anti_shape_field *f = &s->fields[i - 1];
            unsigned char *at = (unsigned char *)object + f->offset;
            struct anti_text words;
            void *p;
            int64_t k;
            if (f->shape->kind == ANTI_SHAPE_CLASS) {
                if (anti_rt_descriptor(at) != NULL) {
                    anti_rt_destroy(at);
                }
                continue;
            }
            if ((f->flags & ANTI_FIELD_OWN) == 0) {
                continue;
            }
            memcpy(&p, at, sizeof p);
            switch (f->shape->kind) {
            case ANTI_SHAPE_STR:
                anti_rt_delete_text(p);
                break;
            case ANTI_SHAPE_INTERFACE:
                if (p != NULL) {
                    struct face face;
                    memcpy(&face, at, sizeof face);
                    anti_rt_delete_interface(p, face.table);
                }
                break;
            case ANTI_SHAPE_SLICE:
                memcpy(&words, at, sizeof words);
                for (k = 0; k < words.len; k++) {
                    if (f->shape->element->kind == ANTI_SHAPE_STR) {
                        struct anti_text one;
                        memcpy(&one, words.ptr + k * (int64_t)sizeof one,
                               sizeof one);
                        anti_rt_delete_text((void *)(uintptr_t)one.ptr);
                    } else {
                        void *one;
                        memcpy(&one, words.ptr + k * (int64_t)sizeof one,
                               sizeof one);
                        anti_rt_delete(one, NULL);
                    }
                }
                free(p);
                break;
            default:
                if (f->shape->element->kind == ANTI_SHAPE_CLASS) {
                    anti_rt_delete(p, NULL);
                } else {
                    free(p);
                }
            }
        }
    }
}

static void teardown(struct anti_object *self)
{
    torn_down++;
    destructs++;
    if (anti_rt_descriptor(self) == shapes[NODE]->descriptor) {
        CHECK((uintptr_t)((struct node *)self)->items.ptr %
                  sizeof(int64_t) == 0);
    }
    tear_fields(self, anti_rt_shape_of(anti_rt_descriptor(self)));
}

/* A `destruct` of a Needy reads its field, which every whole one has. */
static void teardown_needy(struct anti_object *self)
{
    CHECK(((struct needy *)self)->need != NULL);
    teardown(self);
}

static void drop_needy(void *object, int64_t unbuilt)
{
    CHECK(unbuilt == 1);
    torn_down++;
    tear_fields(object, shapes[NEEDY]);
}

/* `write_json` writes `[1, 2]` for 3, and `read_json` sums what it finds. It
   gives an error of its own for a sum of 13. */
static bool swallow;

static void custom_write(void *self, struct anti_json_writer *w)
{
    anti_rt_writer_open(w, false);
    anti_rt_writer_whole(w, 1);
    anti_rt_writer_whole(w, ((struct custom *)self)->sum - 1);
    anti_rt_writer_close(w, false);
}

static void *custom_error(void)
{
    struct anti_object *error = calloc(1, sizeof(struct custom));

    if (error != NULL) {
        prepare(error, CUSTOM);
    }
    return error;
}

static void *custom_read(void *self, struct anti_json_reader *r)
{
    struct custom *c = self;
    bool more = true;
    int64_t n;

    if (!anti_rt_reader_open(r, false)) {
        return swallow ? NULL : custom_error();
    }
    for (;;) {
        if (!anti_rt_reader_more(r, &more)) {
            return swallow ? NULL : custom_error();
        }
        if (!more) {
            return c->sum == 13 ? custom_error() : NULL;
        }
        if (!anti_rt_reader_whole(r, &n)) {
            return swallow ? NULL : custom_error();
        }
        c->sum += n;
    }
}

#define LEVELS(name)                                                \
    static const struct anti_descriptor name##_d;                   \
    static const struct anti_descriptor *const name##_up[2] = {     \
        &anti_lang_Object_descriptor, &name##_d}
#define DESCRIPTOR(name, text, type)                                \
    static const struct anti_descriptor name##_d = {                \
        TEXT(text), &anti_lang_Object_descriptor,                   \
        (int64_t)sizeof(type), 1, name##_up, 0, NULL, 0, NULL}
#define CLASS(id, type, count, list, make)                          \
    .kind = ANTI_SHAPE_CLASS, .size = sizeof(type),                 \
    .field_count = (count), .fields = (list),                       \
    .descriptor = &id##_d, .init = (make)

LEVELS(numbers);
LEVELS(drawing);
LEVELS(shy);
LEVELS(node);
LEVELS(needy);
LEVELS(holder);
LEVELS(custom);
LEVELS(wide);
DESCRIPTOR(numbers, "app.Numbers", struct numbers);
DESCRIPTOR(drawing, "app.Drawing", struct drawing);
DESCRIPTOR(shy, "app.Shy", struct node);
DESCRIPTOR(needy, "app.Needy", struct needy);
DESCRIPTOR(holder, "app.Holder", struct holder);
DESCRIPTOR(custom, "app.Custom", struct custom);
DESCRIPTOR(wide, "app.Wide", struct wide);
DESCRIPTOR(node, "app.Node", struct node);

static const struct anti_descriptor leaf_d;
static const struct anti_descriptor *const leaf_up[3] = {
    &anti_lang_Object_descriptor, &node_d, &leaf_d};
static const struct anti_descriptor leaf_d = {
    TEXT("app.Leaf"), &node_d, (int64_t)sizeof(struct leaf), 2, leaf_up, 0,
    NULL, 0, NULL};

static const struct anti_shape node_s;
static const struct anti_shape needy_s;
static const char named_mark;

static const struct anti_shape node_pointer_s = {
    .kind = ANTI_SHAPE_POINTER, .size = sizeof(void *),
    .flags = ANTI_SHAPE_NULLABLE, .element = &node_s};
static const struct anti_shape node_never_none_s = {
    .kind = ANTI_SHAPE_POINTER, .size = sizeof(void *), .element = &node_s};
static const struct anti_shape nodes_s = {
    .kind = ANTI_SHAPE_SLICE, .size = sizeof(struct anti_text),
    .element = &node_never_none_s};
static const struct anti_shape face_s = {
    .kind = ANTI_SHAPE_INTERFACE, .size = sizeof(struct face),
    .flags = ANTI_SHAPE_NULLABLE, .interface = &named_mark};

static const struct anti_shape_field numbers_fields[] = {
    FIELD("small", struct numbers, small, &i8_s, 0),
    FIELD("octet", struct numbers, octet, &u8_s, 0),
    FIELD("n", struct numbers, n, &i64_s, 0),
    FIELD("wide", struct numbers, wide, &u64_s, 0),
    FIELD("f", struct numbers, f, &f64_s, 0),
    FIELD("single", struct numbers, single, &f32_s, 0),
    FIELD("flag", struct numbers, flag, &bool_s, 0),
    FIELD("letter", struct numbers, letter, &char_s, 0),
    FIELD("color", struct numbers, color, &color_s, 0),
    {TEXT("low"), 3, &i32_s, ANTI_FIELD_BITS, 0},
    {TEXT("high"), 5, &u32_s, ANTI_FIELD_BITS, 1},
};
static const struct anti_shape numbers_s = {
    CLASS(numbers, struct numbers, COUNT(numbers_fields), numbers_fields,
          init_numbers),
    .bits = number_bits, .name = TEXT("app.Numbers")};

static const struct anti_shape_field drawing_fields[] = {
    FIELD("at", struct drawing, at, &point_s, 0),
    FIELD("size", struct drawing, size, &opt_s, 0),
    FIELD("pair", struct drawing, pair, &pair_s, 0),
    FIELD("grid", struct drawing, grid, &grid_s, 0),
    FIELD("raw", struct drawing, raw, &union_s, 0),
    FIELD("handle", struct drawing, handle, &handle_s, 0),
};
static const struct anti_shape drawing_s = {
    CLASS(drawing, struct drawing, COUNT(drawing_fields), drawing_fields,
          init_drawing),
    .name = TEXT("app.Drawing")};

/* An abstract class. */
static const struct anti_shape shy_s = {
    CLASS(shy, struct node, 0, NULL, NULL), .flags = ANTI_SHAPE_ABSTRACT,
    .name = TEXT("app.Shy")};

static const struct anti_shape_field node_fields[] = {
    FIELD("value", struct node, value, &i64_s, 0),
    FIELD("name", struct node, name, &str_s, ANTI_FIELD_OWN),
    FIELD("note", struct node, note, &str_s, 0),
    FIELD("next", struct node, next, &node_pointer_s, ANTI_FIELD_OWN),
    FIELD("kids", struct node, kids, &nodes_s, ANTI_FIELD_OWN),
    FIELD("words", struct node, words, &texts_s, ANTI_FIELD_OWN),
    FIELD("items", struct node, items, &ints_s, 0),
    FIELD("boxed", struct node, boxed, &box_s, ANTI_FIELD_OWN),
    FIELD("plain", struct node, plain, &node_pointer_s, 0),
    FIELD("face", struct node, face, &face_s, ANTI_FIELD_OWN),
};
static const struct anti_shape node_s = {
    CLASS(node, struct node, COUNT(node_fields), node_fields, init_node),
    .name = TEXT("app.Node")};

static const struct anti_shape_field leaf_fields[] = {
    FIELD("extra", struct leaf, extra, &i64_s, 0),
};
static const struct anti_shape leaf_s = {
    CLASS(leaf, struct leaf, 1, leaf_fields, init_leaf), .parent = &node_s,
    .name = TEXT("app.Leaf")};

static const struct anti_shape_field needy_fields[] = {
    FIELD("first", struct needy, first, &node_pointer_s, ANTI_FIELD_OWN),
    FIELD("id", struct needy, id, &i64_s, ANTI_FIELD_REQUIRED),
    FIELD("need", struct needy, need, &node_never_none_s,
          ANTI_FIELD_OWN | ANTI_FIELD_REQUIRED),
};
static const struct anti_shape needy_s = {
    CLASS(needy, struct needy, COUNT(needy_fields), needy_fields, init_needy),
    .drop = drop_needy, .name = TEXT("app.Needy")};

static const struct anti_shape_field holder_fields[] = {
    FIELD("inner", struct holder, inner, &needy_s, ANTI_FIELD_REQUIRED),
};
static void drop_holder(void *object, int64_t unbuilt);
static const struct anti_shape holder_s = {
    CLASS(holder, struct holder, 1, holder_fields, init_holder),
    .drop = drop_holder, .name = TEXT("app.Holder")};

static void drop_holder(void *object, int64_t unbuilt)
{
    CHECK(unbuilt == 1);
    torn_down++;
    tear_fields(object, &holder_s);
}

static const void *custom_table[4];
static const struct anti_shape custom_s = {
    CLASS(custom, struct custom, 0, NULL, init_custom),
    .custom = custom_table, .name = TEXT("app.Custom")};

static struct anti_shape_field wide_fields[WIDE];
static unsigned char wide_names[WIDE][4];
static const struct anti_shape wide_s = {
    CLASS(wide, struct wide, WIDE, wide_fields, init_wide),
    .name = TEXT("app.Wide")};

const struct anti_shape *const shapes[CLASSES] = {
    &numbers_s, &drawing_s, &shy_s, &node_s, &leaf_s, &needy_s, &holder_s,
    &custom_s, &wide_s};

/* Leaf stands behind the interface. */
static const void *leaf_face[2];
static const struct anti_shape_table faces[] = {{&named_mark, leaf_face}};

const struct anti_shapes anti_rt_shapes = {CLASSES, shapes, 1, faces};

static void make_tables(void)
{
    int i;

    for (i = 0; i < CLASSES; i++) {
        tables[i][ANTI_ENTRY_DESCRIPTOR] = shapes[i]->descriptor;
        tables[i][ANTI_ENTRY_DESTRUCT] = body_entry(
            (anti_rt_body)(i == NEEDY ? teardown_needy : teardown));
    }
    leaf_face[0] = body_entry((anti_rt_body)teardown);
    leaf_face[ANTI_INTERFACE_TYPE] = &leaf_d;
    custom_table[ANTI_CUSTOM_WRITE] = body_entry((anti_rt_body)custom_write);
    custom_table[ANTI_CUSTOM_READ] = body_entry((anti_rt_body)custom_read);
    for (i = 0; i < WIDE; i++) {
        wide_names[i][0] = 'v';
        wide_names[i][1] = (unsigned char)('0' + i / 10);
        wide_names[i][2] = (unsigned char)('0' + i % 10);
        wide_fields[i].name = wide_names[i];
        wide_fields[i].name_length = 3;
        wide_fields[i].offset = (int64_t)offsetof(struct wide, v) + i * 8;
        wide_fields[i].shape = &i64_s;
        wide_fields[i].flags = i >= WIDE - 3 ? ANTI_FIELD_REQUIRED : 0;
    }
}

/* Reading */

/* The arena of a read: a list of blocks. */
struct block {
    struct block *next;
};

static struct block *arena;

static unsigned char *place(void *to, const void *bytes, int64_t count)
{
    struct block *b = malloc(sizeof *b + 1 + (size_t)count);
    unsigned char *at;

    CHECK(to == &arena);
    if (b == NULL) {
        abort();
    }
    b->next = arena;
    arena = b;
    /* An odd address, which no slice of numbers may stand at. */
    at = (unsigned char *)(b + 1) + 1;
    memcpy(at, bytes, (size_t)count);
    return at;
}

static void empty_arena(void)
{
    while (arena != NULL) {
        struct block *next = arena->next;
        free(arena);
        arena = next;
    }
}

static char got[1 << 16];
static size_t got_length;

static void take(void *object, struct anti_text text)
{
    (void)object;
    if (got_length + (size_t)text.len < sizeof got) {
        memcpy(got + got_length, text.ptr, (size_t)text.len);
        got_length += (size_t)text.len;
        got[got_length] = 0;
    }
}

/* Read len bytes of text as a value of s, from a heap copy of that size. got
   takes the value written again, or `path: reason`. */
static bool read_bytes(const char *text, size_t len,
                       const struct anti_shape *s)
{
    struct anti_sink_table sink = {0};
    unsigned char *copy = malloc(len > 0 ? len : 1);
    struct anti_json_reader r = {0};
    struct anti_text input;
    struct anti_json_writer w = {0};
    int64_t made = prepared;
    int64_t gone = torn_down;
    void *object = NULL;
    const void *value;

    if (copy == NULL) {
        abort();
    }
    memcpy(copy, text, len);
    input.ptr = copy;
    input.len = (int64_t)len;
    r.arena = &arena;
    r.place = place;
    got_length = 0;
    got[0] = 0;
    if (!anti_rt_reader_value(&r, input, s, &object)) {
        object = NULL;
    }
    free(copy);
    if (object == NULL) {
        CHECK(r.reason != NULL);
        snprintf(got, sizeof got, "%.*s: %s", (int)r.path_length,
                 r.path != NULL ? (const char *)r.path : "",
                 r.error != NULL ? "error of the program" : r.reason);
        anti_rt_delete(r.error, NULL);
    } else {
        CHECK(r.reason == NULL && r.error == NULL && r.path == NULL &&
              r.depth == 0);
        sink.write = take;
        w.out.table = &sink;
        value = object;
        anti_rt_writer_value(&w, &value, s);
        if (s->kind == ANTI_SHAPE_CLASS) {
            anti_rt_delete(object, NULL);
        } else {
            free(object);
        }
    }
    free(r.path);
    empty_arena();
    CHECK(torn_down - gone == prepared - made);
    return object != NULL;
}

#define SAME(shape, text) GIVES(shape, text, text)
#define GIVES(shape, text, expected)                            \
    do {                                                        \
        CHECK(read_bytes(text, strlen(text), &(shape)));        \
        CHECK_STR(got, expected);                               \
    } while (0)
#define FAILS(shape, text, expected)                            \
    do {                                                        \
        CHECK(!read_bytes(text, sizeof(text) - 1, &(shape)));   \
        CHECK_STR(got, expected);                               \
    } while (0)

#define KIND "the text holds a value of another kind"
#define SYNTAX "this is no JSON"
#define RANGE "the number is out of range"
#define DEEP "the text nests too deep"
#define TWICE "the text names it twice"
#define LACKS "the text lacks it, and it has no default"
#define HALF "`read_json` read a part of an object or an array alone"
#define NO_PAIR "the entry of a map is no pair"
#define UTF8 "the text is no valid UTF-8 without a NUL"

#define N(member) "{\"$type\": \"app.Numbers\", " member "}"
#define D(member) "{\"$type\": \"app.Drawing\", " member "}"
#define O(member) "{\"$type\": \"app.Node\", " member "}"
#define Y(member) "{\"$type\": \"app.Needy\", " member "}"

static const char whole_numbers[] =
    N("\"small\": -128, \"octet\": 255, \"n\": -9223372036854775808, "
      "\"wide\": 18446744073709551615, \"f\": 0.1, \"single\": 0.1, "
      "\"flag\": true, \"letter\": \"\xc3\xa9\", \"color\": \"Green\", "
      "\"low\": -4, \"high\": 31");
static const char whole_drawing[] =
    D("\"at\": {\"x\": 1, \"y\": 2}, \"size\": 7, \"pair\": [3, \"p\"], "
      "\"grid\": [[1, 2, 3], [4, 5, 6]], \"raw\": \"00ff10a0\", "
      "\"handle\": null");
#define EMPTY "\"value\": 1, \"name\": \"\", \"note\": \"\", "            \
              "\"next\": null, \"kids\": [], \"words\": [], "              \
              "\"items\": [], \"boxed\": null, \"plain\": null, "          \
              "\"face\": null"
#define FULL                                                               \
    "\"value\": 1, \"name\": \"n\", \"note\": \"a\\\"\\u0001\", "          \
    "\"next\": {\"$type\": \"app.Leaf\", " EMPTY ", \"extra\": 5}, "       \
    "\"kids\": [{\"$type\": \"app.Node\", " EMPTY "}, "                    \
    "{\"$type\": \"app.Leaf\", " EMPTY ", \"extra\": 6}], "                \
    "\"words\": [\"one\", \"\", \"two\"], \"items\": [1, 2, 3], "          \
    "\"boxed\": 9, \"plain\": null, "                                      \
    "\"face\": {\"$type\": \"app.Leaf\", " EMPTY ", \"extra\": 7}"
static const char whole_node[] = O(FULL);
static const char whole_holder[] =
    "{\"$type\": \"app.Holder\", \"inner\": "
    "{\"$type\": \"app.Needy\", \"first\": {\"$type\": \"app.Node\", " EMPTY
    "}, \"id\": 4, \"need\": {\"$type\": \"app.Node\", " EMPTY "}}}";

static void test_whole(void)
{
    SAME(numbers_s, whole_numbers);
    SAME(drawing_s, whole_drawing);
    SAME(node_s, whole_node);
    SAME(holder_s, whole_holder);
    SAME(custom_s, "[1, 2]");
    SAME(i64_s, "7");
    SAME(point_s, "{\"$type\": \"app.Point\", \"x\": 1, \"y\": 2}");
    /* A name of a class below the one that the read names. */
    SAME(node_s, "{\"$type\": \"app.Leaf\", " EMPTY ", \"extra\": 5}");
    /* `$type` may stand anywhere, and a member that no field has is passed. */
    GIVES(leaf_s, "{\"extra\": 5, \"other\": [{\"a\": null}], " EMPTY
                  ", \"$type\": \"app.Leaf\"}",
          "{\"$type\": \"app.Leaf\", " EMPTY ", \"extra\": 5}");
}

static void test_numbers(void)
{
    FAILS(numbers_s, N("\"small\": 128"), "small: " RANGE);
    FAILS(numbers_s, N("\"small\": -129"), "small: " RANGE);
    FAILS(numbers_s, N("\"octet\": 256"), "octet: " RANGE);
    FAILS(numbers_s, N("\"octet\": -1"), "octet: " RANGE);
    FAILS(numbers_s, N("\"n\": 9223372036854775808"), "n: " RANGE);
    FAILS(numbers_s, N("\"n\": 1e2"), "n: the number is no integer");
    FAILS(numbers_s, N("\"n\": 1.0"), "n: the number is no integer");
    FAILS(numbers_s, N("\"n\": 01"), "n: " SYNTAX);
    FAILS(numbers_s, N("\"n\": +1"), "n: " SYNTAX);
    FAILS(numbers_s, N("\"n\": -"), "n: " SYNTAX);
    FAILS(numbers_s, N("\"wide\": 18446744073709551616"), "wide: " RANGE);
    FAILS(numbers_s, N("\"f\": 1e999"), "f: " RANGE);
    FAILS(numbers_s, N("\"f\": -1e999"), "f: " RANGE);
    FAILS(numbers_s, N("\"single\": 1e39"), "single: " RANGE);
    FAILS(numbers_s, N("\"f\": \"NaN\""), "f: " KIND);
    FAILS(numbers_s, N("\"f\": nan"), "f: " SYNTAX);
    FAILS(numbers_s, N("\"low\": 4"), "low: " RANGE);
    FAILS(numbers_s, N("\"low\": -5"), "low: " RANGE);
    FAILS(numbers_s, N("\"high\": 32"), "high: " RANGE);
    FAILS(numbers_s, N("\"flag\": 1"), "flag: " KIND);
    FAILS(numbers_s, N("\"n\": null"), "n: " KIND);
    FAILS(numbers_s, N("\"color\": \"Blue\""),
          "color: the text names no value of the enum");
    FAILS(numbers_s, N("\"color\": 1"), "color: " KIND);
    CHECK(read_bytes(N("\"f\": 1e-999"), strlen(N("\"f\": 1e-999")),
                     &numbers_s));
    CHECK(read_bytes(N("\"f\": \"-inf\", \"single\": \"nan\""),
                     strlen(N("\"f\": \"-inf\", \"single\": \"nan\"")),
                     &numbers_s));
    CHECK(strstr(got, "\"f\": \"-inf\", \"single\": \"nan\"") != NULL);
}

static void test_texts(void)
{
    FAILS(node_s, O("\"name\": \"\xff\""), "name: " UTF8);
    FAILS(node_s, O("\"name\": \"\xc3\""), "name: " UTF8);
    FAILS(node_s, O("\"name\": \"\xc0\x80\""), "name: " UTF8);
    FAILS(node_s, O("\"name\": \"\xed\xa0\x80\""), "name: " UTF8);
    FAILS(node_s, O("\"note\": \"a\\u0000b\""), "note: " UTF8);
    FAILS(node_s, O("\"note\": \"\\ud800\""), "note: " SYNTAX);
    FAILS(node_s, O("\"note\": \"\\x\""), "note: " SYNTAX);
    FAILS(node_s, O("\"note\": \"\x01\""), "note: " SYNTAX);
    FAILS(node_s, O("\"note\": \"a\0b\""), "note: " SYNTAX);
    FAILS(node_s, O("\"note\": 1"), "note: " KIND);
    FAILS(node_s, O("\"words\": [\"a\", \"b\", \"\xff\"]"),
          "words[2]: " UTF8);
    FAILS(numbers_s, N("\"letter\": \"ab\""),
          "letter: the text holds no single character");
    FAILS(numbers_s, N("\"letter\": \"\""),
          "letter: the text holds no single character");
    FAILS(numbers_s, N("\"letter\": \"\xff\""), "letter: " UTF8);
    FAILS(numbers_s, N("\"letter\": \"\\u0000\\u0000\""), "letter: " UTF8);
    FAILS(numbers_s, N("\"letter\": \"a long text of many bytes\""),
          "letter: the text holds no single character");
}

/* A `str` may hold any byte, where a slice cut a character. What the writer
   gives for one reads back, with U+FFFD for each byte that is no UTF-8 and for
   a NUL, which no text of a read holds. */
static void test_bytes_of_a_text(void)
{
    static const struct { const char *bytes; int64_t length;
                          const char *written; } all[] = {
        {"", 0, "\"\""},
        {"\xc3\xa9", 2, "\"\xc3\xa9\""},
        {"\xc3", 1, "\"\xef\xbf\xbd\""},
        {"\xa9z", 2, "\"\xef\xbf\xbdz\""},
        {"a\xf0\x9f\x98", 4, "\"a\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd\""},
        {"\xc3\"", 2, "\"\xef\xbf\xbd\\\"\""},
        {"\xed\xa0\x80", 3, "\"\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd\""},
        {"\xc0\x80", 2, "\"\xef\xbf\xbd\xef\xbf\xbd\""},
        {"a\0b\n", 4, "\"a\xef\xbf\xbd" "b\\n\""},
        {"\x01\x7f\xff", 3, "\"\\u0001\x7f\xef\xbf\xbd\""},
        {"\xf0\x9f\x98\x80", 4, "\"\xf0\x9f\x98\x80\""},
    };
    struct anti_sink_table sink = {0};
    char text[256];
    size_t i;

    sink.write = take;
    for (i = 0; i < sizeof all / sizeof *all; i++) {
        struct anti_json_writer w = {0};
        struct anti_text of;
        of.ptr = (const unsigned char *)all[i].bytes;
        of.len = all[i].length;
        w.out.table = &sink;
        got_length = 0;
        got[0] = 0;
        anti_rt_writer_text(&w, of);
        CHECK_STR(got, all[i].written);
        snprintf(text, sizeof text, "%s", got);
        CHECK(read_bytes(text, strlen(text), &str_s));
        CHECK_STR(got, all[i].written);
    }
}

static void test_parts(void)
{
    SAME(char_s, "\"\\u0000\"");
    FAILS(drawing_s, D("\"grid\": [[1, 2, 3, 4]]"),
          "grid[0]: the text holds more elements than the array");
    FAILS(drawing_s, D("\"grid\": [[], [], []]"),
          "grid: the text holds more elements than the array");
    FAILS(drawing_s, D("\"grid\": [[1], [2, 3, \"x\"]]"),
          "grid[1][2]: " KIND);
    FAILS(drawing_s, D("\"grid\": {}"), "grid: " KIND);
    FAILS(drawing_s, D("\"grid\": [[1,], []]"), "grid[0][1]: " SYNTAX);
    FAILS(drawing_s, D("\"pair\": [1]"),
          "pair: the text holds another number of parts than the tuple");
    FAILS(drawing_s, D("\"pair\": [1, \"a\", 2]"),
          "pair: the text holds another number of parts than the tuple");
    FAILS(drawing_s, D("\"pair\": [1, 2]"), "pair[1]: " KIND);
    FAILS(drawing_s, D("\"raw\": \"00ff10\""),
          "raw: the text holds not the bytes of the union");
    FAILS(drawing_s, D("\"raw\": \"00ff10a0b0\""),
          "raw: the text holds not the bytes of the union");
    FAILS(drawing_s, D("\"raw\": \"00ff10ag\""),
          "raw: the text holds not the bytes of the union");
    FAILS(drawing_s, D("\"handle\": 1"), "handle: " KIND);
    FAILS(drawing_s, D("\"at\": {\"y\": true}"), "at.y: " KIND);
    /* A struct in place keeps what its class gave it. */
    GIVES(drawing_s, D("\"at\": {\"x\": 4}, \"size\": null"),
          D("\"at\": {\"x\": 4, \"y\": 0}, \"size\": null, "
            "\"pair\": [0, \"\"], \"grid\": [[0, 0, 0], [0, 0, 0]], "
            "\"raw\": \"00000000\", \"handle\": null"));
    FAILS(point_s, "{\"$type\": \"app.Point\", \"x\": 1}", "y: " LACKS);
}

static void test_types(void)
{
    FAILS(node_s, "{}", ": the object has no `$type`");
    FAILS(node_s, "{" EMPTY "}", ": the object has no `$type`");
    FAILS(node_s, "{\"$type\": 1}", ": the `$type` is no name");
    FAILS(node_s, "{\"$type\": \"app.None\"}",
          "$type: the text names no type that fits here");
    /* A class of the program that stands not below the one of the place. */
    FAILS(node_s, N("\"n\": 1"),
          "$type: the text names no type that fits here");
    FAILS(leaf_s, O(EMPTY), "$type: the text names no type that fits here");
    FAILS(node_s, "{\"$type\": \"Node\"}",
          "$type: the text names no type that fits here");
    FAILS(node_s, "{\"$type\": \"app.Nod\"}",
          "$type: the text names no type that fits here");
    FAILS(shy_s, "{\"$type\": \"app.Shy\"}",
          "$type: the text names an abstract class");
    FAILS(node_s, O("\"next\": " N("\"n\": 1")),
          "next.$type: the text names no type that fits here");
    /* A class that implements no interface of the field. */
    FAILS(node_s, O("\"face\": " O(EMPTY)),
          "face.$type: the text names no type that fits here");
    FAILS(node_s, O("\"$type\": \"app.Node\""), "$type: " TWICE);
    FAILS(holder_s,
          "{\"$type\": \"app.Holder\", \"inner\": {\"$type\": \"app.Leaf\"}}",
          "inner.$type: the text names another type");
}

static void test_failures_half_way(void)
{
    /* Each fails behind values that the object owns already. */
    FAILS(node_s, O(FULL ", \"value\": 2"), "value: " TWICE);
    FAILS(node_s, O("\"next\": " O(FULL) ", \"next\": null"),
          "next: " TWICE);
    FAILS(node_s, O("\"next\": " O("\"kids\": [" O(FULL) ", "
                                   O("\"boxed\": \"x\"") "]")),
          "next.kids[1].boxed: " KIND);
    FAILS(node_s, O("\"kids\": [" O(FULL) ", null]"),
          "kids[1]: `null` stands for a pointer that is never `none`");
    FAILS(node_s, O("\"plain\": " O(EMPTY)),
          "plain: a pointer without `own` takes `null` alone");
    FAILS(node_s, O(FULL) " x", ": more text follows the value");
    FAILS(node_s, O(FULL) O(EMPTY), ": more text follows the value");
    FAILS(node_s, O("\"face\": {\"$type\": \"app.Leaf\", \"extra\": {}}"),
          "face.extra: " KIND);
}

static void test_required(void)
{
    int64_t before = destructs;

    FAILS(needy_s, Y("\"first\": " O(EMPTY)), "id: " LACKS);
    FAILS(needy_s, Y("\"id\": 1"), "need: " LACKS);
    FAILS(needy_s, Y("\"id\": 1, \"need\": null"),
          "need: `null` stands for a pointer that is never `none`");
    /* The Node of `first` alone ran a `destruct`. */
    CHECK(destructs - before == 1);
    before = destructs;
    FAILS(needy_s, Y("\"need\": " O("\"value\": []")), "need.value: " KIND);
    CHECK(destructs - before == 1);
    FAILS(needy_s, Y("\"need\": " O(EMPTY) ", \"id\": 1, \"first\": 3"),
          "first: " KIND);
    FAILS(holder_s, "{\"$type\": \"app.Holder\"}", "inner: " LACKS);
    FAILS(holder_s, "{\"$type\": \"app.Holder\", \"inner\": {\"id\": 1}}",
          "inner.need: " LACKS);
    FAILS(holder_s, "{\"$type\": \"app.Holder\", \"inner\": null}",
          "inner: " KIND);
    /* More fields than one word marks. */
    FAILS(wide_s, "{\"$type\": \"app.Wide\", \"v67\": 1, \"v69\": 1}",
          "v68: " LACKS);
    FAILS(wide_s, "{\"$type\": \"app.Wide\", \"v67\": 1, \"v67\": 1}",
          "v67: " TWICE);
    FAILS(wide_s, "{\"$type\": \"app.Wide\", \"v67\": 1, \"v03\": 1, "
                  "\"v68\": \"\"}", "v68: " KIND);
}

static void test_syntax(void)
{
    FAILS(node_s, "", ": " SYNTAX);
    FAILS(node_s, " ", ": " SYNTAX);
    FAILS(node_s, "null", ": " KIND);
    FAILS(node_s, "[]", ": " KIND);
    FAILS(node_s, O("\"value\" 1"), ": " SYNTAX);
    FAILS(node_s, O("\"value\": 1,"), ": " SYNTAX);
    FAILS(node_s, O("value: 1"), ": " SYNTAX);
    FAILS(node_s, O("\"other\": [1, 2"), ": " SYNTAX);
    FAILS(node_s, O("\"other\": tru"), ": " SYNTAX);
    FAILS(node_s, O("\"items\": [1 2]"), "items: " SYNTAX);
    FAILS(node_s, O("\"items\": [1, 2,]"), "items[2]: " SYNTAX);
    FAILS(node_s, O("\"items\": [1, 2}"), "items: " SYNTAX);
    FAILS(i64_s, "1 2", ": more text follows the value");
}

static void test_custom(void)
{
    FAILS(custom_s, "[6, 7]", ": error of the program");
    FAILS(custom_s, "[6, \"7\"]", ": " KIND);
    FAILS(custom_s, "{}", ": " KIND);
    /* A `read_json` that catches the failure of the reader and goes on. */
    swallow = true;
    FAILS(custom_s, "[6, \"7\"]", ": " KIND);
    FAILS(custom_s, "[6, 1", ": " SYNTAX);
    swallow = false;
}

/* Delete an owned key or value that a read gave. */
static void delete_part(void *at, const struct anti_shape *s)
{
    void *p;

    memcpy(&p, at, sizeof p);
    if (s->kind == ANTI_SHAPE_STR) {
        free(p);
    } else if (s->kind == ANTI_SHAPE_POINTER) {
        anti_rt_delete(p, NULL);
    }
}

/* A `read_json` that opens an array and says that it is done. */
static void *custom_open(void *self, struct anti_json_reader *r)
{
    (void)self;
    return anti_rt_reader_open(r, false) ? NULL : custom_error();
}

/* The reader makes no object of an abstract class with a form of its own,
   which antic refuses. */
static void test_custom_shapes(void)
{
    const void *half[4];
    struct anti_shape abstract = custom_s;
    struct anti_shape open = custom_s;

    abstract.flags = ANTI_SHAPE_ABSTRACT;
    FAILS(abstract, "[1]", ": an abstract class has no object");
    memcpy(half, custom_table, sizeof half);
    half[ANTI_CUSTOM_READ] = body_entry((anti_rt_body)custom_open);
    open.custom = half;
    FAILS(open, "[", ": " HALF);
    FAILS(open, "[]", ": " HALF);
}

/* Read text as one entry of a map with keys and values of these shapes, which
   it owns, and give whether it read. got takes `path: reason`. */
static bool read_entry(const char *text, const struct anti_shape *key,
                       const struct anti_shape *value)
{
    struct anti_json_reader r = {0};
    unsigned char k[64] = {0};
    unsigned char v[64] = {0};
    int64_t before = prepared - torn_down;
    bool ok;

    CHECK(key->size <= (int64_t)sizeof k && value->size <= (int64_t)sizeof v);
    r.scan.at = (const unsigned char *)text;
    r.scan.end = r.scan.at + strlen(text);
    r.arena = &arena;
    r.place = place;
    ok = anti_rt_reader_entry(&r, k, key, v, value, true, 0);
    snprintf(got, sizeof got, "%.*s: %s", (int)r.path_length,
             r.path != NULL ? (const char *)r.path : "",
             r.reason != NULL ? r.reason : "");
    if (ok) {
        delete_part(k, key);
        delete_part(v, value);
    }
    free(r.path);
    empty_arena();
    CHECK(prepared - torn_down == before);
    return ok;
}

#define ENTRY_FAILS(text, key, value, expected)       \
    do {                                              \
        CHECK(!read_entry(text, &(key), &(value)));   \
        CHECK_STR(got, expected);                     \
    } while (0)

/* An entry that fails in its key, in its value or behind them leaves neither
   of the two. */
static void test_entries(void)
{
    static const char whole[] =
        "\"a\": {\"$type\": \"app.Node\", \"next\": null}";

    CHECK(read_entry(whole, &str_s, &node_pointer_s));
    CHECK(read_entry("[7, {\"$type\": \"app.Node\"}]", &i32_s,
                     &node_pointer_s));
    ENTRY_FAILS("7: null", str_s, node_pointer_s, ": " KIND);
    ENTRY_FAILS("\"a\" null", str_s, node_pointer_s, ": " SYNTAX);
    ENTRY_FAILS("\"a\": 7", str_s, node_pointer_s, "a: " KIND);
    ENTRY_FAILS("\"a\": {\"$type\": \"app.Node\", \"next\": 7}", str_s,
                node_pointer_s, "a.next: " KIND);
    ENTRY_FAILS("7", i32_s, node_pointer_s, "[0]: " KIND);
    ENTRY_FAILS("[]", i32_s, node_pointer_s, "[0]: " NO_PAIR);
    ENTRY_FAILS("[7]", i32_s, node_pointer_s, "[0]: " NO_PAIR);
    ENTRY_FAILS("[true, null]", i32_s, node_pointer_s, "[0][0]: " KIND);
    ENTRY_FAILS("[7, 8]", i32_s, node_pointer_s, "[0][1]: " KIND);
    ENTRY_FAILS("[{\"$type\": \"app.Node\"}, {\"$type\": \"app.Node\"}, 1]",
                node_pointer_s, node_pointer_s, "[0]: " NO_PAIR);
    ENTRY_FAILS("[{\"$type\": \"app.Node\"}, {\"$type\": \"app.Node\"}",
                node_pointer_s, node_pointer_s, "[0]: " SYNTAX);
}

/* A text of count levels that each open with before and end with after. */
static char *nested(const char *before, const char *middle, const char *after,
                    size_t count)
{
    size_t size = count * (strlen(before) + strlen(after)) + strlen(middle);
    char *text = malloc(size + 1);
    char *at = text;
    size_t i;

    if (text == NULL) {
        abort();
    }
    for (i = 0; i < count; i++) {
        memcpy(at, before, strlen(before));
        at += strlen(before);
    }
    memcpy(at, middle, strlen(middle));
    at += strlen(middle);
    for (i = 0; i < count; i++) {
        memcpy(at, after, strlen(after));
        at += strlen(after);
    }
    *at = 0;
    return text;
}

static void test_depth(void)
{
    static const char next[] = "{\"$type\": \"app.Node\", \"next\": ";
    static const char skipped[] = "{\"$type\": \"app.Node\", \"other\": ";
    static const char kids[] = "{\"$type\": \"app.Node\", \"kids\": [";
    char *text = nested(next, "null", "}", ANTI_JSON_DEPTH);
    const char *end;

    CHECK(read_bytes(text, strlen(text), &node_s));
    free(text);
    text = nested(next, "null", "}", ANTI_JSON_DEPTH + 1);
    CHECK(!read_bytes(text, strlen(text), &node_s));
    end = strstr(got, ": ");
    CHECK_STR(end != NULL ? end + 2 : got, DEEP);
    free(text);
    /* A million levels, in a value of the type and in ones that it passes. */
    text = nested(next, "null", "}", 1000000);
    CHECK(!read_bytes(text, strlen(text), &node_s));
    free(text);
    text = nested(kids, "", "]}", 1000000);
    CHECK(!read_bytes(text, strlen(text), &node_s));
    free(text);
    text = nested("[", "", "]", 1000000);
    CHECK(!read_bytes(text, strlen(text), &node_s));
    CHECK_STR(got, ": " DEEP);
    CHECK(!read_bytes(text, strlen(text), &custom_s));
    CHECK(!read_bytes(text, 1000000, &node_s));
    CHECK_STR(got, ": " DEEP);
    free(text);
    text = nested(skipped, "null", "}", ANTI_JSON_DEPTH + 1);
    CHECK(!read_bytes(text, strlen(text), &node_s));
    CHECK_STR(got, ": " DEEP);
    free(text);
}

/* Every cut of a whole text fails, and every text with one byte changed reads
   or fails, and leaves nothing behind. */
static void test_damage(void)
{
    static const struct {
        const char *text;
        const struct anti_shape *shape;
    } all[] = {{whole_numbers, &numbers_s}, {whole_drawing, &drawing_s},
               {whole_node, &node_s}, {whole_holder, &holder_s},
               {"[1, 2]", &custom_s}};
    static const char bytes[] = "\0\"\\{}[],: 0-9ntu$\x7f\x80\xc3\xff";
    size_t i;

    for (i = 0; i < sizeof all / sizeof *all; i++) {
        size_t length = strlen(all[i].text);
        char *text = malloc(length);
        size_t at;
        if (text == NULL) {
            abort();
        }
        for (at = 0; at < length; at++) {
            size_t k;
            if (read_bytes(all[i].text, at, all[i].shape)) {
                check_failures++;
                fprintf(stderr, "read %zu bytes of %s\n", at, all[i].text);
            }
            memcpy(text, all[i].text, length);
            for (k = 0; k < sizeof bytes - 1; k++) {
                text[at] = bytes[k];
                read_bytes(text, length, all[i].shape);
            }
            /* The text without the byte. */
            memmove(text + at, all[i].text + at + 1, length - at - 1);
            read_bytes(text, length - 1, all[i].shape);
        }
        free(text);
    }
}

int main(void)
{
    make_tables();
    test_whole();
    test_numbers();
    test_texts();
    test_bytes_of_a_text();
    test_parts();
    test_types();
    test_failures_half_way();
    test_required();
    test_syntax();
    test_custom();
    test_custom_shapes();
    test_entries();
    test_depth();
    test_damage();
    return check_failures == 0 ? 0 : 1;
}
