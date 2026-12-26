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
}
