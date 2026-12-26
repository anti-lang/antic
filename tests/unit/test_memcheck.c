/* The checks of AddressSanitizer of src/antic/memcheck.c: the targets
   whose runtime archive has them, the declarations a module takes, and a
   check before each load and store that reaches outside the frame. */

#include <string.h>

#include "../binary_stdio.h"
#include "check.h"
#include "pipeline.h"
#include "layout.h"
#include "memcheck.h"
#include "target.h"

/* Lower source, declare the checks for target t as the module that
   links when links is set, lay out each function and put the checks in.
   out receives the IR. */
static void checked_ir(const char *source, enum target t, bool links,
                       struct text *out)
{
    struct lowered l;
    struct layouts layouts;
    char error[160] = "";
    size_t i;

    lowered_run(&l, source);
    if (l.ok) {
        memcheck_declare(&l.ir, "main", links, t);
        CHECK(layout_init(&layouts, t, &l.ir, error, sizeof error));
        CHECK_STR(error, "");
        for (i = 0; i < l.ir.function_count; i++) {
            struct ir_function *f = l.ir.functions[i];
            bool resolved = false;
            CHECK(layout_resolve(&layouts, f, &resolved));
            if (!f->is_extern) {
                memcheck_function(&l.ir, f, &layouts);
            }
        }
        layout_free(&layouts);
        ir_print_own(out, &l.ir);
    }
    lowered_release(&l);
}

/* Count a failure unless text holds line. */
static void holds(const struct text *text, const char *line)
{
    if (strstr(text_cstr(text), line) == NULL) {
        check_failures++;
        fprintf(stderr, "no `%s` in\n%s", line, text_cstr(text));
    }
}

/* Count a failure when text holds line. */
static void lacks(const struct text *text, const char *line)
{
    if (strstr(text_cstr(text), line) != NULL) {
        check_failures++;
        fprintf(stderr, "`%s` in\n%s", line, text_cstr(text));
    }
}

/* An atomic operation is a call of the runtime, whose C carries no check,
   and one of a variable in the frame needs none. */
static void atomics(void)
{
    static const char source[] =
        "extern fn anti_rt_atomic_load(address: ?*byte, width: int) -> int;\n"
        "extern fn anti_rt_atomic_add(address: ?*byte, width: int, v: int)"
        " -> int;\n"
        "fn f(p: *byte) -> int { return anti_rt_atomic_load(p, 4); }\n"
        "fn g(p: *byte) -> int { return anti_rt_atomic_add(p, 8, 1); }\n"
        "fn h() -> int {\n"
        "    let n = 1;\n"
        "    return anti_rt_atomic_load(&n as *byte, 8);\n"
        "}\n";
    struct text out = {0};

    checked_ir(source, TARGET_MACOS_ARM64, false, &out);
    holds(&out, "call void @__asan_loadN(%0, 4)");
    holds(&out, "call void @__asan_storeN(%0, 8)");
    lacks(&out, "@__asan_loadN(%0, 8)");
    text_free(&out);
}

/* A call and a `return` copy an aggregate from its address, so each takes a
   check of all its bytes, and one of a value in the frame takes none. T1720
   of docs/audit/tests-findings.md. [B-7] */
static void aggregates(void)
{
    static const char source[] =
        "struct Three { a: int, b: int, c: int, }\n"
        "extern fn take(n: int, t: Three, u: Three);\n"
        "fn f(p: *Three, q: *Three) { take(1, *p, *q); }\n"
        "fn g(p: *Three) -> Three { return *p; }\n"
        "fn h() -> Three {\n"
        "    let t = Three { a: 1, b: 2, c: 3 };\n"
        "    take(1, t, t);\n"
        "    return t;\n"
        "}\n";
    struct text out = {0};

    checked_ir(source, TARGET_MACOS_ARM64, false, &out);
    holds(&out, "    call void @__asan_loadN(%0, 24)\n"
                "    call void @__asan_loadN(%1, 24)\n"
                "    call void @take(1, %0, %1)\n");
    holds(&out, "    call void @__asan_loadN(%0, 24)\n"
                "    ret");
    lacks(&out, "@__asan_loadN(%2, 24)");
    text_free(&out);
}

/* The address of an aggregate parameter and of an aggregate result of a call
   is one of the frame, so a read there takes no check, and neither does a
   second copy of the value. [B-7] */
static void own_copies(enum target t)
{
    static const char parameter[] =
        "struct Three { a: int, b: int, c: int, }\n"
        "extern fn take(t: Three);\n"
        "fn f(t: Three) -> int { take(t); return t.b; }\n";
    static const char result[] =
        "struct Three { a: int, b: int, c: int, }\n"
        "extern fn give() -> Three;\n"
        "extern fn take(t: Three);\n"
        "fn f() -> int { take(give()); return give().b; }\n"
        "fn g(make: fn() -> Three) -> Three { return make(); }\n";
    struct text out = {0};

    checked_ir(parameter, t, false, &out);
    holds(&out, "call void @take(");
    lacks(&out, "call void @" MEMCHECK_LOAD);
    text_free(&out);
    checked_ir(result, t, false, &out);
    holds(&out, "call void @take(");
    lacks(&out, "call void @" MEMCHECK_LOAD "(%0, 24)");
    lacks(&out, ", 24)\n");
    text_free(&out);
}

