/* The IR built by hand: its printed form, the checks of its verifier and
   the facts a function and an instruction carry. */

#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "arena.h"
#include "ir.h"

static void printed(const struct ir_module *m, const char *expected)
{
    struct text out = {0};
    ir_print(&out, m);
    CHECK_STR(text_cstr(&out), expected);
    text_free(&out);
}

static void verified(const struct ir_module *m, const char *expected_errors)
{
    struct text errors = {0};
    bool ok = ir_verify(m, &errors);
    CHECK(ok == (expected_errors[0] == '\0'));
    CHECK_STR(text_cstr(&errors), expected_errors);
    text_free(&errors);
}

/* The function scale after its constant factor is folded to 6. */
static void scale(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    uint32_t x;
    uint32_t product;

    ir_module_init(&m, &arena, "main");
    f = ir_function_add(&m, "main", "scale", IR_I64, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    product = ir_binary(f, b0, IR_MUL, IR_I64, ir_temp_op(f, x),
                        ir_int_op(IR_I64, 6));
    ir_ret(f, b0, IR_I64, ir_temp_op(f, product));
    printed(&m, "fn main.scale(%0: i64) -> i64 {\n"
                "b0:\n"
                "    %1 = mul i64 %0, 6\n"
                "    ret i64 %1\n"
                "}\n");
    verified(&m, "");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A loop that sums 0 to n - 1, with two temporaries assigned many times. */
static void loop(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *entry, *test, *body, *done;
    uint32_t n, total, i, less;

    ir_module_init(&m, &arena, "main");
    f = ir_function_add(&m, "main", "sum", IR_I64, IR_NO_AGG);
    n = ir_param_add(f, IR_I64, IR_NO_AGG);
    entry = ir_block_add(f);
    test = ir_block_add(f);
    body = ir_block_add(f);
    done = ir_block_add(f);
    total = ir_unary(f, entry, IR_COPY, IR_I64, ir_int_op(IR_I64, 0));
    i = ir_unary(f, entry, IR_COPY, IR_I64, ir_int_op(IR_I64, 0));
    ir_jump(f, entry, test);
    less = ir_binary(f, test, IR_SLT, IR_I8, ir_temp_op(f, i),
                     ir_temp_op(f, n));
    ir_branch(f, test, ir_temp_op(f, less), body, done);
    ir_assign(f, body, total,
              ir_temp_op(f, ir_binary(f, body, IR_ADD, IR_I64,
                                      ir_temp_op(f, total), ir_temp_op(f, i))));
    ir_assign(f, body, i,
              ir_temp_op(f, ir_binary(f, body, IR_ADD, IR_I64,
                                      ir_temp_op(f, i), ir_int_op(IR_I64, 1))));
    ir_jump(f, body, test);
    ir_ret(f, done, IR_I64, ir_temp_op(f, total));
    printed(&m, "fn main.sum(%0: i64) -> i64 {\n"
                "b0:\n"
                "    %1 = copy i64 0\n"
                "    %2 = copy i64 0\n"
                "    jump b1\n"
                "b1:\n"
                "    %3 = slt i8 %2, %0\n"
                "    branch %3, b2, b3\n"
                "b2:\n"
                "    %4 = add i64 %1, %2\n"
                "    %1 = copy i64 %4\n"
                "    %5 = add i64 %2, 1\n"
                "    %2 = copy i64 %5\n"
                "    jump b1\n"
                "b3:\n"
                "    ret i64 %1\n"
                "}\n");
    verified(&m, "");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A str value in a stack slot, passed to an extern C function. The slot
   names its type and the length field its offset, never a number. */
static void memory(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *puts_fn, *f;
    struct ir_global *text;
    struct ir_block *b0;
    struct ir_operand arg;
    struct ir_field fields[2];
    uint32_t str;
    uint32_t slot, bytes, len_field, ptr, status, wide;
    static const uint8_t hi[] = {'h', 'i', 0};

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "ptr";
    fields[0].type = ir_scalar(IR_PTR);
    fields[1].name = "len";
    fields[1].type = ir_scalar(IR_I64);
    str = ir_struct_add(&m, IR_AGG_STRUCT, "str", fields, 2, false, 0);
    puts_fn = ir_extern_add(&m, "puts", IR_I32, false);
    ir_param_add(puts_fn, IR_PTR, IR_NO_AGG);
    text = ir_global_add(&m, "main", "str.0", hi, sizeof hi, 1);
    f = ir_function_add(&m, "main", "main", IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    slot = ir_slot(f, b0, ir_aggregate(str));
    bytes = ir_addr(f, b0, ir_global_op(text));
    ir_store(f, b0, IR_PTR, ir_temp_op(f, bytes), ir_temp_op(f, slot));
    len_field = ir_ptradd(f, b0, ir_temp_op(f, slot),
                          ir_sym_operand(&m, ir_sym_offset_of(&m, str, 1)));
    ir_store(f, b0, IR_I64, ir_int_op(IR_I64, 2), ir_temp_op(f, len_field));
    ptr = ir_load(f, b0, IR_PTR, ir_temp_op(f, slot));
    arg = ir_temp_op(f, ptr);
    status = ir_call(f, b0, IR_I32, ir_func_op(puts_fn), &arg, 1);
    wide = ir_unary(f, b0, IR_SEXT, IR_I64, ir_temp_op(f, status));
    ir_ret(f, b0, IR_I64, ir_temp_op(f, wide));
    printed(&m, "type str = struct { ptr: ptr, len: i64 }\n"
                "extern fn puts(ptr) -> i32\n"
                "global main.str.0 size 3 align 1 bytes 68 69 00\n"
                "fn main.main() -> i64 {\n"
                "b0:\n"
                "    %0 = slot str\n"
                "    %1 = addr @main.str.0\n"
                "    store ptr %1, %0\n"
                "    %2 = ptradd %0, offset_of str.len\n"
                "    store i64 2, %2\n"
                "    %3 = load ptr %0\n"
                "    %4 = call i32 @puts(%3)\n"
                "    %5 = sext i64 %4\n"
                "    ret i64 %5\n"
                "}\n");
    verified(&m, "");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A table entry names a function, and the printer takes its name from
   the functions. A lookup among the globals read past them here, with
   two functions and one global. */
static void function_reloc(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *puts_fn, *putchar_fn;
    struct ir_global *table;
    static const uint8_t zero[16] = {0};

    ir_module_init(&m, &arena, "main");
    puts_fn = ir_extern_add(&m, "puts", IR_I32, false);
    ir_param_add(puts_fn, IR_PTR, IR_NO_AGG);
    putchar_fn = ir_extern_add(&m, "putchar", IR_I32, false);
    ir_param_add(putchar_fn, IR_I32, IR_NO_AGG);
    table = ir_global_add(&m, "main", "table", zero, sizeof zero, 8);
    ir_global_reloc_fn(&m, table, 0, 1);
    ir_global_reloc(&m, table, 8, 0);
    printed(&m, "extern fn puts(ptr) -> i32\n"
                "extern fn putchar(i32) -> i32\n"
                "global main.table size 16 align 8 bytes 00 00 00 00 00 00 "
                "00 00 00 00 00 00 00 00 00 00 reloc 0 @putchar "
                "reloc 8 @main.table\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* The file table holds each path once, and every instruction carries the
   line of the statement the function's cursor stands on. */
static void positions(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    uint32_t x;
    uint32_t product;

    ir_module_init(&m, &arena, "main");
    CHECK(ir_file_add(&m, "com/example/scale.anti") == 0);
    CHECK(ir_file_add(&m, "com/example/scale.anti") == 0);
    CHECK(ir_file_add(&m, "main.anti") == 1);
    CHECK(m.file_count == 2);
    f = ir_function_add(&m, "main", "scale", IR_I64, IR_NO_AGG);
    CHECK(f->file == IR_NO_INDEX);
    f->file = 0;
    f->decl_line = 3;
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    f->at_line = 5;
    product = ir_binary(f, b0, IR_MUL, IR_I64, ir_temp_op(f, x),
                        ir_int_op(IR_I64, 6));
    f->at_line = 6;
    ir_ret(f, b0, IR_I64, ir_temp_op(f, product));
    CHECK(b0->insts[0].line == 5);
    CHECK(b0->insts[1].line == 6);
    ir_module_free(&m);
    arena_free(&arena);
}

/* Symbolic values name sizes and offsets and combine with operations.
   Equal values share one entry, and an entry for a number is an integer
   operand. */
static void symbolic(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    struct ir_field fields[2];
    uint32_t foo, size, length, bytes, x, scaled, sum, copy;

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "a";
    fields[0].type = ir_scalar(IR_I8);
    fields[1].name = "b";
    fields[1].type = ir_scalar(IR_I32);
    foo = ir_struct_add(&m, IR_AGG_STRUCT, "main.Foo", fields, 2, false, 0);
    CHECK(ir_struct_add(&m, IR_AGG_STRUCT, "main.Foo", fields, 2, false, 0) ==
          foo);
    size = ir_sym_size_of(&m, ir_aggregate(foo));
    CHECK(ir_sym_size_of(&m, ir_aggregate(foo)) == size);
    length = ir_sym_op(&m, IR_SUB, IR_I64, size, ir_sym_int(&m, IR_I64, 1));
    bytes = ir_array_add(&m, "[size_of(main.Foo) - 1]byte", ir_scalar(IR_I8),
                         length, "size_of(Foo) - 1");
    CHECK(ir_sym_operand(&m, ir_sym_int(&m, IR_I64, 7)).kind == IR_INT);
    f = ir_function_add(&m, "main", "f", IR_I64, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    copy = ir_slot(f, b0, ir_aggregate(bytes));
    scaled = ir_binary(f, b0, IR_MUL, IR_I64, ir_temp_op(f, x),
                       ir_sym_operand(&m, size));
    sum = ir_binary(f, b0, IR_ADD, IR_I64, ir_temp_op(f, scaled),
                    ir_sym_operand(&m, length));
    ir_memcopy(f, b0, ir_temp_op(f, copy), ir_temp_op(f, copy),
               ir_aggregate(bytes));
    ir_ret(f, b0, IR_I64, ir_temp_op(f, sum));
    printed(&m, "type main.Foo = struct { a: i8, b: i32 }\n"
                "type [size_of(main.Foo) - 1]byte = array "
                "sub i64(size_of main.Foo, 1) of i8\n"
                "fn main.f(%0: i64) -> i64 {\n"
                "b0:\n"
                "    %1 = slot [size_of(main.Foo) - 1]byte\n"
                "    %2 = mul i64 %0, size_of main.Foo\n"
                "    %3 = add i64 %2, sub i64(size_of main.Foo, 1)\n"
                "    memcopy %1, %1, [size_of(main.Foo) - 1]byte\n"
                "    ret i64 %3\n"
                "}\n");
    verified(&m, "");
    ir_module_free(&m);
    arena_free(&arena);
}

static void verifier(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0, *b1;
    uint32_t x, y;

    ir_module_init(&m, &arena, "main");
    f = ir_function_add(&m, "main", "f", IR_I64, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    y = ir_param_add(f, IR_I32, IR_NO_AGG);
    b0 = ir_block_add(f);
    b1 = ir_block_add(f);
    ir_binary(f, b0, IR_ADD, IR_I64, ir_temp_op(f, x), ir_temp_op(f, y));
    ir_ret(f, b1, IR_I32, ir_temp_op(f, y));
    verified(&m, "main.f b0: add i64 has an operand of type i32\n"
                 "main.f b0: the block does not end with a terminator\n"
                 "main.f b1: ret i32 in a function that returns i64\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A call of a function that never returns ends its block with
   unreachable, and nothing follows unreachable in a block. */
static void never_returns(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *stop;
    struct ir_function *f;
    struct ir_block *b0, *b1, *b2;

    ir_module_init(&m, &arena, "main");
    stop = ir_extern_add(&m, "stop", IR_VOID, false);
    stop->never_returns = true;
    f = ir_function_add(&m, "main", "f", IR_VOID, IR_NO_AGG);
    b0 = ir_block_add(f);
    b1 = ir_block_add(f);
    b2 = ir_block_add(f);
    ir_call(f, b0, IR_VOID, ir_func_op(stop), NULL, 0);
    ir_jump(f, b0, b1);
    ir_call(f, b1, IR_VOID, ir_func_op(stop), NULL, 0);
    ir_unreachable(f, b1);
    ir_unreachable(f, b2);
    ir_ret(f, b2, IR_VOID, ir_int_op(IR_I64, 0));
    verified(&m, "main.f b0: stop never returns, and the block goes on "
                 "after its call\n"
                 "main.f b2: unreachable is not the last instruction\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A load or a store of a table pointer and a load of an entry reach a
   pointer, and nothing stores an entry. */
static void table_accesses(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    uint32_t p;
    uint32_t table;
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ir_module_init(&m, &arena, "main");
        f = ir_function_add(&m, "main", "f", IR_VOID, IR_NO_AGG);
        p = ir_param_add(f, IR_PTR, IR_NO_AGG);
        b0 = ir_block_add(f);
        table = ir_load_access(f, b0, ir_temp_op(f, p), IR_ACCESS_TABLE);
        ir_load_access(f, b0, ir_temp_op(f, table), IR_ACCESS_ENTRY);
        ir_store_access(f, b0, ir_temp_op(f, table), ir_temp_op(f, p),
                        IR_ACCESS_TABLE);
        if (pass == 1) {
            ir_load(f, b0, IR_I64, ir_temp_op(f, p));
            b0->insts[b0->count - 1].field = IR_ACCESS_TABLE;
            ir_store_access(f, b0, ir_temp_op(f, table), ir_temp_op(f, p),
                            IR_ACCESS_ENTRY);
            ir_store(f, b0, IR_PTR, ir_temp_op(f, table), ir_temp_op(f, p));
            b0->insts[b0->count - 1].field = 3;
        }
        ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));
        verified(&m, pass == 0
                         ? ""
                         : "main.f b0: a load of a table pointer gives ptr, "
                           "not i64\n"
                           "main.f b0: a store of an entry of a table\n"
                           "main.f b0: an access of the kind 3\n");
        ir_module_free(&m);
    }
    arena_free(&arena);
}

/* The facts of "Parameters and results" in
   docs/work-order-llvm-optimization.md. nonnull, a dereferenceable size and
   own stand on a pointer parameter alone, and a size needs nonnull. An
   extension stands on a result of 8 or 16 bits, and allocates on the
   pointer result of a C function. */
static void param_facts(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *grab;
    struct ir_function *f;
    struct ir_block *b0;
    struct text out = {0};
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ir_module_init(&m, &arena, "main");
        grab = ir_extern_add(&m, "grab", IR_PTR, false);
        grab->allocates = true;
        f = ir_function_add(&m, "main", "f", IR_I8, IR_NO_AGG);
        f->result_ext = IR_EXT_SIGN;
        ir_param_add(f, IR_PTR, IR_NO_AGG);
        f->params[0].nonnull = true;
        f->params[0].deref_size = ir_sym_size_of(&m, ir_scalar(IR_I64));
        f->params[0].own = true;
        ir_param_add(f, IR_I64, IR_NO_AGG);
        b0 = ir_block_add(f);
        ir_ret(f, b0, IR_I8, ir_int_op(IR_I8, 0));
        if (pass == 0) {
            ir_print(&out, &m);
            CHECK(strstr(text_cstr(&out),
                         "extern fn grab() -> ptr allocates\n") != NULL);
            CHECK(strstr(text_cstr(&out),
                         "fn main.f(%0: ptr nonnull deref(size_of i64) own, "
                         "%1: i64) -> i8 signext {") != NULL);
            text_free(&out);
            verified(&m, "");
        } else {
            grab->result_ext = IR_EXT_ZERO;
            f->allocates = true;
            f->params[0].nonnull = false;
            f->params[1].own = true;
            f->params[1].nonnull = true;
            f->params[1].deref_size = (uint32_t)m.sym_count;
            verified(&m, "grab: the result is ptr and has an extension\n"
                         "main.f: the result is i8 and allocates\n"
                         "main.f: a function with a body allocates\n"
                         "main.f: parameter 0 is dereferenceable and may be "
                         "none\n"
                         "main.f: parameter 1 is i64 and has a fact of a "
                         "pointer\n"
                         "main.f: parameter 1 is dereferenceable by a "
                         "symbolic value that does not exist\n");
        }
        ir_module_free(&m);
    }
    arena_free(&arena);
}

/* The facts of "Arithmetic, addresses and ranges": the wrap facts of an
   operation, inbounds on an address, the range of a load and of a result
   and the lifetime of a slot. The second pass puts each where it does not
   belong. */
static void arith_facts(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_function *g;
    struct ir_block *b0;
    struct ir_block *b1;
    struct ir_block *b2;
    uint32_t p;
    uint32_t n;
    uint32_t slot;
    uint32_t step;
    uint32_t sum;
    uint32_t at;
    uint32_t flag;
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ir_module_init(&m, &arena, "main");
        f = ir_function_add(&m, "main", "f", IR_I8, IR_NO_AGG);
        f->result_range = true;
        f->result_low = 0;
        f->result_high = 2;
        p = ir_param_add(f, IR_PTR, IR_NO_AGG);
        n = ir_param_add(f, IR_I64, IR_NO_AGG);
        b0 = ir_block_add(f);
        b1 = ir_block_add(f);
        b2 = ir_block_add(f);
        slot = ir_slot(f, b0, ir_scalar(IR_I64));
        ir_lifetime(f, b0, IR_LIFE_START, ir_temp_op(f, slot));
        step = ir_binary_wrap(f, b0, IR_ADD, IR_I64, ir_temp_op(f, n),
                              ir_int_op(IR_I64, 1), IR_NSW | IR_NUW);
        sum = ir_binary_wrap(f, b0, IR_ADD_OV, IR_I64, ir_temp_op(f, n),
                             ir_temp_op(f, step), IR_NSW);
        ir_branch_ov(f, b0, ir_temp_op(f, sum), b1, b2);
        ir_unreachable(f, b1);
        at = ir_ptradd_inbounds(f, b2, ir_temp_op(f, p),
                                ir_int_op(IR_I64, 8));
        flag = ir_load_range(f, b2, IR_I8, ir_temp_op(f, at), 0, 2);
        ir_lifetime(f, b2, IR_LIFE_END, ir_temp_op(f, slot));
        ir_ret(f, b2, IR_I8, ir_temp_op(f, flag));
        if (pass == 0) {
            printed(&m, "fn main.f(%0: ptr, %1: i64) -> i8 range 0, 2 {\n"
                        "b0:\n"
                        "    %2 = slot i64\n"
                        "    lifestart %2\n"
                        "    %3 = add nuw nsw i64 %1, 1\n"
                        "    %4 = addov nsw i64 %1, %3\n"
                        "    branchov %4, b1, b2\n"
                        "b1:\n"
                        "    unreachable\n"
                        "b2:\n"
                        "    %5 = ptradd inbounds %0, 8\n"
                        "    %6 = load i8 %5 range 0, 2\n"
                        "    lifeend %2\n"
                        "    ret i8 %6\n"
                        "}\n");
            verified(&m, "");
        } else {
            struct ir_block *gb;
            uint32_t q;
            g = ir_function_add(&m, "main", "g", IR_PTR, IR_NO_AGG);
            g->result_range = true;
            q = ir_param_add(g, IR_PTR, IR_NO_AGG);
            gb = ir_block_add(g);
            ir_load_range(g, gb, IR_I8, ir_temp_op(g, q), 0, 2);
            gb->insts[0].b = ir_int_op(IR_I16, 0);
            ir_ret(g, gb, IR_PTR, ir_temp_op(g, q));
            f->result_high = 0;
            b0->insts[2].field = 4;
            b0->insts[3].field = IR_NUW;
            b2->insts[0].field = 2;
            b2->insts[1].b = ir_int_op(IR_I8, 3);
            b2->insts[1].c = ir_int_op(IR_I8, 3);
            b2->insts[2].a = ir_temp_op(f, n);
            verified(&m, "main.f: the result has an empty range\n"
                         "main.f b0: add has the wrap facts 4\n"
                         "main.f b0: addov has a wrap fact other than "
                         "nsw\n"
                         "main.f b2: ptradd has a fact other than "
                         "inbounds\n"
                         "main.f b2: load has an empty range\n"
                         "main.f b2: lifeend names no slot\n"
                         "main.g: the result is ptr and has a range\n"
                         "main.g b0: load of i8 has a range of another "
                         "type\n");
        }
        ir_module_free(&m);
    }
    arena_free(&arena);
}

/* The types of accesses of "Aliasing of views": a field of a struct names
   the struct and the field, and an element or a `*p` its scalar type. The
   second pass types accesses the rules give no type: bytes, a field of a
   union, a bitfield, a field of another type, a table pointer. */
static void type_accesses(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    struct ir_field fields[3];
    uint32_t pair;
    uint32_t word;
    uint32_t p;
    uint32_t at;
    uint32_t v;
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ir_module_init(&m, &arena, "main");
        memset(fields, 0, sizeof fields);
        fields[0].name = "a";
        fields[0].type = ir_scalar(IR_I64);
        fields[1].name = "b";
        fields[1].type = ir_scalar(IR_F64);
        fields[2].name = "c";
        fields[2].type = ir_scalar(IR_I32);
        fields[2].bits = 3;
        pair = ir_struct_add(&m, IR_AGG_STRUCT, "main.Pair", fields, 3, false,
                             0);
        word = ir_struct_add(&m, IR_AGG_UNION, "main.Word", fields, 2, false,
                             0);
        f = ir_function_add(&m, "main", "f", IR_VOID, IR_NO_AGG);
        p = ir_param_add(f, IR_PTR, IR_NO_AGG);
        b0 = ir_block_add(f);
        at = ir_ptradd_inbounds(f, b0, ir_temp_op(f, p),
                                ir_sym_operand(&m, ir_sym_offset_of(&m, pair,
                                                                    1)));
        v = ir_load(f, b0, IR_F64, ir_temp_op(f, at));
        ir_type_access(b0, ir_aggregate(pair), 1);
        ir_store(f, b0, IR_F64, ir_temp_op(f, v), ir_temp_op(f, at));
        ir_type_access(b0, ir_aggregate(pair), 1);
        ir_store(f, b0, IR_I64, ir_int_op(IR_I64, 7), ir_temp_op(f, p));
        ir_type_access(b0, ir_scalar(IR_I64), 0);
        ir_load(f, b0, IR_I8, ir_temp_op(f, p));
        if (pass == 1) {
            ir_type_access(b0, ir_scalar(IR_I8), 0);
            ir_load(f, b0, IR_I64, ir_temp_op(f, p));
            ir_type_access(b0, ir_aggregate(word), 0);
            ir_load(f, b0, IR_I32, ir_temp_op(f, p));
            ir_type_access(b0, ir_aggregate(pair), 2);
            ir_load(f, b0, IR_I64, ir_temp_op(f, p));
            ir_type_access(b0, ir_aggregate(pair), 1);
            ir_load(f, b0, IR_I64, ir_temp_op(f, p));
            ir_type_access(b0, ir_aggregate(pair), 3);
            ir_load(f, b0, IR_I64, ir_temp_op(f, p));
            ir_type_access(b0, ir_scalar(IR_F64), 0);
            ir_load_access(f, b0, ir_temp_op(f, p), IR_ACCESS_TABLE);
            ir_type_access(b0, ir_scalar(IR_PTR), 0);
        }
        ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));
        if (pass == 0) {
            printed(&m, "type main.Pair = struct { a: i64, b: f64, "
                        "c: i32 : 3 zeroext }\n"
                        "type main.Word = union { a: i64, b: f64 }\n"
                        "fn main.f(%0: ptr) {\n"
                        "b0:\n"
                        "    %1 = ptradd inbounds %0, offset_of main.Pair.b\n"
                        "    %2 = load f64 %1 !type main.Pair.b\n"
                        "    store f64 %2, %1 !type main.Pair.b\n"
                        "    store i64 7, %0 !type i64\n"
                        "    %3 = load i8 %0\n"
                        "    ret\n"
                        "}\n");
            verified(&m, "");
        } else {
            verified(&m, "main.f b0: load of i8 has a type, and bytes reach "
                         "any memory\n"
                         "main.f b0: load has the type of a field of "
                         "main.Word, which is no struct\n"
                         "main.f b0: load has the type of the bitfield "
                         "main.Pair.c\n"
                         "main.f b0: load of i64 has the type of "
                         "main.Pair.b, which is f64\n"
                         "main.f b0: load has the type of field 3 of "
                         "main.Pair, which has 3\n"
                         "main.f b0: load of i64 has the type f64\n"
                         "main.f b0: load of a table pointer has a type\n");
        }
        ir_module_free(&m);
    }
    arena_free(&arena);
}

/* A call through a pointer passes the arguments of its signature. */
static void indirect_arguments(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *sig;
    struct ir_function *f;
    struct ir_block *b0;
    uint32_t target;
    uint32_t result;

    ir_module_init(&m, &arena, "main");
    sig = ir_declare_add(&m, "main", "fn.0", IR_I64, IR_NO_AGG);
    ir_param_add(sig, IR_I64, IR_NO_AGG);
    f = ir_function_add(&m, "main", "f", IR_I64, IR_NO_AGG);
    target = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    result = ir_call_indirect(f, b0, IR_I64, ir_temp_op(f, target), sig, NULL,
                              0);
    ir_ret(f, b0, IR_I64, ir_temp_op(f, result));
    verified(&m, "main.f b0: call passes 0 arguments to fn.0, which takes 1\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A variadic argument is a scalar, as the checker requires. The back
   ends read the parameter record of an aggregate argument, which a
   variadic argument does not have. */
static void variadic_aggregate(void)
{
    static const char *const names[] = {"x"};
    struct ir_field fields[1];
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *print;
    struct ir_function *f;
    struct ir_block *b0;
    struct ir_operand args[2];
    uint32_t agg;
    uint32_t value;

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = names[0];
    fields[0].type = ir_scalar(IR_I64);
    agg = ir_struct_add(&m, IR_AGG_STRUCT, "main.Pair", fields, 1, false, 0);
    print = ir_extern_add(&m, "printf", IR_I32, true);
    ir_param_add(print, IR_PTR, IR_NO_AGG);
    f = ir_function_add(&m, "main", "f", IR_VOID, IR_NO_AGG);
    value = ir_param_add(f, IR_AGG, agg);
    b0 = ir_block_add(f);
    args[0] = ir_int_op(IR_PTR, 0);
    args[1] = ir_temp_op(f, value);
    args[1].type = IR_AGG;
    ir_call(f, b0, IR_I32, ir_func_op(print), args, 2);
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));
    verified(&m, "main.f b0: call passes an aggregate as variadic argument 1 "
                 "of printf\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* An integer constant keeps only the bits of its type. */
static void constants(void)
{
    CHECK(ir_int_op(IR_I8, (uint64_t)-1).as.integer == 0xff);
    CHECK(ir_int_op(IR_I16, 0x12345).as.integer == 0x2345);
    CHECK(ir_int_op(IR_I32, (uint64_t)-2).as.integer == 0xfffffffe);
    CHECK(ir_int_op(IR_I64, (uint64_t)-2).as.integer == (uint64_t)-2);
}

/* A temporary is used before any definition on the path through b1. */
static void unassigned(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0, *b1, *b2;
    uint32_t c, x;

    ir_module_init(&m, &arena, "main");
    f = ir_function_add(&m, "main", "f", IR_I64, IR_NO_AGG);
    c = ir_param_add(f, IR_I8, IR_NO_AGG);
    b0 = ir_block_add(f);
    b1 = ir_block_add(f);
    b2 = ir_block_add(f);
    ir_branch(f, b0, ir_temp_op(f, c), b1, b2);
    x = ir_unary(f, b1, IR_COPY, IR_I64, ir_int_op(IR_I64, 1));
    ir_jump(f, b1, b2);
    ir_ret(f, b2, IR_I64, ir_temp_op(f, x));
    verified(&m, "main.f b2: ret uses %1 before a definition on some path\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* Every index an instruction or a parameter holds names something the
   module or the function has, and the verifier fails on one that does
   not. */
static void out_of_range(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *g;
    struct ir_function *f;
    struct ir_block *b0;
    struct ir_operand args[1];
    uint32_t x;
    uint32_t loaded;
    uint32_t copied;
    uint32_t result;
    struct ir_inst *inst;

    ir_module_init(&m, &arena, "main");
    g = ir_function_add(&m, "main", "g", IR_I64, IR_NO_AGG);
    ir_param_add(g, IR_I64, IR_NO_AGG);
    ir_ret(g, ir_block_add(g), IR_I64, ir_int_op(IR_I64, 0));
    f = ir_function_add(&m, "main", "f", IR_I64, IR_NO_AGG);
    x = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    loaded = ir_load(f, b0, IR_I64, ir_temp_op(f, x));
    copied = ir_unary(f, b0, IR_COPY, IR_I64, ir_temp_op(f, loaded));
    args[0] = ir_temp_op(f, copied);
    result = ir_call(f, b0, IR_I64, ir_func_op(g), args, 1);
    ir_ret(f, b0, IR_I64, ir_temp_op(f, result));
    verified(&m, "");

    /* A load of global 99, a copy into %77 and a call of function 99
       with %50 as its argument. */
    inst = &b0->insts[0];
    inst->a.kind = IR_GLOBAL;
    inst->a.type = IR_PTR;
    inst->a.as.index = 99;
    b0->insts[1].result = 77;
    inst = &b0->insts[2];
    inst->a.as.index = 99;
    inst->args[0].as.temp = 50;
    verified(&m, "main.f b0: load names global 99, which does not exist\n"
                 "main.f b0: copy writes %77, which does not exist\n"
                 "main.f b0: call names function 99, which does not exist\n"
                 "main.f b0: call uses %50, which does not exist\n");

    /* A parameter whose temporary the function does not have. */
    b0->insts[0].a = ir_temp_op(f, x);
    b0->insts[1].result = copied;
    b0->insts[2].a = ir_func_op(g);
    b0->insts[2].args[0] = ir_temp_op(f, copied);
    verified(&m, "");
    f->params[0].temp = 99;
    verified(&m, "main.f: parameter 0 is %99, which does not exist\n");
    f->params[0].temp = x;

    /* A jump whose target is the integer 65536 and not a block. */
    f = ir_function_add(&m, "main", "h", IR_VOID, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_jump(f, b0, ir_block_add(f));
    ir_ret(f, f->blocks[1], IR_VOID, ir_int_op(IR_I64, 0));
    f->blocks[1]->insts[0].a.kind = IR_NONE;
    verified(&m, "");
    b0->insts[0].a = ir_int_op(IR_I64, 65536);
    verified(&m, "main.h b0: jump goes to an operand that is not a block\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* One function per instruction the verifier refuses, each built as the
   builders write it and then changed in one value. A library file can
   hold every one of them. */
static void refused_forms(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_function *callee;
    struct ir_block *b0;
    struct ir_field fields[4];
    struct ir_global *table;
    struct ir_class *c;
    struct ir_operand args[1];
    static const uint8_t zero[8] = {0};
    static const uint32_t lanes[4] = {3, 2, 1, 0};
    uint32_t bits;
    uint32_t vec;
    uint32_t p;
    uint32_t x;
    uint32_t t;
    size_t i;

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "plain";
    fields[0].type = ir_scalar(IR_I32);
    fields[1].name = "three";
    fields[1].type = ir_scalar(IR_I32);
    fields[1].bits = 3;
    bits = ir_struct_add(&m, IR_AGG_STRUCT, "main.Bits", fields, 2, false, 0);
    memset(fields, 0, sizeof fields);
    for (i = 0; i < 4; i++) {
        fields[i].name = "l";
        fields[i].type = ir_scalar(IR_F32);
    }
    vec = ir_simd_add(&m, "main.F4", fields, 4);
    table = ir_global_add(&m, "main", "table", zero, sizeof zero, 8);
    callee = ir_function_add(&m, "main", "callee", IR_VOID, IR_NO_AGG);
    ir_param_add(callee, IR_PTR, IR_NO_AGG);
    ir_ret(callee, ir_block_add(callee), IR_VOID, ir_int_op(IR_I64, 0));

    /* A load of an entry of a table that gives an integer. */
    f = ir_function_add(&m, "main", "entry", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_load(f, b0, IR_I64, ir_temp_op(f, p));
    b0->insts[0].field = IR_ACCESS_ENTRY;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A jump to a block the function does not have. */
    f = ir_function_add(&m, "main", "target", IR_VOID, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_jump(f, b0, ir_block_add(f));
    ir_ret(f, f->blocks[1], IR_VOID, ir_int_op(IR_I64, 0));
    b0->insts[0].a.as.index = 9;

    /* A symbolic value the module does not have. */
    f = ir_function_add(&m, "main", "symbol", IR_I64, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    t = ir_binary(f, b0, IR_ADD, IR_I64, ir_temp_op(f, x),
                  ir_sym_operand(&m, ir_sym_size_of(&m, ir_aggregate(bits))));
    b0->insts[0].b.as.index = 99;
    ir_ret(f, b0, IR_I64, ir_temp_op(f, t));

    /* A slot of an aggregate the module does not have, and a store whose
       access names one. */
    f = ir_function_add(&m, "main", "types", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_slot(f, b0, ir_aggregate(bits));
    b0->insts[0].of.agg = 99;
    ir_store(f, b0, IR_I32, ir_int_op(IR_I32, 1), ir_temp_op(f, p));
    ir_type_access(b0, ir_aggregate(bits), 0);
    b0->insts[1].of.agg = 99;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* The operations on a simd struct of four f32 lanes: lanes of
       another type, an operation the lanes do not take, a select
       without its second value, and a shuffle of three lanes and of a
       lane the struct does not have. */
    f = ir_function_add(&m, "main", "lanes", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_vbinary(f, b0, IR_FADD, IR_I32, ir_temp_op(f, p), ir_temp_op(f, p),
               ir_temp_op(f, p), vec);
    ir_vbinary(f, b0, IR_AND, IR_F32, ir_temp_op(f, p), ir_temp_op(f, p),
               ir_temp_op(f, p), vec);
    ir_vbinary(f, b0, IR_FADD, IR_F32, ir_temp_op(f, p), ir_temp_op(f, p),
               ir_temp_op(f, p), vec);
    b0->insts[2].field = IR_RET + 1;
    ir_vselect(f, b0, IR_F32, ir_temp_op(f, p), ir_temp_op(f, p),
               ir_temp_op(f, p), ir_temp_op(f, p), vec);
    b0->insts[3].arg_count = 0;
    ir_vshuffle(f, b0, IR_F32, ir_temp_op(f, p), ir_temp_op(f, p), lanes, 3,
                vec);
    ir_vshuffle(f, b0, IR_F32, ir_temp_op(f, p), ir_temp_op(f, p), lanes, 4,
                vec);
    b0->insts[5].args[1].as.integer = 4;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A flag after the last of the four, and a flag that follows a
       plain add. */
    f = ir_function_add(&m, "main", "flags", IR_VOID, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    t = ir_flag_op(f, b0, IR_ADD_FL, IR_I64, ir_temp_op(f, x),
                   ir_temp_op(f, x), ir_int_op(IR_I8, 0));
    ir_flag(f, b0, IR_FLAG_CARRY, ir_temp_op(f, t));
    b0->insts[1].field = IR_FLAG_NEGATIVE + 1;
    t = ir_binary(f, b0, IR_ADD, IR_I64, ir_temp_op(f, x), ir_temp_op(f, x));
    ir_flag(f, b0, IR_FLAG_CARRY, ir_temp_op(f, t));
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* The two conversions of an f16 with the result of the other. */
    f = ir_function_add(&m, "main", "halves", IR_VOID, IR_NO_AGG);
    x = ir_param_add(f, IR_I16, IR_NO_AGG);
    p = ir_param_add(f, IR_F32, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_unary(f, b0, IR_HEXT, IR_F64, ir_temp_op(f, x));
    ir_unary(f, b0, IR_HTRUNC, IR_I32, ir_temp_op(f, p));
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A bitfield load of a field that is no bitfield. */
    f = ir_function_add(&m, "main", "field", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_bitload(f, b0, IR_I32, ir_temp_op(f, p), bits, 0);
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A call through a table that names the descriptor and no slot. */
    f = ir_function_add(&m, "main", "slot", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    args[0] = ir_temp_op(f, p);
    ir_call_indirect(f, b0, IR_VOID, ir_temp_op(f, p), callee, args, 1);
    b0->insts[0].c = ir_global_op(table);
    b0->insts[0].field = 0;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A block without an instruction, which is no predecessor. */
    f = ir_function_add(&m, "main", "empty", IR_VOID, IR_NO_AGG);
    ir_ret(f, ir_block_add(f), IR_VOID, ir_int_op(IR_I64, 0));
    ir_block_add(f);

    /* A class whose init function the module does not have. */
    c = ir_class_add(&m, "main", "Lost");
    c->init = 99;

    verified(&m,
             "class main.Lost names what the module does not hold\n"
             "main.entry b0: a load of an entry of a table gives ptr, not "
             "i64\n"
             "main.target b0: jump names b9, which does not exist\n"
             "main.symbol b0: add uses a symbolic value that does not "
             "exist\n"
             "main.types b0: slot names a type that does not exist\n"
             "main.types b0: store has the type of an aggregate that does "
             "not exist\n"
             "main.lanes b0: vbinary works on lanes of i32 in a simd struct "
             "of f32\n"
             "main.lanes b0: vbinary takes no and on lanes of f32\n"
             "main.lanes b0: vbinary takes no operation on lanes of f32\n"
             "main.lanes b0: vselect takes one operand after its mask and "
             "value\n"
             "main.lanes b0: vshuffle names 3 lanes of a simd struct of 4\n"
             "main.lanes b0: vshuffle names a lane that is not a constant "
             "index\n"
             "main.flags b0: flag reads a flag of a temporary into an i8\n"
             "main.flags b0: flag does not follow its operation\n"
             "main.halves b0: hext gives f32, not f64\n"
             "main.halves b0: htrunc gives i16, not i32\n"
             "main.field b0: bitload names a field that is not a bitfield\n"
             "main.slot b0: call names a table that is not a class and a "
             "slot\n"
             "main.empty b1: the block does not end with a terminator\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* The forms the verifier refuses that the tests above leave: an operand
   past the temporaries after the operands of a call, a range on a void
   result, the facts of a pointer on an integer, typed accesses of a lock,
   an aggregate and a lane, the lane operations of each kind of simd
   operation, a simd operation and a bitfield that name no type of the
   module, the operand of a table slot, the ranges of a load, a slot past
   the temporaries, a branch on overflow and the reads of the flags at the
   start of a block, and a call that never returns at the end of one. */
static void verifier_sides(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_function *callee;
    struct ir_function *stop;
    struct ir_block *b0;
    struct ir_block *b1;
    struct ir_block *b2;
    struct ir_field fields[4];
    struct ir_operand args[1];
    static const uint32_t lanes[4] = {0, 1, 2, 3};
    uint32_t bits;
    uint32_t ints;
    uint32_t floats;
    uint32_t p;
    uint32_t x;
    size_t i;

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "plain";
    fields[0].type = ir_scalar(IR_I32);
    bits = ir_struct_add(&m, IR_AGG_STRUCT, "main.Plain", fields, 1, false, 0);
    for (i = 0; i < 4; i++) {
        fields[i].name = "l";
        fields[i].type = ir_scalar(IR_I32);
    }
    ints = ir_simd_add(&m, "main.I4", fields, 4);
    for (i = 0; i < 4; i++) {
        fields[i].type = ir_scalar(IR_F32);
    }
    floats = ir_simd_add(&m, "main.F4", fields, 4);
    callee = ir_function_add(&m, "main", "callee", IR_VOID, IR_NO_AGG);
    ir_param_add(callee, IR_PTR, IR_NO_AGG);
    ir_ret(callee, ir_block_add(callee), IR_VOID, ir_int_op(IR_I64, 0));
    stop = ir_extern_add(&m, "stop", IR_VOID, false);
    stop->never_returns = true;

    /* A call whose third operand is past the temporaries, with a whole
       argument after it. */
    f = ir_function_add(&m, "main", "operands", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    args[0] = ir_temp_op(f, p);
    ir_call(f, b0, IR_VOID, ir_func_op(callee), args, 1);
    b0->insts[0].c = ir_temp_op(f, p);
    b0->insts[0].c.as.temp = 99;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A range on a void result, an owning integer and an integer that is
       dereferenceable. */
    f = ir_function_add(&m, "main", "facts", IR_VOID, IR_NO_AGG);
    f->result_range = true;
    ir_param_add(f, IR_I64, IR_NO_AGG);
    f->params[0].own = true;
    ir_param_add(f, IR_I64, IR_NO_AGG);
    f->params[1].deref_size = ir_sym_size_of(&m, ir_scalar(IR_I64));
    ir_ret(f, ir_block_add(f), IR_VOID, ir_int_op(IR_I64, 0));

    /* A slot of void, typed accesses of a lock word, of an aggregate and
       of a lane of a simd struct, and a slot past the temporaries. */
    f = ir_function_add(&m, "main", "accesses", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_slot(f, b0, ir_scalar(IR_VOID));
    ir_load(f, b0, IR_LOCK, ir_temp_op(f, p));
    ir_type_access(b0, ir_scalar(IR_I32), 0);
    ir_load(f, b0, IR_AGG, ir_temp_op(f, p));
    ir_type_access(b0, ir_scalar(IR_I32), 0);
    ir_load(f, b0, IR_F32, ir_temp_op(f, p));
    ir_type_access(b0, ir_aggregate(floats), 0);
    ir_slot(f, b0, ir_scalar(IR_I64));
    b0->insts[4].result = 99;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A lane operation that no kind takes on its lanes, and simd
       operations whose type is no simd struct of the module. */
    f = ir_function_add(&m, "main", "lanes", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_vbinary(f, b0, IR_SDIV, IR_I32, ir_temp_op(f, p), ir_temp_op(f, p),
               ir_temp_op(f, p), ints);
    ir_vunary(f, b0, IR_COPY, IR_I32, ir_temp_op(f, p), ir_temp_op(f, p),
              ints);
    ir_vreduce(f, b0, IR_FMUL, IR_F32, ir_temp_op(f, p), floats);
    ir_vreduce(f, b0, IR_MUL, IR_I32, ir_temp_op(f, p), ints);
    ir_vsplat(f, b0, IR_I32, ir_temp_op(f, p), ir_int_op(IR_I32, 1), ints);
    b0->insts[4].of = ir_scalar(IR_I32);
    ir_vsplat(f, b0, IR_I32, ir_temp_op(f, p), ir_int_op(IR_I32, 1), ints);
    b0->insts[5].of.agg = 99;
    ir_vshuffle(f, b0, IR_I32, ir_temp_op(f, p), ir_temp_op(f, p), lanes, 4,
                ints);
    b0->insts[6].args[0] = ir_temp_op(f, p);
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* Bitfield accesses of a scalar, of an aggregate the module does not
       have and of a field the struct does not have, and a call through a
       table whose operand is no global. */
    f = ir_function_add(&m, "main", "fields", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_bitload(f, b0, IR_I32, ir_temp_op(f, p), bits, 0);
    b0->insts[0].of = ir_scalar(IR_I32);
    ir_bitload(f, b0, IR_I32, ir_temp_op(f, p), 99, 0);
    ir_bitload(f, b0, IR_I32, ir_temp_op(f, p), bits, 5);
    args[0] = ir_temp_op(f, p);
    ir_call_indirect(f, b0, IR_VOID, ir_temp_op(f, p), callee, args, 1);
    b0->insts[3].c = ir_int_op(IR_I64, 0);
    b0->insts[3].field = 1;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* The ranges of a load: an upper bound alone, a bound that is no
       constant, a bound of another type, and the ranges of a void and
       of a float. */
    f = ir_function_add(&m, "main", "ranges", IR_VOID, IR_NO_AGG);
    p = ir_param_add(f, IR_PTR, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_load_range(f, b0, IR_I32, ir_temp_op(f, p), 0, 2);
    b0->insts[0].b.kind = IR_NONE;
    ir_load_range(f, b0, IR_I32, ir_temp_op(f, p), 0, 2);
    b0->insts[1].c = ir_temp_op(f, p);
    ir_load_range(f, b0, IR_I32, ir_temp_op(f, p), 0, 2);
    b0->insts[2].c = ir_int_op(IR_I64, 2);
    ir_load_range(f, b0, IR_I32, ir_temp_op(f, p), 0, 2);
    b0->insts[3].type = IR_VOID;
    b0->insts[3].b.type = IR_VOID;
    b0->insts[3].c.type = IR_VOID;
    ir_load_range(f, b0, IR_I32, ir_temp_op(f, p), 0, 2);
    b0->insts[4].type = IR_F32;
    b0->insts[4].b.type = IR_F32;
    b0->insts[4].c.type = IR_F32;
    ir_ret(f, b0, IR_VOID, ir_int_op(IR_I64, 0));

    /* A branch on overflow that starts its block, a flag that starts its
       block, a flag of a temporary that the operation before it does not
       write, in an i16, and a flag of a constant. */
    f = ir_function_add(&m, "main", "starts", IR_VOID, IR_NO_AGG);
    x = ir_param_add(f, IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    b1 = ir_block_add(f);
    b2 = ir_block_add(f);
    ir_branch_ov(f, b0, ir_temp_op(f, x), b1, b2);
    ir_flag(f, b1, IR_FLAG_CARRY, ir_temp_op(f, x));
    ir_ret(f, b1, IR_VOID, ir_int_op(IR_I64, 0));
    ir_flag_op(f, b2, IR_ADD_FL, IR_I64, ir_temp_op(f, x), ir_temp_op(f, x),
               ir_int_op(IR_I8, 0));
    ir_flag(f, b2, IR_FLAG_CARRY, ir_temp_op(f, x));
    b2->insts[1].type = IR_I16;
    ir_flag(f, b2, IR_FLAG_CARRY, ir_int_op(IR_I64, 0));
    ir_ret(f, b2, IR_VOID, ir_int_op(IR_I64, 0));

    /* A call that never returns at the end of its block. */
    f = ir_function_add(&m, "main", "last", IR_VOID, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_call(f, b0, IR_VOID, ir_func_op(stop), NULL, 0);

    verified(&m,
             "main.operands b0: call uses %99, which does not exist\n"
             "main.facts: the result is void and has a range\n"
             "main.facts: parameter 0 is i64 and has a fact of a pointer\n"
             "main.facts: parameter 1 is dereferenceable and may be none\n"
             "main.facts: parameter 1 is i64 and has a fact of a pointer\n"
             "main.accesses b0: slot names a type that does not exist\n"
             "main.accesses b0: load of lock has a type\n"
             "main.accesses b0: load of agg has a type\n"
             "main.accesses b0: load has the type of a field of main.F4, "
             "which is no struct\n"
             "main.accesses b0: slot writes %99, which does not exist\n"
             "main.lanes b0: vbinary takes no sdiv on lanes of i32\n"
             "main.lanes b0: vunary takes no copy on lanes of i32\n"
             "main.lanes b0: vreduce takes no fmul on lanes of f32\n"
             "main.lanes b0: vreduce takes no mul on lanes of i32\n"
             "main.lanes b0: vsplat names a type that is not a simd struct\n"
             "main.lanes b0: vsplat names a type that is not a simd struct\n"
             "main.lanes b0: vshuffle names a lane that is not a constant "
             "index\n"
             "main.fields b0: bitload names a field that is not a bitfield\n"
             "main.fields b0: bitload names a field that is not a bitfield\n"
             "main.fields b0: bitload names a field that is not a bitfield\n"
             "main.fields b0: call names a table that is not a class and a "
             "slot\n"
             "main.ranges b0: load of i32 has a range of another type\n"
             "main.ranges b0: load of i32 has a range of another type\n"
             "main.ranges b0: load of i32 has a range of another type\n"
             "main.ranges b0: load of void has a range of another type\n"
             "main.ranges b0: load of f32 has a range of another type\n"
             "main.starts b0: branchov does not follow its operation\n"
             "main.starts b1: flag does not follow its operation\n"
             "main.starts b2: flag reads a flag of a temporary into an i8\n"
             "main.starts b2: flag does not follow its operation\n"
             "main.starts b2: flag reads a flag of a temporary into an i8\n"
             "main.starts b2: flag does not follow its operation\n"
             "main.last b0: stop never returns, and the block goes on after "
             "its call\n"
             "main.last b0: the block does not end with a terminator\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A class record names a global, a function, an aggregate or a field of
   the module in every part: the descriptors, the tables and the init,
   its aggregate, the aggregate and field of each subtable, and the
   descriptor of each `inject` and `provides` entry. One class gets each
   wrong part and the others are whole, the last after the wrong ones. An
   init function in a module of no functions is past the list. */
static void class_records(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_class *c;
    struct ir_field fields[1];
    uint32_t agg;
    uint32_t g;
    static const uint8_t zero[8] = {0};

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "x";
    fields[0].type = ir_scalar(IR_I64);
    agg = ir_struct_add(&m, IR_AGG_STRUCT, "main.Shape", fields, 1, false, 0);
    g = ir_global_add(&m, "main", "descriptor", zero, sizeof zero, 8)->index;

    c = ir_class_add(&m, "main", "Whole");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g, g, agg, 0);
    ir_class_inject(&m, c, "main.Log", "log", g, false);
    ir_class_provides(&m, c, "main.Log", g);

    c = ir_class_add(&m, "main", "Shapeless");
    c->descriptor = g;
    c->base = g;

    c = ir_class_add(&m, "main", "SubAggregate");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g, g, agg + 1, 0);

    c = ir_class_add(&m, "main", "SubField");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g, g, agg, 1);

    c = ir_class_add(&m, "main", "Injected");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_inject(&m, c, "main.Log", "log", g + 1, false);

    c = ir_class_add(&m, "main", "Provided");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_provides(&m, c, "main.Log", g + 1);

    c = ir_class_add(&m, "main", "Baseless");
    c->descriptor = g;
    c->base = g + 1;
    c->agg = agg;

    c = ir_class_add(&m, "main", "Tableless");
    c->descriptor = g;
    c->base = g;
    c->table = g + 1;
    c->agg = agg;

    c = ir_class_add(&m, "main", "Uninitialized");
    c->descriptor = g;
    c->base = g;
    c->init = 0;
    c->agg = agg;

    c = ir_class_add(&m, "main", "SubInterface");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g + 1, g, agg, 0);

    c = ir_class_add(&m, "main", "SubTable");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g, g + 1, agg, 0);

    c = ir_class_add(&m, "main", "Later");
    c->descriptor = g;
    c->base = g;
    c->agg = agg;

    verified(&m,
             "class main.Shapeless names what the module does not hold\n"
             "class main.SubAggregate names what the module does not "
             "hold\n"
             "class main.SubField names what the module does not hold\n"
             "class main.Injected names what the module does not hold\n"
             "class main.Provided names what the module does not hold\n"
             "class main.Baseless names what the module does not hold\n"
             "class main.Tableless names what the module does not hold\n"
             "class main.Uninitialized names what the module does not "
             "hold\n"
             "class main.SubInterface names what the module does not "
             "hold\n"
             "class main.SubTable names what the module does not hold\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A class record prints every flag and every list it holds: here the
   flag `required`, a subtable, an `inject final` field and a `provides`
   entry. */
static void class_printed(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_class *c;
    struct ir_field fields[1];
    uint32_t agg;
    uint32_t g;
    static const uint8_t zero[8] = {0};

    ir_module_init(&m, &arena, "main");
    memset(fields, 0, sizeof fields);
    fields[0].name = "x";
    fields[0].type = ir_scalar(IR_I64);
    agg = ir_struct_add(&m, IR_AGG_STRUCT, "main.Shape", fields, 1, false, 0);
    g = ir_global_add(&m, "main", "descriptor", zero, sizeof zero, 8)->index;
    c = ir_class_add(&m, "main", "Whole");
    c->flags = IR_CLASS_REQUIRED;
    c->descriptor = g;
    c->base = g;
    c->agg = agg;
    ir_class_subtable(c, g, g, agg, 0);
    ir_class_inject(&m, c, "main.Log", "log", g, true);
    ir_class_provides(&m, c, "main.Log", g);
    printed(&m, "type main.Shape = struct { x: i64 }\n"
                "global main.descriptor size 8 align 8 bytes 00 00 00 00 00 "
                "00 00 00\n"
                "class main.Whole required descriptor @main.descriptor base "
                "@main.descriptor implements @main.descriptor in "
                "@main.descriptor inject final log main.Log by "
                "@main.descriptor provides main.Log by @main.descriptor\n");
    verified(&m, "");
    ir_module_free(&m);
    arena_free(&arena);
}

/* A global of the runtime and a function of a library have no module.
   The printer and the verifier write the name alone, where they once
   passed the NULL module to %s. */
static void no_module(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *f;
    struct ir_block *b0;
    static const uint8_t zero[8] = {0};

    ir_module_init(&m, &arena, "main");
    ir_global_add(&m, NULL, "anti_rt_slots", zero, sizeof zero, 8);
    printed(&m, "global anti_rt_slots size 8 align 8 bytes 00 00 00 00 00 "
                "00 00 00\n");
    f = ir_function_add(&m, NULL, "f", IR_I64, IR_NO_AGG);
    b0 = ir_block_add(f);
    ir_ret(f, b0, IR_I32, ir_int_op(IR_I32, 0));
    verified(&m, "f b0: ret i32 in a function that returns i64\n");
    ir_module_free(&m);
    arena_free(&arena);
}

/* The main of a program is the function main that the object of its
   module defines. A main of another module, a declared one and a C
   function main are not, and neither is a function main that the object
   of another module defines. */
static void main_of(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *own;
    struct ir_function *other;
    struct ir_function *c;
    struct ir_function *helper;
    struct ir_function *declared;
    struct ir_function *made;

    ir_module_init(&m, &arena, "app");
    own = ir_function_add(&m, "app", "main", IR_I32, IR_NO_AGG);
    other = ir_function_add(&m, "lib", "main", IR_I32, IR_NO_AGG);
    c = ir_function_add(&m, NULL, "main", IR_I32, IR_NO_AGG);
    helper = ir_function_add(&m, "app", "helper", IR_I32, IR_NO_AGG);
    declared = ir_function_add(&m, "app", "main", IR_I32, IR_NO_AGG);
    declared->is_extern = true;
    made = ir_function_add(&m, "lib", "main", IR_I32, IR_NO_AGG);
    made->unit = "app";
    CHECK(ir_is_main_of(own, "app"));
    CHECK(!ir_is_main_of(other, "app"));
    CHECK(ir_is_main_of(other, "lib"));
    CHECK(!ir_is_main_of(c, "app"));
    CHECK(!ir_is_main_of(helper, "app"));
    CHECK(!ir_is_main_of(declared, "app"));
    CHECK(ir_is_main_of(made, "app"));
    CHECK(!ir_is_main_of(made, "lib"));
    ir_module_free(&m);
    arena_free(&arena);
}

/* Two constants are equal when both are missing, or when they have one
   kind, one scalar type and one value. A missing constant equals no
   other, an integer of i32 no integer of i64, and the address of a
   function or a global names one function or one global. Aggregates of
   one type compare their items, and of two lengths are unequal. Lowering
   compares the aggregate constants of a module alone, whose items hold no
   function and whose type fixes their count. */
static void compared_constants(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_vtype type = {IR_AGG, 0};
    struct ir_const *a;
    struct ir_const *b;
    struct ir_const f = {0};
    struct ir_const g = {0};
    struct ir_operand global = {0};

    ir_module_init(&m, &arena, "main");
    a = ir_const_int(&m, IR_I32, 7);
    b = ir_const_int(&m, IR_I64, 7);
    CHECK(ir_const_equal(NULL, NULL));
    CHECK(!ir_const_equal(a, NULL));
    CHECK(!ir_const_equal(NULL, a));
    CHECK(!ir_const_equal(a, b));
    f.kind = IR_CONST_FUNC;
    f.scalar = IR_PTR;
    f.global = 2;
    g = f;
    CHECK(ir_const_equal(&f, &g));
    g.global = 3;
    CHECK(!ir_const_equal(&f, &g));
    a = ir_const_agg(&m, type, 1);
    a->items[0] = f;
    b = ir_const_agg(&m, type, 2);
    b->items[0] = f;
    b->items[1] = f;
    CHECK(!ir_const_equal(a, b));
    b->item_count = 1;
    CHECK(ir_const_equal(a, b));
    global.kind = IR_GLOBAL;
    CHECK(!ir_same_scalar(&global, &global));
    ir_module_free(&m);
    arena_free(&arena);
}

/* A function or a datum belongs to the object of its unit, the module
   that made it, or without one to the object of its own module. One of
   no module and no unit belongs to none, and a function of no module is
   no start of the patterns of a module. Lowering gives every function it
   defines the path of its module. */
static void units_of_names(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *start;
    struct ir_function *loose;

    CHECK(ir_in_unit("lib", "app", "app"));
    CHECK(!ir_in_unit("app", "lib", "app"));
    CHECK(ir_in_unit("app", NULL, "app"));
    CHECK(!ir_in_unit(NULL, NULL, "app"));
    ir_module_init(&m, &arena, "app");
    start = ir_function_add(&m, "app", IR_PATTERNS_START, IR_VOID, IR_NO_AGG);
    loose = ir_function_add(&m, NULL, IR_PATTERNS_START, IR_VOID, IR_NO_AGG);
    CHECK(ir_is_patterns_start(start));
    CHECK(!ir_is_patterns_start(loose));
    ir_module_free(&m);
    arena_free(&arena);
}

/* A read of a table is noted once per class, slot and function, and a
   write once per class and the class it was laid out against. A read of
   another function at the same slot and a write against a class of
   another module are records of their own. Lowering reads one function
   at each slot of a class. */
static void table_records(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct ir_table_slot slot = {"add", 2, "fn(self, int)"};

    ir_module_init(&m, &arena, "app");
    ir_table_read_add(&m, "lib", "Shape", "area", 1, 3, "fn(self) -> int");
    ir_table_read_add(&m, "lib", "Shape", "area", 1, 3, "fn(self) -> int");
    CHECK(m.table_read_count == 1);
    ir_table_read_add(&m, "lib", "Shape", "edge", 1, 3, "fn(self) -> int");
    CHECK(m.table_read_count == 2);
    ir_table_write_add(&m, "app.Dog", "animal", "Animal", &slot, 1);
    ir_table_write_add(&m, "app.Dog", "animal", "Animal", &slot, 1);
    CHECK(m.table_write_count == 1);
    ir_table_write_add(&m, "app.Dog", "tally", "Animal", &slot, 1);
    CHECK(m.table_write_count == 2);
    ir_module_free(&m);
    arena_free(&arena);
}

void test_ir(void)
{
    constants();
    out_of_range();
    indirect_arguments();
    variadic_aggregate();
    unassigned();
    scale();
    loop();
    memory();
    function_reloc();
    positions();
    symbolic();
    verifier();
    class_records();
    class_printed();
    never_returns();
    table_accesses();
    param_facts();
    arith_facts();
    type_accesses();
    refused_forms();
    verifier_sides();
    no_module();
    main_of();
    compared_constants();
    units_of_names();
    table_records();
}
