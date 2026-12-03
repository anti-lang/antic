/* Two parts. The type table of src/antic/types.c, and the pointer sets
   of src/antic/ptrset.c. */

#include <stdint.h>
#include <stdlib.h>

#include "../binary_stdio.h"
#include "check.h"
#include "arena.h"
#include "ptrset.h"
#include "types.h"

static struct name name_of(const char *s)
{
    struct name n = {s, strlen(s)};
    return n;
}

static void named(const struct type *t, const char *expected)
{
    struct text out = {0};
    types_name(&out, t);
    CHECK_STR(text_cstr(&out), expected);
    text_free(&out);
}

/* A variant of a library file whose tag has no value is damage, since a
   variant has a case. An enum of a program may have none. */
static void variant_without_a_case(struct types *types)
{
    struct type *tag = types_enum(types, name_of("m"), name_of("Tag"),
                                  types_builtin(types, TYPE_U8));
    struct type *v = types_struct(types, name_of("m"), name_of("V"));
    struct struct_field value;
    struct struct_field field;

    v->kind = TYPE_VARIANT;
    memset(&field, 0, sizeof field);
    field.name = name_of(VARIANT_TAG);
    field.type = tag;
    types_set_fields(types, v, &field, 1);
    CHECK(!types_cases_from_fields(types, v));
    memset(&value, 0, sizeof value);
    value.name = name_of("A");
    value.type = tag;
    types_set_fields(types, tag, &value, 1);
    CHECK(types_cases_from_fields(types, v));
    CHECK(v->param_count == 1);
}

void test_types(void)
{
    struct arena arena = {0};
    struct types types;
    struct type *i64, *u8, *f32, *f64, *boolean, *character, *str;
    struct type *pixel, *node, *params[2];
    /* Every field record is zero here, so a flag the test does not set
       reads as false rather than as whatever the stack held. */
    struct struct_field fields[3] = {0};

    types_init(&types, &arena);
    i64 = types_builtin(&types, TYPE_I64);
    u8 = types_builtin(&types, TYPE_U8);
    f32 = types_builtin(&types, TYPE_F32);
    f64 = types_builtin(&types, TYPE_F64);
    boolean = types_builtin(&types, TYPE_BOOL);
    character = types_builtin(&types, TYPE_CHAR);
    str = types_builtin(&types, TYPE_STR);

    /* Derived types are interned, so equal spelling means one pointer. */
    CHECK(types_pointer(&types, i64) == types_pointer(&types, i64));
    /* `*T` and `?*T` are two types, so the checker tells them apart by
       the pointer alone, as it does for every other pair. */
    CHECK(types_pointer_nullable(&types, i64) ==
          types_pointer_nullable(&types, i64));
    CHECK(types_pointer_nullable(&types, i64) != types_pointer(&types, i64));
    CHECK(types_pointer_nullable(&types, i64)->element == i64);
    CHECK(types_is_nullable(types_pointer_nullable(&types, i64)));
    CHECK(!types_is_nullable(types_pointer(&types, i64)));
    CHECK(!types_is_nullable(i64));
    CHECK(types_slice(&types, u8) == types_slice(&types, u8));
    CHECK(types_array(&types, f32, 4) == types_array(&types, f32, 4));
    CHECK(types_array(&types, f32, 4) != types_array(&types, f32, 5));
    params[0] = i64;
    params[1] = types_pointer(&types, u8);
    CHECK(types_fn(&types, params, 2, f64) == types_fn(&types, params, 2, f64));
    CHECK(types_fn(&types, params, 2, f64) != types_fn(&types, params, 1, f64));

    named(i64, "int");
    named(f64, "float");
    named(u8, "byte");
    named(types_builtin(&types, TYPE_I32), "i32");
    named(types_pointer(&types, types_slice(&types, u8)), "*[]byte");
    named(types_pointer_nullable(&types, i64), "?*int");
    named(types_pointer(&types, types_pointer_nullable(&types, u8)),
          "*?*byte");
    named(types_array(&types, f32, 4), "[4]f32");
    named(types_fn(&types, params, 2, f64), "fn(int, *byte) -> float");
    named(types_fn(&types, NULL, 0, types_builtin(&types, TYPE_VOID)),
          "fn()");


    /* A tuple is interned by its elements, so two tuples of the same
       elements in the same order are one type. Its fields are `_0`
       upwards, which is what `t.0` names. */
    {
        struct type *elements[3];
        struct type *pair;
        elements[0] = i64;
        elements[1] = str;
        elements[2] = f32;
        pair = types_tuple(&types, elements, 2);
        CHECK(pair == types_tuple(&types, elements, 2));
        CHECK(pair != types_tuple(&types, elements, 3));
        elements[0] = str;
        elements[1] = i64;
        CHECK(pair != types_tuple(&types, elements, 2));
        CHECK(types_has_fields(pair) && pair->field_count == 2);
        CHECK(pair->fields[0].type == i64 && pair->fields[1].type == str);
        CHECK(pair->fields[0].name.length == 2 &&
              memcmp(pair->fields[0].name.text, "_0", 2) == 0);
        CHECK(pair->fields[1].name.length == 2 &&
              memcmp(pair->fields[1].name.text, "_1", 2) == 0);
        named(pair, "(int, str)");
        elements[0] = types_pointer(&types, i64);
        elements[1] = pair;
        named(types_tuple(&types, elements, 2), "(*int, (int, str))");
        CHECK(types_pointer_free(pair));
        CHECK(!types_pointer_free(types_tuple(&types, elements, 2)));
    }

    /* struct Pixel { tag: u8, value: i32, flag: u8 } */
    pixel = types_struct(&types, name_of("main"), name_of("Pixel"));
    named(pixel, "Pixel");
    CHECK(pixel != types_struct(&types, name_of("main"), name_of("Pixel")));
    fields[0].name = name_of("tag");
    fields[0].type = u8;
    fields[1].name = name_of("value");
    fields[1].type = types_builtin(&types, TYPE_I32);
    fields[2].name = name_of("flag");
    fields[2].type = u8;
    types_set_fields(&types, pixel, fields, 3);
    CHECK(types_nest(pixel, NULL) == NEST_FITS);
    CHECK(pixel->nest == 1);

    /* A length computed from size_of is a symbolic value. Equal values
       are one node, so arrays of equal length are one type. */
    {
        struct symbolic key;
        const struct symbolic *size, *four, *length;
        memset(&key, 0, sizeof key);
        key.kind = SYMBOLIC_SIZE_OF;
        key.type = i64;
        key.of = pixel;
        size = types_symbolic(&types, &key);
        CHECK(types_symbolic(&types, &key) == size);
        memset(&key, 0, sizeof key);
        key.kind = SYMBOLIC_INT;
        key.type = i64;
        key.value = 4;
        four = types_symbolic(&types, &key);
        memset(&key, 0, sizeof key);
        key.kind = SYMBOLIC_BINARY;
        key.type = i64;
        key.op = TOKEN_MINUS;
        key.a = size;
        key.b = four;
        length = types_symbolic(&types, &key);
        CHECK(types_array_symbolic(&types, u8, length) ==
              types_array_symbolic(&types, u8, length));
        named(types_array_symbolic(&types, u8, length),
              "[size_of(Pixel) - 4]byte");
    }

    /* struct Node { next: *Node, value: Node } holds itself by value. */
    node = types_struct(&types, name_of("main"), name_of("Node"));
    fields[0].name = name_of("next");
    fields[0].type = types_pointer(&types, node);
    fields[1].name = name_of("value");
    fields[1].type = node;
    types_set_fields(&types, node, fields, 2);
    CHECK(types_nest(node, NULL) == NEST_CYCLE);
    CHECK(types_nest(node, types_builtin(&types, TYPE_ERROR)) == NEST_CYCLE);
    CHECK(node->fields[1].type == types_builtin(&types, TYPE_ERROR));
    CHECK(node->fields[0].type == types_pointer(&types, node));
    CHECK(types_nest(node, NULL) == NEST_FITS);

    CHECK(types_pointer_free(i64));
    CHECK(types_pointer_free(str));
    CHECK(types_pointer_free(pixel));
    CHECK(types_pointer_free(types_array(&types, pixel, 2)));
    CHECK(!types_pointer_free(types_pointer(&types, i64)));
    CHECK(!types_pointer_free(types_slice(&types, i64)));
    CHECK(!types_pointer_free(types_fn(&types, NULL, 0, i64)));

    CHECK(types_is_integer(u8) && !types_is_signed(u8));
    CHECK(types_is_integer(i64) && types_is_signed(i64));
    CHECK(types_is_float(f32) && !types_is_integer(f32));
    CHECK(!types_is_numeric(boolean) && !types_is_numeric(character));
    CHECK(types_bits(types_builtin(&types, TYPE_U16)) == 16);
    variant_without_a_case(&types);

    arena_free(&arena);
}