/* The addresses of f(t: Three, p: ptr), made by hand: a load through t and
   one through p, then a copy of p into t where agg is set and one of a slot
   into p otherwise. A temporary with an address from outside the frame on one
   path keeps its check. [B-7] */
static void other_address(bool agg, const char *check)
{
    static const struct ir_field fields[] = {
        {"a", {IR_I64, IR_NO_AGG}, 0, IR_EXT_NONE}};
    struct arena arena = {0};
    struct ir_module m;
    struct layouts layouts;
    char error[160] = "";
    struct ir_function *f;
    struct ir_block *b;
    struct ir_operand t;
    struct ir_operand p;
    struct ir_operand slot;
    struct ir_operand none = {IR_NONE, IR_VOID, {0}};
    struct text out = {0};
    uint32_t three;

    ir_module_init(&m, &arena, "main");
    three = ir_struct_add(&m, IR_AGG_STRUCT, "Three", fields, 1, false, 0);
    memcheck_declare(&m, "main", false, TARGET_MACOS_ARM64);
    f = ir_function_add(&m, "main", "f", IR_VOID, IR_NO_AGG);
    t = ir_temp_op(f, ir_param_add(f, IR_AGG, three));
    p = ir_temp_op(f, ir_param_add(f, IR_PTR, IR_NO_AGG));
    b = ir_block_add(f);
    slot = ir_temp_op(f, ir_slot(f, b, ir_scalar(IR_I64)));
    ir_load(f, b, IR_I64, agg ? t : p);
    if (agg) {
        ir_assign(f, b, t.as.temp, p);
    } else {
        ir_assign(f, b, p.as.temp, slot);
    }
    ir_ret(f, b, IR_VOID, none);
    CHECK(layout_init(&layouts, TARGET_MACOS_ARM64, &m, error, sizeof error));
    memcheck_function(&m, f, &layouts);
    ir_print_own(&out, &m);
    holds(&out, check);
    text_free(&out);
    layout_free(&layouts);
    ir_module_free(&m);
    arena_free(&arena);
}

void test_memcheck(void)
{
    static const char source[] = "fn f(p: *int) -> int {\n"
                                 "    let n = 1;\n"
                                 "    *p = n;\n"
                                 "    return *p;\n"
                                 "}\n";
    struct text out = {0};

    /* compiler-rt builds no runtime of AddressSanitizer for Windows on
       ARM64. */
    CHECK(memcheck_available(TARGET_MACOS_ARM64));
    CHECK(memcheck_available(TARGET_LINUX_X86_64));
    CHECK(memcheck_available(TARGET_WINDOWS_X86_64));
    CHECK(!memcheck_available(TARGET_WINDOWS_ARM64));

    /* The store and the load through p take a check of their 8 bytes. The
       slot of n stands in the frame and takes none. A module that does
       not link gets neither the options hook nor the marking. */
    checked_ir(source, TARGET_LINUX_X86_64, false, &out);
    holds(&out, "extern fn " MEMCHECK_LOAD "(ptr, i64)\n");
    holds(&out, "extern fn " MEMCHECK_STORE "(ptr, i64)\n");
    holds(&out, "    call void @" MEMCHECK_STORE "(%0, 8)\n");
    holds(&out, "    call void @" MEMCHECK_LOAD "(%0, 8)\n");
    lacks(&out, "    call ptr @" MEMCHECK_FREE);
    lacks(&out, MEMCHECK_OPTIONS_HOOK);
    lacks(&out, MEMCHECK_KEPT);
    lacks(&out, MEMCHECK_FOUND);
    text_free(&out);

    /* The `free` of a `delete` takes the check of its address right before
       it. */
    checked_ir("fn g(p: *int) { delete(p); }\n", TARGET_LINUX_X86_64, false,
               &out);
    holds(&out, "extern fn " MEMCHECK_FREE "(ptr) -> ptr\n");
    holds(&out, "    call ptr @" MEMCHECK_FREE "(%0)\n"
                "    call void @free(%0)\n");
    text_free(&out);
    checked_ir("fn g(s: str) { delete(s); }\n", TARGET_LINUX_X86_64, false,
               &out);
    holds(&out, "    call ptr @" MEMCHECK_FREE "(");
    text_free(&out);

    /* The module that links gets the hook and the marking on Linux, and
       neither on Windows, whose runtime has no leak check. */
    checked_ir(source, TARGET_LINUX_X86_64, true, &out);
    holds(&out, MEMCHECK_OPTIONS_HOOK);
    holds(&out, "extern fn " MEMCHECK_IGNORE "(ptr)\n");
    holds(&out, MEMCHECK_KEPT);
    holds(&out, "extern fn " MEMCHECK_LEAKS "() -> i32\n");
    holds(&out, MEMCHECK_FOUND);
    text_free(&out);
    checked_ir(source, TARGET_WINDOWS_X86_64, true, &out);
    lacks(&out, MEMCHECK_OPTIONS_HOOK);
    lacks(&out, MEMCHECK_KEPT);
    lacks(&out, MEMCHECK_FOUND);
    text_free(&out);
    atomics();
    aggregates();
    own_copies(TARGET_MACOS_ARM64);
    own_copies(TARGET_LINUX_X86_64);
    own_copies(TARGET_LINUX_ARM64);
    own_copies(TARGET_WINDOWS_X86_64);
    other_address(true, "call void @" MEMCHECK_LOAD "(%0, 8)\n");
    other_address(false, "call void @" MEMCHECK_LOAD "(%1, 8)\n");
}