/* The three pointer tables share one probe, and each keeps every key
   through the growths that 1000 keys take. */
void test_ptr_tables(void)
{
    static int keys[1000];
    struct ptr_set set;
    struct ptr_map map;
    struct ptr_index index;
    uint32_t found = 0;
    size_t i;
    bool all = true;

    memset(&set, 0, sizeof set);
    memset(&map, 0, sizeof map);
    memset(&index, 0, sizeof index);
    CHECK(!ptr_set_has(&set, &keys[0]));
    CHECK(ptr_map_get(&map, &keys[0]) == NULL);
    CHECK(!ptr_index_get(&index, &keys[0], &found));
    for (i = 0; i < 1000; i++) {
        all = all && ptr_set_add(&set, &keys[i]);
        ptr_map_put(&map, &keys[i], &keys[999 - i]);
        ptr_index_put(&index, &keys[i], (uint32_t)i * 3);
    }
    CHECK(all);
    CHECK(!ptr_set_add(&set, &keys[500]));
    CHECK(set.count == 1000 && map.count == 1000 && index.count == 1000);
    for (i = 0; i < 1000; i++) {
        all = all && ptr_set_has(&set, &keys[i]) &&
              ptr_map_get(&map, &keys[i]) == &keys[999 - i] &&
              ptr_index_get(&index, &keys[i], &found) && found == i * 3;
    }
    CHECK(all);
    ptr_map_put(&map, &keys[7], &keys[7]);
    ptr_index_put(&index, &keys[7], 1);
    CHECK(ptr_map_get(&map, &keys[7]) == &keys[7]);
    CHECK(ptr_index_get(&index, &keys[7], &found) && found == 1);
    CHECK(map.count == 1000 && index.count == 1000);
    ptr_set_free(&set);
    ptr_map_free(&map);
    ptr_index_free(&index);
    CHECK(set.capacity == 0 && map.capacity == 0 && index.capacity == 0);
    CHECK(set.count == 0 && !ptr_set_has(&set, &keys[0]));
}
