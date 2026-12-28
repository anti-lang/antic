/* The library file written, read back and damaged, the imports across
   modules and the module paths. */

#include "../binary_stdio.h"
#include <stdlib.h>
#include "check.h"
#include "alloc.h"
#include "pipeline.h"
#include "antl.h"
#include "modpath.h"
#include "../../src/antic/platform.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "files.h"
#include "ir.h"
#include "lexer.h"
#include "lower.h"
#include "parser.h"
#include "sema.h"
#include "types.h"

/* What the damage of build_damaged changes: the interface it writes, and
   the memory pool of its compilation for what the damage adds. */
struct damaged {
    struct interface *written;
    struct arena *arena;
};

/* Compile a library and add its interface to the compilation. */
static void library(struct compilation *s, const char *name,
                    const char *source)
{
    struct interface *iface = arena_alloc(&s->arena, sizeof *iface);
    bool ok;
    struct module *module = compilation_check(s, name, source, &ok);

    if (!ok) {
        check_failures++;
        fprintf(stderr, "library %s does not check:\n", name);
        print_diagnostics(&s->diags, source);
        return;
    }
    sema_interface(module, name, &s->arena, iface);
    compilation_add(s, iface);
}

static const char geometry[] =
    "pub struct Rect { w: int, h: int }\n"
    "struct Private { x: int }\n"
    "pub const SIDES: int = 4;\n"
    "pub extern fn putchar(c: i32) -> i32;\n"
    "pub fn area(w: int, h: int) -> int {\n"
    "    return w * h;\n"
    "}\n"
    "pub fn make() -> ?*Rect {\n"
    "    return alloc Rect { w: 0, h: 0 };\n"
    "}\n"
    "pub fn release(r: *Rect) {\n"
    "    delete(r);\n"
    "}\n"
    "fn hidden() -> int {\n"
    "    return 1;\n"
    "}\n";

static void geometry_accepts(const char *source)
{
    struct compilation s;
    bool ok;

    compilation_open(&s);
    library(&s, "geometry", geometry);
    compilation_check(&s, "main", source, &ok);
    expect_accepted(ok, &s.diags, source);
    compilation_close(&s);
}

static void geometry_rejects(const char *source, int line, int column,
                                      const char *message)
{
    struct compilation s;
    bool ok;

    compilation_open(&s);
    library(&s, "geometry", geometry);
    compilation_check(&s, "main", source, &ok);
    expect_refused(ok, &s.diags, source, line, column, message);
    compilation_close(&s);
}

static void imports(void)
{
    geometry_accepts("import geometry as g;\n"
                     "const TWICE: int = g.SIDES * 2;\n"
                     "fn main() -> int {\n"
                     "    let r = g.make() else { return 1; };\n"
                     "    let v = g.Rect { w: 1, h: TWICE };\n"
                     "    g.release(r);\n"
                     "    g.putchar(65);\n"
                     "    return g.area(v.w, v.h);\n"
                     "}\n");
    geometry_rejects("import geometry;\nfn f() -> int {\n    return geometry.hidden();\n}\n",
                     3, 12, "`geometry` has no public item `hidden`");
    geometry_rejects("import geometry;\nfn f(p: *geometry.Private) {}\n", 2, 10,
                     "`geometry` has no public type `Private`");
    geometry_rejects("import geometry;\nfn f() {\n    let m = geometry;\n}\n", 3, 13,
                     "`geometry` is a module, not a value");
    geometry_rejects("import geometry;\nfn f() {\n    let t = geometry.Rect;\n}\n", 3, 13,
                     "`geometry.Rect` is a type, not a value");
    geometry_rejects("import geometry;\nfn geometry() {}\n", 2, 4,
                     "`geometry` is already declared");
    geometry_rejects("import main;\n", 1, 8, "`main` cannot import itself");
    geometry_rejects("import shapes;\n", 1, 8, "cannot find module `shapes`");
    /* A method comes from the module that declares the struct. */
    geometry_rejects("import geometry;\n"
                     "fn area(r: *geometry.Rect) -> int {\n    return r.area();\n}\n",
                     3, 12, "`Rect` has no function `area`");
}

/* Sixteen damaged libraries that each import all the others. The search
   for a cycle went down every path to the depth of the library count,
   15^16 of them. */
static void damaged_imports(void)
{
    enum { COUNT = 16 };
    static char names[COUNT][4];
    static const char *imports[COUNT][COUNT - 1];
    static struct interface libs[COUNT];
    static const char source[] = "import l0;\n";
    struct compilation s;
    bool ok;
    size_t i;
    size_t j;

    for (i = 0; i < COUNT; i++) {
        snprintf(names[i], sizeof names[i], "l%zu", i);
    }
    for (i = 0; i < COUNT; i++) {
        size_t n = 0;
        for (j = 0; j < COUNT; j++) {
            if (j != i) {
                imports[i][n++] = names[j];
            }
        }
        memset(&libs[i], 0, sizeof libs[i]);
        libs[i].module = names[i];
        libs[i].imports = imports[i];
        libs[i].import_count = n;
    }
    compilation_open(&s);
    for (i = 0; i < COUNT; i++) {
        compilation_add(&s, &libs[i]);
    }
    compilation_check(&s, "main", source, &ok);
    CHECK(ok);
    compilation_close(&s);
}

static void cycles(void)
{
    struct compilation s;
    bool ok;

    /* c was built against an earlier main, and b against c. */
    compilation_open(&s);
    library(&s, "main", "pub fn g() {}\n");
    library(&s, "c", "import main;\npub fn h() {}\n");
    library(&s, "b", "import c;\npub fn f() {}\n");
    s.libraries[0] = s.libraries[1];
    s.libraries[1] = s.libraries[2];
    s.library_count = 2;
    compilation_check(&s, "main", "import b;\n", &ok);
    CHECK(!ok);
    CHECK(s.diags.count == 1);
    if (s.diags.count == 1) {
        CHECK(s.diags.items[0].line == 1 && s.diags.items[0].column == 8);
        CHECK_STR(s.diags.items[0].message,
                  "`b` depends on `main`, so the import forms a cycle");
    }
    compilation_close(&s);
    damaged_imports();
}

/* A compilation holds COMPILATION_MODULES modules. One more counts a
   failure, is refused and leaves the arrays of the compilation alone. */
static void compilation_bound(void)
{
    struct compilation s;
    int failures;
    bool ok = false;
    size_t i;

    compilation_open(&s);
    for (i = 0; i < COMPILATION_MODULES; i++) {
        compilation_check(&s, "main", "fn f() {}\n", &ok);
        CHECK(ok);
    }
    failures = check_failures;
    CHECK(compilation_check(&s, "main", "fn f() {}\n", &ok) == NULL);
    CHECK(!ok);
    CHECK(check_failures == failures + 1);
    check_failures = failures;
    compilation_close(&s);
}

static void lowers_imports(void)
{
    struct compilation s;
    struct ir_module ir;
    struct text out = {0};
    struct text errors = {0};
    struct module *module;
    bool ok;
    const char *source = "import geometry;\n"
                         "fn main() -> int {\n"
                         "    let r = geometry.make() else { return 1; };\n"
                         "    geometry.release(r);\n"
                         "    geometry.putchar(10);\n"
                         "    return geometry.area(geometry.SIDES, 2);\n"
                         "}\n";

    compilation_open(&s);
    library(&s, "geometry", geometry);
    module = compilation_check(&s, "main", source, &ok);
    CHECK(ok);
    ir_module_init(&ir, &s.arena, "main");
    if (ok) {
        lower_module(module, "main", &ir, false);
    }
    ir_print(&out, &ir);
    CHECK_STR(text_cstr(&out),
              "type geometry.Rect = struct { w: i64, h: i64 }\n"
              "extern fn geometry.make() -> ptr\n"
              "extern fn geometry.release(ptr nonnull "
              "deref(size_of geometry.Rect))\n"
              "extern fn putchar(i32) -> i32\n"
              "extern fn geometry.area(i64, i64) -> i64\n"
              "fn main.main() -> i64 {\n"
              "b0:\n"
              "    %0 = call ptr @geometry.make()\n"
              "    %1 = copy ptr %0\n"
              "    %2 = eq i8 %1, 0\n"
              "    branch %2, b1, b2\n"
              "b1:\n"
              "    ret i64 1\n"
              "b2:\n"
              "    call void @geometry.release(%1)\n"
              "    %3 = call i32 @putchar(10)\n"
              "    %4 = call i64 @geometry.area(4, 2)\n"
              "    ret i64 %4\n"
              "}\n");
    CHECK(ir_verify(&ir, &errors));
    text_free(&out);
    text_free(&errors);
    ir_module_free(&ir);
    compilation_close(&s);
}

/* Compile a library, add its interface and write its file. damage, when
   set, changes the checked trees of its generics before the writer reads
   them, and ir_damage the IR of the module. */
static bool build_changed(struct compilation *s, const char *name,
                          const char *source,
                          void (*damage)(struct damaged *),
                          void (*ir_damage)(struct ir_module *),
                          struct text *bytes)
{
    struct interface *iface = arena_alloc(&s->arena, sizeof *iface);
    struct ir_module ir;
    struct module *module;
    bool copies = s->compile_copies;
    bool ok;

    /* The copies of the generics that the library calls stand in its file,
       as the driver writes it, and a call of one names its function. */
    s->compile_copies = true;
    module = compilation_check(s, name, source, &ok);
    s->compile_copies = copies;
    /* The generics leave the module before lowering, as in the driver. */
    if (ok) {
        sema_strip_generics(module, &s->arena);
    }
    ir_module_init(&ir, &s->arena, name);
    if (ok) {
        lower_module(module, name, &ir, false);
    }
    if (!ok) {
        check_failures++;
        fprintf(stderr, "library %s does not compile:\n", name);
        print_diagnostics(&s->diags, source);
    } else {
        sema_interface(module, name, &s->arena, iface);
        compilation_add(s, iface);
        if (damage != NULL) {
            struct damaged d = {iface, &s->arena};
            damage(&d);
        }
        if (ir_damage != NULL) {
            ir_damage(&ir);
        }
        antl_write(bytes, iface, &ir, false);
    }
    ir_module_free(&ir);
    return ok;
}

static bool build_damaged(struct compilation *s, const char *name,
                          const char *source,
                          void (*damage)(struct damaged *),
                          struct text *bytes)
{
    return build_changed(s, name, source, damage, NULL, bytes);
}

static bool build_library(struct compilation *s, const char *name,
                          const char *source, struct text *bytes)
{
    return build_damaged(s, name, source, NULL, bytes);
}

static const char scale_source[] = "pub const SCALE: u64 = 6;\n"
                                   "pub fn scale(x: u64) -> u64 {\n"
                                   "    return x * SCALE;\n"
                                   "}\n";

/* The library file of scale_source, byte by byte but for its checksum. */
static const uint8_t scale_antl[] = {
    'A', 'N', 'T', 'L', 177, 0, 0, 0,               /* magic, version */
    172, 1, 0, 0, 0, 0, 0, 0,                        /* the length */
    0, 0, 0, 0, 0, 0, 0, 0,                         /* the checksum */
    5, 0, 0, 0, 's', 'c', 'a', 'l', 'e',            /* package name */
    5, 0, 0, 0, '0', '.', '0', '.', '0',            /* package version */
    0, 0, 0, 0,                                     /* dependencies */
    0, 0, 0, 0,                                     /* license */
    0, 0, 0, 0,                                     /* license text */
    0, 0, 0, 0,                                     /* attribution */
    5, 0, 0, 0, 's', 'c', 'a', 'l', 'e',            /* module */
    0, 0, 0, 0,                                     /* imports */
    0, 0, 0, 0,                                     /* frameworks */
    0, 0, 0, 0,                                     /* module doc */
    0, 0, 0, 0,                                     /* no copies of generics */
    2, 0, 0, 0,                                     /* types */
    11,                                             /* 0: uint */
    22, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,      /* 1: fn(int) -> int */
    2, 0, 0, 0,                                     /* items */
    2, 5, 0, 0, 0, 'S', 'C', 'A', 'L', 'E', 0, 0, 0, 0, 0,
    0, 0, 0, 0,                                     /* no second name */
    0, 0, 0, 0,                                     /* no module spelled */
    0, 0, 0, 0,
    0, 6, 0, 0, 0, 0, 0, 0, 0,                      /* const SCALE = 6 */
    3, 5, 0, 0, 0, 's', 'c', 'a', 'l', 'e', 1, 0, 0, 0, 0,
    0, 0, 0, 0,                                     /* no second name */
    0, 0, 0, 0,                                     /* no module spelled */
    0, 0, 0, 0,
    1, 0, 0, 0, 'x',                                /* fn scale(x) */
    0, 0, 0, 0,                                     /* no defaults */
    0,                                              /* no facts */
    0, 0, 0, 0,                                     /* no `keep` */
    0, 0, 0, 0,                                     /* generics */
    0, 0, 0, 0,                                     /* extern symbols */
    0, 0, 0, 0,                                     /* generic bodies */
    1, 0, 0, 0,                                     /* source files */
    5, 0, 0, 0, 's', 'c', 'a', 'l', 'e',            /* the one file */
    0, 0, 0, 0,                                     /* symbolic values */
    0, 0, 0, 0,                                     /* aggregates */
    0, 0, 0, 0,                                     /* globals */
    1, 0, 0, 0,                                     /* functions */
    0, 0, 5, 0, 0, 0, 's', 'c', 'a', 'l', 'e',      /* flags, effects */
    5, 0, 0, 0, 's', 'c', 'a', 'l', 'e',            /* scale.scale */
    14, 0, 0, 0, 'f', 'n', '(', 'u', '6', '4', ')', /* its signature */
    ' ', '-', '>', ' ', 'u', '6', '4',
    4, 255, 255, 255, 255, 0,                       /* -> i64 */
    0, 0, 0, 0, 2, 0, 0, 0,                         /* file 0, line 2 */
    1, 0, 0, 0, 4, 0, 255, 255, 255, 255,           /* one i64 parameter */
    0, 255, 255, 255, 255,                          /* with no facts */
    2, 0, 0, 0, 4, 4,                               /* temporaries */
    1, 0, 0, 0,                                     /* blocks */
    0,                                              /* not an assert arm */
    2, 0, 0, 0,                                     /* instructions */
    2, 4, 3, 0, 0, 0, 1, 0, 0, 0,                   /* line 3: %1 = mul i64 */
    1, 4, 0, 0, 0, 0, 0, 0, 0, 0,                   /* %0 */
    2, 4, 6, 0, 0, 0, 0, 0, 0, 0,                   /* 6 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 255, 255, 255, 255, 0, 0, 0, 0,              /* no type, field 0 */
    0, 0, 0, 0,                                     /* no arguments */
    63, 4, 3, 0, 0, 0, 255, 255, 255, 255,          /* line 3: ret i64 */
    1, 4, 1, 0, 0, 0, 0, 0, 0, 0,                   /* %1 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 255, 255, 255, 255, 0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,                                     /* classes */
    0, 0, 0, 0,                                     /* no interface tables */
    0, 0, 0, 0,                                     /* no reads of tables */
    0, 0, 0, 0,                                     /* no writes of tables */
};

static void writes_format(void)
{
    struct compilation s;
    struct text bytes = {0};
    uint8_t expected[sizeof scale_antl];
    size_t i;

    memcpy(expected, scale_antl, sizeof expected);
    antl_seal(expected, sizeof expected);
    compilation_open(&s);
    build_library(&s, "scale", scale_source, &bytes);
    CHECK(bytes.length == sizeof scale_antl);
    for (i = 0; i < bytes.length && i < sizeof scale_antl; i++) {
        if ((uint8_t)bytes.data[i] != expected[i]) {
            check_failures++;
            fprintf(stderr, "byte %zu is %u, expected %u\n", i,
                    (uint8_t)bytes.data[i], expected[i]);
            break;
        }
    }
    /* A file starts with the magic, and a shorter or other start is no
       library file. */
    CHECK(antl_starts((const uint8_t *)bytes.data, bytes.length));
    CHECK(!antl_starts((const uint8_t *)bytes.data, 3));
    CHECK(!antl_starts((const uint8_t *)"ANTX", 4));
    text_free(&bytes);
    compilation_close(&s);
}

static const char vec_source[] = "pub struct V2 { x: int = 0, y: int = 0 }\n"
                                 "struct Hidden { v: V2, next: ?*Hidden }\n"
                                 "pub const ORIGIN: V2 = V2 { x: 0, y: 0 };\n"
                                 "pub const NAME: str = \"vec\";\n"
                                 "pub const HALF: f64 = 0.5;\n"
                                 "pub fn make() -> ?*V2 {\n"
                                 "    return (alloc [1]V2).ptr;\n"
                                 "}\n"
                                 "pub fn hidden() -> ?*Hidden {\n"
                                 "    return none;\n"
                                 "}\n";

static const char shapes_source[] = "import vec;\n"
                                    "pub struct Box { corner: vec.V2 }\n"
                                    "pub fn make() -> ?*vec.V2 {\n"
                                    "    return vec.make();\n"
                                    "}\n";

/* Write a library, read it into a new session and write it again. */
static void round_trip(void)
{
    struct compilation a;
    struct compilation b;
    struct text first = {0};
    struct text second = {0};
    struct text ir_a = {0};
    struct text ir_b = {0};
    struct ir_module program;
    struct interface *vec;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "vec", vec_source, &first);

    compilation_open(&b);
    ir_module_init(&program, &b.arena, "vec");
    vec = compilation_read(&b, (const uint8_t *)first.data, first.length,
                           &program, error, sizeof error);
    CHECK_STR(error, "");
    CHECK(vec != NULL);
    if (vec != NULL) {
        antl_write(&second, vec, &program, false);
        CHECK(first.length == second.length &&
              memcmp(first.data, second.data, first.length) == 0);
        CHECK_STR(vec->module, "vec");
        CHECK(vec->item_count == 6);
        ir_print_own(&ir_b, &program);
        CHECK_STR(text_cstr(&ir_b),
                  "type vec.V2 = struct { x: i64, y: i64 }\n"
                  "type [2]anti.rt.Field = array 2 of anti.rt.Field\n"
                  "type vec.Hidden = struct { v: vec.V2, next: ptr }\n"
                  "type []vec.V2 = struct { ptr: ptr, len: i64 }\n"
                  "extern fn anti_rt_check_failed(ptr, i64, i32, i64, i64) "
                  "-> never\n"
                  "extern fn anti_rt_alloc_aligned(i64, i64, i64, i64) -> "
                  "ptr allocates\n"
                  "global vec.V2.descriptor anti.rt.Descriptor { @vec.1, "
                  "i64 2, ptr 0, size_of vec.V2, i64 0, ptr 0, i64 2, "
                  "@vec.V2.fields, i64 0, ptr 0 }\n"
                  "global vec.1 size 3 align 1 bytes 56 32 00\n"
                  "global vec.2 size 2 align 1 bytes 78 00\n"
                  "global vec.3 size 2 align 1 bytes 79 00\n"
                  "global vec.V2.fields [2]anti.rt.Field { anti.rt.Field { "
                  "@vec.2, i64 1, offset_of vec.V2.x, i64 6, i64 0, ptr 0 "
                  "}, anti.rt.Field { @vec.3, i64 1, offset_of vec.V2.y, "
                  "i64 6, i64 0, ptr 0 } }\n"
                  "global vec.6 size 7 align 1 bytes 76 65 63 2e 56 32 00\n"
                  "global vec.Hidden.descriptor anti.rt.Descriptor { "
                  "@vec.10, i64 6, ptr 0, size_of vec.Hidden, i64 0, ptr 0, "
                  "i64 2, @vec.Hidden.fields, i64 0, ptr 0 }\n"
                  "global vec.10 size 7 align 1 bytes 48 69 64 64 65 6e 00\n"
                  "global vec.11 size 2 align 1 bytes 76 00\n"
                  "global vec.12 size 5 align 1 bytes 6e 65 78 74 00\n"
                  "global vec.Hidden.fields [2]anti.rt.Field { "
                  "anti.rt.Field { @vec.11, i64 1, offset_of vec.Hidden.v, "
                  "i64 21, i64 0, @vec.V2.descriptor }, anti.rt.Field { "
                  "@vec.12, i64 4, offset_of vec.Hidden.next, i64 5393, i64 "
                  "0, @vec.Hidden.descriptor } }\n"
                  "global vec.15 size 11 align 1 bytes 76 65 63 2e 48 69 64 "
                  "64 65 6e 00\n"
                  "fn vec.make() -> ptr {\n"
                  "b0:\n"
                  "    %0 = slot []vec.V2\n"
                  "    %1 = sge i8 1, 0\n"
                  "    branch %1, b2, b1\n"
                  "b1:\n"
                  "    %2 = addr @vec.18\n"
                  "    call void @anti_rt_check_failed(%2, 32, 2, 1, 0)\n"
                  "    unreachable\n"
                  "b2:\n"
                  "    %3 = call ptr @anti_rt_alloc_aligned(1, size_of "
                  "vec.V2, 16, 1)\n"
                  "    store ptr %3, %0\n"
                  "    %4 = ptradd %0, offset_of []vec.V2.len\n"
                  "    store i64 1, %4\n"
                  "    %5 = load ptr %0 !type ptr\n"
                  "    ret ptr %5\n"
                  "}\n"
                  "fn vec.hidden() -> ptr {\n"
                  "b0:\n"
                  "    ret ptr 0\n"
                  "}\n");
    }
    text_free(&first);
    text_free(&second);
    text_free(&ir_a);
    text_free(&ir_b);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A library whose symbolic values and aggregates were made interleaved
   comes out of a read and a write as it went in. The descriptor of a
   class takes the size of the class before its field list makes the
   array that holds the records. */
static void round_trip_class(void)
{
    struct compilation a;
    struct compilation b;
    struct text first = {0};
    struct text second = {0};
    struct ir_module program;
    struct interface *iface;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "boxes",
                  "pub class Box { pub w: int = 1, pub h: int = 2 }\n",
                  &first);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "boxes");
    iface = compilation_read(&b, (const uint8_t *)first.data, first.length,
                             &program, error, sizeof error);
    CHECK_STR(error, "");
    CHECK(iface != NULL);
    if (iface != NULL) {
        antl_write(&second, iface, &program, false);
        CHECK(first.length == second.length &&
              memcmp(first.data, second.data, first.length) == 0);
    }
    text_free(&first);
    text_free(&second);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A constant and an array length computed from size_of stay symbolic in
   the interface and in the IR of a library. A module that imports it uses
   them in its own types. */
static void keeps_symbolic_sizes(void)
{
    struct compilation a;
    struct compilation b;
    struct text first = {0};
    struct text second = {0};
    struct text ir = {0};
    struct ir_module program;
    struct ir_module reread;
    struct interface *sized;
    struct module *module;
    char error[160] = "";
    bool ok;

    compilation_open(&a);
    build_library(&a, "sized",
                  "pub struct H { tag: u8, n: i32 }\n"
                  "pub const N: int = size_of(H) * 2;\n"
                  "pub struct B { data: [N]byte }\n",
                  &first);
    compilation_open(&b);
    ir_module_init(&reread, &b.arena, "sized");
    sized = compilation_read(&b, (const uint8_t *)first.data, first.length,
                             &reread, error, sizeof error);
    CHECK_STR(error, "");
    if (sized != NULL) {
        antl_write(&second, sized, &reread, false);
        CHECK(first.length == second.length &&
              memcmp(first.data, second.data, first.length) == 0);
        CHECK(sized->items[1]->value->kind == CONST_SYMBOLIC);
    }
    ir_module_init(&program, &b.arena, "main");
    compilation_add(&b, sized);
    module = compilation_check(&b, "main",
                               "import sized;\n"
                               "fn main() -> int {\n"
                               "    let b = sized.B { data: [3; sized.N] };\n"
                               "    return b.data.len;\n"
                               "}\n", &ok);
    CHECK(ok);
    if (ok) {
        lower_module(module, "main", &program, false);
    }
    ir_print(&ir, &program);
    CHECK_STR(text_cstr(&ir),
              "type sized.H = struct { tag: i8, n: i32 }\n"
              "type [size_of(sized.H) * 2]byte = array mul i64(size_of sized.H, 2) of i8\n"
              "type sized.B = struct { data: [size_of(sized.H) * 2]byte }\n"
              "fn main.main() -> i64 {\n"
              "b0:\n"
              "    %0 = slot sized.B\n"
              "    lifestart %0\n"
              "    %1 = copy i64 0\n"
              "    jump b1\n"
              "b1:\n"
              "    %2 = slt i8 %1, mul i64(size_of sized.H, 2)\n"
              "    branch %2, b2, b3\n"
              "b2:\n"
              "    %3 = mul i64 %1, size_of i8\n"
              "    %4 = ptradd %0, %3\n"
              "    store i8 3, %4\n"
              "    %5 = add i64 %1, 1\n"
              "    %1 = copy i64 %5\n"
              "    jump b1\n"
              "b3:\n"
              "    ret i64 mul i64(size_of sized.H, 2)\n"
              "}\n");
    text_free(&first);
    text_free(&second);
    text_free(&ir);
    ir_module_free(&program);
    ir_module_free(&reread);
    compilation_close(&b);
    compilation_close(&a);
}

/* Two modules may not export one name, because an export fn has the
   symbol of its name. */
static void unique_exports(void)
{
    struct compilation a;
    struct text bytes = {0};
    char error[160] = "";
    bool ok;
    struct ir_module program;

    compilation_open(&a);
    build_library(&a, "geo", "export fn dot(a: int) -> int { return a; }\n",
                  &bytes);
    compilation_check(&a, "main",
                      "import geo;\n"
                      "export fn dot(b: int) -> int { return b; }\n", &ok);
    CHECK(!ok);
    CHECK(a.diags.count == 1);
    if (a.diags.count == 1) {
        CHECK_STR(a.diags.items[0].message,
                  "export fn `dot` has the symbol of export fn `dot` in "
                  "module `geo`");
    }
    ir_module_init(&program, &a.arena, "main");
    CHECK(compilation_read(&a, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    CHECK(program.function_count == 1 && program.functions[0]->exported);
    ir_module_free(&program);
    text_free(&bytes);
    compilation_close(&a);
}

static void path_of(const char *source, const char *const *roots,
                    size_t count, const char *expected)
{
    struct text out = {0};
    char error[160] = "";

    if (!modpath_of_source(source, roots, count, &out, error,
                               sizeof error)) {
        CHECK_STR(error, expected);
    } else {
        CHECK_STR(text_cstr(&out), expected);
    }
    text_free(&out);
}

/* The module path of a source file is its path under the search root that
   holds it, with dots for slashes. Outside every root it is the file name
   alone. [P-1] */
static void module_paths(void)
{
    static const char *const roots[] = {"lib", "src/"};

    path_of("src/com/niese/geo.anti", roots, 2, "com.niese.geo");
    path_of("lib/anti/text.anti", roots, 2, "anti.text");
    path_of("tools/geo.anti", roots, 2, "geo");
    path_of("geo.anti", NULL, 0, "geo");
    path_of("src/com/my-lib/geo.anti", roots, 2,
            "`my-lib` in src/com/my-lib/geo.anti is not a lowercase "
            "identifier");
    path_of("src/Com/geo.anti", roots, 2,
            "`Com` in src/Com/geo.anti is not a lowercase identifier");
    path_of("src/com/fn/geo.anti", roots, 2,
            "`fn` in src/com/fn/geo.anti is a keyword");
    /* A file named for the suffix alone names no module, so its empty
       name is refused as every other name that is no identifier. */
    path_of(".anti", NULL, 0, "`` in .anti is not a lowercase identifier");
    path_of("src/.anti", roots, 2,
            "`` in src/.anti is not a lowercase identifier");
    path_of("src/.git/geo.anti", roots, 2,
            "`.git` in src/.git/geo.anti is not a lowercase identifier");
    path_of("src/a{b/geo.anti", roots, 2,
            "`a{b` in src/a{b/geo.anti is not a lowercase identifier");
    path_of("src/com/geo.txt", roots, 2,
            "`geo.txt` in src/com/geo.txt is not a lowercase identifier");
    /* A file without the suffix is named in full. */
    path_of("src/com/geo", roots, 2, "com.geo");
    /* A root holds the directories below it, not one whose name it
       starts. */
    path_of("srcx/geo.anti", roots, 2, "geo");
    /* A file at the root of the file system, and one in a directory of
       two characters, the second of them `:` or not. */
    path_of("/geo.anti", NULL, 0, "geo");
    path_of("a:/geo.anti", NULL, 0, "geo");
    path_of("ab/geo.anti", NULL, 0, "geo");
    /* A Windows host separates the parts of a path with `\` as well, as
       its programs and a script that joins a path there write it. */
    if (platform_separator() == '\\') {
        static const char *const windows_roots[] = {"C:\\work\\src"};
        path_of("C:\\work\\bench\\objects.anti", NULL, 0, "objects");
        path_of("C:\\work\\src\\com\\niese\\geo.anti", windows_roots, 1,
                "com.niese.geo");
        path_of("C:\\work\\src/com\\niese/geo.anti", windows_roots, 1,
                "com.niese.geo");
    }
    CHECK(modpath_reserved("anti"));
    CHECK(modpath_reserved("anti.text"));
    CHECK(!modpath_reserved("antique.text"));
    CHECK(modpath_segments("com.niese.geo") == 3);
    CHECK_STR(modpath_last("com.niese.geo"), "geo");
}

/* The root of the file system holds every absolute path, so the module
   path of a source under it is the whole path. */
static void module_path_under_the_root(void)
{
    static const char *const roots[] = {"/"};
    static const char *const empty[] = {""};

    path_of("/com/niese/geo.anti", roots, 1, "com.niese.geo");
    /* A relative source whose directory cannot be resolved is compared
       as written, and the root holds no relative path. */
    path_of("com/niese/geo.anti", roots, 1, "geo");
    /* An empty root holds nothing. */
    path_of("/com/geo.anti", empty, 1, "geo");
}

/* An import names the full module path. The last segment, or the name
   after as, is the name in the importing module. */
static void dotted_imports(void)
{
    struct compilation s;
    bool ok;

    compilation_open(&s);
    library(&s, "com.example.scale", "pub fn scale(x: int) -> int { return x; }\n");
    library(&s, "org.other.scale", "pub fn half(x: int) -> int { return x; }\n");
    compilation_check(&s, "main",
                      "import com.example.scale;\n"
                      "import org.other.scale as other;\n"
                      "fn main() -> int { return scale.scale(2) + other.half(4); }\n", &ok);
    CHECK(ok);
    CHECK(s.diags.count == 0);
    compilation_check(&s, "main",
                      "import com.example.scale;\n"
                      "import org.other.scale;\n", &ok);
    CHECK(!ok && s.diags.count == 1 &&
          strcmp(s.diags.items[0].message, "`scale` is already declared") == 0);
    diagnostics_free(&s.diags);
    memset(&s.diags, 0, sizeof s.diags);
    compilation_check(&s, "main", "import com.Example.scale;\n", &ok);
    CHECK(!ok && s.diags.count == 1 &&
          strcmp(s.diags.items[0].message,
                 "the module path `com.Example.scale` is not lowercase") == 0);
    compilation_close(&s);
}

/* Write a library of source with the given package header. */
static void write_with(struct compilation *s, const char *source,
                       const struct package *package, bool strip,
                       struct text *bytes)
{
    struct interface *iface = arena_alloc(&s->arena, sizeof *iface);
    struct ir_module ir;
    struct module *module;
    bool ok;

    module = compilation_check(s, "com.example.geo", source, &ok);
    ir_module_init(&ir, &s->arena, "com.example.geo");
    CHECK(ok);
    if (ok) {
        lower_module(module, "com.example.geo", &ir, false);
    }
    sema_interface(module, "com.example.geo", &s->arena, iface);
    if (package != NULL) {
        iface->package = *package;
    }
    antl_write(bytes, iface, &ir, strip);
    ir_module_free(&ir);
}

/* DESIGN: the three sources below put every item on the same line,
   because a library file records the line of every statement. The blank
   lines are what makes the files comparable byte for byte: what is
   compared is then the doc text alone. */
static const char line_docs[] =
    "//! Plane geometry.\n"                            /* 1 */
    "//#! Built for the tests.\n"                      /* 2 */
    "\n\n\n\n\n\n"                                     /* 3 to 8 */
    "/// A point.\n"                                   /* 9 */
    "///\n"                                            /* 10 */
    "///     Two fields.\n"                            /* 11 */
    "pub struct Point {\n"                             /* 12 */
    "\n\n"                                             /* 13, 14 */
    "    /// Across.\n"                                /* 15 */
    "    x: f64,\n"                                    /* 16 */
    "    y: f64,\n"                                    /* 17 */
    "}\n"                                              /* 18 */
    "\n\n\n\n"                                         /* 19 to 22 */
    "/// Dot product.\n"                               /* 23 */
    "//# Not a note in the file.\n"                    /* 24 */
    "pub fn dot(a: Point, b: Point) -> f64 { return a.x * b.x + a.y * b.y; }\n"
    "\n\n"                                             /* 26, 27 */
    "/// Private, not in the file.\n"                  /* 28 */
    "fn hidden() -> f64 { return 1.0; }\n";            /* 29 */

static const char block_docs[] =
    "/" "*!\n"
    "    Plane geometry.\n"
    "*/\n"
    "/" "*#!\n"
    "    Built for the tests.\n"
    "*/\n"
    "/" "**\n"
    "  A point.\n"
    "\n"
    "      Two fields.\n"
    "*/\n"
    "pub struct Point {\n"
    "    /" "**\n"
    "        Across.\n"
    "    *" "/\n"
    "    x: f64,\n"
    "    y: f64,\n"
    "}\n"
    "/" "** \n"
    "Dot product.\n"
    "*/\n"
    "/" "*#\n"
    "  Not a note in the file.\n"
    "*/\n"
    "pub fn dot(a: Point, b: Point) -> f64 { return a.x * b.x + a.y * b.y; }\n"
    "/" "**\n"
    "  Private, not in the file.\n"
    "*/\n"
    "fn hidden() -> f64 { return 1.0; }\n";

static const char no_docs[] =
    "\n\n\n\n\n\n\n\n\n\n\n"                              /* 1 to 11 */
    "pub struct Point {\n"                             /* 12 */
    "\n\n\n"                                           /* 13 to 15 */
    "    x: f64,\n"                                    /* 16 */
    "    y: f64,\n"                                    /* 17 */
    "}\n"                                              /* 18 */
    "\n\n\n\n\n\n"                                     /* 19 to 24 */
    "pub fn dot(a: Point, b: Point) -> f64 { return a.x * b.x + a.y * b.y; }\n"
    "\n\n\n"                                           /* 26 to 28 */
    "fn hidden() -> f64 { return 1.0; }\n";            /* 29 */

/* The package header and the doc text of the public interface. The line
   and the block form of the comments write the same bytes. Without doc
   text a file equals the file of the source without comments. */
static void package_and_docs(void)
{
    struct compilation a;
    struct compilation b;
    struct text lines = {0};
    struct text blocks = {0};
    struct text stripped = {0};
    struct text bare = {0};
    struct interface header;
    struct interface *read;
    struct ir_module program;
    struct package package;
    static struct package_dependency deps[1] = {
        {"com.example.vec", "^1.2", "https://anti.example.com/repo"}};
    static const char *const attribution[2] = {"Copyright 2026 Example",
                                               "Contains code from Other"};
    char error[160] = "";

    memset(&package, 0, sizeof package);
    package.name = "com.example";
    package.version = "1.2.4";
    package.dependencies = deps;
    package.dependency_count = 1;
    package.license = "MIT";
    package.license_text = "Permission is hereby granted.\n";
    package.attribution = attribution;
    package.attribution_count = 2;
    compilation_open(&a);
    write_with(&a, line_docs, &package, false, &lines);
    write_with(&a, block_docs, &package, false, &blocks);
    write_with(&a, line_docs, &package, true, &stripped);
    write_with(&a, no_docs, &package, false, &bare);
    CHECK(lines.length == blocks.length &&
          memcmp(lines.data, blocks.data, lines.length) == 0);
    CHECK(stripped.length == bare.length &&
          memcmp(stripped.data, bare.data, bare.length) == 0);
    CHECK(antl_header((const uint8_t *)lines.data, lines.length, &a.arena,
                      &header, error, sizeof error));
    CHECK_STR(error, "");
    CHECK_STR(header.module, "com.example.geo");
    CHECK_STR(header.package.name, "com.example");
    CHECK_STR(header.package.version, "1.2.4");
    CHECK(header.package.dependency_count == 1);
    if (header.package.dependency_count == 1) {
        CHECK_STR(header.package.dependencies[0].url,
                  "https://anti.example.com/repo");
    }
    CHECK_STR(header.package.license, "MIT");
    CHECK_STR(header.package.license_text, "Permission is hereby granted.\n");
    CHECK(header.package.attribution_count == 2);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "main");
    read = compilation_read(&b, (const uint8_t *)lines.data, lines.length,
                            &program, error, sizeof error);
    CHECK_STR(error, "");
    if (read != NULL) {
        CHECK_STR(read->doc, "Plane geometry.");
        CHECK(read->item_count == 2);
        CHECK_STR(read->items[0]->doc.text, "A point.\n\n    Two fields.");
        CHECK_STR(read->items[0]->type->fields[0].doc.text, "Across.");
        CHECK(read->items[0]->type->fields[1].doc.length == 0);
        CHECK_STR(read->items[1]->doc.text, "Dot product.");
        CHECK(read->items[1]->params != NULL &&
              read->items[1]->params[0].length == 1 &&
              read->items[1]->params[1].length == 1 &&
              read->items[1]->params[0].text[0] == 'a' &&
              read->items[1]->params[1].text[0] == 'b');
    }
    ir_module_free(&program);
    compilation_close(&b);
    text_free(&lines);
    text_free(&blocks);
    text_free(&stripped);
    text_free(&bare);
    compilation_close(&a);
}

/* A private struct that a pub item reaches keeps its fields and loses the
   /// text of them, like every other private item. */
static void private_field_docs(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct interface *read;
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    write_with(&a,
               "struct Inner {\n"
               "    /// Private, not in the file.\n"
               "    v: int,\n"
               "}\n"
               "pub fn make() -> Inner { return Inner { v: 1 }; }\n",
               NULL, false, &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "main");
    read = compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                            &program, error, sizeof error);
    CHECK_STR(error, "");
    CHECK(read != NULL && read->item_count == 1);
    if (read != NULL && read->item_count == 1) {
        const struct type *inner = read->items[0]->type->result;
        CHECK(inner->field_count == 1);
        CHECK(inner->field_count == 1 && inner->fields[0].doc.length == 0);
    }
    ir_module_free(&program);
    compilation_close(&b);
    text_free(&bytes);
    compilation_close(&a);
}

/* A library keeps how each narrow parameter extends to 32 bits. */
static void keeps_extensions(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "narrow",
                  "extern fn putb(b: u8) -> i32;\n"
                  "pub fn pick(a: i8, b: u16, c: bool, d: i32) -> i32 {\n"
                  "    return putb(1);\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "narrow");
    CHECK(compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    ir_print(&ir, &program);
    CHECK_STR(text_cstr(&ir),
              "extern fn putb(i8 zeroext) -> i32\n"
              "fn narrow.pick(%0: i8 signext, %1: i16 zeroext, %2: i8 zeroext, "
              "%3: i32) -> i32 {\n"
              "b0:\n"
              "    %4 = call i32 @putb(1)\n"
              "    ret i32 %4\n"
              "}\n");
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* The C function name of program, or NULL. */
static const struct ir_function *c_function(const struct ir_module *program,
                                            const char *name)
{
    size_t i;

    for (i = 0; i < program->function_count; i++) {
        const struct ir_function *f = program->functions[i];
        if (f->module == NULL && strcmp(f->name, name) == 0) {
            return f;
        }
    }
    return NULL;
}

/* A library keeps the type of "Aliasing of views" of every access, a
   field of a struct with its field and an element with its scalar type,
   and writes it again byte for byte. */
static void keeps_access_types(void)
{
    struct compilation a;
    struct compilation b;
    struct text first = {0};
    struct text second = {0};
    struct text ir = {0};
    struct ir_module program;
    struct interface *read;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "geo",
                  "pub struct P { x: int, y: f64 }\n"
                  "pub fn y(p: *P) -> f64 { return p.y; }\n"
                  "pub fn at(a: []int, i: int) -> int { return a[i]; }\n",
                  &first);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "geo");
    read = compilation_read(&b, (const uint8_t *)first.data, first.length,
                            &program, error, sizeof error);
    CHECK_STR(error, "");
    CHECK(read != NULL);
    if (read != NULL) {
        antl_write(&second, read, &program, false);
        CHECK(first.length == second.length &&
              memcmp(first.data, second.data, first.length) == 0);
        ir_print_own(&ir, &program);
        CHECK(strstr(text_cstr(&ir), "load f64 %1 !type geo.P.y\n") != NULL);
        CHECK(strstr(text_cstr(&ir), "!type i64\n") != NULL);
    }
    text_free(&first);
    text_free(&second);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A library keeps the memory effects of a runtime function it calls. A
   second library that declares the same function without them leaves the
   program with the weaker of the two, as for a function that never
   returns. */
static void keeps_effects(void)
{
    struct compilation a;
    struct compilation b;
    struct compilation c;
    struct text same = {0};
    struct text mine = {0};
    struct text ir = {0};
    struct ir_module program;
    const struct ir_function *f;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "same",
                  "pub fn eq(a: str, b: str) -> bool {\n"
                  "    return a == b;\n"
                  "}\n",
                  &same);
    compilation_open(&b);
    build_library(&b, "mine",
                  "import anti.c;\n"
                  "extern fn anti_rt_same_bytes(a: ?*byte, an: int, "
                  "b: ?*byte, bn: int) -> c.int;\n"
                  "pub fn eq(a: str, b: str) -> bool {\n"
                  "    return anti_rt_same_bytes(a.ptr, a.len, b.ptr, "
                  "b.len) != 0;\n"
                  "}\n",
                  &mine);
    compilation_open(&c);
    ir_module_init(&program, &c.arena, "main");
    CHECK(compilation_read(&c, (const uint8_t *)same.data, same.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    f = c_function(&program, "anti_rt_same_bytes");
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(f->effects == IR_EFFECTS_READS_ARGS);
        CHECK(f->guarantees == (IR_WILLRETURN | IR_NOSYNC | IR_NOFREE));
    }
    ir_print(&ir, &program);
    CHECK(strstr(text_cstr(&ir),
                 "extern fn anti_rt_same_bytes(ptr, i64, ptr, i64) -> i32 "
                 "effects reads willreturn nosync nofree\n") != NULL);
    CHECK(compilation_read(&c, (const uint8_t *)mine.data, mine.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    f = c_function(&program, "anti_rt_same_bytes");
    CHECK(f != NULL);
    if (f != NULL) {
        CHECK(f->effects == IR_EFFECTS_ANY);
        CHECK(f->guarantees == 0);
    }
    text_free(&same);
    text_free(&mine);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&c);
    compilation_close(&b);
    compilation_close(&a);
}

/* A library keeps the globals of its literals, and a module that imports
   it numbers its own literals from 0. */
static void keeps_literals(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    struct module *module;
    char error[160] = "";
    bool ok;

    compilation_open(&a);
    build_library(&a, "words",
                  "pub fn hi() -> str {\n"
                  "    return \"hi\";\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "main");
    compilation_add(&b, compilation_read(&b, (const uint8_t *)bytes.data,
                                         bytes.length, &program, error,
                                         sizeof error));
    CHECK_STR(error, "");
    module = compilation_check(&b, "main",
                               "import words;\n"
                               "fn main() -> int {\n"
                               "    return words.hi().len + \"hi\".len;\n"
                               "}\n", &ok);
    CHECK(ok);
    if (ok) {
        lower_module(module, "main", &program, false);
    }
    ir_print_own(&ir, &program);
    CHECK_STR(text_cstr(&ir),
              "type str = struct { ptr: ptr, len: i64 }\n"
              "extern fn anti_rt_check_failed(ptr, i64, i32, i64, i64) -> never\n"
              "global words.0 size 3 align 1 bytes 68 69 00\n"
              "global main.0 size 3 align 1 bytes 68 69 00\n"
              "fn words.hi() -> agg str {\n"
              "b0:\n"
              "    %0 = slot str\n"
              "    %1 = addr @words.0\n"
              "    store ptr %1, %0\n"
              "    %2 = ptradd %0, offset_of str.len\n"
              "    store i64 2, %2\n"
              "    ret ptr %0\n"
              "}\n"
              "fn main.main() -> i64 {\n"
              "b0:\n"
              "    %3 = slot str\n"
              "    %0 = call agg @words.hi()\n"
              "    %1 = ptradd inbounds %0, offset_of str.len\n"
              "    %2 = load i64 %1 !type i64\n"
              "    %4 = addr @main.0\n"
              "    store ptr %4, %3\n"
              "    %5 = ptradd %3, offset_of str.len\n"
              "    store i64 2, %5\n"
              "    %6 = ptradd inbounds %3, offset_of str.len\n"
              "    %7 = load i64 %6 !type i64\n"
              "    %8 = addov nsw i64 %2, %7\n"
              "    branchov %8, b1, b2\n"
              "b1:\n"
              "    %9 = addr @main.1\n"
              "    call void @anti_rt_check_failed(%9, 23, 1, %2, %7)\n"
              "    unreachable\n"
              "b2:\n"
              "    ret i64 %8\n"
              "}\n");
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A library keeps the value of an aggregate constant, which the back end
   turns into bytes for its target. */
static void keeps_constants(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    struct module *module;
    char error[160] = "";
    bool ok;

    compilation_open(&a);
    build_library(&a, "pair",
                  "pub struct Pair { a: u8, b: i32 }\n"
                  "const BASE: Pair = Pair { a: 7, b: 11 };\n"
                  "pub fn base() -> Pair {\n"
                  "    return BASE;\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "main");
    compilation_add(&b, compilation_read(&b, (const uint8_t *)bytes.data,
                                         bytes.length, &program, error,
                                         sizeof error));
    CHECK_STR(error, "");
    module = compilation_check(&b, "main",
                               "import pair;\n"
                               "fn main() -> int {\n"
                               "    return pair.base().b as int;\n"
                               "}\n", &ok);
    CHECK(ok);
    if (ok) {
        lower_module(module, "main", &program, false);
    }
    ir_print(&ir, &program);
    CHECK(strstr(text_cstr(&ir),
                 " pair.Pair { i8 7, i32 11 }\n") != NULL);
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A call through a function pointer keeps its signature in the library
   file. */
/* A C function with an aggregate result keeps its aggregate in a library
   file, as a function of the module does. An `extern fn` takes C types
   alone, by R126 of "Rules of 2026-10-13", and a function of the runtime
   is the one that gives a `str`. */
static void keeps_extern_aggregates(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "wrap",
                  "extern fn anti_rt_make() -> str;\n"
                  "pub fn wrap() -> str {\n"
                  "    return anti_rt_make();\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "wrap");
    CHECK(compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    CHECK(program.function_count == 2 &&
          program.functions[0]->result_agg != IR_NO_AGG);
    if (program.function_count == 2 &&
        program.functions[0]->result_agg != IR_NO_AGG) {
        ir_print(&ir, &program);
        CHECK_STR(text_cstr(&ir),
                  "type str = struct { ptr: ptr, len: i64 }\n"
                  "extern fn anti_rt_make() -> agg str\n"
                  "fn wrap.wrap() -> agg str {\n"
                  "b0:\n"
                  "    %0 = call agg @anti_rt_make()\n"
                  "    ret ptr %0\n"
                  "}\n");
    }
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A parameter of function type crosses the library file in its form of two
   words. The module that loads it passes the code and the context. */
static void keeps_context_signatures(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    char error[160] = "";
    const struct interface *lib;
    const struct type *f = NULL;

    compilation_open(&a);
    build_library(&a, "calls",
                  "pub fn run(f: fn(i16) -> int) -> int {\n"
                  "    return f(1);\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "calls");
    lib = compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error);
    CHECK(lib != NULL);
    CHECK_STR(error, "");
    if (lib != NULL && lib->item_count == 1 &&
        lib->items[0]->type->param_count == 1) {
        f = lib->items[0]->type->params[0];
    }
    CHECK(f != NULL && f->context);
    ir_print(&ir, &program);
    CHECK_STR(text_cstr(&ir),
              "type fn(...) = struct { code: ptr, context: ptr }\n"
              "extern fn calls.fn.0(i16 signext, ptr) -> i64\n"
              "fn calls.run(%0: ptr, %1: ptr) -> i64 {\n"
              "b0:\n"
              "    %2 = slot fn(...)\n"
              "    store ptr %0, %2\n"
              "    %3 = ptradd %2, offset_of fn(...).context\n"
              "    store ptr %1, %3\n"
              "    %4 = load ptr %2\n"
              "    %5 = ptradd %2, offset_of fn(...).context\n"
              "    %6 = load ptr %5\n"
              "    %7 = call i64 %4 via @calls.fn.0(1, %6)\n"
              "    ret i64 %7\n"
              "}\n");
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

static void keeps_signatures(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "calls",
                  "export fn run(f: fn(i16) -> int) -> int {\n"
                  "    return f(1);\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "calls");
    CHECK(compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    ir_print(&ir, &program);
    CHECK_STR(text_cstr(&ir),
              "extern fn calls.fn.0(i16 signext) -> i64\n"
              "export fn calls.run(%0: ptr) -> i64 {\n"
              "b0:\n"
              "    %1 = call i64 %0 via @calls.fn.0(1)\n"
              "    ret i64 %1\n"
              "}\n");
    text_free(&bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* The generic named name among the generics of lib, or NULL. */
static const struct item *generic_of(const struct interface *lib,
                                     const char *name)
{
    size_t i;

    for (i = 0; lib != NULL && i < lib->generic_count; i++) {
        const struct item *it = lib->generics[i];
        if (it->name.length == strlen(name) &&
            memcmp(it->name.text, name, it->name.length) == 0) {
            return it;
        }
    }
    return NULL;
}

/* Every mark the checker leaves on a generic survives the library file.
   The declaration and its symbol keep `operator`, a parameter keeps
   `keep`, and the receiver of a nested hash call keeps `prechecked`. A
   copy hands that receiver to the checker again as it stands. */
static void keeps_generic_marks(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct ir_module program;
    char error[160] = "";
    const struct interface *lib;
    const struct item *box;
    const struct item *peek;
    const struct item *mixed;
    const struct expr *call = NULL;
    const struct expr *at = NULL;

    compilation_open(&a);
    build_library(&a, "marks",
                  "pub struct Box<T: eq> { v: T,\n"
                  "    operator fn eq(self, o: Box<T>) -> bool {\n"
                  "        return self.v == o.v;\n"
                  "    }\n"
                  "}\n"
                  "pub fn peek<T>(f: fn(*T) -> T, keep p: *T) -> T {\n"
                  "    return f(p);\n"
                  "}\n"
                  "pub struct Name { n: int,\n"
                  "    operator fn hash(self) -> u64 {\n"
                  "        return self.n as u64;\n"
                  "    }\n"
                  "}\n"
                  "pub fn mixed<T: hash>(v: T) -> u64 {\n"
                  "    return (v, Name { n: 1 }).hash();\n"
                  "}\n",
                  &bytes);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "marks");
    lib = compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error);
    CHECK(lib != NULL);
    CHECK_STR(error, "");
    box = generic_of(lib, "Box");
    CHECK(box != NULL && box->member_count == 1 &&
          box->members[0]->is_operator);
    peek = generic_of(lib, "peek");
    CHECK(peek != NULL && peek->param_count == 2 && peek->params[1].keep);
    mixed = generic_of(lib, "mixed");
    if (mixed != NULL && mixed->body != NULL && mixed->body->count == 1 &&
        mixed->body->stmts[0]->kind == STMT_RETURN) {
        call = mixed->body->stmts[0]->as.return_value;
    }
    /* The hash of the `Name` in the tuple is a call that takes `&*hole`,
       the address of the value. */
    if (call != NULL && call->kind == EXPR_CALL &&
        call->as.call.hash_count == 1 &&
        call->as.call.hash_calls[0]->as.call.arg_count == 1) {
        at = call->as.call.hash_calls[0]->as.call.args[0];
    }
    CHECK(at != NULL && at->kind == EXPR_UNARY);
    at = at != NULL ? at->as.unary.operand : NULL;
    CHECK(at != NULL && at->kind == EXPR_UNARY &&
          at->as.unary.operand->kind == EXPR_NONE);
    CHECK(at != NULL && at->prechecked && at->as.unary.operand->prechecked);
    text_free(&bytes);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

/* A struct keeps one identity when two libraries mention it. */
static void dependencies(void)
{
    struct compilation a;
    struct compilation b;
    struct text vec_bytes = {0};
    struct text shapes_bytes = {0};
    struct text ir = {0};
    struct ir_module program;
    const struct interface *libs[2];
    struct antl_context with_vec;
    char error[160] = "";

    compilation_open(&a);
    build_library(&a, "vec", vec_source, &vec_bytes);
    build_library(&a, "shapes", shapes_source, &shapes_bytes);

    compilation_open(&b);
    ir_module_init(&program, &b.arena, "main");
    CHECK(compilation_read(&b, (const uint8_t *)shapes_bytes.data,
                           shapes_bytes.length, &program, error,
                           sizeof error) == NULL);
    CHECK_STR(error, "needs module `vec`");
    libs[0] = compilation_read(&b, (const uint8_t *)vec_bytes.data,
                               vec_bytes.length, &program, error,
                               sizeof error);
    CHECK(libs[0] != NULL);
    with_vec.libraries = libs;
    with_vec.library_count = 1;
    with_vec.types = &b.types;
    with_vec.arena = &b.arena;
    with_vec.program = &program;
    libs[1] = antl_read((const uint8_t *)shapes_bytes.data,
                        shapes_bytes.length, &with_vec, error, sizeof error);
    CHECK(libs[1] != NULL);
    if (libs[0] != NULL && libs[1] != NULL) {
        const struct type *v2 = libs[0]->items[0]->type;
        const struct type *box = libs[1]->items[0]->type;
        CHECK(box->kind == TYPE_STRUCT && box->field_count == 1 &&
              box->fields[0].type == v2);
        ir_print_own(&ir, &program);
        CHECK_STR(text_cstr(&ir),
                  "type vec.V2 = struct { x: i64, y: i64 }\n"
                  "type [2]anti.rt.Field = array 2 of anti.rt.Field\n"
                  "type vec.Hidden = struct { v: vec.V2, next: ptr }\n"
                  "type []vec.V2 = struct { ptr: ptr, len: i64 }\n"
                  "type shapes.Box = struct { corner: vec.V2 }\n"
                  "type [1]anti.rt.Field = array 1 of anti.rt.Field\n"
                  "extern fn anti_rt_check_failed(ptr, i64, i32, i64, i64) "
                  "-> never\n"
                  "extern fn anti_rt_alloc_aligned(i64, i64, i64, i64) -> "
                  "ptr allocates\n"
                  "global vec.V2.descriptor anti.rt.Descriptor { @vec.1, "
                  "i64 2, ptr 0, size_of vec.V2, i64 0, ptr 0, i64 2, "
                  "@vec.V2.fields, i64 0, ptr 0 }\n"
                  "global vec.1 size 3 align 1 bytes 56 32 00\n"
                  "global vec.2 size 2 align 1 bytes 78 00\n"
                  "global vec.3 size 2 align 1 bytes 79 00\n"
                  "global vec.V2.fields [2]anti.rt.Field { anti.rt.Field { "
                  "@vec.2, i64 1, offset_of vec.V2.x, i64 6, i64 0, ptr 0 "
                  "}, anti.rt.Field { @vec.3, i64 1, offset_of vec.V2.y, "
                  "i64 6, i64 0, ptr 0 } }\n"
                  "global vec.6 size 7 align 1 bytes 76 65 63 2e 56 32 00\n"
                  "global vec.Hidden.descriptor anti.rt.Descriptor { "
                  "@vec.10, i64 6, ptr 0, size_of vec.Hidden, i64 0, ptr 0, "
                  "i64 2, @vec.Hidden.fields, i64 0, ptr 0 }\n"
                  "global vec.10 size 7 align 1 bytes 48 69 64 64 65 6e 00\n"
                  "global vec.11 size 2 align 1 bytes 76 00\n"
                  "global vec.12 size 5 align 1 bytes 6e 65 78 74 00\n"
                  "global vec.Hidden.fields [2]anti.rt.Field { "
                  "anti.rt.Field { @vec.11, i64 1, offset_of vec.Hidden.v, "
                  "i64 21, i64 0, @vec.V2.descriptor }, anti.rt.Field { "
                  "@vec.12, i64 4, offset_of vec.Hidden.next, i64 5393, i64 "
                  "0, @vec.Hidden.descriptor } }\n"
                  "global vec.15 size 11 align 1 bytes 76 65 63 2e 48 69 64 "
                  "64 65 6e 00\n"
                  "global shapes.Box.descriptor anti.rt.Descriptor { "
                  "@shapes.1, i64 3, ptr 0, size_of shapes.Box, i64 0, ptr "
                  "0, i64 1, @shapes.Box.fields, i64 0, ptr 0 }\n"
                  "global shapes.1 size 4 align 1 bytes 42 6f 78 00\n"
                  "global shapes.2 size 7 align 1 bytes 63 6f 72 6e 65 72 "
                  "00\n"
                  "global vec.V2.descriptor size 0 align 1 bytes\n"
                  "global shapes.Box.fields [1]anti.rt.Field { "
                  "anti.rt.Field { @shapes.2, i64 6, offset_of "
                  "shapes.Box.corner, i64 21, i64 0, @vec.V2.descriptor } }\n"
                  "global shapes.5 size 11 align 1 bytes 73 68 61 70 65 73 "
                  "2e 42 6f 78 00\n"
                  "global vec.V2.shape:written size 0 align 1 bytes\n"
                  "fn vec.make() -> ptr {\n"
                  "b0:\n"
                  "    %0 = slot []vec.V2\n"
                  "    %1 = sge i8 1, 0\n"
                  "    branch %1, b2, b1\n"
                  "b1:\n"
                  "    %2 = addr @vec.18\n"
                  "    call void @anti_rt_check_failed(%2, 32, 2, 1, 0)\n"
                  "    unreachable\n"
                  "b2:\n"
                  "    %3 = call ptr @anti_rt_alloc_aligned(1, size_of "
                  "vec.V2, 16, 1)\n"
                  "    store ptr %3, %0\n"
                  "    %4 = ptradd %0, offset_of []vec.V2.len\n"
                  "    store i64 1, %4\n"
                  "    %5 = load ptr %0 !type ptr\n"
                  "    ret ptr %5\n"
                  "}\n"
                  "fn vec.hidden() -> ptr {\n"
                  "b0:\n"
                  "    ret ptr 0\n"
                  "}\n"
                  "fn shapes.make() -> ptr {\n"
                  "b0:\n"
                  "    %0 = call ptr @vec.make()\n"
                  "    ret ptr %0\n"
                  "}\n");
    }
    text_free(&vec_bytes);
    text_free(&shapes_bytes);
    text_free(&ir);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

static void refuses_file(const uint8_t *data, size_t size,
                         const char *expected)
{
    struct compilation s;
    struct ir_module program;
    char error[160] = "";

    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    CHECK(compilation_read(&s, data, size, &program, error,
                           sizeof error) == NULL);
    if (expected != NULL) {
        CHECK_STR(error, expected);
    } else {
        CHECK(error[0] != '\0');
    }
    ir_module_free(&program);
    compilation_close(&s);
}

/* Whether antl_header and antl_read refuse the size bytes at data, as
   they stand, with the message expected. */
static void refuses_unsealed(const uint8_t *data, size_t size,
                             const char *expected)
{
    struct compilation s;
    struct ir_module program;
    struct interface header;
    struct antl_context in = {0};
    char error[160] = "";

    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    in.types = &s.types;
    in.arena = &s.arena;
    in.program = &program;
    CHECK(antl_read(data, size, &in, error, sizeof error) == NULL);
    CHECK_STR(error, expected);
    error[0] = '\0';
    CHECK(!antl_header(data, size, &s.arena, &header, error, sizeof error));
    CHECK_STR(error, expected);
    ir_module_free(&program);
    compilation_close(&s);
}

#define ANOTHER_VERSION "was written by another version of antic"

/* Answer 1 of "Answers of 2026-12-23" in docs/v2-decisions.md: antic
   refuses a library file that is not byte for byte the one it wrote. The
   magic and the version are read before the checksum. */
static void checksum_guards_every_byte(void)
{
    static const char broken[] =
        "is damaged, its checksum does not match its bytes";
    uint8_t good[sizeof scale_antl];
    uint8_t copy[sizeof scale_antl + 1];
    size_t i;
    int bit;

    memcpy(good, scale_antl, sizeof good);
    antl_seal(good, sizeof good);
    for (i = 0; i < sizeof good; i++) {
        for (bit = 0; bit < 8; bit++) {
            memcpy(copy, good, sizeof good);
            copy[i] ^= (uint8_t)(1u << bit);
            refuses_unsealed(copy, sizeof good,
                             i < 4                ? "is not a library file"
                             : i < ANTL_LENGTH_AT ? ANOTHER_VERSION
                                                  : broken);
        }
    }
    /* Cut short after the version, and with a byte after the end. */
    for (i = ANTL_LENGTH_AT; i < sizeof good; i++) {
        refuses_unsealed(good, i, broken);
    }
    memcpy(copy, good, sizeof good);
    copy[sizeof good] = 0;
    refuses_unsealed(copy, sizeof copy, broken);
    /* A file of another version is named as one, whatever follows, by [P-6]. */
    memcpy(copy, good, sizeof good);
    copy[4] ^= 1;
    refuses_unsealed(copy, sizeof good, ANOTHER_VERSION);
    refuses_unsealed(copy, ANTL_LENGTH_AT, ANOTHER_VERSION);
    /* A copy of a package header in an object ends where it says. */
    copy[4] = good[4];
    CHECK(antl_length(copy, sizeof copy) == sizeof good);
    CHECK(antl_length(copy, sizeof good - 1) == sizeof good - 1);
    CHECK(antl_length(copy, 4) == 4);
}

static bool reads_file(const struct text *bytes);

static void damaged_files(void)
{
    /* Where the fields a poke below reaches sit, counted back from the
       end of the file. First the counts of the writes and of the reads of
       tables, of the interface tables and of the classes, two instructions
       of 53 bytes each and the 15 bytes that open the body.
       Then the one parameter of the signature with its facts, its count,
       the source of the function and its result with its extension. */
    enum {
        TAIL = 4 + 4 + 4 + 4 + 2 * 53 + 15,
        MUL_OPERAND = 4 + 4 + 4 + 4 + 2 * 53 - 12,
        PARAM_FACTS = TAIL + 4 + 1,
        PARAM_DEREF = TAIL + 4,
        PARAM_EXT = PARAM_FACTS + 4 + 1,
        RESULT_EXT = TAIL + 11 + 4 + 8 + 1,
        RESULT_AGG = RESULT_EXT + 4,
        /* The memory effects of the function, before its module and its
           name, each a count and five bytes, its signature, a count and
           fourteen bytes, and its result type. */
        FN_EFFECTS = RESULT_AGG + 1 + 2 * 9 + 18 + 1,
        /* The flags, the last byte of type 1, which starts at byte 92
           after the header and the one byte of type 0. */
        FN_FLAGS = 101
    };
    uint8_t copy[sizeof scale_antl];
    struct text good = {0};
    size_t n;

    memcpy(copy, scale_antl, sizeof copy);
    copy[4] ^= 1;
    refuses_file(copy, sizeof copy, ANOTHER_VERSION);
    memcpy(copy, scale_antl, sizeof copy);
    copy[3] = 'X';
    refuses_file(copy, sizeof copy, "is not a library file");
    /* Every shorter file fails without reading past its end. */
    for (n = 0; n < sizeof scale_antl; n++) {
        refuses_file(scale_antl, n, NULL);
    }
    /* The result type agg needs an aggregate of the type table. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - RESULT_AGG] = IR_AGG;
    refuses_file(copy, sizeof copy, NULL);
    /* The memory effects take two bits of a class and three of the
       guarantees, and no more. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - FN_EFFECTS] = IR_EFFECTS_READS_ARGS |
                                     IR_GUARANTEES << 2;
    text_append_bytes(&good, (const char *)copy, sizeof copy);
    CHECK(reads_file(&good));
    text_free(&good);
    copy[sizeof copy - FN_EFFECTS] = 8 << 2;
    refuses_file(copy, sizeof copy, NULL);
    /* The flags of a function, right before its effects, take eight
       bits. The sixth has no meaning, and the seventh marks that it
       allocates, which a C function alone does. The eighth marks the
       range of the result, whose two words follow its extension, and the
       file holds none. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - FN_EFFECTS - 1] |= 32;
    refuses_file(copy, sizeof copy, NULL);
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - FN_EFFECTS - 1] |= 64;
    refuses_file(copy, sizeof copy, NULL);
    copy[sizeof copy - FN_EFFECTS - 1] = 128;
    refuses_file(copy, sizeof copy, NULL);
    /* Only a parameter or a result of 8 or 16 bits extends. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - PARAM_EXT] = IR_EXT_SIGN;
    refuses_file(copy, sizeof copy, NULL);
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - RESULT_EXT] = IR_EXT_SIGN;
    refuses_file(copy, sizeof copy, NULL);
    /* The facts of a pointer stand on a pointer alone, and a
       dereferenceable size needs nonnull. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - PARAM_FACTS] = 1;
    refuses_file(copy, sizeof copy, NULL);
    memcpy(copy, scale_antl, sizeof copy);
    memset(copy + sizeof copy - PARAM_DEREF, 0, 4);
    refuses_file(copy, sizeof copy, NULL);
    /* The temporary of the mul instruction points past the temporaries. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - MUL_OPERAND] = 9;
    refuses_file(copy, sizeof copy, NULL);
    /* The flags of the function type: `-> never` with `may fail`, which
       a function that never returns cannot be, and an out pointer without
       `may fail`. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[FN_FLAGS] = 32 | 4;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    /* Bit 1, which marked a bound function before `F-12` dropped it,
       alone and with the form of two words. */
    copy[FN_FLAGS] = 2;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    copy[FN_FLAGS] = 18;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    /* Bit 6 marks a `worker fn`, which cannot fail and has the form of one
       word. */
    copy[FN_FLAGS] = 64 | 4;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    copy[FN_FLAGS] = 64 | 16;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    /* A bit past the last flag. */
    copy[FN_FLAGS] = 128;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    copy[FN_FLAGS] = 8;
    refuses_file(copy, sizeof copy, "is damaged at byte 102");
    /* S16 of the first audit: a body without a block. The count of blocks
       follows the temporaries, and the classes follow the blocks. */
    n = sizeof scale_antl - TAIL + 6;
    memcpy(copy, scale_antl, n);
    memset(copy + n, 0, 4);
    memcpy(copy + n + 4, scale_antl + sizeof scale_antl - 4, 4);
    refuses_file(copy, n + 8, NULL);
    /* A block whose failure kind names nothing. The kind opens the block,
       after the temporaries and the count of blocks. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[sizeof copy - TAIL + 10] = IR_FAIL_CHECK + 1;
    refuses_file(copy, sizeof copy, NULL);
    /* A module path with a NUL inside, which a C string would cut to
       `sc`. The path starts at byte 62. */
    memcpy(copy, scale_antl, sizeof copy);
    copy[64] = '\0';
    refuses_file(copy, sizeof copy, NULL);
}

/* A file writes a name as a 32-bit length and the bytes. This is the
   offset past the first copy of name, or past the last when last is set.
   SIZE_MAX when there is none. */
static size_t name_end(const struct text *bytes, const char *name, bool last)
{
    size_t n = strlen(name);
    size_t found = SIZE_MAX;
    size_t i;

    for (i = 0; i + 4 + n <= bytes->length; i++) {
        const uint8_t *p = (const uint8_t *)bytes->data + i;
        if (p[0] == n && p[1] == 0 && p[2] == 0 && p[3] == 0 &&
            memcmp(p + 4, name, n) == 0) {
            found = i + 4 + n;
            if (!last) {
                break;
            }
        }
    }
    CHECK(found != SIZE_MAX);
    return found;
}

/* The unsigned 32-bit number at byte at. */
static uint32_t u32_at(const struct text *bytes, size_t at)
{
    const uint8_t *p = (const uint8_t *)bytes->data + at;

    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
           (uint32_t)p[3] << 24;
}

static bool reads_file(const struct text *bytes)
{
    struct compilation s;
    struct ir_module program;
    char error[160] = "";
    bool ok;

    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    ok = compilation_read(&s, (const uint8_t *)bytes->data, bytes->length,
                          &program, error, sizeof error) != NULL;
    if (!ok) {
        fprintf(stderr, "  %s\n", error);
    }
    ir_module_free(&program);
    compilation_close(&s);
    return ok;
}

/* The file with the count bytes of value written at byte at is refused. */
static void refuses_poke(const struct text *bytes, size_t at,
                         const void *value, size_t count)
{
    uint8_t *copy;

    if (at == SIZE_MAX || at + count > bytes->length) {
        check_failures++;
        fprintf(stderr, "no place to poke at %zu\n", at);
        return;
    }
    copy = alloc_zeroed(bytes->length, 1);
    memcpy(copy, bytes->data, bytes->length);
    memcpy(copy + at, value, count);
    refuses_file(copy, bytes->length, NULL);
    free(copy);
}

/* Whether the file with the count bytes of value written at byte at is
   read. The place is one that refuses_poke takes. */
static bool reads_poked(const struct text *bytes, size_t at,
                        const void *value, size_t count)
{
    struct text copy = {0};
    bool ok;

    text_append_bytes(&copy, bytes->data, bytes->length);
    memcpy(copy.data + at, value, count);
    ok = reads_file(&copy);
    text_free(&copy);
    return ok;
}

/* The value of a class literal that defaults a field: its base is a value
   of the base, and a field the literal leaves out is CONST_DEFAULT. The
   file reads back to the same bytes. A CONST_DEFAULT in place of the base,
   or as the whole default, is refused. */
static void class_literal_defaults(void)
{
    /* Box { w: 3 }: the struct of three fields, the base Object with its
       table left out, w as the integer 3 and h left out. */
    static const uint8_t value[] = {
        CONST_STRUCT, 3, 0, 0, 0,
        CONST_STRUCT, 1, 0, 0, 0, CONST_DEFAULT,
        CONST_INT, 3, 0, 0, 0, 0, 0, 0, 0,
        CONST_DEFAULT,
    };
    static const uint8_t left_out = CONST_DEFAULT;
    struct compilation a;
    struct compilation b;
    struct text first = {0};
    struct text second = {0};
    struct ir_module program;
    struct interface *iface;
    char error[160] = "";
    size_t at = SIZE_MAX;
    size_t i;

    compilation_open(&a);
    build_library(&a, "boxes",
                  "pub class Box { pub w: int = 1, pub h: int = 2 }\n"
                  "pub class Shelf { pub box: Box = Box { w: 3 }, "
                  "pub n: int = 4 }\n",
                  &first);
    for (i = 0; i + sizeof value <= first.length; i++) {
        if (memcmp(first.data + i, value, sizeof value) == 0) {
            at = i;
        }
    }
    CHECK(at != SIZE_MAX);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "boxes");
    iface = compilation_read(&b, (const uint8_t *)first.data, first.length,
                             &program, error, sizeof error);
    CHECK_STR(error, "");
    CHECK(iface != NULL);
    if (iface != NULL) {
        antl_write(&second, iface, &program, false);
        CHECK(first.length == second.length &&
              memcmp(first.data, second.data, first.length) == 0);
    }
    if (at != SIZE_MAX) {
        refuses_poke(&first, at + 5, &left_out, 1);
        refuses_poke(&first, at, &left_out, 1);
    }
    text_free(&first);
    text_free(&second);
    ir_module_free(&program);
    compilation_close(&b);
    compilation_close(&a);
}

static void poke_u32(uint8_t out[4], uint32_t v)
{
    out[0] = (uint8_t)v;
    out[1] = (uint8_t)(v >> 8);
    out[2] = (uint8_t)(v >> 16);
    out[3] = (uint8_t)(v >> 24);
}

/* A library whose records name what a well-formed file never does. Each
   file below is written from source and read back first, then refused
   with one record changed. */
static const char record_source[] =
    "pub const ZZK: int = 1;\n"
    "pub const ZZF: f64 = 1.5;\n"
    "pub const ZZT: []u8 = b\"abc\";\n"
    "pub enum ZE: u8 { A, B }\n"
    "pub struct ZB { zw: i8 : 3, zv: i8 : 2 }\n"
    "pub class ZC\n"
    "{\n"
    "    n: int = 0,\n"
    "    pub fn zzm(self) -> int\n"
    "    {\n"
    "        return self.n;\n"
    "    }\n"
    "}\n"
    "pub fn zbits(b: ZB) -> int { return b.zw as int; }\n"
    "pub fn zloop(x: int) -> int\n"
    "{\n"
    "    let t = 0;\n"
    "    for i in 0..x {\n"
    "        if i > 2 {\n"
    "            return i;\n"
    "        }\n"
    "    }\n"
    "    return t;\n"
    "}\n";

/* The first instruction of op at or after from whose operand number
   operand is a block, or SIZE_MAX. An instruction starts with its op,
   its type, its line and its result, and each operand is 10 bytes. */
static size_t block_operand(const struct text *bytes, uint8_t op,
                            int operand)
{
    const uint8_t *p = (const uint8_t *)bytes->data;
    size_t at = (size_t)(10 + 10 * operand);
    size_t i;

    for (i = 0; i + 40 <= bytes->length; i++) {
        if (p[i] == op && p[i + 1] == IR_VOID && p[i + 6] == 0xff &&
            p[i + 7] == 0xff && p[i + 8] == 0xff && p[i + 9] == 0xff &&
            p[i + at] == IR_BLOCK && p[i + at + 1] == IR_VOID) {
            return i + at;
        }
    }
    check_failures++;
    fprintf(stderr, "no block operand of op %u\n", op);
    return SIZE_MAX;
}

/* The element index of the first slice record before end, which is the
   one slice of record_source. */
static size_t find_slice(const struct text *bytes, size_t end)
{
    const uint8_t *p = (const uint8_t *)bytes->data;
    size_t i;

    for (i = ANTL_PREFIX_SIZE; i + 5 <= end; i++) {
        if (p[i] == TYPE_SLICE && p[i + 2] == 0 && p[i + 3] == 0 &&
            p[i + 4] == 0 && p[i + 1] < 16) {
            return i + 1;
        }
    }
    check_failures++;
    fprintf(stderr, "no slice record\n");
    return SIZE_MAX;
}

static void damaged_records(void)
{
    struct compilation s;
    struct text bytes = {0};
    uint8_t value[10];
    size_t at;
    uint32_t int_type;
    uint32_t f64_type;
    uint32_t fn_type;

    compilation_open(&s);
    if (!build_library(&s, "zz", record_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));
    int_type = u32_at(&bytes, name_end(&bytes, "ZZK", false));
    f64_type = u32_at(&bytes, name_end(&bytes, "ZZF", false));
    fn_type = u32_at(&bytes, name_end(&bytes, "zbits", false));

    /* S12 of the first audit: a member of a class body whose type is `int`,
       and one whose type has a parameter the declaration did not write. */
    at = name_end(&bytes, "zzm", false);
    poke_u32(value, int_type);
    refuses_poke(&bytes, at, value, 4);
    poke_u32(value, fn_type);
    refuses_poke(&bytes, at, value, 4);

    /* The class with the mark of an exported item. The items start at `ZZK`,
       and the marks follow the name and the type. */
    at = name_end(&bytes, "ZZK", false);
    if (at != SIZE_MAX) {
        struct text items = {bytes.data + at, bytes.length - at,
                             bytes.length - at};
        at += name_end(&items, "ZC", false) + 4;
        value[0] = 1;
        refuses_poke(&bytes, at, value, 1);
        value[0] = 0;
        CHECK(reads_poked(&bytes, at, value, 1));
    }

    /* S15 of the first audit: a jump and a branch whose target is the integer
       65536. */
    memset(value, 0, sizeof value);
    value[0] = IR_INT;
    value[1] = IR_VOID;
    value[4] = 1;
    refuses_poke(&bytes, block_operand(&bytes, IR_JUMP, 0), value, 10);
    refuses_poke(&bytes, block_operand(&bytes, IR_BRANCH, 1), value, 10);
    refuses_poke(&bytes, block_operand(&bytes, IR_BRANCH, 2), value, 10);

    /* M3 of the first audit: a bitfield of 40 bits on an `i8` field, in the
       type table and in the aggregate of the IR. */
    value[0] = 40;
    refuses_poke(&bytes, name_end(&bytes, "zw", false) + 4, value, 1);
    refuses_poke(&bytes, name_end(&bytes, "zw", true) + 5, value, 1);

    /* The field of the aggregate of the IR with an extension past the
       zero extension, which follows the width of its bitfield. */
    value[0] = 3;
    refuses_poke(&bytes, name_end(&bytes, "zw", true) + 6, value, 1);

    /* M4 of the first audit: an aggregate of the IR aligned to 3. Before its
       first field stand the count, the empty length text, the length and the
       alignment. */
    at = name_end(&bytes, "zw", true) - 6 - 4 - 4 - 4 - 8;
    memset(value, 0, sizeof value);
    value[0] = 3;
    refuses_poke(&bytes, at, value, 8);

    /* M5 of the first audit: the text constant of `ZZT` typed as a slice of
       `int`. The slice is the one record of its kind in the type table, which
       ends before the items. */
    at = find_slice(&bytes, name_end(&bytes, "ZZK", false));
    poke_u32(value, int_type);
    refuses_poke(&bytes, at, value, 4);

    /* M6 of the first audit: the enum `ZE` over `f64`. */
    at = name_end(&bytes, "ZE", false);
    poke_u32(value, f64_type);
    refuses_poke(&bytes, at, value, 4);
    /* The count of the values of `ZE`, which stands after its base. An enum
       may have none, by T490, and the two values the file holds are then no
       records of the type table. */
    poke_u32(value, 0);
    refuses_poke(&bytes, at + 4, value, 4);
    poke_u32(value, 1);
    refuses_poke(&bytes, at + 4, value, 4);
    poke_u32(value, 3);
    refuses_poke(&bytes, at + 4, value, 4);
    poke_u32(value, UINT32_MAX);
    refuses_poke(&bytes, at + 4, value, 4);

    text_free(&bytes);
    compilation_close(&s);
}

/* Whether the file reads into a program whose IR passes the verifier,
   as the driver takes a library it links. */
static bool verifies_file(const uint8_t *data, size_t size)
{
    struct compilation s;
    struct ir_module program;
    struct text errors = {0};
    char error[160] = "";
    bool ok;

    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    ok = compilation_read(&s, data, size, &program, error,
                          sizeof error) != NULL &&
         ir_verify(&program, &errors);
    text_free(&errors);
    ir_module_free(&program);
    compilation_close(&s);
    return ok;
}

/* The flags of the struct whose first field is field, in the type table.
   Between them stand its alignment and the count of its fields. */
static size_t type_flags(const struct text *bytes, const char *field)
{
    return name_end(bytes, field, false) - strlen(field) - 4 - 4 - 8 - 1;
}

/* The flags of the aggregate of the IR whose first field is field.
   Between them stand its alignment, its length, its empty length text
   and the count of its fields. */
static size_t agg_flags(const struct text *bytes, const char *field)
{
    return name_end(bytes, field, true) - strlen(field) - 4 - 4 - 4 - 4 -
           8 - 1;
}

/* A library of a plain struct, whose records of the type table and of the
   IR the test below damages. */
static const char fields_source[] =
    "pub struct Z3 { za: i32, zb: i32, zc: i32 }\n"
    "pub fn zz(t: Z3) -> int { return 0; }\n";

static void damaged_fields(void)
{
    /* Bit 4 of the flags of a type and bit 6 of the form of a field
       marked a singleton and a `mutable` field. */
    static const uint8_t type_flag = 16;
    static const uint8_t field_form = 64;
    static const uint8_t agg_flag = 2;
    struct compilation s;
    struct text bytes = {0};
    uint8_t value[4];
    size_t at;

    compilation_open(&s);
    if (build_library(&s, "zs", fields_source, &bytes)) {
        CHECK(verifies_file((const uint8_t *)bytes.data, bytes.length));
        /* The places of the flags hold what the source gave, and a flag
           past the last is refused, in both tables. */
        CHECK(((const uint8_t *)bytes.data)[type_flags(&bytes, "za")] == 0);
        CHECK(((const uint8_t *)bytes.data)[agg_flags(&bytes, "za")] == 0);
        refuses_poke(&bytes, type_flags(&bytes, "za"), &type_flag, 1);
        refuses_poke(&bytes, agg_flags(&bytes, "za"), &agg_flag, 1);
        /* The form of the field follows its name, its type and its
           width. */
        refuses_poke(&bytes, name_end(&bytes, "za", false) + 4 + 1,
                     &field_form, 1);
        /* The count of the fields in the IR, one short, one over and past
           every byte of the file. It follows the alignment, the length and
           the empty length text. */
        at = agg_flags(&bytes, "za") + 1 + 8 + 4 + 4;
        poke_u32(value, 2);
        refuses_poke(&bytes, at, value, 4);
        poke_u32(value, 4);
        refuses_poke(&bytes, at, value, 4);
        poke_u32(value, UINT32_MAX);
        refuses_poke(&bytes, at, value, 4);
        /* Every shorter file fails without reading past its end. */
        for (at = 8; at < bytes.length; at++) {
            refuses_file((const uint8_t *)bytes.data, at, NULL);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* A library of constants: a class with defaults, and a class whose
   descriptor is a global with a value. */
static const char const_source[] =
    "pub class ZN { zp: ?*int = none, zi: int = 3 }\n"
    "pub class ZD\n"
    "{\n"
    "    n: int = 0,\n"
    "    pub fn zdn(self) -> int\n"
    "    {\n"
    "        return self.n;\n"
    "    }\n"
    "}\n";

static bool same_name(const struct name *n, const char *text)
{
    return n->length == strlen(text) && memcmp(n->text, text, n->length) == 0;
}

/* The type of the field field of the class or struct name of the file,
   or NULL when the file is refused. */
static const struct type *field_type_of(const struct text *bytes,
                                        struct compilation *s,
                                        const char *name,
                                        const char *field)
{
    struct ir_module program;
    const struct interface *iface;
    const struct type *found = NULL;
    char error[160] = "";
    size_t i;
    size_t j;

    ir_module_init(&program, &s->arena, "main");
    iface = compilation_read(s, (const uint8_t *)bytes->data, bytes->length,
                             &program, error, sizeof error);
    for (i = 0; iface != NULL && i < iface->item_count; i++) {
        const struct type *t = iface->items[i]->type;
        if (iface->items[i]->kind != SYMBOL_STRUCT ||
            !same_name(&t->name, name)) {
            continue;
        }
        for (j = 0; j < t->field_count; j++) {
            if (same_name(&t->fields[j].name, field)) {
                found = t->fields[j].type;
            }
        }
    }
    ir_module_free(&program);
    return found;
}

/* The first global of the program whose value is an aggregate that
   opens with a scalar item. */
static const struct ir_global *valued_global(const struct ir_module *program)
{
    size_t i;

    for (i = 0; i < program->global_count; i++) {
        const struct ir_global *g = program->globals[i];
        if (g->value != NULL && g->value->kind == IR_CONST_AGG &&
            g->value->item_count > 0 &&
            g->value->items[0].kind != IR_CONST_NONE &&
            g->value->items[0].kind != IR_CONST_AGG) {
            return g;
        }
    }
    return NULL;
}

/* The value of the last item of s inside holders optionals. */
static void held_none(struct damaged *s, uint32_t holders)
{
    struct symbol *last = s->written->items[s->written->item_count - 1];
    struct const_value *value = arena_alloc(s->arena, sizeof *value);

    CHECK(last->kind == SYMBOL_CONST && last->value->kind == CONST_NULL);
    *value = *last->value;
    CHECK(value->as.holders == 1);
    value->as.holders = holders;
    last->value = value;
}

static void none_in_every_optional(struct damaged *s)
{
    held_none(s, 2);
}

static void none_in_a_number(struct damaged *s)
{
    held_none(s, 3);
}

/* T1441: `none` inside optionals that hold it. A `??int` has two of them, and
   the value inside both is an `int`, which holds no `none`. */
static void held_nones(void)
{
    static const char source[] = "const N: ?int = none;\n"
                                 "pub const HELD: ??int = N;\n";
    void (*const damages[])(struct damaged *) = {
        NULL, none_in_every_optional, none_in_a_number};
    size_t i;

    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        struct compilation s;
        struct text bytes = {0};
        compilation_open(&s);
        CHECK(build_damaged(&s, "held", source, damages[i], &bytes));
        CHECK(reads_file(&bytes) == (damages[i] == NULL));
        text_free(&bytes);
        compilation_close(&s);
    }
}

/* The first offset of the count bytes of pattern in bytes, which must
   hold them. */
static size_t bytes_at(const struct text *bytes, const uint8_t *pattern,
                       size_t count)
{
    size_t at;

    for (at = 0; at + count <= bytes->length; at++) {
        if (memcmp(bytes->data + at, pattern, count) == 0) {
            return at;
        }
    }
    check_failures++;
    fprintf(stderr, "no such bytes in the file\n");
    return SIZE_MAX;
}

/* The facts of a function name a parameter and a field by their numbers. */
enum { FACT_STORE = 1 };

/* The fact of `take` that stores the pointer. */
static struct fact *stored_fact(struct damaged *s)
{
    struct symbol *sym = s->written->items[FACT_STORE];

    CHECK(sym->facts != NULL && sym->facts->count == 1);
    return &sym->facts->items[0];
}

static void fact_of_no_parameter(struct damaged *s)
{
    stored_fact(s)->param = 2;
}

static void fact_into_no_parameter(struct damaged *s)
{
    stored_fact(s)->to = 2;
}

static void fact_of_no_field(struct damaged *s)
{
    stored_fact(s)->from.steps[0].index = 1;
}

static void fact_of_a_type_without_fields(struct damaged *s)
{
    struct fact *f = stored_fact(s);

    f->from.steps[0].of = f->from.steps[0].of->fields[0].type;
}

static void fact_of_an_element_too_far(struct damaged *s)
{
    struct fact *f = stored_fact(s);

    f->from.steps[0].of = NULL;
    f->from.steps[0].index = FACT_ELEMENTS + 1;
}

/* A library file whose facts name a parameter or a field that is not there is
   damaged. [M-14] */
static void damaged_facts(void)
{
    static const char source[] =
        "pub struct Holder {\n"
        "    p: *int,\n"
        "}\n"
        "pub fn take(to: *Holder, h: *Holder) {\n"
        "    to.p = h.p;\n"
        "}\n";
    void (*const damages[])(struct damaged *) = {
        NULL,
        fact_of_no_parameter,
        fact_into_no_parameter,
        fact_of_no_field,
        fact_of_a_type_without_fields,
        fact_of_an_element_too_far};
    size_t i;

    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        struct compilation s;
        struct compilation reader;
        struct ir_module program;
        struct text bytes = {0};
        char error[160] = "";
        bool read;
        compilation_open(&s);
        CHECK(build_damaged(&s, "facts", source, damages[i], &bytes));
        compilation_open(&reader);
        ir_module_init(&program, &reader.arena, "main");
        read = compilation_read(&reader, (const uint8_t *)bytes.data,
                                bytes.length, &program, error,
                                sizeof error) != NULL;
        CHECK(read == (damages[i] == NULL));
        CHECK(read || strncmp(error, "is damaged at byte ", 19) == 0);
        ir_module_free(&program);
        compilation_close(&reader);
        if (damages[i] == NULL) {
            /* One fact, of the parameter 1: a store into the parameter 0 of
               what one step reads. A fact is a result, a store, a place or
               the element of a `next`, so its kind is 3 at most. */
            const uint8_t fact[] = {1, 1, 1, 0, 1};
            const uint8_t kind = 4;
            size_t at = bytes_at(&bytes, fact, sizeof fact);
            CHECK(at < bytes.length);
            refuses_poke(&bytes, at + 2, &kind, 1);
        }
        text_free(&bytes);
        compilation_close(&s);
    }
}

static void damaged_constants(void)
{
    struct compilation s;
    struct compilation r;
    struct text bytes = {0};
    struct ir_module program;
    const struct ir_global *g;
    char error[160] = "";
    uint8_t value[8];
    size_t at;
    uint32_t own;
    uint32_t i;

    compilation_open(&s);
    if (!build_library(&s, "zk", const_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));

    /* The default `none` of `zp` given each other type of the table:
       a file that reads has a pointer or a function that may be `none`
       there, and never `*ZD`. */
    at = name_end(&bytes, "zp", false);
    own = u32_at(&bytes, at);
    for (i = 0; i < 64; i++) {
        struct compilation t;
        struct text poked = {0};
        const struct type *type;
        if (i == own) {
            continue;
        }
        text_append_bytes(&poked, bytes.data, bytes.length);
        poke_u32((uint8_t *)poked.data + at, i);
        compilation_open(&t);
        type = field_type_of(&poked, &t, "ZN", "zp");
        CHECK(type == NULL || types_is_nullable(type));
        compilation_close(&t);
        text_free(&poked);
    }

    /* S23 of the second audit: the scalar of the first item of a global's
       value made an aggregate and void. The global's name, its size, its
       alignment, its bytes, its relocations and its marks come before the
       value, and the value opens with its kind, its scalar, its count and its
       aggregate. */
    compilation_open(&r);
    ir_module_init(&program, &r.arena, "main");
    CHECK(compilation_read(&r, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    g = valued_global(&program);
    CHECK(g != NULL);
    if (g != NULL) {
        size_t name = name_end(&bytes, g->name, false);
        uint64_t size = (uint64_t)u32_at(&bytes, name) |
                        (uint64_t)u32_at(&bytes, name + 4) << 32;
        size_t relocs = name + 8 + 8 + (size_t)size;
        size_t item = relocs + 4 + 13 * (size_t)u32_at(&bytes, relocs) + 1 +
                      1 + 1 + 8 + 5;
        CHECK(((const uint8_t *)bytes.data)[item] ==
              (uint8_t)g->value->items[0].kind);
        value[0] = IR_AGG;
        refuses_poke(&bytes, item + 1, value, 1);
        value[0] = IR_VOID;
        refuses_poke(&bytes, item + 1, value, 1);
        /* The alignment of the global, 3. */
        memset(value, 0, sizeof value);
        value[0] = 3;
        refuses_poke(&bytes, name + 8, value, 8);
    }
    ir_module_free(&program);
    compilation_close(&r);

    text_free(&bytes);
    compilation_close(&s);
}

/* A library with two public module variables. `f32` stands in its type
   table for `zf` alone. */
static const char variable_source[] =
    "pub class ZW { n: int = 0 }\n"
    "pub struct ZS { p: *int, w: *ZW }\n"
    "pub let zv: ?*int = none;\n"
    "pub let zf: f32 = 0.0;\n";

/* The type of the module variable name of the file, or NULL when the file
   is refused. */
static const struct type *variable_type_of(const struct text *bytes,
                                           struct compilation *s,
                                           const char *name)
{
    struct ir_module program;
    const struct interface *iface;
    const struct type *found = NULL;
    char error[160] = "";
    size_t i;

    ir_module_init(&program, &s->arena, "main");
    iface = compilation_read(s, (const uint8_t *)bytes->data, bytes->length,
                             &program, error, sizeof error);
    for (i = 0; iface != NULL && i < iface->item_count; i++) {
        if (iface->items[i]->kind == SYMBOL_GLOBAL &&
            same_name(&iface->items[i]->name, name)) {
            found = iface->items[i]->type;
        }
    }
    ir_module_free(&program);
    return found;
}

/* The bytes with the one byte at at made value, read for the type of the
   module variable name. */
static const struct type *poked_variable_type(const struct text *bytes,
                                              size_t at, uint8_t value,
                                              struct compilation *t,
                                              const char *name)
{
    struct text poked = {0};
    const struct type *type;

    text_append_bytes(&poked, bytes->data, bytes->length);
    ((uint8_t *)poked.data)[at] = value;
    type = variable_type_of(&poked, t, name);
    text_free(&poked);
    return type;
}

/* The record of a public module variable given each other type of the
   table: a file that reads has a type `P-5` allows there, and never a
   class value or a `*int`. The type table may
   hold `void`, the type of `none` and the error type for the trees, by
   read_type of antl_read.c, so each byte of the table that could be the
   record of `f32` is made the error type: no file that reads gives `zf`
   that type. */
static void damaged_variables(void)
{
    struct compilation s;
    struct text bytes = {0};
    size_t at;
    size_t k;
    uint32_t own;
    uint32_t i;
    int refused = 0;

    compilation_open(&s);
    if (!build_library(&s, "zm", variable_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    {
        struct compilation t;
        const struct type *type;
        compilation_open(&t);
        type = variable_type_of(&bytes, &t, "zv");
        CHECK(type != NULL && type->kind == TYPE_POINTER && type->nullable);
        type = variable_type_of(&bytes, &t, "zf");
        CHECK(type != NULL && type->kind == TYPE_F32);
        compilation_close(&t);
    }
    at = name_end(&bytes, "zv", false);
    own = u32_at(&bytes, at);
    for (i = 0; i < 64; i++) {
        struct compilation t;
        struct text poked = {0};
        const struct type *type;
        if (i == own) {
            continue;
        }
        text_append_bytes(&poked, bytes.data, bytes.length);
        poke_u32((uint8_t *)poked.data + at, i);
        compilation_open(&t);
        type = variable_type_of(&poked, &t, "zv");
        if (type == NULL) {
            refused++;
        } else {
            CHECK(!types_holds_class(type) &&
                  !(type->kind == TYPE_POINTER && !type->nullable));
        }
        compilation_close(&t);
        text_free(&poked);
    }
    CHECK(refused > 0);
    for (k = 0; k < at; k++) {
        struct compilation t;
        const struct type *type;
        if (((const uint8_t *)bytes.data)[k] != TYPE_F32) {
            continue;
        }
        compilation_open(&t);
        type = poked_variable_type(&bytes, k, TYPE_ERROR, &t, "zf");
        CHECK(type == NULL || type->kind != TYPE_ERROR);
        compilation_close(&t);
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* bytes with the relocations of the global named name, which has none,
   replaced by count addresses at offsets, each of global 0. */
static void with_targets(const struct text *bytes, const char *name,
                         const uint64_t *offsets, uint32_t count,
                         uint8_t to_function, uint32_t target,
                         struct text *out)
{
    size_t at = name_end(bytes, name, false);
    uint64_t size = (uint64_t)u32_at(bytes, at) |
                    (uint64_t)u32_at(bytes, at + 4) << 32;
    size_t relocs = at + 8 + 8 + (size_t)size;
    uint8_t word[8];
    uint32_t i;
    int k;

    CHECK(u32_at(bytes, relocs) == 0);
    out->length = 0;
    text_append_bytes(out, bytes->data, relocs);
    poke_u32(word, count);
    text_append_bytes(out, word, 4);
    for (i = 0; i < count; i++) {
        for (k = 0; k < 8; k++) {
            word[k] = (uint8_t)(offsets[i] >> (8 * k));
        }
        text_append_bytes(out, word, 8);
        poke_u32(word, target);
        text_append_bytes(out, word, 4);
        word[0] = to_function;
        text_append_bytes(out, word, 1);
    }
    text_append_bytes(out, bytes->data + relocs + 4,
                      bytes->length - relocs - 4);
}

/* bytes with the addresses at offsets inside the data of the global name,
   each of global or function 0. */
static void with_relocations(const struct text *bytes, const char *name,
                             const uint64_t *offsets, uint32_t count,
                             uint8_t to_function, struct text *out)
{
    with_targets(bytes, name, offsets, count, to_function, 0, out);
}

/* The addresses of a global each take eight bytes inside its data, apart
   from the others. A library file is the one source of a global whose
   addresses break that, so the reader refuses one that ends past the
   data or overlaps another. */
static void damaged_relocations(void)
{
    static const char source[] =
        "pub fn text() -> str\n"
        "{\n"
        "    return \"abcdefghijklmnopqrstuvwxyz\";\n"
        "}\n";
    static const uint64_t apart[] = {0, 8};
    static const uint64_t overlap[] = {0, 4};
    static const uint64_t past[] = {24};
    struct compilation s;
    struct text bytes = {0};
    struct text changed = {0};

    compilation_open(&s);
    if (!build_library(&s, "zr", source, &bytes)) {
        compilation_close(&s);
        return;
    }
    with_relocations(&bytes, "0", apart, 2, 0, &changed);
    CHECK(reads_file(&changed));
    with_relocations(&bytes, "0", overlap, 2, 0, &changed);
    refuses_file((const uint8_t *)changed.data, changed.length, NULL);
    with_relocations(&bytes, "0", past, 1, 0, &changed);
    refuses_file((const uint8_t *)changed.data, changed.length, NULL);
    /* Rule 14: whether the target is a function is a flag, and the marks
       of a global take bits 0 to 3. */
    with_relocations(&bytes, "0", apart, 2, 2, &changed);
    refuses_file((const uint8_t *)changed.data, changed.length, NULL);
    /* An address of the one function of the file, and of a function and
       a global past those the file holds. */
    with_relocations(&bytes, "0", apart, 1, 1, &changed);
    CHECK(reads_file(&changed));
    with_targets(&bytes, "0", apart, 1, 1, 1, &changed);
    refuses_file((const uint8_t *)changed.data, changed.length, NULL);
    with_targets(&bytes, "0", apart, 1, 0, 99, &changed);
    refuses_file((const uint8_t *)changed.data, changed.length, NULL);
    {
        size_t at = name_end(&bytes, "0", false);
        uint64_t size = (uint64_t)u32_at(&bytes, at) |
                        (uint64_t)u32_at(&bytes, at + 4) << 32;
        size_t marks = at + 8 + 8 + (size_t)size + 4;
        const uint8_t unknown = (uint8_t)(bytes.data[marks] | 16);
        refuses_poke(&bytes, marks, &unknown, 1);
    }
    text_free(&changed);
    text_free(&bytes);
    compilation_close(&s);
}

/* A library whose signature records the tests below change. `zsmall`
   gives a `bool`, so its record carries the range of the result, and
   `labs` is a function of C. */
static const char signature_source[] =
    "import anti.c;\n"
    "extern fn labs(n: c.long) -> c.long;\n"
    "pub fn zsmall(x: int) -> bool { return x > 3; }\n"
    "pub fn zcall(n: int) -> int { return labs(n as c.long) as int; }\n";

/* The byte of the flags of the signature record of the function name of
   the module module, which is "" for a function of C. The record starts
   with its flags and its effects, then the module and the name, each a
   count of four bytes and the bytes. */
static size_t signature_at(const struct text *bytes, const char *module,
                           const char *name)
{
    const uint8_t *p = (const uint8_t *)bytes->data;
    size_t m = strlen(module);
    size_t n = strlen(name);
    size_t i;

    for (i = 2; i + 8 + m + n <= bytes->length; i++) {
        if (p[i] == m && p[i + 1] == 0 && p[i + 2] == 0 && p[i + 3] == 0 &&
            memcmp(p + i + 4, module, m) == 0 && p[i + 4 + m] == n &&
            p[i + 5 + m] == 0 && p[i + 6 + m] == 0 && p[i + 7 + m] == 0 &&
            memcmp(p + i + 8 + m, name, n) == 0) {
            return i - 2;
        }
    }
    check_failures++;
    fprintf(stderr, "no signature record of %s\n", name);
    return SIZE_MAX;
}

/* The byte of the result of the signature record at at: after the flags,
   the effects, the module, the name and the signature text. */
static size_t signature_result(const struct text *bytes, size_t at)
{
    size_t m;
    size_t n;

    if (at == SIZE_MAX) {
        return SIZE_MAX;
    }
    m = u32_at(bytes, at + 2);
    n = u32_at(bytes, at + 6 + m);
    return at + 10 + m + n + 4 + u32_at(bytes, at + 10 + m + n);
}

/* The signature records of a function of the IR name what a well-formed
   file never does: a result of no IR type, a result range on a result of
   no integer type or one its type does not hold or that holds one value,
   an extension past the zero extension, facts of a parameter past its two
   bits, a class of memory effects past the last one, the flag of a function that
   allocates on a function of C that gives no pointer, a variadic function
   of Anti and an exported function of C. Each file is read back first. */
static void damaged_signatures(void)
{
    struct compilation s;
    struct text bytes = {0};
    uint8_t value[8];
    size_t small;
    size_t call;
    size_t labs;
    size_t result;

    compilation_open(&s);
    if (!build_library(&s, "zz", signature_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));
    small = signature_at(&bytes, "zz", "zsmall");
    call = signature_at(&bytes, "zz", "zcall");
    labs = signature_at(&bytes, "", "labs");
    if (small == SIZE_MAX || call == SIZE_MAX || labs == SIZE_MAX) {
        text_free(&bytes);
        compilation_close(&s);
        return;
    }
    CHECK(((const uint8_t *)bytes.data)[small] & 128);
    result = signature_result(&bytes, small);

    /* The result, then its aggregate, its extension and its range. */
    value[0] = 0xff;
    refuses_poke(&bytes, result, value, 1);
    value[0] = IR_VOID;
    refuses_poke(&bytes, result, value, 1);
    value[0] = IR_F32;
    refuses_poke(&bytes, result, value, 1);
    value[0] = 3;
    refuses_poke(&bytes, result + 5, value, 1);
    memset(value, 0, sizeof value);
    value[1] = 1;
    refuses_poke(&bytes, result + 6, value, 8);
    refuses_poke(&bytes, result + 14, value, 8);
    memcpy(value, (const uint8_t *)bytes.data + result + 6, 8);
    refuses_poke(&bytes, result + 14, value, 8);

    /* The facts of the `int` parameter of `zsmall`, after the range, the
       file, the line, the count of the parameters and the type, the
       extension and the aggregate of the parameter. Two bits name them. */
    value[0] = 4;
    refuses_poke(&bytes, result + 40, value, 1);

    /* The flags: 64 on `labs`, 2 on `zcall` and 4 on `labs`. */
    value[0] = (uint8_t)(((const uint8_t *)bytes.data)[labs] | 64);
    refuses_poke(&bytes, labs, value, 1);
    value[0] = (uint8_t)(((const uint8_t *)bytes.data)[call] | 2);
    refuses_poke(&bytes, call, value, 1);
    value[0] = (uint8_t)(((const uint8_t *)bytes.data)[labs] | 4);
    refuses_poke(&bytes, labs, value, 1);

    /* The memory effects, two bits for three classes, and the guarantees
       above them. The reader takes the last class and refuses the value
       after it, with and without guarantees. */
    value[0] = IR_EFFECTS_WRITES_ARGS;
    CHECK(reads_poked(&bytes, labs + 1, value, 1));
    value[0] = IR_EFFECTS_WRITES_ARGS + 1;
    refuses_poke(&bytes, labs + 1, value, 1);
    value[0] = (uint8_t)(IR_EFFECTS_WRITES_ARGS + 1 | IR_GUARANTEES << 2);
    refuses_poke(&bytes, labs + 1, value, 1);
    refuses_poke(&bytes, small + 1, value, 1);

    text_free(&bytes);
    compilation_close(&s);
}

/* Rule 14: the address of a constant of the IR names a global by an index
   of 64 bits, which the reader holds to the count of the globals whole.
   The descriptor of `V2` starts with the address of its name. */
static void wide_addresses(void)
{
    struct compilation s;
    struct text bytes = {0};
    size_t at;
    uint64_t size;
    size_t item;
    const uint8_t high = 1;

    compilation_open(&s);
    if (!build_library(&s, "vec", vec_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    at = name_end(&bytes, "V2.descriptor", false);
    size = (uint64_t)u32_at(&bytes, at) | (uint64_t)u32_at(&bytes, at + 4)
                                              << 32;
    /* The size, the alignment, the data, no addresses, the marks, and
       the kind, the type, the count and the aggregate of the value. */
    item = at + 8 + 8 + (size_t)size + 4 + 1 + 1 + 1 + 8 + 5;
    CHECK(item + 10 <= bytes.length &&
          (uint8_t)bytes.data[item] == IR_CONST_ADDR);
    CHECK(reads_file(&bytes));
    refuses_poke(&bytes, item + 2 + 4, &high, 1);
    text_free(&bytes);
    compilation_close(&s);
}

/* M336: `Object` of `anti.lang`, which the compiler declares, in the
   signature of a function and in the body of a generic. */
static const char declared_source[] =
    "pub fn every(o: *Object) -> int {\n"
    "    return 0;\n"
    "}\n"
    "pub fn held<T>(o: *Object, extra: T) -> bool {\n"
    "    let copy = o;\n"
    "    return copy == o;\n"
    "}\n";

/* The symbol of the item name of lib, or NULL. */
static const struct symbol *item_of(const struct interface *lib,
                                    const char *name)
{
    size_t i;

    for (i = 0; lib != NULL && i < lib->item_count; i++) {
        if (lib->items[i]->name.length == strlen(name) &&
            memcmp(lib->items[i]->name.text, name, strlen(name)) == 0) {
            return lib->items[i];
        }
    }
    return NULL;
}

/* M336: a library file names each type the compiler declares and
   declares none, and the reader gives the compiler's own type for each
   name. The file reads back and writes again byte for byte. */
static void declared_types(void)
{
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct text again = {0};
    struct ir_module program;
    const struct interface *read;
    const struct symbol *every;
    char error[160] = "";

    compilation_open(&a);
    if (!build_library(&a, "decl", declared_source, &bytes)) {
        compilation_close(&a);
        return;
    }
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "decl");
    read = compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                            &program, error, sizeof error);
    CHECK_STR(error, "");
    every = item_of(read, "every");
    CHECK(every != NULL && every->type->param_count == 1);
    if (every != NULL && every->type->param_count == 1) {
        struct type *const *p = every->type->params;
        CHECK(p[0]->element == types_object(&b.types));
    }
    if (read != NULL) {
        antl_write(&again, read, &program, false);
        CHECK(again.length == bytes.length &&
              memcmp(again.data, bytes.data, bytes.length) == 0);
    }
    ir_module_free(&program);
    compilation_close(&b);
    text_free(&again);
    text_free(&bytes);
    compilation_close(&a);
}

/* A library file keeps the class records, the mark of a `worker fn` and
   the class and slot of a call through a table. The passes over the
   whole program read them. The program read back prints as the module
   did. */
static void keeps_classes(void)
{
    static const char source[] =
        "pub abstract class Shape\n"
        "{\n"
        "    abstract fn area(self) -> int;\n"
        "}\n"
        "pub interface Named\n"
        "{\n"
        "    fn label(self) -> int;\n"
        "}\n"
        "pub class Square inherits Shape implements Named\n"
        "{\n"
        "    side: int = 2,\n"
        "    concrete fn area(self) -> int\n"
        "    {\n"
        "        return self.side * self.side;\n"
        "    }\n"
        "    pub fn label(self) -> int\n"
        "    {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "pub class Board\n"
        "{\n"
        "    hits: int = 0,\n"
        "    score: int = 0,\n"
        "}\n"
        "pub worker fn tally(part: []int) -> int\n"
        "{\n"
        "    return part.len;\n"
        "}\n"
        "pub fn total(s: *Shape) -> int\n"
        "{\n"
        "    return s.area();\n"
        "}\n";
    struct compilation a;
    struct compilation b;
    struct interface *iface;
    struct ir_module ir;
    struct ir_module program;
    struct module *module;
    struct text bytes = {0};
    struct text before = {0};
    struct text after = {0};
    char error[160] = "";
    bool ok;

    compilation_open(&a);
    module = compilation_check(&a, "shapes", source, &ok);
    ir_module_init(&ir, &a.arena, "shapes");
    if (ok) {
        lower_module(module, "shapes", &ir, false);
    }
    CHECK(ok);
    iface = arena_alloc(&a.arena, sizeof *iface);
    if (ok) {
        sema_interface(module, "shapes", &a.arena, iface);
        antl_write(&bytes, iface, &ir, false);
        ir_print(&before, &ir);
    }
    CHECK(strstr(text_cstr(&before), "class shapes.Square") != NULL);
    CHECK(strstr(text_cstr(&before), "worker fn shapes.tally") != NULL);
    CHECK(strstr(text_cstr(&before),
                 " table @shapes.Shape.descriptor:written 4") != NULL);
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "");
    CHECK(compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                           &program, error, sizeof error) != NULL);
    CHECK_STR(error, "");
    ir_print(&after, &program);
    CHECK_STR(text_cstr(&after), text_cstr(&before));
    text_free(&bytes);
    text_free(&before);
    text_free(&after);
    ir_module_free(&program);
    ir_module_free(&ir);
    compilation_close(&b);
    compilation_close(&a);
}

/* The global of ir named name in module, or NULL. */
static const struct ir_global *global_in(const struct ir_module *ir,
                                         const char *module, const char *name)
{
    size_t i;

    for (i = 0; i < ir->global_count; i++) {
        const struct ir_global *g = ir->globals[i];
        if (g->module != NULL && strcmp(g->module, module) == 0 &&
            strcmp(g->name, name) == 0) {
            return g;
        }
    }
    return NULL;
}

/* A struct has one descriptor in a program, which the module that
   declares it writes whether a class there names it or not. A module
   that names the struct of another in a field record refers to that
   one, so the two records hold one address. */
static void one_struct_descriptor(void)
{
    static const char vec[] = "pub struct V2 { x: int, y: int }\n"
                              "struct Hidden { v: V2 }\n"
                              "union Bits { i: i32, f: f32 }\n";
    static const char source[] =
        "import vec;\n"
        "struct Holder {\n"
        "    at: vec.V2,\n"
        "    p: ?*vec.V2,\n"
        "}\n";
    struct compilation s;
    struct interface *iface;
    struct ir_module lib;
    struct ir_module ir;
    struct module *module;
    const struct ir_global *g;
    size_t i;
    bool ok;

    compilation_open(&s);
    module = compilation_check(&s, "vec", vec, &ok);
    ir_module_init(&lib, &s.arena, "vec");
    if (ok) {
        lower_module(module, "vec", &lib, false);
    }
    CHECK(ok);
    g = global_in(&lib, "vec", "V2.descriptor");
    CHECK(g != NULL && !g->is_extern && g->value != NULL);
    g = global_in(&lib, "vec", "Hidden.descriptor");
    CHECK(g != NULL && !g->is_extern && g->value != NULL);
    CHECK(global_in(&lib, "vec", "Bits.descriptor") == NULL);
    iface = arena_alloc(&s.arena, sizeof *iface);
    if (ok) {
        sema_interface(module, "vec", &s.arena, iface);
        compilation_add(&s, iface);
    }

    module = compilation_check(&s, "main", source, &ok);
    ir_module_init(&ir, &s.arena, "main");
    if (ok) {
        lower_module(module, "main", &ir, false);
    }
    CHECK(ok);
    g = global_in(&ir, "vec", "V2.descriptor");
    CHECK(g != NULL && g->is_extern && g->value == NULL);
    for (i = 0; i < ir.global_count; i++) {
        const struct ir_global *own = ir.globals[i];
        if (own->module != NULL && strcmp(own->module, "main") == 0 &&
            strstr(own->name, "V2.") != NULL) {
            fprintf(stderr, "main writes %s\n", own->name);
            check_failures++;
        }
    }
    ir_module_free(&ir);
    ir_module_free(&lib);
    compilation_close(&s);
}

static void put_u8(struct text *b, uint8_t v)
{
    text_append_bytes(b, &v, 1);
}

static void put_u32(struct text *b, uint32_t v)
{
    uint8_t out[4];

    poke_u32(out, v);
    text_append_bytes(b, out, 4);
}

static void put_u64(struct text *b, uint64_t v)
{
    put_u32(b, (uint32_t)v);
    put_u32(b, (uint32_t)(v >> 32));
}

static void put_str(struct text *b, const char *s)
{
    put_u32(b, (uint32_t)strlen(s));
    text_append_bytes(b, s, strlen(s));
}

/* The records of the types the declaration of an item spells with a
   module, by 1 of "Answers of 2026-11-23" in docs/decisions.md. The
   count of the first item, `SCALE`, stands at byte 125 after its word of
   R178. A record of three names reads, and one with an empty name, of the
   module, of the type or before it, is damage, which the reader finds at
   the end of the record. */
static void spelling_records(void)
{
    enum { COUNT = 125 };
    static const char *const records[][3] = {
        {"m", "T", "q"}, {"", "T", "q"}, {"m", "", "q"}, {"m", "T", ""}};
    size_t k;

    for (k = 0; k < sizeof records / sizeof records[0]; k++) {
        struct text bytes = {0};
        size_t j;
        text_append_bytes(&bytes, (const char *)scale_antl, COUNT);
        put_u32(&bytes, 1);
        for (j = 0; j < 3; j++) {
            put_str(&bytes, records[k][j]);
        }
        text_append_bytes(&bytes, (const char *)scale_antl + COUNT + 4,
                          sizeof scale_antl - COUNT - 4);
        if (k == 0) {
            CHECK(reads_file(&bytes));
        } else {
            refuses_file((const uint8_t *)bytes.data, bytes.length,
                         "is damaged at byte 143");
        }
        text_free(&bytes);
    }
}

/* Where the tables sit in scale_antl. The count of the type table comes
   first and the items follow the table. Then come the counts of the
   symbolic values and of the aggregates of the IR. */
enum {
    SCALE_TYPES = 83,
    SCALE_ITEMS = 102,
    SCALE_SYMS = 208,
    SCALE_AGGS = 212
};

/* The index of link k of a chain of n: each link names the next one
   forward, or the one before it backward. The end of the chain is the
   link that names none. */
static uint32_t chain_next(uint32_t k, uint32_t n, bool forward)
{
    if (forward) {
        return k + 1 < n ? k + 1 : UINT32_MAX;
    }
    return k > 0 ? k - 1 : UINT32_MAX;
}

/* scale_antl with n symbolic values, each the negation of the next. */
static void sym_chain(struct text *b, uint32_t n, bool forward)
{
    uint32_t k;

    text_append_bytes(b, scale_antl, SCALE_SYMS);
    put_u32(b, n);
    for (k = 0; k < n; k++) {
        uint32_t next = chain_next(k, n, forward);
        put_u8(b, next == UINT32_MAX ? IR_SYM_INT : IR_SYM_OP);
        put_u8(b, IR_I64);
        put_u64(b, 1);
        put_u8(b, IR_VOID);
        put_u32(b, IR_NO_AGG);
        put_u32(b, 0);
        put_u8(b, next == UINT32_MAX ? 0 : IR_NEG);
        put_u32(b, next == UINT32_MAX ? 0 : next);
        put_u32(b, IR_NO_AGG);
    }
    text_append_bytes(b, scale_antl + SCALE_AGGS,
                      sizeof scale_antl - SCALE_AGGS);
}

/* scale_antl with n IR structs, each holding the next. */
static void agg_chain(struct text *b, uint32_t n, bool forward)
{
    char name[16];
    uint32_t k;

    text_append_bytes(b, scale_antl, SCALE_AGGS);
    put_u32(b, n);
    for (k = 0; k < n; k++) {
        uint32_t next = chain_next(k, n, forward);
        snprintf(name, sizeof name, "a%u", (unsigned)k);
        put_u8(b, IR_AGG_STRUCT);
        put_str(b, name);
        put_str(b, "");                 /* no module */
        put_u8(b, IR_FORM_NONE);
        put_u8(b, 0);
        put_u64(b, 0);
        put_u32(b, IR_NO_AGG);
        put_str(b, "");
        put_u32(b, 1);
        put_str(b, "f");
        put_u8(b, next == UINT32_MAX ? IR_I64 : IR_AGG);
        put_u32(b, next);
        put_u8(b, 0);                   /* no bitfield */
        put_u8(b, 0);                   /* no extension */
    }
    text_append_bytes(b, scale_antl + SCALE_AGGS + 4,
                      sizeof scale_antl - SCALE_AGGS - 4);
}

/* scale_antl with n structs after its two types, each holding the next,
   and the last a uint. */
static void struct_chain(struct text *b, uint32_t n, bool forward)
{
    char name[16];
    uint32_t k;

    text_append_bytes(b, scale_antl, SCALE_TYPES);
    put_u32(b, 2 + n);
    text_append_bytes(b, scale_antl + SCALE_TYPES + 4,
                      SCALE_ITEMS - SCALE_TYPES - 4);
    for (k = 0; k < n; k++) {
        uint32_t next = chain_next(k, n, forward);
        snprintf(name, sizeof name, "s%u", (unsigned)k);
        put_u8(b, TYPE_STRUCT);
        put_str(b, "scale");
        put_str(b, name);
        put_u8(b, 0);                   /* a plain struct */
        put_u8(b, 0);
        put_u64(b, 0);
        put_u32(b, 1);
        put_str(b, "f");
        put_u32(b, next == UINT32_MAX ? 0 : 2 + next);
        put_u8(b, 0);
        put_u8(b, FIELD_PLAIN);
        put_u8(b, VIS_PUB);
        put_str(b, "");
        put_u32(b, 0);                  /* no interfaces */
        put_u32(b, 0);                  /* no functions */
        put_u32(b, 0);                  /* no private functions */
        put_u32(b, 0);                  /* no constants */
    }
    /* No field has a default value. */
    for (k = 0; k < n; k++) {
        put_u8(b, 0);
    }
    text_append_bytes(b, scale_antl + SCALE_ITEMS,
                      sizeof scale_antl - SCALE_ITEMS);
}

/* S13 of the first audit: a table of a library file that nests deeper than the
   reader allows is refused. Its entries may point forward, which the reader
   follows on demand, or back. A short chain reads either way. */
static void deep_tables(void)
{
    void (*const chains[])(struct text *, uint32_t, bool) = {
        sym_chain, agg_chain, struct_chain};
    size_t i;

    for (i = 0; i < sizeof chains / sizeof chains[0]; i++) {
        int forward;
        for (forward = 0; forward < 2; forward++) {
            struct text b = {0};
            chains[i](&b, 16, forward != 0);
            CHECK(reads_file(&b));
            text_free(&b);
            chains[i](&b, 300000, forward != 0);
            refuses_file((const uint8_t *)b.data, b.length, NULL);
            text_free(&b);
        }
    }
}

/* scale_antl with n entries of kind after its two types, each built over
   the entry before it and the first over `uint`. Each stands one level
   above the entry it is built over. */
static void type_chain(struct text *b, uint32_t n, uint8_t kind)
{
    uint32_t k;

    text_append_bytes(b, scale_antl, SCALE_TYPES);
    put_u32(b, 2 + n);
    text_append_bytes(b, scale_antl + SCALE_TYPES + 4,
                      SCALE_ITEMS - SCALE_TYPES - 4);
    for (k = 0; k < n; k++) {
        uint32_t below = k == 0 ? 0 : 1 + k;
        put_u8(b, kind);
        switch (kind) {
        case TYPE_POINTER:
            put_u32(b, below);
            put_u8(b, 0);               /* no marks */
            break;
        case TYPE_SLICE:
            put_u32(b, below);
            break;
        case TYPE_ARRAY:
            put_u32(b, below);
            put_u8(b, 0);               /* a number of elements */
            put_u64(b, 2);
            break;
        case TYPE_FN:
            put_u32(b, 0);              /* no parameters */
            put_u32(b, below);
            put_u8(b, 0);
            break;
        default:                        /* a tuple of two */
            put_u32(b, 2);
            put_u32(b, below);
            put_u32(b, below);
            break;
        }
    }
    text_append_bytes(b, scale_antl + SCALE_ITEMS,
                      sizeof scale_antl - SCALE_ITEMS);
}

/* S305: a pointer, a slice, an array, a function type or a tuple of the
   type table nests at most TYPES_NEST_MAX levels deep, as the checker
   holds a type the program writes. A deeper one is refused before a walk
   over its parts recurses once per level. */
static void deep_types(void)
{
    static const uint8_t kinds[] = {TYPE_POINTER, TYPE_SLICE, TYPE_ARRAY,
                                    TYPE_FN, TYPE_TUPLE};
    size_t i;

    for (i = 0; i < sizeof kinds; i++) {
        struct text b = {0};
        type_chain(&b, TYPES_NEST_MAX, kinds[i]);
        CHECK(reads_file(&b));
        text_free(&b);
        type_chain(&b, TYPES_NEST_MAX + 1, kinds[i]);
        refuses_file((const uint8_t *)b.data, b.length, NULL);
        text_free(&b);
    }
}

/* The type of parameter 0 of the item name of lib, or NULL. */
static const struct type *param_of(const struct interface *lib,
                                   const char *name)
{
    size_t i;

    for (i = 0; lib != NULL && i < lib->item_count; i++) {
        const struct symbol *sym = lib->items[i];
        if (sym->name.length == strlen(name) &&
            memcmp(sym->name.text, name, sym->name.length) == 0 &&
            sym->type != NULL && sym->type->kind == TYPE_FN &&
            sym->type->param_count > 0) {
            return sym->type->params[0];
        }
    }
    return NULL;
}

/* S305: a copy of a generic the reader makes stands one level above its
   deepest argument, as the copy the checker makes does, so the limit
   holds a chain of copies as well. */
static void copy_depths(void)
{
    static const char source[] = "pub struct Box<T> { v: T }\n"
                                 "pub fn deep(b: Box<Box<Box<int>>>) -> int {\n"
                                 "    return 0;\n"
                                 "}\n";
    struct compilation a;
    struct compilation b;
    struct text bytes = {0};
    struct ir_module program;
    const struct interface *read;
    const struct type *written;
    const struct type *got;
    char error[160] = "";

    compilation_open(&a);
    if (!build_library(&a, "boxes", source, &bytes)) {
        compilation_close(&a);
        return;
    }
    written = param_of(a.libraries[0], "deep");
    compilation_open(&b);
    ir_module_init(&program, &b.arena, "boxes");
    read = compilation_read(&b, (const uint8_t *)bytes.data, bytes.length,
                            &program, error, sizeof error);
    CHECK_STR(error, "");
    got = param_of(read, "deep");
    CHECK(written != NULL && written->depth == 3);
    CHECK(got != NULL && got->depth == 3);
    ir_module_free(&program);
    compilation_close(&b);
    text_free(&bytes);
    compilation_close(&a);
}

/* M329: a library of structs that nest levels deep, a constant of the
   outermost, which a function keeps as a global of the IR, and an array
   whose length is a sum of levels terms of `size_of`. */
static void deep_source(struct text *out, int levels)
{
    char line[96];
    int k;

    for (k = 0; k < levels; k++) {
        if (k + 1 < levels) {
            snprintf(line, sizeof line, "pub struct D%d { f: D%d }\n", k,
                     k + 1);
        } else {
            snprintf(line, sizeof line, "pub struct D%d { v: int }\n", k);
        }
        text_append(out, line);
    }
    text_append(out, "pub struct Wide { b: [size_of(int)");
    for (k = 1; k < levels; k++) {
        text_append(out, " + size_of(int)");
    }
    text_append(out, "]u8 }\npub const DEEP: D0 = ");
    for (k = 0; k + 1 < levels; k++) {
        snprintf(line, sizeof line, "D%d { f: ", k);
        text_append(out, line);
    }
    snprintf(line, sizeof line, "D%d { v: 1 }", levels - 1);
    text_append(out, line);
    for (k = 0; k + 1 < levels; k++) {
        text_append(out, " }");
    }
    text_append(out, ";\n"
                     "pub fn deep() -> D0 {\n"
                     "    return DEEP;\n"
                     "}\n"
                     "pub fn wide(w: Wide) -> int {\n"
                     "    return 0;\n"
                     "}\n");
}

/* M329: one limit bounds how deep the tables of a library file nest, the
   limit of the checker. A constant of the type table, a constant of the
   IR and a symbolic value that the checker took read back. */
static void deep_values(void)
{
    struct compilation s;
    struct text source = {0};
    struct text bytes = {0};

    deep_source(&source, 100);
    compilation_open(&s);
    if (build_library(&s, "deepv", text_cstr(&source), &bytes)) {
        CHECK(reads_file(&bytes));
    }
    text_free(&bytes);
    text_free(&source);
    compilation_close(&s);
}

/* scale_antl with an entry of the builtin kind and a struct or a class
   whose one field has that type and form. */
static void field_of_kind(struct text *b, uint8_t kind, uint8_t holder,
                          uint8_t form)
{
    text_append_bytes(b, scale_antl, SCALE_TYPES);
    put_u32(b, 4);
    text_append_bytes(b, scale_antl + SCALE_TYPES + 4,
                      SCALE_ITEMS - SCALE_TYPES - 4);
    put_u8(b, kind);
    put_u8(b, holder);
    put_str(b, "scale");
    put_str(b, "s0");
    put_u8(b, 0);                       /* a plain struct */
    put_u8(b, 0);
    put_u64(b, 0);
    put_u32(b, 1);
    put_str(b, "f");
    put_u32(b, 2);
    put_u8(b, 0);
    put_u8(b, form);
    put_u8(b, VIS_PUB);
    put_str(b, "");
    put_u32(b, 0);                      /* no interfaces */
    put_u32(b, 0);                      /* no functions */
    put_u32(b, 0);                      /* no private functions */
    put_u32(b, 0);                      /* no constants */
    put_u8(b, 0);                       /* no default */
    text_append_bytes(b, scale_antl + SCALE_ITEMS,
                      sizeof scale_antl - SCALE_ITEMS);
}

/* Rule 14: the type table carries the type of `none` and the error type
   for the trees, and no field of a struct has either, as none has
   `void`. The base of a class is a class. A field of `int` reads. */
static void field_kinds(void)
{
    static const uint8_t refused[] = {TYPE_VOID, TYPE_NONE, TYPE_ERROR};
    struct text b = {0};
    size_t i;

    field_of_kind(&b, TYPE_I64, TYPE_STRUCT, FIELD_PLAIN);
    CHECK(reads_file(&b));
    text_free(&b);
    for (i = 0; i < sizeof refused; i++) {
        field_of_kind(&b, refused[i], TYPE_STRUCT, FIELD_PLAIN);
        refuses_file((const uint8_t *)b.data, b.length, NULL);
        text_free(&b);
    }
    field_of_kind(&b, TYPE_I64, TYPE_CLASS, FIELD_BASE);
    refuses_file((const uint8_t *)b.data, b.length, NULL);
    text_free(&b);
}

/* Read the library file bytes of module name into a new session and
   write it again into out. False when the reader refuses it. */
static bool read_and_write(const uint8_t *bytes, size_t length,
                           const char *name, struct text *out)
{
    struct compilation s;
    struct ir_module program;
    struct interface *read;
    char error[160] = "";

    compilation_open(&s);
    ir_module_init(&program, &s.arena, name);
    read = compilation_read(&s, bytes, length, &program, error, sizeof error);
    out->length = 0;
    if (read != NULL) {
        antl_write(out, read, &program, false);
    }
    ir_module_free(&program);
    compilation_close(&s);
    return read != NULL;
}

/* Rule 14: a byte that holds a flag holds 0 or 1, and the reader refuses
   any other value. Each byte of 1 is changed to 2 in turn. A reader that
   took the 2 for a 1 would give the file it was written from when it
   writes what it read, so the test refuses that outcome. */
static void flags_refused(const char *name, const char *source)
{
    struct compilation s;
    struct text bytes = {0};
    struct text again = {0};
    uint8_t *copy;
    size_t at;

    compilation_open(&s);
    if (!build_library(&s, name, source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(read_and_write((const uint8_t *)bytes.data, bytes.length, name,
                         &again));
    CHECK(again.length == bytes.length &&
          memcmp(again.data, bytes.data, bytes.length) == 0);
    copy = alloc_zeroed(bytes.length, 1);
    for (at = ANTL_PREFIX_SIZE; at < bytes.length; at++) {
        if ((uint8_t)bytes.data[at] != 1) {
            continue;
        }
        memcpy(copy, bytes.data, bytes.length);
        copy[at] = 2;
        if (read_and_write(copy, bytes.length, name, &again) &&
            again.length == bytes.length &&
            memcmp(again.data, bytes.data, bytes.length) == 0) {
            check_failures++;
            fprintf(stderr, "%s: the flag at byte %zu reads 2 as 1\n", name,
                    at);
        }
    }
    free(copy);
    text_free(&again);
    text_free(&bytes);
    compilation_close(&s);
}

/* S01 of the second audit: the checked tree of a generic that a library file
   carries. Each test below writes the tree of `tree` with one relation the
   checker never leaves, and the reader refuses the file. */
static const char tree_source[] =
    "pub enum TColor: u8 { Red, Green }\n"
    "pub struct TPoint { x: int, y: int }\n"
    "pub fn tpair<T, U>(x: T, y: U) -> T {\n"
    "    return x;\n"
    "}\n"
    "fn tcall(f: fn(int) -> int, k: int) -> int {\n"
    "    return f(k);\n"
    "}\n"
    "fn thelper(k: int) -> int {\n"
    "    return k;\n"
    "}\n"
    "const TLIMIT: int = 5;\n"
    "pub fn tree<T>(x: T, n: int, s: TColor, pairs: [](int, int),"
    " xs: []int) -> int {\n"
    "    let total = 0;\n"
    "    switch s {\n"
    "        TColor.Red => total = total + 2,\n"
    "        else => total = total + 1,\n"
    "    }\n"
    "    let tested = n as i32;\n"
    "    let color = TColor.Green;\n"
    "    let pt = TPoint { x: n, y: 1 };\n"
    "    let px = pt.x;\n"
    "    let sl = []int { ptr: none, len: 0 };\n"
    "    total = total + px + sl.len;\n"
    "    for (a, b) in pairs {\n"
    "        total = total + a + b;\n"
    "    }\n"
    "    for v in xs {\n"
    "        total = total + v;\n"
    "    }\n"
    "    for j in 0..10 by -3 {\n"
    "        total = total + j;\n"
    "    }\n"
    "    while total > 100 do {\n"
    "        break;\n"
    "    }\n"
    "    {\n"
    "        total = total + 3;\n"
    "    }\n"
    "    let kept = tpair(x, n);\n"
    "    let neg = -n;\n"
    "    let sum = total + n;\n"
    "    let helped = thelper(sum) + TLIMIT;\n"
    "    let f = tcall(fn(k: int) -> int { return k + 1; }, sum);\n"
    "    return f;\n"
    "}\n";

/* The tree of the generic `tree` among the generics s writes. */
static struct item *tree_of(struct damaged *s)
{
    size_t i;

    for (i = 0; i < s->written->generic_count; i++) {
        struct item *it = s->written->generics[i];
        if (it->name.length == 4 && memcmp(it->name.text, "tree", 4) == 0) {
            return it;
        }
    }
    check_failures++;
    fprintf(stderr, "no generic `tree`\n");
    return NULL;
}

/* The statement of kind among the top statements of the body of `tree`,
   the nth of that kind. */
static struct stmt *tree_stmt(struct damaged *s, enum stmt_kind kind,
                              size_t nth)
{
    struct item *it = tree_of(s);
    size_t i;

    for (i = 0; it != NULL && i < it->body->count; i++) {
        struct stmt *st = it->body->stmts[i];
        if (st->kind == kind && nth-- == 0) {
            return st;
        }
    }
    check_failures++;
    fprintf(stderr, "no statement of kind %d\n", (int)kind);
    return NULL;
}

/* The value of `let name` in the body of `tree`. */
static struct expr *tree_let(struct damaged *s, const char *name)
{
    struct item *it = tree_of(s);
    size_t i;

    for (i = 0; it != NULL && i < it->body->count; i++) {
        struct stmt *st = it->body->stmts[i];
        if (st->kind == STMT_LET && st->as.let.name.length == strlen(name) &&
            memcmp(st->as.let.name.text, name, strlen(name)) == 0) {
            return st->as.let.value;
        }
    }
    check_failures++;
    fprintf(stderr, "no `let %s`\n", name);
    return NULL;
}

static void enum_value_past_values(struct damaged *s)
{
    tree_let(s, "color")->as.field.enum_value = 9;
}

static void name_without_symbol(struct damaged *s)
{
    tree_let(s, "sum")->as.binary.right->symbol = NULL;
}

static void operand_without_type(struct damaged *s)
{
    tree_let(s, "neg")->as.unary.operand->type = NULL;
}

static void pattern_without_element(struct damaged *s)
{
    tree_stmt(s, STMT_FOR, 0)->as.for_loop.element = NULL;
}

/* Three names for the two parts of `(int, int)`. */
static void pattern_past_parts(struct damaged *s)
{
    struct stmt *loop = tree_stmt(s, STMT_FOR, 0);
    struct binding *names = arena_alloc(s->arena, 3 * sizeof *names);

    names[0] = loop->as.for_loop.names[0];
    names[1] = loop->as.for_loop.names[1];
    names[2] = loop->as.for_loop.names[1];
    loop->as.for_loop.names = names;
    loop->as.for_loop.name_count = 3;
}

static void walk_without_name(struct damaged *s)
{
    tree_stmt(s, STMT_FOR, 1)->as.for_loop.name_count = 0;
}

/* The `break` of the `while` in place of the loop, outside it. */
static void break_outside_loop(struct damaged *s)
{
    struct item *it = tree_of(s);
    size_t i;

    for (i = 0; i < it->body->count; i++) {
        struct stmt *loop = it->body->stmts[i];
        if (loop->kind == STMT_WHILE) {
            it->body->stmts[i] = loop->as.loop.body->stmts[0];
            return;
        }
    }
}

/* Two parameters on a function whose type takes one. */
static void closure_past_params(struct damaged *s)
{
    struct item *fn = tree_let(s, "f")->as.call.args[0]->as.fn;
    struct param *params = arena_alloc(s->arena, 2 * sizeof *params);

    params[0] = fn->params[0];
    params[1] = fn->params[0];
    fn->params = params;
    fn->param_count = 2;
}

static void generic_short_of_params(struct damaged *s)
{
    tree_of(s)->param_count = 4;
}

/* One argument recorded for a copy of a generic of two. */
static void copy_short_of_args(struct damaged *s)
{
    tree_let(s, "kept")->as.call.copy_count = 1;
}

/* The nested block holds the statement that holds it. */
static void block_holds_itself(struct damaged *s)
{
    struct stmt *nested = tree_stmt(s, STMT_BLOCK, 0);

    nested->as.block->stmts[0] = nested;
}

static void expr_holds_itself(struct damaged *s)
{
    struct expr *sum = tree_let(s, "sum");

    sum->as.binary.left = sum;
}

/* One statement in two places of the body. */
static void stmt_twice(struct damaged *s)
{
    struct stmt *nested = tree_stmt(s, STMT_BLOCK, 0);
    struct item *it = tree_of(s);

    it->body->stmts[0] = nested;
}

/* S304: a name that no field of the struct holds. */
static const struct name no_field = {"zz", 2};

/* `pt.zz`, which lowering finds no field for. */
static void field_past_struct(struct damaged *s)
{
    tree_let(s, "px")->as.field.name = no_field;
}

/* `TPoint { zz: n, y: 1 }`. */
static void init_past_struct(struct damaged *s)
{
    tree_let(s, "pt")->as.struct_lit.fields[0].name = no_field;
}

/* `[]int { zz: none, len: 0 }`. */
static void init_past_slice(struct damaged *s)
{
    tree_let(s, "sl")->as.slice_lit.fields[0].name = no_field;
}

/* T263: the callee of `thelper(sum)` replaced by a callee without a
   type that no symbol names, a copy of the literal `TPoint { x: n, y: 1 }`
   and a copy of the field `pt.x`. Lowering evaluates such a callee, and
   reads its type. */
static struct expr *helper_call(struct damaged *s)
{
    return tree_let(s, "helped")->as.binary.left;
}

/* The byte of `anti.thread` in a call that carries other arguments. The
   call `thelper(sum)` has one argument and `tpair(x, n)` has two. */
static void with_short_of_args(struct damaged *s)
{
    helper_call(s)->as.call.thread = THREAD_CALL_WITH;
}

static void parallel_short_of_args(struct damaged *s)
{
    tree_let(s, "kept")->as.call.thread = THREAD_CALL_PARALLEL;
}

/* Three arguments, and the size among them is `x` of the type `T`. */
static void parallel_size_no_integer(struct damaged *s)
{
    struct expr *call = helper_call(s);
    const struct expr *x = tree_let(s, "kept")->as.call.args[0];
    struct expr **args = arena_alloc(s->arena, 3 * sizeof *args);
    size_t i;

    for (i = 0; i < 3; i++) {
        args[i] = arena_alloc(s->arena, sizeof *args[i]);
        *args[i] = *x;
    }
    call->as.call.args = args;
    call->as.call.arg_count = 3;
    call->as.call.thread = THREAD_CALL_PARALLEL;
}

static void callee_literal_without_type(struct damaged *s)
{
    struct expr *lit = arena_alloc(s->arena, sizeof *lit);

    *lit = *tree_let(s, "pt");
    lit->type = NULL;
    helper_call(s)->as.call.callee = lit;
}

static void callee_field_without_type(struct damaged *s)
{
    struct expr *field = arena_alloc(s->arena, sizeof *field);

    *field = *tree_let(s, "px");
    field->type = NULL;
    field->symbol = NULL;
    helper_call(s)->as.call.callee = field;
}

/* A copy of the symbol that e names, which the file then writes as an
   extern of its own. */
static struct symbol *own_symbol(struct damaged *s, struct expr *e)
{
    struct symbol *copy = arena_alloc(s->arena, sizeof *copy);

    *copy = *e->symbol;
    e->symbol = copy;
    return copy;
}

/* The callee of the copy `tpair(x, n)` written as an extern of the file
   without its item, so no generic gives the count of the type arguments
   the copy records. */
static void copy_without_generic(struct damaged *s)
{
    own_symbol(s, tree_let(s, "kept")->as.call.callee)->item = NULL;
}

/* The anonymous function of `f` in a second place, as the value of
   `neg`. An anonymous function stands in one place. */
static void fn_twice(struct damaged *s)
{
    struct item *it = tree_of(s);
    struct expr *copy = arena_alloc(s->arena, sizeof *copy);
    size_t i;

    *copy = *tree_let(s, "f");
    for (i = 0; i < it->body->count; i++) {
        struct stmt *st = it->body->stmts[i];
        if (st->kind == STMT_LET && st->as.let.name.length == 3 &&
            memcmp(st->as.let.name.text, "neg", 3) == 0) {
            st->as.let.value = copy;
        }
    }
}

/* The private function `thelper` written with the type `int`. */
static void extern_fn_not_fn(struct damaged *s)
{
    struct expr *call = tree_let(s, "helped")->as.binary.left;

    own_symbol(s, call->as.call.callee)->type = call->type;
}

/* The private constant `TLIMIT` written without its value. */
static void extern_const_without_value(struct damaged *s)
{
    own_symbol(s, tree_let(s, "helped")->as.binary.right)->value = NULL;
}

/* A line above INT_MAX, which a negative line of the compiler writes. */
static void line_negative(struct damaged *s)
{
    tree_let(s, "sum")->pos.line = -1;
}

/* A chain of `-` as deep as depth, with the operand of `-n` at its end. */
static void unary_chain(struct damaged *s, size_t depth)
{
    struct expr *neg = tree_let(s, "neg");
    struct expr *chain = neg->as.unary.operand;
    size_t k;

    for (k = 0; k < depth; k++) {
        struct expr *link = arena_alloc(s->arena, sizeof *link);
        *link = *neg;
        link->as.unary.operand = chain;
        chain = link;
    }
    neg->as.unary.operand = chain;
}

static void short_chain(struct damaged *s)
{
    unary_chain(s, 16);
}

static void deep_chain(struct damaged *s)
{
    unary_chain(s, ANTL_TREE_DEPTH_MAX + 16);
}

/* The record of the private function `thelper` with an item of its own,
   which the file then writes beside the symbol. */
static struct item *own_item(struct damaged *s)
{
    struct symbol *sym = own_symbol(s, helper_call(s)->as.call.callee);
    struct item *it = arena_alloc(s->arena, sizeof *it);

    *it = *sym->item;
    sym->item = it;
    return it;
}

/* The function record of `thelper` with a contract past the three of
   enum fn_contract. */
static void extern_fn_past_contract(struct damaged *s)
{
    own_item(s)->contract = (enum fn_contract)(FN_CONCRETE + 1);
}

/* The function record of `thelper` with a visibility past `pub`. */
static void extern_fn_past_visibility(struct damaged *s)
{
    own_item(s)->vis = (enum visibility)(VIS_PUB + 1);
}

/* The private function `thelper` written with a kind past the last of
   enum symbol_kind. */
static void extern_past_kinds(struct damaged *s)
{
    own_symbol(s, helper_call(s)->as.call.callee)->kind =
        (enum symbol_kind)(SYMBOL_GLOBAL + 1);
}

/* Item 1 of "Answers of 2026-11-19": a name of a local stands after a
   binding of it. `-n` names `sum`, which the `let` after it binds, and
   then a copy of `sum` that no binding of the tree binds. T350 of
   docs/audit/tests-findings.md. */
static struct stmt *let_stmt(struct damaged *s, const char *of,
                             const char *name);

static void name_bound_later(struct damaged *s)
{
    tree_let(s, "neg")->as.unary.operand->symbol =
        let_stmt(s, "tree", "sum")->as.let.symbol;
}

static void name_never_bound(struct damaged *s)
{
    struct symbol *copy = arena_alloc(s->arena, sizeof *copy);

    *copy = *let_stmt(s, "tree", "sum")->as.let.symbol;
    tree_let(s, "neg")->as.unary.operand->symbol = copy;
}

/* A generic struct and a generic function, whose declarations the tests
   below change. */
static const char generic_decls[] = "pub struct GP<T> { v: T }\n"
                                    "pub fn gp<T>(x: T) -> int {\n"
                                    "    return 1;\n"
                                    "}\n";

/* A private generic that a public one calls. */
static const char hidden_generic[] = "fn hidden<T>(x: T) -> int {\n"
                                     "    return 1;\n"
                                     "}\n"
                                     "pub fn shown<T>(x: T) -> int {\n"
                                     "    return hidden<T>(x);\n"
                                     "}\n";

/* The declaration of the generic struct `GP` as a class. */
static void struct_as_class(struct damaged *s)
{
    size_t i;

    for (i = 0; i < s->written->generic_count; i++) {
        struct item *it = s->written->generics[i];
        if (it->kind == ITEM_STRUCT) {
            it->kind = ITEM_CLASS;
        }
    }
}

/* Where the marks of the generic of kind with a name of two letters stand,
   which line declares: after its kind, its name, its line, its column, its
   visibility and its type. */
static size_t marks_of(const struct text *bytes, uint8_t kind,
                       const char *name, uint32_t line)
{
    size_t found = SIZE_MAX;
    size_t at;

    for (at = 0; at + 24 <= bytes->length; at++) {
        const uint8_t *p = (const uint8_t *)bytes->data + at;
        if (p[0] == kind && u32_at(bytes, at + 1) == 2 &&
            memcmp(p + 5, name, 2) == 0 && u32_at(bytes, at + 7) == line) {
            found = at + 1 + 4 + 2 + 4 + 4 + 1 + 4;
            break;
        }
    }
    CHECK(found != SIZE_MAX);
    return found;
}

/* The declaration of a generic carries the marks of its kind, and each
   tree names the generic it belongs to. The reader refuses a function or
   a struct whose byte of marks holds more than its marks, a function
   that names more parameters than its type has, a tree of no kind or of a
   function the generic lacks, and a struct that the declaration calls a
   class. */
static void damaged_declarations(void)
{
    static const uint8_t marks = 16;
    /* The marks of a struct or a class take two bits. Bit 1 marked a
       `final` class and bit 2 a singleton before. */
    static const uint8_t singleton_mark = 4;
    static const uint8_t names = 2;
    static const uint8_t tree[] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t past_kinds = 2;
    static const uint8_t of_struct[] = {1, 0, 0, 0, 0};
    struct compilation s;
    struct text bytes = {0};
    size_t at;
    size_t found = SIZE_MAX;

    compilation_open(&s);
    if (build_library(&s, "gd", generic_decls, &bytes)) {
        CHECK(reads_file(&bytes));
        refuses_poke(&bytes, marks_of(&bytes, ITEM_FN, "gp", 2), &marks, 1);
        refuses_poke(&bytes, marks_of(&bytes, ITEM_STRUCT, "GP", 1), &marks,
                     1);
        refuses_poke(&bytes, marks_of(&bytes, ITEM_STRUCT, "GP", 1),
                     &singleton_mark, 1);
        /* The one tree, of `gp`: its kind 0, the generic 1 and the
           function 0 of the generic, after the count of the trees. A kind
           past 1 is refused, and so is a function past the functions of
           the struct `GP`, which has none. */
        found = SIZE_MAX;
        for (at = 0; at + sizeof tree <= bytes.length; at++) {
            if (memcmp(bytes.data + at, tree, sizeof tree) == 0) {
                CHECK(found == SIZE_MAX);
                found = at + 4;
            }
        }
        CHECK(found != SIZE_MAX);
        refuses_poke(&bytes, found, &past_kinds, 1);
        refuses_poke(&bytes, found, of_struct, sizeof of_struct);
    }
    text_free(&bytes);
    compilation_close(&s);

    /* The private generic `hidden`, whose symbol takes the names of its
       parameters from the declaration: two names, where its type has one
       parameter. */
    memset(&bytes, 0, sizeof bytes);
    found = SIZE_MAX;
    compilation_open(&s);
    if (build_library(&s, "gn", hidden_generic, &bytes)) {
        CHECK(reads_file(&bytes));
        for (at = 0; at + 28 <= bytes.length; at++) {
            const uint8_t *p = (const uint8_t *)bytes.data + at;
            if (p[0] == ITEM_FN && u32_at(&bytes, at + 1) == 6 &&
                memcmp(p + 5, "hidden", 6) == 0 &&
                u32_at(&bytes, at + 11) == 1) {
                found = at + 1 + 4 + 6 + 4 + 4 + 1 + 4 + 1;
                break;
            }
        }
        CHECK(found != SIZE_MAX);
        refuses_poke(&bytes, found, &names, 1);
    }
    text_free(&bytes);
    compilation_close(&s);

    memset(&bytes, 0, sizeof bytes);
    compilation_open(&s);
    if (build_damaged(&s, "gd", generic_decls, struct_as_class, &bytes)) {
        refuses_file((const uint8_t *)bytes.data, bytes.length, NULL);
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* Read the library of tree_source written with damage, or refuse it. */
static void tree_file(void (*damage)(struct damaged *),
                      bool reads)
{
    struct compilation s;
    struct text bytes = {0};

    compilation_open(&s);
    if (build_damaged(&s, "tt", tree_source, damage, &bytes)) {
        if (reads) {
            CHECK(reads_file(&bytes));
        } else {
            refuses_file((const uint8_t *)bytes.data, bytes.length, NULL);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* `tpair(x, n, n)`, the last argument shared. Every table keeps its
   size, and the first byte that differs is the count of the arguments. */
static void arg_repeated(struct damaged *s)
{
    struct expr *call = tree_let(s, "kept");
    struct expr **args = arena_alloc(s->arena, 3 * sizeof *args);

    args[0] = call->as.call.args[0];
    args[1] = call->as.call.args[1];
    args[2] = call->as.call.args[1];
    call->as.call.args = args;
    call->as.call.arg_count = 3;
}

/* `tpair(x)`: the table of expressions of the tree loses `n`, and the
   first byte that differs is the count of that table. */
static void arg_dropped(struct damaged *s)
{
    tree_let(s, "kept")->as.call.arg_count = 1;
}

/* The first byte after the length and the checksum where the file of
   tree_source written with damage differs from the one written without, or
   SIZE_MAX. A byte of the digest of the private functions differs as well
   and comes first, so the damage of one names the bytes from and to that
   the search takes. */
static size_t tree_change(const struct text *plain,
                          void (*damage)(struct damaged *), int from, int to)
{
    struct compilation s;
    struct text other = {0};
    size_t at = SIZE_MAX;
    size_t i;

    compilation_open(&s);
    if (build_damaged(&s, "tt", tree_source, damage, &other)) {
        for (i = ANTL_PREFIX_SIZE; i < plain->length && i < other.length;
             i++) {
            if (plain->data[i] != other.data[i] &&
                (from < 0 || ((uint8_t)plain->data[i] == from &&
                              (uint8_t)other.data[i] == to))) {
                at = i;
                break;
            }
        }
    }
    text_free(&other);
    compilation_close(&s);
    return at;
}

static size_t tree_difference(const struct text *plain,
                              void (*damage)(struct damaged *))
{
    return tree_change(plain, damage, -1, -1);
}

/* plain with the u32 value at byte at is refused at the byte after it,
   where the count stands, and not later. */
static void refuses_count(const struct text *plain, size_t at, uint32_t value)
{
    uint8_t *copy;
    char expected[64];
    int k;

    if (at == SIZE_MAX || at + 4 > plain->length) {
        check_failures++;
        fprintf(stderr, "no count at %zu\n", at);
        return;
    }
    copy = alloc_zeroed(plain->length, 1);
    memcpy(copy, plain->data, plain->length);
    for (k = 0; k < 4; k++) {
        copy[at + (size_t)k] = (uint8_t)(value >> (8 * k));
    }
    snprintf(expected, sizeof expected, "is damaged at byte %zu", at + 4);
    refuses_file(copy, plain->length, expected);
    free(copy);
}

/* M33 of the second audit: a count of a tree is measured against the rest of
   the file before the reader allocates for it. A list of arguments takes four
   bytes per element and a record of the table of expressions more than two. */
static void tree_counts(void)
{
    struct compilation s;
    struct text plain = {0};
    size_t list;
    size_t table;

    compilation_open(&s);
    if (!build_damaged(&s, "tt", tree_source, NULL, &plain)) {
        compilation_close(&s);
        return;
    }
    compilation_close(&s);
    list = tree_difference(&plain, arg_repeated);
    table = tree_difference(&plain, arg_dropped);
    if (list == SIZE_MAX || table == SIZE_MAX) {
        check_failures++;
        fprintf(stderr, "no counts in the tree\n");
        text_free(&plain);
        return;
    }
    CHECK((uint8_t)plain.data[list] == 2);
    CHECK((uint8_t)plain.data[table] > 2);
    refuses_count(&plain, list, (uint32_t)((plain.length - list - 4) / 3));
    refuses_count(&plain, table, (uint32_t)((plain.length - table - 4) / 2));
    refuses_count(&plain, list, UINT32_MAX);
    refuses_count(&plain, table, UINT32_MAX);
    text_free(&plain);
}

/* Every prefix of a file that carries trees is refused, and the reader
   reads no byte past its end. Each prefix stands in memory of its own
   length, so a sanitizer sees a read past it. */
static void truncated_trees(void)
{
    struct compilation s;
    struct text bytes = {0};
    size_t n;

    compilation_open(&s);
    if (build_library(&s, "tt", tree_source, &bytes)) {
        CHECK(reads_file(&bytes));
        for (n = 0; n < bytes.length; n++) {
            uint8_t *prefix = alloc_zeroed(n, 1);
            memcpy(prefix, bytes.data, n);
            refuses_file(prefix, n, NULL);
            free(prefix);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* A class below another and a class that implements an interface, which
   has a record of its table. */
static const char class_records_source[] =
    "pub abstract class Speaker\n"
    "{\n"
    "    pub abstract fn speak(self) -> int;\n"
    "}\n"
    "pub class Dog inherits Speaker\n"
    "{\n"
    "    barks: int = 0,\n"
    "    concrete fn speak(self) -> int\n"
    "    {\n"
    "        return 1;\n"
    "    }\n"
    "}\n"
    "pub interface Named\n"
    "{\n"
    "    fn name(self) -> int;\n"
    "}\n"
    "pub class Cell implements Named\n"
    "{\n"
    "    score: int = 0,\n"
    "    pub fn name(self) -> int\n"
    "    {\n"
    "        return self.score;\n"
    "    }\n"
    "}\n";

/* Every prefix of a file with class records and a table of an interface
   is refused, so a file that ends inside one of those records is. */
static void truncated_class_records(void)
{
    struct compilation s;
    struct text bytes = {0};
    size_t n;

    compilation_open(&s);
    if (build_library(&s, "cr", class_records_source, &bytes)) {
        CHECK(reads_file(&bytes));
        for (n = 0; n < bytes.length; n++) {
            uint8_t *prefix = alloc_zeroed(n, 1);
            memcpy(prefix, bytes.data, n);
            refuses_file(prefix, n, NULL);
            free(prefix);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* A field of the form of a base stands first in a class. The type table
   writes the form after the name, the type and the bits of a field, and
   its low four bits name it. A base as the second field of a class, or
   as the field of a struct, is refused, and so is a form with its top
   bit set. */
static void damaged_field_forms(void)
{
    static const char source[] = "pub class Base\n"
                                 "{\n"
                                 "    pub n: int = 0,\n"
                                 "}\n"
                                 "pub class Kid inherits Base\n"
                                 "{\n"
                                 "    pub other: Base,\n"
                                 "}\n"
                                 "pub struct Holder\n"
                                 "{\n"
                                 "    held: *Base,\n"
                                 "}\n";
    const char *const fields[] = {"other", "held"};
    struct compilation s;
    struct text bytes = {0};
    size_t i;

    compilation_open(&s);
    if (!build_library(&s, "ff", source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));
    for (i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        size_t at = name_end(&bytes, fields[i], false);
        uint8_t form;
        if (at == SIZE_MAX || at + 5 >= bytes.length) {
            continue;
        }
        at += 5;
        CHECK((((const uint8_t *)bytes.data)[at] & 15) == FIELD_PLAIN);
        form = (uint8_t)((((const uint8_t *)bytes.data)[at] & ~15) |
                         FIELD_BASE);
        refuses_poke(&bytes, at, &form, 1);
        /* Bit 5 follows the mark `own`, and no mark sets it. */
        form = (uint8_t)(((const uint8_t *)bytes.data)[at] | 32);
        refuses_poke(&bytes, at, &form, 1);
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* The negative step of `for j in 0..10 by -3` reads back as -3. */
static void signed_numbers(void)
{
    struct compilation s;
    struct text bytes = {0};
    struct ir_module program;
    const struct interface *read = NULL;
    char error[160] = "";
    size_t found = 0;
    size_t i;

    compilation_open(&s);
    if (build_library(&s, "tt", tree_source, &bytes)) {
        ir_module_init(&program, &s.arena, "main");
        read = compilation_read(&s, (const uint8_t *)bytes.data, bytes.length,
                                &program, error, sizeof error);
        CHECK(read != NULL);
        for (i = 0; read != NULL && i < read->generic_count; i++) {
            const struct item *it = read->generics[i];
            size_t k;
            if (it->name.length != 4 || memcmp(it->name.text, "tree", 4) != 0) {
                continue;
            }
            for (k = 0; k < it->body->count; k++) {
                const struct stmt *st = it->body->stmts[k];
                if (st->kind == STMT_FOR && st->as.for_loop.step != NULL) {
                    CHECK(st->as.for_loop.step_value == 3);
                    CHECK(st->as.for_loop.step_down);
                    found++;
                }
            }
        }
        ir_module_free(&program);
        CHECK(found == 1);
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* A library of the records the sweep below damages: a generic
   with constraints, a struct with an array of a type parameter,
   an enum, a class with defaults, a `?T`, a tuple, a length of
   `size_of` and a hook, and a default of a parameter. */
static const char sweep_source[] =
    "pub struct Pair<T> { v: [size_of(T)]T, n: int }\n"
    "pub struct Reals { x: f32, y: f32, z: f32, w: f32 }\n"
    "pub enum Color: u8 { Red, Green }\n"
    "pub class Box\n"
    "{\n"
    "    pub w: int = 3,\n"
    "    pub at: (int, bool) = (1, true),\n"
    "    pub maybe: ?int,\n"
    "    pub bytes: [size_of(int)]u8,\n"
    "    pub operator fn index(self, i: int) -> int\n"
    "    {\n"
    "        return self.w + i;\n"
    "    }\n"
    "}\n"
    "pub fn least<T: eq + lt>(a: T, b: T) -> T {\n"
    "    if a < b {\n"
    "        return a;\n"
    "    }\n"
    "    return b;\n"
    "}\n"
    "pub fn first<T>(p: Pair<T>) -> T {\n"
    "    return p.v[0];\n"
    "}\n"
    "pub fn half(x: int, c: Color = Color.Green) -> ?int {\n"
    "    if x < 0 {\n"
    "        return none;\n"
    "    }\n"
    "    return x / 2;\n"
    "}\n"
    "pub fn sum(l: Reals, c: Color) -> f32 {\n"
    "    return l.x + l.w;\n"
    "}\n";

/* DESIGN: one byte of a library file changed, at every position, once to
   the byte with its lowest bit turned and once to 0. The reader either
   takes the file or refuses it with a message, and a file it takes goes
   through the verifier as in the driver. The test holds no result per
   byte. It checks that no change ends the process, and a sanitizer build
   checks every read of memory on the way. Two values keep the test
   short: 0xff and the byte plus 16 as well reached three more refusals of
   the reader for twice the time. */
static void sweep_file(const char *name, const char *source)
{
    struct compilation s;
    struct text bytes = {0};
    uint8_t *copy;
    size_t at;
    size_t pokes = 0;
    size_t refused = 0;

    compilation_open(&s);
    if (!build_library(&s, name, source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));
    CHECK(verifies_file((const uint8_t *)bytes.data, bytes.length));
    copy = alloc_zeroed(bytes.length, 1);
    for (at = ANTL_PREFIX_SIZE; at < bytes.length; at++) {
        const uint8_t old = (uint8_t)bytes.data[at];
        const uint8_t values[] = {(uint8_t)(old ^ 1), 0};
        size_t k;

        for (k = 0; k < sizeof values; k++) {
            if (values[k] == old) {
                continue;
            }
            memcpy(copy, bytes.data, bytes.length);
            copy[at] = values[k];
            pokes++;
            if (!verifies_file(copy, bytes.length)) {
                refused++;
            }
        }
    }
    CHECK(refused > 0 && refused < pokes);
    free(copy);
    text_free(&bytes);
    compilation_close(&s);
}

static void damaged_bytes(void)
{
    sweep_file("sweep", sweep_source);
    sweep_file("tt", tree_source);
}

static void damaged_trees(void)
{
    void (*const damages[])(struct damaged *) = {
        enum_value_past_values,  name_without_symbol,
        operand_without_type,    pattern_without_element,
        pattern_past_parts,      walk_without_name,
        break_outside_loop,      closure_past_params,
        generic_short_of_params, copy_short_of_args,
        block_holds_itself,      expr_holds_itself,
        stmt_twice,              deep_chain,
        extern_fn_not_fn,        extern_const_without_value,
        line_negative,           field_past_struct,
        init_past_struct,        init_past_slice,
        callee_literal_without_type, callee_field_without_type,
        with_short_of_args,      parallel_short_of_args,
        parallel_size_no_integer,
        copy_without_generic,    fn_twice,
        extern_fn_past_contract, extern_fn_past_visibility,
        extern_past_kinds,       name_bound_later,
        name_never_bound};
    size_t i;

    tree_file(NULL, true);
    tree_file(short_chain, true);
    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        tree_file(damages[i], false);
    }
}

/* Batch 3u of coverage: the rules of antl_verify.c that no damage above
   breaks. Each damage below writes the tree of a generic with one
   relation the checker never leaves, and the reader refuses the file.
   Where a rule lets a relation stand, the file reads. */

/* The statement of kind among the top statements of the generic name,
   the nth of that kind. */
static struct stmt *stmt_of(struct damaged *s, const char *name,
                            enum stmt_kind kind, size_t nth)
{
    const struct item *it = generic_of(s->written, name);
    size_t i;

    for (i = 0; it != NULL && i < it->body->count; i++) {
        struct stmt *st = it->body->stmts[i];
        if (st->kind == kind && nth-- == 0) {
            return st;
        }
    }
    check_failures++;
    fprintf(stderr, "no statement of kind %d in `%s`\n", (int)kind, name);
    return NULL;
}

/* The statement `let name` or `const name` among the top statements of
   the generic of. */
static struct stmt *let_stmt(struct damaged *s, const char *of,
                             const char *name)
{
    const struct item *it = generic_of(s->written, of);
    size_t i;

    for (i = 0; it != NULL && i < it->body->count; i++) {
        struct stmt *st = it->body->stmts[i];
        if ((st->kind == STMT_LET || st->kind == STMT_CONST) &&
            st->as.let.name.length == strlen(name) &&
            memcmp(st->as.let.name.text, name, strlen(name)) == 0) {
            return st;
        }
    }
    check_failures++;
    fprintf(stderr, "no `let %s` in `%s`\n", name, of);
    return NULL;
}

/* The target of `total = total + px + sl.len;` without a type. A target
   goes without one where it is an index on a value of a type parameter
   alone. */
static void name_target_without_type(struct damaged *s)
{
    tree_stmt(s, STMT_ASSIGN, 0)->as.assign.target->type = NULL;
}

/* A chain of `-` of length under `-n`, which `thelper(sum) + TLIMIT` then
   holds as well, as the argument and one record deeper. */
static size_t chain_length;

static void chain_in_two_places(struct damaged *s)
{
    unary_chain(s, chain_length);
    helper_call(s)->as.call.args[0] = tree_let(s, "neg")->as.unary.operand;
}

/* The operand of `-n` as the right operand of `k + 1` in the anonymous
   function `f`, which reads no `n`. */
static void operand_in_two_functions(struct damaged *s)
{
    struct item *fn = tree_let(s, "f")->as.call.args[0]->as.fn;
    struct stmt *ret = fn->body->stmts[0];

    ret->as.return_value->as.binary.right =
        tree_let(s, "neg")->as.unary.operand;
}

static void long_chain(struct damaged *s)
{
    unary_chain(s, chain_length);
}

/* `n as i32` on a value without a type. */
static void cast_operand_without_type(struct damaged *s)
{
    tree_let(s, "tested")->as.cast.operand->type = NULL;
}

/* `n as i32` as an `as?`, which goes from a pointer to a class or an
   interface to a pointer to a class alone. */
static void downcast_of_an_int(struct damaged *s)
{
    tree_let(s, "tested")->as.cast.checked = true;
}

/* The callee of the copy `tpair(x, n)` as the expression `-n` that names
   the function `tpair`. The copy pass finds the arguments of a copy
   through a callee that is a name or a field alone. */
static void copy_callee_not_a_name(struct damaged *s)
{
    struct expr *call = tree_let(s, "kept");
    struct expr *callee = arena_alloc(s->arena, sizeof *callee);

    *callee = *tree_let(s, "neg");
    callee->symbol = call->as.call.callee->symbol;
    call->as.call.callee = callee;
}

/* The callee `thelper` of `thelper(sum)` without a type, which lowering
   reads by its symbol. */
static void callee_name_without_type(struct damaged *s)
{
    helper_call(s)->as.call.callee->type = NULL;
}

/* The callee of `thelper(sum)` as the field `pt.x` without a type and
   without its base. */
static void callee_field_without_base(struct damaged *s)
{
    struct expr *field = arena_alloc(s->arena, sizeof *field);

    *field = *tree_let(s, "px");
    field->type = NULL;
    field->symbol = NULL;
    field->as.field.base = NULL;
    helper_call(s)->as.call.callee = field;
}

/* `for j in 0..10 by -3` with the name `j` twice. A range binds one
   name. */
static void range_with_two_names(struct damaged *s)
{
    struct stmt *loop = tree_stmt(s, STMT_FOR, 2);
    struct binding *names = arena_alloc(s->arena, 2 * sizeof *names);

    names[0] = loop->as.for_loop.names[0];
    names[1] = loop->as.for_loop.names[0];
    loop->as.for_loop.names = names;
    loop->as.for_loop.name_count = 2;
}

/* `for v in xs` with three names. A walk binds the element and an index
   at the most. */
static void walk_with_three_names(struct damaged *s)
{
    struct stmt *loop = tree_stmt(s, STMT_FOR, 1);
    struct binding *names = arena_alloc(s->arena, 3 * sizeof *names);

    names[0] = loop->as.for_loop.names[0];
    names[1] = loop->as.for_loop.names[0];
    names[2] = loop->as.for_loop.names[0];
    loop->as.for_loop.names = names;
    loop->as.for_loop.name_count = 3;
}

/* `for j in 0..10 by -3` with no name and with `j` as its element. */
static void range_with_element(struct damaged *s)
{
    struct stmt *loop = tree_stmt(s, STMT_FOR, 2);

    loop->as.for_loop.element = loop->as.for_loop.names[0].symbol;
    loop->as.for_loop.name_count = 0;
}

/* `for v in xs` over a value without a type. */
static void walk_over_without_type(struct damaged *s)
{
    tree_stmt(s, STMT_FOR, 1)->as.for_loop.over->type = NULL;
}

/* The arm `TColor.Red =>` with a value that is none. */
static void arm_without_value(struct damaged *s)
{
    tree_stmt(s, STMT_SWITCH, 0)->as.switch_stmt.arms[0].values[0] = NULL;
}

/* The arm `TColor.Red =>` with a list of no value. */
static void arm_of_no_values(struct damaged *s)
{
    tree_stmt(s, STMT_SWITCH, 0)->as.switch_stmt.arms[0].value_count = 0;
}

/* The local `sum` without a type. */
static void local_without_type(struct damaged *s)
{
    let_stmt(s, "tree", "sum")->as.let.symbol->type = NULL;
}

/* A generic of the forms that tree_source lacks: the repeat form of an
   array, an index as a target, a destructuring, `==` that calls an `operator fn eq` of a part, a hash
   that calls an `operator fn hash` of a part and a walk of an
   iterator. */
static const char forms_source[] =
    "pub class FB { pub own p: ?*int = none }\n"
    "pub struct FE { a: int,\n"
    "    operator fn eq(self, o: FE) -> bool {\n"
    "        return self.a == o.a;\n"
    "    }\n"
    "}\n"
    "pub struct FW { q: FE }\n"
    "pub struct FH { a: int,\n"
    "    operator fn hash(self) -> u64 {\n"
    "        return 1;\n"
    "    }\n"
    "}\n"
    "pub class FBag {\n"
    "    pub items: [3]int = [1, 2, 3],\n"
    "    operator fn iter(self) -> FIter {\n"
    "        return FIter { bag: self, at: -1 };\n"
    "    }\n"
    "}\n"
    "pub struct FIter {\n"
    "    bag: *FBag,\n"
    "    at: int,\n"
    "    operator fn next(self) -> ?int {\n"
    "        self.at += 1;\n"
    "        if self.at > 2 { return none; }\n"
    "        return self.bag.items[self.at];\n"
    "    }\n"
    "}\n"
    "pub fn forms<T>(x: T, n: int, b: *FB, xs: []int, pair: (int, int),"
    " w: FW, v: FW, h: (FH, int), bag: *FBag) -> int {\n"
    "    let arr = [n; 4];\n"
    "    let held = b.p;\n"
    "    xs[0] = 1;\n"
    "    let (l, r) = pair;\n"
    "    let same = w == v;\n"
    "    let hashed = h.hash();\n"
    "    for k in bag {\n"
    "        xs[2] = k;\n"
    "    }\n"
    "    delete(held);\n"
    "    return l + r;\n"
    "}\n";

/* The value of `let name` in the body of `forms`, which is of kind. */
static struct expr *forms_let(struct damaged *s, const char *name,
                              enum expr_kind kind)
{
    struct expr *value = let_stmt(s, "forms", name)->as.let.value;

    CHECK(value->kind == kind);
    return value;
}

static void repeat_without_value(struct damaged *s)
{
    forms_let(s, "arr", EXPR_ARRAY_REPEAT)->as.array_repeat.value = NULL;
}

static void repeat_without_count(struct damaged *s)
{
    forms_let(s, "arr", EXPR_ARRAY_REPEAT)->as.array_repeat.count = NULL;
}

/* The target `xs[0]` without a type, on a slice. */
static void index_target_without_type(struct damaged *s)
{
    stmt_of(s, "forms", STMT_ASSIGN, 0)->as.assign.target->type = NULL;
}

/* The target `xs[0]` without a type and without its base. */
static void index_target_without_base(struct damaged *s)
{
    struct expr *target =
        stmt_of(s, "forms", STMT_ASSIGN, 0)->as.assign.target;

    target->type = NULL;
    target->as.index.base = NULL;
}

/* The target `xs[0]` without a type, on a base without a type. */
static void index_target_on_base_without_type(struct damaged *s)
{
    struct expr *target =
        stmt_of(s, "forms", STMT_ASSIGN, 0)->as.assign.target;

    target->type = NULL;
    target->as.index.base->type = NULL;
}

/* `let (l, r) = pair;` with the name `l` without its symbol. */
static void destructuring_name_without_symbol(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "forms", STMT_LET, 2);

    CHECK(let->as.let.name_count == 2);
    let->as.let.names[0].symbol = NULL;
}

/* `G-7`: a literal of a type parameter, as `T { }` and `T()` leave one. */
static const char made_source[] =
    "pub fn made<T: Default>() -> *T {\n"
    "    let p = alloc T { };\n"
    "    return p;\n"
    "}\n"
    "pub fn called<T: Default>() -> *T {\n"
    "    let p = alloc T();\n"
    "    return p;\n"
    "}\n";

/* The literal itself as the value of the `let`, without its `alloc`. The
   copy of `T()` is a call that allocates, wherever the literal stands. */
static void bare_literal(struct damaged *s, const char *name)
{
    struct stmt *let = stmt_of(s, name, STMT_LET, 0);

    CHECK(let->as.let.value->kind == EXPR_ALLOC);
    let->as.let.value = let->as.let.value->as.alloc.value;
}

static void literal_without_alloc(struct damaged *s)
{
    bare_literal(s, "made");
}

static void called_without_alloc(struct damaged *s)
{
    bare_literal(s, "called");
}

/* `G-7`: a function that copies its `T`, one that hands its `T` to it, a
   class that copies and one that keeps its `T` in place. */
static const char uses_source[] =
    "pub fn same<T>(x: T) -> T { return x; }\n"
    "pub fn hand<T>(p: *T) -> T { return same<T>(*p); }\n"
    "pub fn look<T>(p: *T) -> int { return size_of(T); }\n"
    "pub class Slot<T> {\n"
    "    v: T,\n"
    "    pub fn take(self) -> T { return self.v; }\n"
    "}\n";

/* The mark that the first type parameter of the generic name is copied. */
static void unmark(struct damaged *s, const char *name)
{
    struct type *p = generic_of(s->written, name)->type_params[0].type;

    CHECK((p->uses & 1u << PARAM_COPIED) != 0);
    p->uses &= ~(1u << PARAM_COPIED);
}

static void copy_unnamed(struct damaged *s)
{
    unmark(s, "same");
}

static void hand_unnamed(struct damaged *s)
{
    unmark(s, "hand");
}

static void class_copy_unnamed(struct damaged *s)
{
    unmark(s, "Slot");
}

/* More uses than the trees give refuse a class and copy none. */
static void copy_named_too_much(struct damaged *s)
{
    struct type *p = generic_of(s->written, "look")->type_params[0].type;

    CHECK(p->uses == 0);
    p->uses = 1u << PARAM_COPIED;
}

/* T292: `let (l, r) = pair;` without the symbol of the value the names
   take apart. Lowering reads the symbol of every `let`. */
static void destructuring_without_value(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "forms", STMT_LET, 2);

    CHECK(let->as.let.name_count == 2);
    let->as.let.symbol = NULL;
}

/* `w == v` without the call of `operator fn eq` of `FE`. */
static void eq_call_missing(struct damaged *s)
{
    struct expr *same = forms_let(s, "same", EXPR_BINARY);

    CHECK(same->as.binary.eq_count == 1);
    same->as.binary.eq_calls[0] = NULL;
}

/* `h.hash()` without the call of `operator fn hash` of `FH`. */
static void hash_call_missing(struct damaged *s)
{
    struct expr *hashed = forms_let(s, "hashed", EXPR_CALL);

    CHECK(hashed->as.call.hash_count == 1);
    hashed->as.call.hash_calls[0] = NULL;
}

/* `for k in bag` without the call of `next`. */
static void walk_without_step(struct damaged *s)
{
    stmt_of(s, "forms", STMT_FOR, 0)->as.for_loop.hooks.step = NULL;
}

/* `for k in bag` whose `next` gives a value that is never `none`. */
static void walk_without_end(struct damaged *s)
{
    struct expr *step = stmt_of(s, "forms", STMT_FOR, 0)->as.for_loop.hooks.step;

    step->type = step->type->element;
}

/* Read the library of source written with damage, or refuse it. */
static void source_file(const char *source, void (*damage)(struct damaged *),
                        bool reads)
{
    struct compilation s;
    struct text bytes = {0};

    compilation_open(&s);
    if (build_damaged(&s, "tf", source, damage, &bytes)) {
        if (reads) {
            CHECK(reads_file(&bytes));
        } else {
            refuses_file((const uint8_t *)bytes.data, bytes.length, NULL);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* The longest chain of `-` under `-n` that the call of `thelper` may hold
   as well, found by trying each length from the deepest. */
static size_t longest_shared_chain(void)
{
    size_t length;

    for (length = ANTL_TREE_DEPTH_MAX; length > 0; length--) {
        struct compilation s;
        struct text bytes = {0};
        bool read = false;
        chain_length = length;
        compilation_open(&s);
        if (build_damaged(&s, "tt", tree_source, chain_in_two_places,
                          &bytes)) {
            struct compilation r;
            struct ir_module program;
            char error[160] = "";
            compilation_open(&r);
            ir_module_init(&program, &r.arena, "main");
            read = compilation_read(&r, (const uint8_t *)bytes.data,
                                    bytes.length, &program, error,
                                    sizeof error) != NULL;
            ir_module_free(&program);
            compilation_close(&r);
        }
        text_free(&bytes);
        compilation_close(&s);
        if (read) {
            return length;
        }
    }
    return 0;
}

/* An expression may stand in more than one place, and it nests as deep
   as the deepest of them. The chain that the deeper place cannot hold
   any longer still reads in the one place of `-n`. */
static void shared_chains(void)
{
    size_t longest = longest_shared_chain();

    CHECK(longest > 0);
    chain_length = longest + 1;
    tree_file(long_chain, true);
    tree_file(chain_in_two_places, false);
    tree_file(operand_in_two_functions, false);
}

/* A generic of the kinds that the two sources before lack: a call through
   an interface, a pointer to a class as one to an interface, `==` of a
   struct, the address of a parameter, a name of a function and of a
   constant, a walk of an iterator, one with an index, a `switch` and
   `defer`. */
static const char kinds_source[] =
    "pub interface KS { fn size(self) -> int; }\n"
    "pub class KB implements KS {\n"
    "    pub n: int = 1,\n"
    "    pub fn size(self) -> int { return self.n; }\n"
    "}\n"
    "pub class KO { pub m: int = 1 }\n"
    "pub class KBag {\n"
    "    pub items: [3]int = [1, 2, 3],\n"
    "    operator fn iter(self) -> KIter {\n"
    "        return KIter { bag: self, at: -1 };\n"
    "    }\n"
    "}\n"
    "pub struct KIter {\n"
    "    bag: *KBag,\n"
    "    at: int,\n"
    "    operator fn next(self) -> ?int {\n"
    "        self.at += 1;\n"
    "        if self.at > 2 {\n"
    "            return none;\n"
    "        }\n"
    "        return self.bag.items[self.at];\n"
    "    }\n"
    "}\n"
    "pub interface KZ { fn zone(self) -> never; fn zsize(self) -> int; }\n"
    "pub class KC {\n"
    "    pub n: int = 1,\n"
    "    pub fn width(self) -> int { return self.n; }\n"
    "    pub fn stop(self) -> never { while true do { self.n += 1; } }\n"
    "}\n"
    "pub struct KP { a: int, b: int }\n"
    "pub const KLIMIT: int = 4;\n"
    "pub fn kplain(n: int) -> int { return n; }\n"
    "pub fn kinds<T>(x: T, n: int, ks: *KS, kb: *KB, ko: *KO, bag: *KBag,"
    " pair: (int, bool), two: KP, kz: *KZ, kc: *KC) -> int {\n"
    "    let got = kplain(n);\n"
    "    let size = ks.size();\n"
    "    let up = kb as *KS;\n"
    "    let same = two == two;\n"
    "    let less = n < 4;\n"
    "    let limit = KLIMIT;\n"
    "    let f = kplain;\n"
    "    let place = &n;\n"
    "    let list = bag.items[0..2];\n"
    "    let (l, r) = pair;\n"
    "    let total = 0;\n"
    "    let half = 0.5;\n"
    "    for v in bag {\n"
    "        total += v;\n"
    "    }\n"
    "    for i, v in list {\n"
    "        total += v;\n"
    "    }\n"
    "    switch n {\n"
    "        1, 2 => total += 1,\n"
    "        (false && n > 3) as int => total += 3,\n"
    "        else => total += 2,\n"
    "    }\n"
    "    defer total += 1;\n"
    "    kz.zone();\n"
    "    let zs = kz.zsize();\n"
    "    let width = kc.width();\n"
    "    return total;\n"
    "}\n";

/* The value of `let name` in the body of `kinds`. */
static struct expr *kinds_let(struct damaged *s, const char *name)
{
    return let_stmt(s, "kinds", name)->as.let.value;
}

/* A copy of e. Each function, handler and `defer` that holds an expression
   needs one of its own. */
static struct expr *fresh(struct damaged *s, const struct expr *e)
{
    struct expr *copy = arena_alloc(s->arena, sizeof *copy);

    *copy = *e;
    return copy;
}

/* The type of the parameter at of `kinds`. */
static struct type *kinds_param(struct damaged *s, size_t at)
{
    return generic_of(s->written, "kinds")->params[at].symbol->type;
}

/* `two`, a struct. */
static struct expr *kinds_struct(struct damaged *s)
{
    return kinds_let(s, "same")->as.binary.left;
}

static struct stmt *kinds_walk(struct damaged *s, size_t nth)
{
    return stmt_of(s, "kinds", STMT_FOR, nth);
}

/* `kplain(n)` whose callee has no type, on another symbol or with other
   arguments than the function takes. */
static void untyped_callee_without_argument(struct damaged *s)
{
    struct expr *got = kinds_let(s, "got");

    got->as.call.callee->type = NULL;
    got->as.call.arg_count = 0;
}

static void untyped_callee_of_a_constant(struct damaged *s)
{
    struct expr *got = kinds_let(s, "got");

    got->as.call.callee = kinds_let(s, "limit");
    got->as.call.callee->type = NULL;
}

static void untyped_callee_with_a_struct(struct damaged *s)
{
    struct expr *got = kinds_let(s, "got");

    got->as.call.callee->type = NULL;
    got->as.call.args[0] = kinds_struct(s);
}

static void dispatch_on_a_struct(struct damaged *s)
{
    kinds_let(s, "size")->as.call.dispatch = kinds_param(s, 7);
}

static void dispatch_on_a_class(struct damaged *s)
{
    kinds_let(s, "size")->as.call.dispatch = kinds_param(s, 4)->element;
}

static void dispatch_on_no_entry(struct damaged *s)
{
    kinds_let(s, "size")->as.call.entry.text = "none";
}

static void cast_to_no_interface_of_it(struct damaged *s)
{
    kinds_let(s, "up")->as.cast.operand->type = kinds_param(s, 4);
}

static void address_of_a_function(struct damaged *s)
{
    kinds_let(s, "place")->as.unary.operand = kinds_let(s, "f");
}

static void address_of_a_constant(struct damaged *s)
{
    kinds_let(s, "place")->as.unary.operand = kinds_let(s, "limit");
}

static void assignment_to_a_constant(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.body->stmts[0]->as.assign.target =
        kinds_let(s, "limit");
}

static void name_of_another_type(struct damaged *s)
{
    struct expr *value = stmt_of(s, "kinds", STMT_RETURN, 0)->as.return_value;

    value->symbol = kinds_struct(s)->symbol;
    value->as.name = value->symbol->name;
}

static void function_of_another_type(struct damaged *s)
{
    struct type *fn = arena_alloc(s->arena, sizeof *fn);

    *fn = *kinds_let(s, "f")->type;
    fn->param_count = 0;
    kinds_let(s, "f")->type = fn;
}

static void equals_on_numbers(struct damaged *s)
{
    struct expr *less = kinds_let(s, "less");

    less->as.binary.op = TOKEN_EQ;
    less->as.binary.equals = true;
}

static void structs_without_equals(struct damaged *s)
{
    kinds_let(s, "same")->as.binary.equals = false;
}

static void part_of_another_type(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "kinds", STMT_LET, 9);

    CHECK(let->as.let.name_count == 2);
    let->as.let.names[0].symbol->type = kinds_param(s, 7);
}

static void names_of_a_slice(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "kinds", STMT_LET, 9);
    struct stmt *list = stmt_of(s, "kinds", STMT_LET, 8);

    list->as.let.names = let->as.let.names;
    list->as.let.name_count = let->as.let.name_count;
}

static void walk_from_a_bool(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.hooks.start = kinds_let(s, "less");
}

static void walk_without_start(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.hooks.start = NULL;
}

static void kinds_without_step(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.hooks.step = NULL;
}

static void walk_that_never_ends(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.hooks.step = kinds_let(s, "got");
}

static void walk_of_another_value(struct damaged *s)
{
    struct stmt *walk = kinds_walk(s, 0);

    walk->as.for_loop.names[0].symbol->type = kinds_param(s, 7);
}

static void walk_with_half_a_watch(struct damaged *s)
{
    kinds_walk(s, 0)->as.for_loop.hooks.changed = kinds_let(s, "less");
}

static void walk_with_a_struct_index(struct damaged *s)
{
    kinds_walk(s, 1)->as.for_loop.names[0].symbol->type = kinds_param(s, 7);
}

static void walk_without_a_step(struct damaged *s)
{
    kinds_walk(s, 1)->as.for_loop.step_value = 0;
}

/* A size of 2^64 - 1 would move the index below 0. [S-19] */
static void walk_with_a_step_past_one(struct damaged *s)
{
    kinds_walk(s, 1)->as.for_loop.step_value = UINT64_MAX;
}

static void switch_on_a_struct(struct damaged *s)
{
    struct stmt *over = stmt_of(s, "kinds", STMT_SWITCH, 0);

    over->as.switch_stmt.value = kinds_struct(s);
}

/* The arm `1, 2 =>` whose second value is a `bool`. */
static void arm_value_of_another_type(struct damaged *s)
{
    stmt_of(s, "kinds", STMT_SWITCH, 0)->as.switch_stmt.arms[0].values[1] =
        kinds_let(s, "less");
}

/* `switch` on value with the value arm in place of `1`, of one type. */
static void switch_on(struct damaged *s, struct expr *value,
                      struct expr *arm)
{
    struct stmt *over = stmt_of(s, "kinds", STMT_SWITCH, 0);

    over->as.switch_stmt.value = value;
    over->as.switch_stmt.arms[0].values[0] = arm;
}

static void switch_on_a_bool(struct damaged *s)
{
    struct expr *less = kinds_let(s, "less");
    struct expr *yes = fresh(s, less);

    yes->kind = EXPR_BOOL;
    yes->as.boolean = true;
    switch_on(s, less, yes);
}

static void switch_on_a_float(struct damaged *s)
{
    struct expr *half = kinds_let(s, "half");

    switch_on(s, half, fresh(s, half));
}

static void arm_value_that_is_a_variable(struct damaged *s)
{
    struct stmt *over = stmt_of(s, "kinds", STMT_SWITCH, 0);

    over->as.switch_stmt.arms[0].values[0] =
        fresh(s, over->as.switch_stmt.value);
}

/* `(true && n > 3) as int`, whose left side does not decide. */
static void arm_value_that_its_left_side_leaves_open(struct damaged *s)
{
    struct stmt *over = stmt_of(s, "kinds", STMT_SWITCH, 0);
    struct expr *cast = over->as.switch_stmt.arms[1].values[0];

    cast->as.cast.operand->as.binary.left->as.boolean = true;
}

/* A `defer` that leaves the function, as its `return` or its `yield`. */
static void defer_returns(struct damaged *s)
{
    struct stmt *deferred = stmt_of(s, "kinds", STMT_DEFER, 0)->as.deferred;

    deferred->kind = STMT_RETURN;
    deferred->as.return_value = fresh(s, kinds_let(s, "limit"));
}

static void yield_without_a_handler(struct damaged *s)
{
    stmt_of(s, "kinds", STMT_RETURN, 0)->kind = STMT_YIELD;
}

static void constraint_of_no_param(struct damaged *s)
{
    kinds_let(s, "size")->as.call.args[0]->param_type = kinds_param(s, 1);
}

/* The record of the private function `thelper` with the kind of a
   parameter, and of a local. The writer keeps both kinds in the table of
   the tree, so the kind past the last that extern_past_kinds writes finds
   the byte of the kind. */
static void extern_kind_bytes(void)
{
    static const uint8_t param = SYMBOL_PARAM;
    static const uint8_t local = SYMBOL_LOCAL;
    struct compilation s;
    struct text plain = {0};
    size_t at;

    compilation_open(&s);
    if (build_library(&s, "tt", tree_source, &plain)) {
        at = tree_change(&plain, extern_past_kinds, SYMBOL_FN,
                         SYMBOL_GLOBAL + 1);
        CHECK(at != SIZE_MAX && (uint8_t)plain.data[at] == SYMBOL_FN);
        if (at != SIZE_MAX) {
            refuses_poke(&plain, at, &param, 1);
            refuses_poke(&plain, at, &local, 1);
        }
    }
    text_free(&plain);
    compilation_close(&s);
}

static void damaged_forms(void)
{
    void (*const trees[])(struct damaged *) = {
        name_target_without_type, cast_operand_without_type,
        copy_callee_not_a_name,    downcast_of_an_int,
        callee_field_without_base, range_with_two_names,
        walk_with_three_names,     range_with_element,
        walk_over_without_type,    arm_without_value,
        arm_of_no_values,
        local_without_type};
    void (*const forms[])(struct damaged *) = {
        repeat_without_value,
        repeat_without_count,
        index_target_without_type,
        index_target_without_base,
        index_target_on_base_without_type,
        destructuring_name_without_symbol,
        destructuring_without_value,
        eq_call_missing,
        hash_call_missing,
        walk_without_step,
        walk_without_end};
    size_t i;

    for (i = 0; i < sizeof trees / sizeof trees[0]; i++) {
        tree_file(trees[i], false);
    }
    tree_file(callee_name_without_type, true);
    shared_chains();
    source_file(forms_source, NULL, true);
    for (i = 0; i < sizeof forms / sizeof forms[0]; i++) {
        source_file(forms_source, forms[i], false);
    }
    source_file(made_source, NULL, true);
    source_file(made_source, literal_without_alloc, false);
    source_file(made_source, called_without_alloc, false);
    source_file(uses_source, NULL, true);
    source_file(uses_source, copy_unnamed, false);
    source_file(uses_source, hand_unnamed, false);
    source_file(uses_source, class_copy_unnamed, false);
    source_file(uses_source, copy_named_too_much, true);
    extern_kind_bytes();
}

/* A generic that calls a function of the root, whose C symbol the file
   carries beside its name. */
static const char root_source[] =
    "pub class RC { }\n"
    "pub fn rname<T>(x: T, c: *RC) -> str {\n"
    "    return c.type_name();\n"
    "}\n";

/* A generic whose closure captures a local. */
static const char capture_source[] =
    "fn ask(f: fn(int) -> int) -> int {\n"
    "    return f(2);\n"
    "}\n"
    "pub fn grab<T>(v: T) -> int {\n"
    "    let n = 1;\n"
    "    let f = ask(fn(k: int) -> int { return k + n; });\n"
    "    return f;\n"
    "}\n";

/* The closure of `grab`, with the room for captures the checker gave
   it, as find_closure finds it before the writer runs. */
static struct item *capturing;
static size_t capture_room;

static void find_closure(struct damaged *s)
{
    const struct item *grab = generic_of(s->written, "grab");
    size_t i;

    capturing = NULL;
    for (i = 0; grab != NULL && i < grab->body->count; i++) {
        const struct stmt *st = grab->body->stmts[i];
        if (st->kind == STMT_LET && st->as.let.value != NULL &&
            st->as.let.value->kind == EXPR_CALL) {
            capturing = st->as.let.value->as.call.args[0]->as.fn;
        }
    }
    if (capturing != NULL) {
        capture_room = capturing->capture_capacity;
    }
}

/* The writer reads the trees it writes and changes none of them: the
   room of the captures of a closure stays as the checker left it. */
static void writer_keeps_trees(void)
{
    struct compilation s;
    struct text bytes = {0};

    compilation_open(&s);
    CHECK(build_damaged(&s, "cap", capture_source, find_closure, &bytes));
    CHECK(capturing != NULL && capturing->capture_count == 1);
    CHECK(capturing != NULL && capture_room > 1 &&
          capturing->capture_capacity == capture_room);
    text_free(&bytes);
    compilation_close(&s);
}

/* Rule 14: the C symbol of a function of the root becomes a C string,
   so one with a NUL inside is refused, where it would name a shorter
   symbol. */
static void runtime_names(void)
{
    static const char name[] = "type_name";
    struct compilation s;
    struct text bytes = {0};
    size_t at;
    size_t found = SIZE_MAX;

    compilation_open(&s);
    if (!build_library(&s, "rn", root_source, &bytes)) {
        compilation_close(&s);
        return;
    }
    CHECK(reads_file(&bytes));
    /* The symbol stands before the mark of the item and its name. */
    for (at = 4; at + 18 + 2 * strlen(name) <= bytes.length; at++) {
        const uint8_t *p = (const uint8_t *)bytes.data + at;
        if (u32_at(&bytes, at) == strlen(name) &&
            memcmp(p + 4, name, strlen(name)) == 0 &&
            p[4 + strlen(name)] == 1 &&
            u32_at(&bytes, at + 5 + strlen(name)) == strlen(name)) {
            found = at + 4 + 4;
            break;
        }
    }
    CHECK(found != SIZE_MAX);
    refuses_poke(&bytes, found, "", 1);
    text_free(&bytes);
    compilation_close(&s);
}

/* A variadic C function that a generic calls. */
static const char variadic_source[] =
    "import anti.c;\n"
    "extern fn printf(format: ?*c.char, ...) -> c.int;\n"
    "pub fn say<T>(x: T) -> c.int {\n"
    "    return printf(none, 1);\n"
    "}\n";

static void flag_bytes(void)
{
    flags_refused("sweep", sweep_source);
    flags_refused("tt", tree_source);
    flags_refused("rn", root_source);
    flags_refused("va", variadic_source);
}

/* A pattern literal across a carriage return and a line feed counts the
   two as one line break, so the error stands at the byte PCRE2 names on
   the second line, as in a file of line feeds alone. The literal asks
   for `anti.regex`, which an empty library of that name stands for. */
static void pattern_lines(void)
{
    static const char source[] = "import anti.regex;\r\n"
                                 "fn f() {\r\n"
                                 "\tlet p = re\"first\r\nsecond(?<\";\r\n"
                                 "}\r\n";
    struct compilation s;
    bool ok;

    compilation_open(&s);
    library(&s, "anti.regex", "");
    compilation_check(&s, "main", source, &ok);
    expect_refused(ok, &s.diags, source, 4, 10,
                   "malformed pattern: subpattern name expected at byte 15");
    compilation_close(&s);
}

/* scale_antl with count entries after its two types, the bytes of extra,
   and after the table the defaults of the structs among them. */
static void scale_types(struct text *b, uint32_t count,
                        const uint8_t *extra, size_t extra_length,
                        const uint8_t *defaults, size_t defaults_length)
{
    text_append_bytes(b, scale_antl, SCALE_TYPES);
    put_u32(b, 2 + count);
    text_append_bytes(b, scale_antl + SCALE_TYPES + 4,
                      SCALE_ITEMS - SCALE_TYPES - 4);
    text_append_bytes(b, extra, extra_length);
    text_append_bytes(b, defaults, defaults_length);
    text_append_bytes(b, scale_antl + SCALE_ITEMS,
                      sizeof scale_antl - SCALE_ITEMS);
}

/* Whether scale_antl with the entries of extra reads. */
static bool scale_reads(uint32_t count, const struct text *extra,
                        const struct text *defaults)
{
    struct text b = {0};
    bool ok;
    struct compilation s;
    struct ir_module program;
    char error[160] = "";

    scale_types(&b, count, (const uint8_t *)extra->data, extra->length,
                defaults != NULL ? (const uint8_t *)defaults->data : NULL,
                defaults != NULL ? defaults->length : 0);
    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    ok = compilation_read(&s, (const uint8_t *)b.data, b.length, &program,
                          error, sizeof error) != NULL;
    ir_module_free(&program);
    compilation_close(&s);
    text_free(&b);
    return ok;
}

/* The marks of the struct `s0` that struct_entry writes. */
struct scale_struct {
    uint8_t kind;                       /* TYPE_CLASS, or 0 for a struct */
    uint8_t flags;
    bool value;                         /* a constant `K` of its body */
    uint32_t value_type;
    uint8_t value_vis;                  /* its visibility */
};

/* A struct `s0` of one field `f: uint`, the type at index 0. */
static void struct_entry(struct text *e, const struct scale_struct *s)
{
    put_u8(e, s->kind != 0 ? s->kind : TYPE_STRUCT);
    put_str(e, "scale");
    put_str(e, "s0");
    put_u8(e, 0);                       /* a plain struct */
    put_u8(e, s->flags);
    put_u64(e, 0);
    put_u32(e, 1);
    put_str(e, "f");
    put_u32(e, 0);
    put_u8(e, 0);
    put_u8(e, FIELD_PLAIN);
    put_u8(e, VIS_PUB);
    put_str(e, "");
    put_u32(e, 0);                      /* no interfaces */
    put_u32(e, 0);                      /* no functions */
    put_u32(e, 0);                      /* no private functions */
    put_u32(e, s->value ? 1 : 0);
    if (s->value) {
        put_str(e, "K");
        put_u8(e, s->value_vis);
        put_u32(e, s->value_type);
        put_str(e, "");
    }
}

/* Whether scale_antl with the struct s and the defaults of its field and
   its constant reads. */
static bool struct_reads(const struct scale_struct *s,
                         const struct text *defaults)
{
    struct text e = {0};
    bool ok;

    struct_entry(&e, s);
    ok = scale_reads(1, &e, defaults);
    text_free(&e);
    return ok;
}

/* The marks of a struct of the type table, flags of three bits. The
   fourth marked a `final` class and the fifth a singleton. A constant of
   the body has a type of the table and a value of that type, and a field
   that takes a function by default names one. */
static void damaged_struct_entries(void)
{
    struct scale_struct plain = {0, 0, false, 0, VIS_PUB};
    struct scale_struct s = plain;
    struct text d = {0};

    put_u8(&d, 0);                      /* the field takes no default */
    CHECK(struct_reads(&s, &d));
    s.flags = 7;
    CHECK(struct_reads(&s, &d));
    s.flags = 8;
    CHECK(!struct_reads(&s, &d));
    /* The constant `K: uint = 7`, then one of a type past the table, and
       one whose value is text. */
    s = plain;
    s.value = true;
    put_u8(&d, CONST_INT);
    put_u64(&d, 7);
    CHECK(struct_reads(&s, &d));
    /* A constant of a class reads, and one of a visibility past `pub` and
       a private one do not. */
    s.kind = TYPE_CLASS;
    CHECK(struct_reads(&s, &d));
    s.kind = 0;
    s.value_vis = VIS_PUB + 1;
    CHECK(!struct_reads(&s, &d));
    s.value_vis = VIS_PRIVATE;
    CHECK(!struct_reads(&s, &d));
    s.value_vis = VIS_PUB;
    s.value_type = 3;
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    /* A value of `uint` is no float, no character, no array and no
       symbolic value of a type that is no integer. */
    s.value_type = 0;
    put_u8(&d, 0);
    put_u8(&d, CONST_FLOAT);
    put_u64(&d, 0);
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    put_u8(&d, 0);
    put_u8(&d, CONST_CHAR);
    put_u32(&d, 'a');
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    put_u8(&d, 0);
    put_u8(&d, CONST_ARRAY);
    put_u32(&d, 1);
    put_u8(&d, CONST_INT);
    put_u64(&d, 7);
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    put_u8(&d, 0);
    put_u8(&d, CONST_SYMBOLIC);
    put_u8(&d, SYMBOLIC_INT);
    put_u32(&d, 1);
    put_u64(&d, 7);
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    s.value_type = 0;
    put_u8(&d, 0);
    put_u8(&d, CONST_TEXT);
    put_str(&d, "7");
    CHECK(!struct_reads(&s, &d));
    text_free(&d);
    /* The field takes the function `zz` by default, of the type of
       `scale` and then of `uint`. */
    put_u8(&d, 2);
    put_str(&d, "zz");
    put_u32(&d, 1);
    CHECK(struct_reads(&plain, &d));
    text_free(&d);
    put_u8(&d, 2);
    put_str(&d, "zz");
    put_u32(&d, 0);
    CHECK(!struct_reads(&plain, &d));
    text_free(&d);
}

/* The entries of a struct or a class `s0` of one field `f: uint` whose body
   holds the function `g(self)`, with the marks marks: the type at index 2, a
   pointer to it, `void` and the type of `g`. An operator is the hook
   `hash(self) -> u64` in its place. Whether scale_antl with them reads. */
static bool body_function_reads(uint8_t kind, uint8_t marks, uint8_t vis)
{
    struct text e = {0};
    struct text d = {0};
    bool hook = marks == 16;
    bool ok;

    put_u8(&e, kind);
    put_str(&e, "scale");
    put_str(&e, "s0");
    put_u8(&e, 0);                      /* a plain struct */
    put_u8(&e, 0);
    put_u64(&e, 0);
    put_u32(&e, 1);
    put_str(&e, "f");
    put_u32(&e, 0);
    put_u8(&e, 0);
    put_u8(&e, FIELD_PLAIN);
    put_u8(&e, VIS_PUB);
    put_str(&e, "");
    put_u32(&e, 0);                     /* no interfaces */
    put_u32(&e, 1);                     /* the function */
    put_str(&e, hook ? "hash" : "g");
    put_u32(&e, 5);
    put_u8(&e, marks);
    put_u8(&e, vis);
    put_str(&e, "");
    put_u32(&e, 0);                     /* no names besides `self` */
    put_u32(&e, 0);                     /* no `keep` */
    put_u32(&e, 0);                     /* no private functions */
    put_u32(&e, 0);                     /* no constants */
    put_u8(&e, TYPE_POINTER);
    put_u32(&e, 2);
    put_u8(&e, 0);
    put_u8(&e, TYPE_VOID);
    put_u8(&e, TYPE_FN);
    put_u32(&e, 1);
    put_u32(&e, 3);
    put_u32(&e, hook ? 0 : 4);          /* the result */
    put_u8(&e, 0);
    put_u8(&d, 0);                      /* the field takes no default */
    put_u32(&d, 0);                     /* `g` takes no default */
    put_u8(&d, 0);                      /* and has no facts */
    ok = scale_reads(4, &e, &d);
    text_free(&e);
    text_free(&d);
    return ok;
}

/* A function of a struct body carries no contract, which a class may. It may be an operator hook, whose mark is 16, and it is `pub`
   or private, never a level above them. */
static void damaged_struct_functions(void)
{
    CHECK(body_function_reads(TYPE_STRUCT, 0, VIS_PUB));
    CHECK(body_function_reads(TYPE_STRUCT, 32, VIS_PUB));
    CHECK(!body_function_reads(TYPE_STRUCT, FN_ABSTRACT, VIS_PUB));
    CHECK(!body_function_reads(TYPE_STRUCT, FN_CONCRETE, VIS_PUB));
    CHECK(body_function_reads(TYPE_STRUCT, 16, VIS_PUB));
    CHECK(!body_function_reads(TYPE_STRUCT, 64, VIS_PUB));
    CHECK(!body_function_reads(TYPE_STRUCT, 0, VIS_PUB + 1));
    CHECK(!body_function_reads(TYPE_STRUCT, 0, VIS_PUB + 2));
    CHECK(body_function_reads(TYPE_CLASS, 16, VIS_PUB));
    CHECK(body_function_reads(TYPE_CLASS, 0, VIS_PRIVATE));
}

/* The entries of an enum `e0` over `uint` of the value `A` whose body holds
   the function `g(self)` with the marks marks, and the constant `K`: the
   type at index 2, a pointer to it, `void` and the type of `g`. Whether
   scale_antl with them reads. */
static bool enum_body_reads(uint8_t marks, uint32_t fn_type, uint8_t vis)
{
    struct text e = {0};
    struct text d = {0};
    bool ok;

    put_u8(&e, TYPE_ENUM);
    put_str(&e, "scale");
    put_str(&e, "e0");
    put_u32(&e, 0);
    put_u32(&e, 1);
    put_str(&e, "A");
    put_u64(&e, 0);
    put_str(&e, "");
    put_u32(&e, 1);                     /* the function `g` */
    put_str(&e, "g");
    put_u32(&e, fn_type);
    put_u8(&e, marks);
    put_u8(&e, vis);
    put_str(&e, "");
    put_u32(&e, 0);                     /* no names besides `self` */
    put_u32(&e, 0);                     /* no `keep` */
    put_u32(&e, 1);                     /* the private function `h` */
    put_str(&e, "h");
    put_u32(&e, 1);                     /* the constant `K` */
    put_str(&e, "K");
    put_u8(&e, VIS_PUB);
    put_u32(&e, 0);
    put_str(&e, "");
    put_u8(&e, TYPE_POINTER);
    put_u32(&e, 2);
    put_u8(&e, 0);
    put_u8(&e, TYPE_VOID);
    put_u8(&e, TYPE_FN);
    put_u32(&e, 1);
    put_u32(&e, 3);
    put_u32(&e, 4);
    put_u8(&e, 0);
    put_u32(&d, 0);                     /* `g` takes no default */
    put_u8(&d, 0);                      /* and has no facts */
    put_u8(&d, CONST_INT);              /* `K` is 7 */
    put_u64(&d, 7);
    ok = scale_reads(4, &e, &d);
    text_free(&e);
    text_free(&d);
    return ok;
}

/* The body of an enum carries its functions, the names of its private
   ones and its constants, as a struct does. A function is plain and `pub`
   or private, and the type of a function stands in the table and is a
   function type. */
static void damaged_enum_bodies(void)
{
    CHECK(enum_body_reads(0, 5, VIS_PUB));
    CHECK(!enum_body_reads(FN_ABSTRACT, 5, VIS_PUB));
    CHECK(!enum_body_reads(16, 5, VIS_PUB));
    CHECK(!enum_body_reads(64, 5, VIS_PUB));
    CHECK(!enum_body_reads(0, 6, VIS_PUB));
    CHECK(!enum_body_reads(0, 3, VIS_PUB));
    CHECK(!enum_body_reads(0, 5, VIS_PUB + 1));
    CHECK(!enum_body_reads(0, 5, VIS_PUB + 2));
}

/* A pointer whose mark takes one bit, a `?T` of a pointer that may be
   none and not of one that may not, and `anti.lang.Object` as a class in
   the plain form and as nothing else. */
static void damaged_type_entries(void)
{
    struct text e = {0};
    uint8_t form;

    for (form = 0; form < 5; form++) {
        put_u8(&e, TYPE_POINTER);
        put_u32(&e, 0);
        put_u8(&e, form);
        CHECK(scale_reads(1, &e, NULL) == (form < 2));
        text_free(&e);
    }
    for (form = 0; form < 2; form++) {
        put_u8(&e, TYPE_POINTER);
        put_u32(&e, 0);
        put_u8(&e, form);
        put_u8(&e, TYPE_OPTIONAL);
        put_u32(&e, 2);
        CHECK(scale_reads(2, &e, NULL) == (form == 1));
        text_free(&e);
    }
    put_u8(&e, TYPE_CLASS);
    put_str(&e, "anti.lang");
    put_str(&e, "Object");
    put_u8(&e, 0);
    CHECK(scale_reads(1, &e, NULL));
    e.data[0] = TYPE_STRUCT;
    CHECK(!scale_reads(1, &e, NULL));
    e.data[0] = TYPE_CLASS;
    e.data[e.length - 1] = 1;
    CHECK(!scale_reads(1, &e, NULL));
    text_free(&e);
}

/* What interface_reads writes of the interface `s0` and of the struct
   `s1` that implements it. */
struct scale_interface {
    uint8_t marks;                      /* of the function `g` of s0 */
    uint8_t vis;
    uint32_t type;                      /* the type of that function */
    uint32_t private_fns;
    uint32_t implements;                /* the interface that s1 names */
    uint8_t flags;                      /* the marks of s1 */
    bool gives;                         /* whether s1 has a `g` */
    uint32_t given;                     /* and the type of it */
};

static void put_function(struct text *e, uint32_t type, uint8_t marks,
                         uint8_t vis)
{
    put_str(e, "g");
    put_u32(e, type);
    put_u8(e, marks);
    put_u8(e, vis);
    put_str(e, "");
    put_u32(e, 0);                      /* no names besides `self` */
    put_u32(e, 0);                      /* no `keep` */
}

/* The type `fn(*T)` of the type at index of, whose pointer has the index
   at: the pointer and the function. result is the result. */
static void put_self_function(struct text *e, uint32_t of, uint32_t at,
                              uint32_t result)
{
    put_u8(e, TYPE_POINTER);
    put_u32(e, of);
    put_u8(e, 0);
    put_u8(e, TYPE_FN);
    put_u32(e, 1);
    put_u32(e, at);
    put_u32(e, result);
    put_u8(e, 0);
}

/* Whether scale_antl reads with the types of i: 2 is void, 3 the interface
   s0, 5 `fn(*s0)`, 6 the struct s1, 8 `fn(*s1)` and 10 `fn(*s1) -> uint`. */
static bool interface_reads(const struct scale_interface *i)
{
    struct text e = {0};
    struct text d = {0};
    uint32_t k;
    bool ok;

    put_u8(&e, TYPE_VOID);
    put_u8(&e, TYPE_INTERFACE);
    put_str(&e, "scale");
    put_str(&e, "s0");
    put_u8(&e, 0);                      /* no generic */
    put_u32(&e, 1);
    put_function(&e, i->type, i->marks, i->vis);
    put_u32(&e, i->private_fns);
    for (k = 0; k < i->private_fns; k++) {
        put_str(&e, "p");
    }
    put_u32(&e, 0);                     /* no constants */
    put_self_function(&e, 3, 4, 2);
    put_u8(&e, TYPE_STRUCT);
    put_str(&e, "scale");
    put_str(&e, "s1");
    put_u8(&e, 0);
    put_u8(&e, i->flags);
    put_u64(&e, 0);
    put_u32(&e, 1);
    put_str(&e, "f");
    put_u32(&e, 0);
    put_u8(&e, 0);
    put_u8(&e, FIELD_PLAIN);
    put_u8(&e, VIS_PUB);
    put_str(&e, "");
    put_u32(&e, 1);                     /* one interface */
    put_u32(&e, i->implements);
    put_u32(&e, i->gives ? 1 : 0);
    if (i->gives) {
        put_function(&e, i->given, 0, VIS_PUB);
    }
    put_u32(&e, 0);
    put_u32(&e, 0);
    put_self_function(&e, 6, 7, 2);
    put_self_function(&e, 6, 9, 0);
    put_u32(&d, 0);                     /* g of s0: no default */
    put_u8(&d, 0);                      /* and no facts */
    put_u8(&d, 0);                      /* the field takes no default */
    if (i->gives) {
        put_u32(&d, 0);
        put_u8(&d, 0);
    }
    ok = scale_reads(9, &e, &d);
    text_free(&e);
    text_free(&d);
    return ok;
}

/* [C-13] [C-14] A function of an interface is public, has no body and takes
   `self`, and an interface holds nothing else. A type names an interface
   alone and gives each function of it with its signature, and a union names
   none. A file that says otherwise is refused, since the table of the type
   would hold a function that is not there. */
static void damaged_interfaces(void)
{
    const struct scale_interface good = {FN_ABSTRACT, VIS_PUB, 5, 0,
                                         3, 0, true, 8};
    struct scale_interface i = good;

    CHECK(interface_reads(&i));
    i.marks = FN_PLAIN;
    CHECK(!interface_reads(&i));
    i.marks = FN_CONCRETE;
    CHECK(!interface_reads(&i));
    i.marks = FN_ABSTRACT | 16;
    CHECK(!interface_reads(&i));
    i = good;
    i.vis = VIS_PRIVATE;
    CHECK(!interface_reads(&i));
    i = good;
    i.type = 8;
    CHECK(!interface_reads(&i));
    i = good;
    i.private_fns = 1;
    CHECK(!interface_reads(&i));
    i = good;
    i.implements = 6;
    CHECK(!interface_reads(&i));
    i.implements = 11;
    CHECK(!interface_reads(&i));
    i = good;
    i.flags = 1;
    CHECK(!interface_reads(&i));
    i = good;
    i.gives = false;
    CHECK(!interface_reads(&i));
    i = good;
    i.given = 10;
    CHECK(!interface_reads(&i));
}

/* The marks of an item take five bits, and a generic and an operator are
   functions. The marks of `SCALE`, the first
   item, follow its kind, its name and its type. */
static void damaged_item_marks(void)
{
    static const uint8_t refused[] = {128, 64, 32, 16, 8};
    enum { MARKS = SCALE_ITEMS + 4 + 1 + 4 + 5 + 4 };
    uint8_t copy[sizeof scale_antl];
    size_t i;

    CHECK(memcmp(scale_antl + SCALE_ITEMS + 9, "SCALE", 5) == 0);
    CHECK(scale_antl[MARKS] <= 1);
    for (i = 0; i < sizeof refused; i++) {
        memcpy(copy, scale_antl, sizeof copy);
        copy[MARKS] = (uint8_t)(copy[MARKS] | refused[i]);
        refuses_file(copy, sizeof copy, NULL);
    }
}

/* The kind of an item is one of enum symbol_kind, whose last is a module
   variable. The byte stands before the name of `SCALE`. */
static void damaged_item_kind(void)
{
    uint8_t copy[sizeof scale_antl];

    CHECK(scale_antl[SCALE_ITEMS + 4] == SYMBOL_CONST);
    memcpy(copy, scale_antl, sizeof copy);
    copy[SCALE_ITEMS + 4] = SYMBOL_GLOBAL + 1;
    refuses_file(copy, sizeof copy, NULL);
}

/* The marks `keep` of `scale`: their count, which is 0 or that of the
   parameters, and a byte for each. */
static bool keeps_read(uint32_t count, uint8_t mark)
{
    enum { KEEPS = SCALE_SYMS - 29 };
    struct text b = {0};
    uint32_t i;
    bool ok;

    CHECK(scale_antl[KEEPS - 6] == 'x');
    text_append_bytes(&b, (const char *)scale_antl, KEEPS);
    put_u32(&b, count);
    for (i = 0; i < count; i++) {
        put_u8(&b, mark);
    }
    text_append_bytes(&b, (const char *)scale_antl + KEEPS + 4,
                      sizeof scale_antl - KEEPS - 4);
    ok = reads_file(&b);
    text_free(&b);
    return ok;
}

/* A function that keeps nothing writes no marks, by `M-16` of
   docs/v2-spec.md, so a list without one is damage. */
static void damaged_keeps(void)
{
    CHECK(keeps_read(0, 0));
    CHECK(keeps_read(1, 1));
    CHECK(!keeps_read(1, 0));
    CHECK(!keeps_read(1, 2));
    CHECK(!keeps_read(2, 1));
}

/* The library file of a mark differs from the file without it, so its
   digest does, and `anti build` compiles every importer again. [M-16] */
static void keep_changes_the_file(void)
{
    static const char *const sources[] = {
        "pub fn f(p: *int) { }\n", "pub fn f(keep p: *int) { }\n"};
    struct text bytes[2] = {{0}, {0}};
    size_t i;

    for (i = 0; i < 2; i++) {
        struct compilation s;
        compilation_open(&s);
        build_library(&s, "kept", sources[i], &bytes[i]);
        compilation_close(&s);
    }
    CHECK(bytes[0].length + 1 == bytes[1].length);
    text_free(&bytes[0]);
    text_free(&bytes[1]);
}

/* A type parameter `T` of the type table with that role and the uses of
   `uses`, the first of them in `f`, no constraint, no hook and no
   interface. */
static bool param_reads(uint8_t role, uint8_t uses)
{
    struct text e = {0};
    bool ok;

    put_u8(&e, TYPE_PARAM);
    put_str(&e, "T");
    put_u8(&e, role);
    put_u32(&e, 0);
    put_u32(&e, 0);
    put_u8(&e, uses);
    if ((uses & 15) != 0) {
        put_str(&e, "f");
    }
    put_u32(&e, 0);
    ok = scale_reads(1, &e, NULL);
    text_free(&e);
    return ok;
}

/* The roles of a type parameter end at 2, the value `e[i]` reads. */
static void damaged_param_roles(void)
{
    CHECK(param_reads(0, 0));
    CHECK(!param_reads(3, 0));
}

/* The uses of a type parameter take four bits, by `G-7`. */
static void damaged_param_uses(void)
{
    CHECK(param_reads(0, 1));
    CHECK(param_reads(0, 8));
    CHECK(!param_reads(0, 16));
}

/* `[L]uint`, whose length L is the symbolic value of kind and op over the
   integer 2. */
static bool symbolic_length_reads(uint8_t kind, uint8_t op)
{
    struct text e = {0};
    bool ok;

    put_u8(&e, TYPE_ARRAY);
    put_u32(&e, 0);
    put_u8(&e, 1);                      /* a symbolic length */
    put_u8(&e, kind);
    put_u32(&e, 0);
    if (kind == SYMBOLIC_INT) {
        put_u64(&e, 2);
    } else {
        put_u8(&e, op);
        put_u8(&e, SYMBOLIC_INT);
        put_u32(&e, 0);
        put_u64(&e, 2);
    }
    if (kind == SYMBOLIC_BINARY) {
        put_u8(&e, SYMBOLIC_INT);
        put_u32(&e, 0);
        put_u64(&e, 3);
    }
    ok = scale_reads(1, &e, NULL);
    text_free(&e);
    return ok;
}

/* A symbolic value of the type table has one of the five kinds, and an
   operation the checker folds: `-`, `~` and `!` before an operand, `as`
   and the arithmetic, the wrapping arithmetic, the shifts and the
   comparisons between two. */
static void damaged_symbolic_ops(void)
{
    CHECK(symbolic_length_reads(SYMBOLIC_INT, 0));
    CHECK(!symbolic_length_reads(SYMBOLIC_CAST + 1, 0));
    CHECK(symbolic_length_reads(SYMBOLIC_UNARY, TOKEN_MINUS));
    CHECK(symbolic_length_reads(SYMBOLIC_UNARY, TOKEN_BANG));
    CHECK(!symbolic_length_reads(SYMBOLIC_UNARY, TOKEN_PLUS));
    CHECK(symbolic_length_reads(SYMBOLIC_CAST, TOKEN_AS));
    CHECK(!symbolic_length_reads(SYMBOLIC_CAST, TOKEN_MINUS));
    CHECK(symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_SHL));
    CHECK(symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_PLUS_WRAP));
    CHECK(symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_STAR_WRAP));
    CHECK(!symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_PLUS_WRAP_ASSIGN));
    CHECK(!symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_TILDE));
    CHECK(!symbolic_length_reads(SYMBOLIC_BINARY, TOKEN_ASSIGN));
}

/* A library built against a module that declared a struct, read beside a
   later file of that module that no longer does. The generics of the
   later file do not stand for the struct either. */
static void missing_struct(void)
{
    static const char before[] = "pub struct Gone { v: int }\n"
                                 "pub struct Kept<T> { v: T }\n"
                                 "pub fn same<T>(x: T) -> T {\n"
                                 "    return x;\n"
                                 "}\n";
    static const char after[] = "pub struct Kept<T> { v: T }\n"
                                "pub fn same<T>(x: T) -> T {\n"
                                "    return x;\n"
                                "}\n";
    static const char user[] = "import gm;\n"
                               "pub fn width(g: gm.Gone) -> int {\n"
                               "    return g.v;\n"
                               "}\n";
    struct compilation a;
    struct compilation b;
    struct compilation c;
    struct text old_bytes = {0};
    struct text new_bytes = {0};
    struct text user_bytes = {0};
    struct ir_module program;
    const struct interface *libs[1];
    struct antl_context with_gm;
    char error[160] = "";

    compilation_open(&a);
    compilation_open(&b);
    if (build_library(&a, "gm", before, &old_bytes) &&
        build_library(&a, "gu", user, &user_bytes) &&
        build_library(&b, "gm", after, &new_bytes)) {
        compilation_open(&c);
        ir_module_init(&program, &c.arena, "main");
        libs[0] = compilation_read(&c, (const uint8_t *)new_bytes.data,
                                   new_bytes.length, &program, error,
                                   sizeof error);
        CHECK(libs[0] != NULL);
        with_gm.libraries = libs;
        with_gm.library_count = 1;
        with_gm.types = &c.types;
        with_gm.arena = &c.arena;
        with_gm.program = &program;
        CHECK(antl_read((const uint8_t *)user_bytes.data, user_bytes.length,
                        &with_gm, error, sizeof error) == NULL);
        CHECK_STR(error, "needs struct `gm.Gone`");
        ir_module_free(&program);
        compilation_close(&c);
    }
    text_free(&old_bytes);
    text_free(&new_bytes);
    text_free(&user_bytes);
    compilation_close(&b);
    compilation_close(&a);
}

/* A link of the chain deep_constant gives a global: an aggregate of one
   item of aggregate 0. */
enum { CHAIN_LINKS = TYPES_NEST_MAX + 40 };

static void deep_constant(struct ir_module *ir)
{
    struct ir_const *links = arena_alloc(ir->arena,
                                         CHAIN_LINKS * sizeof *links);
    size_t k;

    memset(links, 0, CHAIN_LINKS * sizeof *links);
    for (k = 0; k < CHAIN_LINKS; k++) {
        links[k].kind = IR_CONST_AGG;
        links[k].scalar = IR_I64;
        links[k].type.type = IR_AGG;
        links[k].type.agg = 0;
        links[k].items = k + 1 < CHAIN_LINKS ? &links[k + 1] : NULL;
        links[k].item_count = k + 1 < CHAIN_LINKS ? 1 : 0;
    }
    ir->globals[0]->value = links;
}

/* A constant of the IR nests no deeper than TYPES_NEST_MAX, which no
   aggregate exceeds either. The reader refuses the link past it before it
   reads the link, so before the chain recurses further. */
static void deep_ir_constants(void)
{
    static const char source[] = "pub struct P { a: int }\n"
                                 "pub fn get() -> P {\n"
                                 "    return P { a: 1 };\n"
                                 "}\n";
    static const uint8_t link[] = {IR_CONST_AGG, IR_I64, 1, 0, 0, 0, 0, 0,
                                   0, 0, IR_AGG, 0, 0, 0, 0};
    struct compilation s;
    struct text bytes = {0};
    char expected[64];
    size_t at;

    compilation_open(&s);
    if (build_changed(&s, "dc", source, NULL, deep_constant, &bytes)) {
        for (at = 0; at + sizeof link <= bytes.length; at++) {
            if (memcmp(bytes.data + at, link, sizeof link) == 0) {
                break;
            }
        }
        CHECK(at + sizeof link <= bytes.length);
        snprintf(expected, sizeof expected, "is damaged at byte %zu",
                 at + (TYPES_NEST_MAX + 1) * sizeof link);
        refuses_file((const uint8_t *)bytes.data, bytes.length, expected);
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* The C function of name among the functions of program, or NULL. */
static const struct ir_function *c_function_named(
    const struct ir_module *program, const char *name)
{
    size_t i;

    for (i = 0; i < program->function_count; i++) {
        const struct ir_function *f = program->functions[i];
        if (f->module == NULL && strcmp(f->name, name) == 0) {
            return f;
        }
    }
    return NULL;
}

/* Read the files of count libraries into s and program, each against
   those before it. Returns whether every one reads, with the message of
   the first that does not in error. */
static bool read_in_order(struct compilation *s, struct ir_module *program,
                          const struct text *files, size_t count,
                          char *error, size_t error_size)
{
    const struct interface *libs[8];
    struct antl_context context;
    size_t i;

    context.types = &s->types;
    context.arena = &s->arena;
    context.program = program;
    for (i = 0; i < count && i < 8; i++) {
        context.libraries = libs;
        context.library_count = i;
        libs[i] = antl_read((const uint8_t *)files[i].data, files[i].length,
                            &context, error, error_size);
        if (libs[i] == NULL) {
            return false;
        }
    }
    return true;
}

/* DESIGN of merge_declaration: two libraries declare one C function. It
   never returns only where both say so, and its result extends only where
   both extend it alike. `i8` and `u8` pass as the same C type. */
static void merged_declarations(void)
{
    static const char first[] = "pub extern fn getb() -> i8;\n"
                                "pub extern fn quit(c: i32) -> never;\n"
                                "pub fn one() -> i8 {\n"
                                "    return getb();\n"
                                "}\n"
                                "pub fn stop() {\n"
                                "    quit(1);\n"
                                "}\n";
    static const char second[] = "pub extern fn getb() -> u8;\n"
                                 "pub extern fn quit(c: i32);\n"
                                 "pub fn two() -> u8 {\n"
                                 "    return getb();\n"
                                 "}\n"
                                 "pub fn halt() {\n"
                                 "    quit(2);\n"
                                 "}\n";
    struct compilation a;
    struct compilation b;
    struct text files[2] = {{0}, {0}};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    if (build_library(&a, "ma", first, &files[0]) &&
        build_library(&a, "mb", second, &files[1])) {
        const struct ir_function *getb;
        const struct ir_function *quit;
        compilation_open(&b);
        ir_module_init(&program, &b.arena, "main");
        CHECK(read_in_order(&b, &program, files, 1, error, sizeof error));
        getb = c_function_named(&program, "getb");
        quit = c_function_named(&program, "quit");
        CHECK(getb != NULL && getb->result_ext == IR_EXT_SIGN);
        CHECK(quit != NULL && quit->never_returns);
        ir_module_free(&program);
        compilation_close(&b);
        compilation_open(&b);
        ir_module_init(&program, &b.arena, "main");
        CHECK(read_in_order(&b, &program, files, 2, error, sizeof error));
        getb = c_function_named(&program, "getb");
        quit = c_function_named(&program, "quit");
        CHECK(getb != NULL && getb->result_ext == IR_EXT_NONE);
        CHECK(quit != NULL && !quit->never_returns);
        ir_module_free(&program);
        compilation_close(&b);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    compilation_close(&a);
}

static size_t copies_declared;

/* Every copy of a generic that the module defines, a function or a
   datum, written as a declaration. */
static void declare_copies(struct ir_module *ir)
{
    size_t i;

    for (i = 0; i < ir->function_count; i++) {
        if (ir->functions[i]->module != NULL &&
            ir_is_copy_name(ir->functions[i]->name)) {
            ir->functions[i]->is_extern = true;
            copies_declared++;
        }
    }
    for (i = 0; i < ir->global_count; i++) {
        if (ir->globals[i]->module != NULL &&
            ir_is_copy_name(ir->globals[i]->name)) {
            ir->globals[i]->is_extern = true;
            copies_declared += 1000;
        }
    }
}

/* Compile the library name against the module whose file is used, read
   from that file as the driver reads it, so the checker makes the copies
   of its generics. */
static bool build_user(const struct text *used, const char *name,
                       const char *source,
                       void (*ir_damage)(struct ir_module *),
                       struct text *bytes)
{
    struct compilation s;
    struct ir_module program;
    struct interface *lib;
    char error[160] = "";
    bool ok = false;

    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    lib = compilation_read(&s, (const uint8_t *)used->data, used->length,
                           &program, error, sizeof error);
    CHECK_STR(error, "");
    if (lib != NULL) {
        compilation_add(&s, lib);
        s.compile_copies = true;
        ok = build_changed(&s, name, source, NULL, ir_damage, bytes);
    }
    ir_module_free(&program);
    compilation_close(&s);
    return ok;
}

/* DESIGN of read_signature and merge_copy_global: a copy of a generic
   that a file declares and a later file defines takes the definition, a
   function with its body and a datum with its bytes. */
static void copies_declared_first(void)
{
    static const char generic[] = "pub struct Box<T> { v: T }\n"
                                  "pub fn size<T>(b: Box<T>) -> int {\n"
                                  "    return 1;\n"
                                  "}\n";
    static const char first[] = "import ca;\n"
                                "pub fn one(b: ca.Box<int>) -> int {\n"
                                "    return ca.size(b);\n"
                                "}\n";
    static const char second[] = "import ca;\n"
                                 "pub fn two(b: ca.Box<int>) -> int {\n"
                                 "    return ca.size(b);\n"
                                 "}\n";
    struct compilation a;
    struct compilation b;
    struct text files[3] = {{0}, {0}, {0}};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    copies_declared = 0;
    if (build_library(&a, "ca", generic, &files[0]) &&
        build_user(&files[0], "cb", first, declare_copies, &files[1]) &&
        build_user(&files[0], "cc", second, NULL, &files[2])) {
        size_t i;
        size_t defined = 0;
        size_t data = 0;
        CHECK(copies_declared % 1000 > 0 && copies_declared / 1000 > 0);
        compilation_open(&b);
        ir_module_init(&program, &b.arena, "main");
        CHECK(read_in_order(&b, &program, files, 3, error, sizeof error));
        CHECK_STR(error, "");

        for (i = 0; i < program.function_count; i++) {
            const struct ir_function *f = program.functions[i];
            if (f->module != NULL && ir_is_copy_name(f->name)) {
                CHECK(!f->is_extern && f->block_count > 0);
                CHECK(f->unit != NULL && strcmp(f->unit, "cc") == 0);
                defined++;
            }
        }
        for (i = 0; i < program.global_count; i++) {
            const struct ir_global *g = program.globals[i];
            if (g->module != NULL && ir_is_copy_name(g->name)) {
                CHECK(!g->is_extern);
                CHECK(g->unit != NULL && strcmp(g->unit, "cc") == 0);
                data++;
            }
        }
        CHECK(defined == copies_declared % 1000);
        CHECK(data == copies_declared / 1000);
        ir_module_free(&program);
        compilation_close(&b);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    text_free(&files[2]);
    compilation_close(&a);
}

/* The function `g` of the module written as the function `f` of `da`. */
static void define_other(struct ir_module *ir)
{
    size_t i;

    for (i = 0; i < ir->function_count; i++) {
        if (strcmp(ir->functions[i]->name, "g") == 0) {
            ir->functions[i]->module = "da";
            ir->functions[i]->name = "f";
        }
    }
}

/* A function that two library files define. */
static void defined_twice(void)
{
    struct compilation a;
    struct compilation b;
    struct text files[2] = {{0}, {0}};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    if (build_library(&a, "da", "pub fn f() -> int {\n    return 1;\n}\n",
                      &files[0]) &&
        build_changed(&a, "db", "pub fn g() -> int {\n    return 2;\n}\n",
                      NULL, define_other, &files[1])) {
        compilation_open(&b);
        ir_module_init(&program, &b.arena, "main");
        CHECK(!read_in_order(&b, &program, files, 2, error, sizeof error));
        CHECK_STR(error, "defines `da.f`, which another library defines");
        ir_module_free(&program);
        compilation_close(&b);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    compilation_close(&a);
}

/* The library of source written with damage reads where damage is NULL,
   and is refused with a message for any other. */
static void ir_file(const char *source, void (*damage)(struct ir_module *))
{
    struct compilation s;
    struct text bytes = {0};

    compilation_open(&s);
    if (build_changed(&s, "cl", source, NULL, damage, &bytes)) {
        if (damage == NULL) {
            CHECK(reads_file(&bytes));
        } else {
            refuses_file((const uint8_t *)bytes.data, bytes.length, NULL);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* The class records of the IR, each with one part that names nothing or
   holds a value no class has, as a flag past the ones that a class
   carries. The record of an interface table names two globals. */
/* The record of `Cell`, the one class of the module. */
static struct ir_class *cell_record(struct ir_module *ir)
{
    static struct ir_class none;

    if (ir->class_count != 1) {
        check_failures++;
        fprintf(stderr, "the module has %zu class records\n",
                ir->class_count);
        return &none;
    }
    return ir->classes[0];
}

static void interface_past_globals(struct ir_module *ir)
{
    ir_interface_table_add(ir, 9999, cell_record(ir)->table);
}

static void interface_table_past_globals(struct ir_module *ir)
{
    ir_interface_table_add(ir, cell_record(ir)->descriptor, 9999);
}

static void flag_past_flags(struct ir_module *ir)
{
    cell_record(ir)->flags = IR_CLASS_ABSTRACT << 1;
}

static void class_without_module(struct ir_module *ir)
{
    cell_record(ir)->module = "";
}

static void damaged_class_records(void)
{
    static const char source[] = "pub class Cell\n"
                                 "{\n"
                                 "    pub v: int = 0,\n"
                                 "}\n"
                                 "pub fn make() -> int {\n"
                                 "    let c = Cell { v: 1 };\n"
                                 "    return c.v;\n"
                                 "}\n";
    void (*const damages[])(struct ir_module *) = {
        NULL, interface_past_globals, interface_table_past_globals,
        flag_past_flags, class_without_module};
    size_t i;

    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        ir_file(source, damages[i]);
    }
}

/* The constants and the types of the IR that a damaged byte made antic
   read past, one global each: arrays of numbers, a tuple with an address
   and a function that loads. */
static const char constants_source[] =
    "pub let table: [3]int = [1, 2, 3];\n"
    "pub let small: [3]u8 = [1, 2, 3];\n"
    "pub let names: [2]str = [\"a\", \"b\"];\n"
    "pub struct Pair { a: int, b: int }\n"
    "pub fn load(p: *Pair, i: int) -> int {\n"
    "    return table[i] + small[i] as int + names[i].len + p.b;\n"
    "}\n"
    "pub fn same(p: *Pair) -> *Pair {\n"
    "    return p;\n"
    "}\n"
    "pub fn direct(p: *Pair) -> *Pair {\n"
    "    return same(p);\n"
    "}\n"
    "pub fn through(f: fn(*Pair) -> *Pair, p: *Pair) -> *Pair {\n"
    "    return f(p);\n"
    "}\n"
    "pub fn put(p: *Pair) {\n"
    "    p.b = 1;\n"
    "}\n"
    "pub fn drop(p: *Pair) {\n"
    "    put(p);\n"
    "}\n";

/* The value of the global name. */
static struct ir_const *constant_of(struct ir_module *ir, const char *name)
{
    size_t i;

    for (i = 0; i < ir->global_count; i++) {
        if (strcmp(ir->globals[i]->name, name) == 0 &&
            ir->globals[i]->value != NULL) {
            return ir->globals[i]->value;
        }
    }
    check_failures++;
    fprintf(stderr, "no constant `%s`\n", name);
    return NULL;
}

static struct ir_sym *length_of(struct ir_module *ir, const char *name)
{
    return &ir->syms[ir->aggs[constant_of(ir, name)->type.agg]->length];
}

static void length_past_the_items(struct ir_module *ir)
{
    length_of(ir, "table")->value |= (uint64_t)16 << 56;
}

static void length_the_target_decides(struct ir_module *ir)
{
    struct ir_sym *length = length_of(ir, "table");

    length->kind = IR_SYM_SIZE_OF;
    length->of = ir_scalar(IR_I64);
}

static void item_wider_than_its_field(struct ir_module *ir)
{
    constant_of(ir, "small")->items[1].scalar = IR_I64;
}

/* The pointer of the first `str` in a field that is a number. */
static void address_in_a_number(struct ir_module *ir)
{
    const struct ir_const *text = &constant_of(ir, "names")->items[0];

    CHECK(text->items[0].kind == IR_CONST_ADDR);
    ir->aggs[text->type.agg]->fields[0].type = ir_scalar(IR_I64);
}

static void huge_alignment(struct ir_module *ir)
{
    size_t i;

    for (i = 0; i < ir->agg_count; i++) {
        if (ir->aggs[i]->form == IR_FORM_STRUCT) {
            ir->aggs[i]->align = (uint64_t)8 << 56;
            return;
        }
    }
    check_failures++;
    fprintf(stderr, "no struct in the IR\n");
}

/* The first instruction op of the function name, or of any function when
   name is NULL. */
static struct ir_inst *inst_of(struct ir_module *ir, const char *name,
                               enum ir_op op)
{
    size_t f;
    size_t b;
    size_t i;

    for (f = 0; f < ir->function_count; f++) {
        if (name != NULL && strcmp(ir->functions[f]->name, name) != 0) {
            continue;
        }
        for (b = 0; b < ir->functions[f]->block_count; b++) {
            struct ir_block *block = ir->functions[f]->blocks[b];
            for (i = 0; i < block->count; i++) {
                if (block->insts[i].op == op) {
                    return &block->insts[i];
                }
            }
        }
    }
    check_failures++;
    fprintf(stderr, "no instruction %s in the IR\n", ir_op_name(op));
    return NULL;
}

/* The first load of a word of `load`, which writes a temporary, with a
   type of an aggregate or of another number. */
static void retype_load(struct ir_module *ir, enum ir_type type)
{
    inst_of(ir, NULL, IR_LOAD)->type = type;
}

static void load_of_an_aggregate(struct ir_module *ir)
{
    retype_load(ir, IR_AGG);
}

static void load_of_another_number(struct ir_module *ir)
{
    retype_load(ir, IR_F64);
}

static void load_of_no_kind(struct ir_module *ir)
{
    inst_of(ir, NULL, IR_LOAD)->field = IR_ACCESS_ENTRY + 1;
}

/* A call that writes the pointer its callee gives, with the type of a call
   that gives an aggregate. */
static void call_of_an_aggregate(struct ir_module *ir)
{
    struct ir_inst *call = inst_of(ir, "direct", IR_CALL);

    CHECK(call->type == IR_PTR && call->a.kind == IR_FUNC);
    call->type = IR_AGG;
}

static void call_of_an_aggregate_through_a_pointer(struct ir_module *ir)
{
    struct ir_inst *call = inst_of(ir, "through", IR_CALL);

    CHECK(call->type == IR_PTR && call->a.kind != IR_FUNC);
    call->type = IR_AGG;
}

/* The operation op of the first instruction was of a function, with the
   result as it stood. */
static void other_operation(struct ir_module *ir, const char *name,
                            enum ir_op was, enum ir_op op)
{
    inst_of(ir, name, was)->op = op;
}

static void add_without_a_result(struct ir_module *ir)
{
    other_operation(ir, "put", IR_STORE, IR_ADD);
}

static void load_without_a_result(struct ir_module *ir)
{
    other_operation(ir, "drop", IR_CALL, IR_LOAD);
}

static void store_with_a_result(struct ir_module *ir)
{
    other_operation(ir, "load", IR_LOAD, IR_STORE);
}

/* A call that gives a word, without the temporary it writes. */
static void call_without_its_result(struct ir_module *ir)
{
    struct ir_inst *call = inst_of(ir, "drop", IR_CALL);

    CHECK(call->type == IR_VOID && call->result == IR_NO_RESULT);
    call->type = IR_I64;
}

static void damaged_ir_values(void)
{
    void (*const damages[])(struct ir_module *) = {
        NULL,
        length_past_the_items,
        length_the_target_decides,
        item_wider_than_its_field,
        address_in_a_number,
        huge_alignment,
        load_of_an_aggregate,
        load_of_another_number,
        load_of_no_kind,
        call_of_an_aggregate,
        call_of_an_aggregate_through_a_pointer,
        add_without_a_result,
        load_without_a_result,
        store_with_a_result,
        call_without_its_result};
    size_t i;

    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        ir_file(constants_source, damages[i]);
    }
}

/* The source of anti.lang, whose `Error` a function that may fail
   gives and whose `Format` an `f"..."` is. */
static struct text lang_text;

/* A generic `tree` whose body holds the records tree_source lacks: the
   handler of a call that can fail and an
   interpolation with an alignment and a kind. */
static const char ops_source[] =
    "import anti.lang;\n"
    "fn show(f: lang.Format) {\n"
    "}\n"
    "fn tfail(k: int) -> int may fail {\n"
    "    return k;\n"
    "}\n"
    "pub fn tree<T>(x: T, n: int) -> int {\n"
    "    let added = n + 1;\n"
    "    let text = \"t\";\n"
    "    let object: ?*Object = none;\n"
    "    let caught = tfail(n) catch {\n"
    "        return 0;\n"
    "    };\n"
    "    show(f\"{n:>7x}\");\n"
    "    return added + caught;\n"
    "}\n";

/* Write the files of anti.lang and of the library of
   ops_source with damage, in the order they read. */
static bool build_ops(void (*damage)(struct damaged *), struct text *files)
{
    struct compilation s;
    bool ok;

    compilation_open(&s);
    ok = build_library(&s, "anti.lang", text_cstr(&lang_text), &files[0]) &&
         build_damaged(&s, "to", ops_source, damage, &files[1]);
    compilation_close(&s);
    return ok;
}

/* Whether the files read in order, the last with the count bytes of value
   at byte at. A refusal names the damage. */
static bool ops_read(const struct text *files, size_t at, const void *value,
                     size_t count)
{
    struct text poked[2] = {{0}, {0}};
    struct compilation s;
    struct ir_module program;
    char error[160] = "";
    bool ok;
    size_t i;

    for (i = 0; i < 2; i++) {
        text_append_bytes(&poked[i], files[i].data, files[i].length);
    }
    if (at != SIZE_MAX && at + count <= poked[1].length) {
        memcpy(poked[1].data + at, value, count);
        antl_seal((uint8_t *)poked[1].data, poked[1].length);
    } else if (count > 0) {
        check_failures++;
        fprintf(stderr, "no place to poke at %zu\n", at);
    }
    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    ok = read_in_order(&s, &program, poked, 2, error, sizeof error);
    if (!ok && strstr(error, "is damaged at byte") == NULL) {
        check_failures++;
        fprintf(stderr, "refused for another reason: %s\n", error);
    }
    ir_module_free(&program);
    compilation_close(&s);
    for (i = 0; i < 2; i++) {
        text_free(&poked[i]);
    }
    return ok;
}

/* The library of ops_source written with damage reads, or is refused. */
static void ops_file(void (*damage)(struct damaged *), bool reads)
{
    struct text files[2] = {{0}, {0}};
    size_t i;

    if (build_ops(damage, files)) {
        CHECK(ops_read(files, SIZE_MAX, NULL, 0) == reads);
    }
    for (i = 0; i < 2; i++) {
        text_free(&files[i]);
    }
}

/* A generic of the forms that the rules of a tree read and the sources
   before lack: a call that can fail with each handler, an `f"..."`, `here`,
   a build, the literals and a `defer` in a loop. */
static const char rules_source[] =
    "import anti.lang;\n"
    "pub interface RI { fn size(self) -> int; }\n"
    "pub class RBase { pub b: int = 1 }\n"
    "pub class RHigh inherits RBase { pub n: int = 1 }\n"
    "pub class RBox {\n"
    "    pub n: int = 1,\n"
    "    fn construct(self, n: int) may fail {\n"
    "        if n > 9 { fail \"big\"; }\n"
    "        self.n = n;\n"
    "    }\n"
    "}\n"
    "pub struct RP { a: int, b: int }\n"
    "pub struct RE { a: int,\n"
    "    operator fn eq(self, o: RE) -> bool { return self.a == o.a; }\n"
    "}\n"
    "pub struct RW { q: RE }\n"
    "fn rshow(f: lang.Format) { }\n"
    "fn rplain(n: int) -> int { return n; }\n"
    "fn rcall(f: fn(int) -> int, k: int) -> int { return f(k); }\n"
    "fn rfail(k: int) -> int may fail {\n"
    "    if k > 3 { fail \"big\"; }\n"
    "    return k;\n"
    "}\n"
    "fn rcheck(k: int) may fail {\n"
    "    if k > 3 { fail \"big\"; }\n"
    "}\n"
    "pub enum RE3 { A, B }\n"
    "pub fn rstop<T>(x: T, n: int) -> never {\n"
    "    while true do {\n"
    "        rplain(n);\n"
    "    }\n"
    "}\n"
    "pub fn rpaths<T>(x: T, n: int, ok: bool, way: RE3, maybe: ?int) -> int"
    " may fail {\n"
    "    let total = 0;\n"
    "    let sure = maybe else {\n"
    "        return 0;\n"
    "    };\n"
    "    for i in 0..n {\n"
    "        let near = rfail(i) catch e {\n"
    "            if ok { continue; } else { break; }\n"
    "        };\n"
    "        total += near;\n"
    "    }\n"
    "    let far = rfail(n) catch e {\n"
    "        while true do {\n"
    "            rplain(n);\n"
    "            while ok do { break; }\n"
    "        }\n"
    "    };\n"
    "    let arms = rfail(far) catch e {\n"
    "        switch way {\n"
    "            RE3.A => yield 1,\n"
    "            RE3.B => fail e,\n"
    "        }\n"
    "    };\n"
    "    let last = rfail(arms) catch e {\n"
    "        rstop(1, n);\n"
    "    };\n"
    "    rcheck(n) catch e { };\n"
    "    rfail(n) catch e { };\n"
    "    return total + sure + last;\n"
    "}\n"
    "pub fn rules<T>(x: T, n: int, m: int, ok: bool, real: f64, xs: []int,"
    " w: RW, v: RW, ri: *RI, rb: *RBox) -> int may fail {\n"
    "    const LAST: int = 2;\n"
    "    let total = 0;\n"
    "    let whole = real;\n"
    "    let test = ok;\n"
    "    let num = n;\n"
    "    let four = 4;\n"
    "    let frac = 1.5;\n"
    "    let yes = true;\n"
    "    let text = \"t\";\n"
    "    let nil: ?*int = none;\n"
    "    let wide = size_of(int);\n"
    "    let maybe: ?int = n;\n"
    "    let sum = n + 1;\n"
    "    let small = n as i32;\n"
    "    let near = &n;\n"
    "    let first = *near;\n"
    "    let plain = rplain(n);\n"
    "    let same = w == v;\n"
    "    let point = RP { a: n, b: 2 };\n"
    "    let empty = []int { ptr: none, len: 0 };\n"
    "    let list = [1, 2, 3];\n"
    "    let fill = [n; 4];\n"
    "    let pair = (n, true);\n"
    "    let item = xs[0];\n"
    "    let part = xs[0..2];\n"
    "    let place = here;\n"
    "    let shape = ri;\n"
    "    let many = alloc [n]int;\n"
    "    let high = alloc RHigh { n: n };\n"
    "    let low = high.b;\n"
    "    let made = alloc RBox(n) catch e {\n"
    "        yield rb;\n"
    "    };\n"
    "    let got = rfail(n) catch e {\n"
    "        defer total += 1;\n"
    "        yield 4;\n"
    "    };\n"
    "    let add = rcall(fn(k: int) -> int {\n"
    "        rplain(k);\n"
    "        return k + n;\n"
    "    }, n);\n"
    "    total = n;\n"
    "    if ok {\n"
    "        let inner = total;\n"
    "        total = inner;\n"
    "    }\n"
    "    while ok do {\n"
    "        break;\n"
    "    }\n"
    "    assert(ok);\n"
    "    rshow(f\"{n} and\");\n"
    "    for i in 0..3 {\n"
    "        defer total += 1;\n"
    "        total += i;\n"
    "    }\n"
    "    for 0..(n as u8) {\n"
    "        total += 1;\n"
    "    }\n"
    "    defer total += 1;\n"
    "    try rcheck(n);\n"
    "    if n > 8 {\n"
    "        fail \"huge\";\n"
    "    }\n"
    "    delete(many);\n"
    "    delete(high);\n"
    "    rfail(n) catch {\n"
    "        yield;\n"
    "    };\n"
    "    return total;\n"
    "}\n";

static struct expr *rules_let(struct damaged *s, const char *name)
{
    return let_stmt(s, "rules", name)->as.let.value;
}

static struct stmt *rules_stmt(struct damaged *s, enum stmt_kind kind,
                               size_t nth)
{
    return stmt_of(s, "rules", kind, nth);
}

/* The local of `let name` of `rules`. */
static struct symbol *rules_local(struct damaged *s, const char *name)
{
    return let_stmt(s, "rules", name)->as.let.symbol;
}

/* `real` and `n`, each an expression of its own. */
static struct expr *a_float(struct damaged *s)
{
    return fresh(s, rules_let(s, "whole"));
}

static struct expr *an_int(struct damaged *s)
{
    return fresh(s, rules_let(s, "num"));
}

/* The value of `let name` and its local with the type t, so the two still
   agree. */
static void retype(struct damaged *s, const char *name, struct type *t)
{
    rules_let(s, name)->type = t;
    rules_local(s, name)->type = t;
}

/* `RP`, `f64` and `int`. */
static struct type *struct_type(struct damaged *s)
{
    return rules_let(s, "point")->type;
}

static struct type *float_type(struct damaged *s)
{
    return rules_let(s, "whole")->type;
}

static struct type *int_type(struct damaged *s)
{
    return rules_let(s, "num")->type;
}

/* The name e as one of sym, whose text it takes as well. */
static void rename_to(struct expr *e, struct symbol *sym)
{
    e->symbol = sym;
    e->as.name = sym->name;
}

/* The literal `fn(k: int) -> int` of `let add`, and its function. */
static struct expr *rules_literal(struct damaged *s)
{
    return rules_let(s, "add")->as.call.args[0];
}

static struct item *rules_closure(struct damaged *s)
{
    return rules_literal(s)->as.fn;
}

/* The block of the handler of `rfail(n)`. */
static struct block *rules_handler(struct damaged *s)
{
    return rules_let(s, "got")->as.call.handler.body;
}

/* Where the top statement st of `rules` stands. */
static struct stmt **rules_place(struct damaged *s, const struct stmt *st)
{
    struct block *body = generic_of(s->written, "rules")->body;
    size_t i = 0;

    while (i + 1 < body->count && body->stmts[i] != st) {
        i++;
    }
    CHECK(body->stmts[i] == st);
    return &body->stmts[i];
}

/* Where `fail "huge";` stands. */
static struct stmt **rules_fail(struct damaged *s)
{
    return &rules_stmt(s, STMT_IF, 1)->as.if_chain.branches[0].body->stmts[0];
}

static void optional_of_another_type(struct damaged *s)
{
    struct expr *value = a_float(s);

    value->to_optional = rules_let(s, "maybe")->to_optional;
    let_stmt(s, "rules", "maybe")->as.let.value = value;
}

static void context_of_a_number(struct damaged *s)
{
    rules_let(s, "num")->to_context = true;
    rules_local(s, "num")->type = rules_literal(s)->type;
}

static void minus_of_a_pointer(struct damaged *s)
{
    rules_let(s, "first")->as.unary.op = TOKEN_MINUS;
}

static void dereference_of_a_number(struct damaged *s)
{
    rules_let(s, "first")->as.unary.operand = an_int(s);
}

static void equals_through_another_function(struct damaged *s)
{
    rules_let(s, "same")->as.binary.eq_calls[0] =
        fresh(s, rules_let(s, "plain"));
}

static void sum_with_a_float(struct damaged *s)
{
    rules_let(s, "sum")->as.binary.right = a_float(s);
}

static void cast_to_a_struct(struct damaged *s)
{
    retype(s, "small", struct_type(s));
}

static void handler_without_its_block(struct damaged *s)
{
    rules_let(s, "got")->as.call.handler.body = NULL;
}

static void build_whose_callee_has_no_type(struct damaged *s)
{
    rules_let(s, "made")->as.alloc.value->as.call.callee->type = NULL;
}

/* `RBox(n)` whose callee takes a float and gets one, where the
   `construct` of the class takes an int. */
static void build_with_another_construct(struct damaged *s)
{
    struct expr *build = rules_let(s, "made")->as.alloc.value;
    struct type *fn = arena_alloc(s->arena, sizeof *fn);

    *fn = *build->as.call.callee->type;
    fn->params = arena_alloc(s->arena, 2 * sizeof *fn->params);
    fn->params[0] = build->as.call.callee->type->params[0];
    fn->params[1] = float_type(s);
    build->as.call.callee->type = fn;
    build->as.call.args[0] = a_float(s);
}

static void argument_of_another_type(struct damaged *s)
{
    rules_let(s, "plain")->as.call.args[0] = a_float(s);
}

static void call_marked_as_a_hash(struct damaged *s)
{
    rules_let(s, "plain")->as.call.hashes = true;
}

static void result_of_another_type(struct damaged *s)
{
    retype(s, "plain", float_type(s));
}

static void function_as_a_number(struct damaged *s)
{
    rename_to(rules_let(s, "num"),
              rules_let(s, "plain")->as.call.callee->symbol);
}

static void field_of_the_base_on_the_class(struct damaged *s)
{
    struct expr *low = rules_let(s, "low");

    CHECK(low->as.field.base->kind == EXPR_FIELD);
    low->as.field.base = low->as.field.base->as.field.base;
}

static void struct_with_a_float(struct damaged *s)
{
    rules_let(s, "point")->as.struct_lit.fields[0].value = a_float(s);
}

static void slice_with_a_float_length(struct damaged *s)
{
    rules_let(s, "empty")->as.slice_lit.fields[1].value = a_float(s);
}

static void array_with_a_float(struct damaged *s)
{
    rules_let(s, "list")->as.array_lit.elements[1] = a_float(s);
}

static void array_short_of_an_element(struct damaged *s)
{
    rules_let(s, "list")->as.array_lit.count = 2;
}

static void repeat_of_a_float(struct damaged *s)
{
    rules_let(s, "fill")->as.array_repeat.value = a_float(s);
}

static void tuple_with_a_float(struct damaged *s)
{
    rules_let(s, "pair")->as.tuple.elements[0] = a_float(s);
}

static void index_by_a_float(struct damaged *s)
{
    rules_let(s, "item")->as.index.index = a_float(s);
}

static void slice_from_a_float(struct damaged *s)
{
    rules_let(s, "part")->as.slice.low = a_float(s);
}

static void delete_that_gives_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_EXPR, 3)->as.expr->type = int_type(s);
}

static void delete_of_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_EXPR, 2)->as.expr->as.delete_operand = an_int(s);
}

/* `alloc [n]int` with a count that is no integer, and as one pointer. */
static void alloc_of_a_float_count(struct damaged *s)
{
    rules_let(s, "many")->as.alloc.count = a_float(s);
}

static void alloc_of_many_as_a_pointer(struct damaged *s)
{
    struct type *pointer = rules_let(s, "near")->type;

    retype(s, "many", pointer);
    rules_stmt(s, STMT_EXPR, 2)->as.expr->as.delete_operand->type = pointer;
}

static void alloc_of_a_float(struct damaged *s)
{
    rules_let(s, "high")->as.alloc.value = a_float(s);
}

static struct expr *rules_format(struct damaged *s)
{
    return rules_stmt(s, STMT_EXPR, 0)->as.expr->as.call.args[0];
}

/* The parts of an `f"..."`, which give no value, with the type `int`. */
static void format_parts_with_a_value(struct damaged *s)
{
    const struct item *fn = rules_format(s)->as.format.closure->as.fn;

    CHECK(fn->body->stmts[0]->as.expr->as.format.body);
    fn->body->stmts[0]->as.expr->type = int_type(s);
}

static void format_of_a_struct(struct damaged *s)
{
    rules_format(s)->type = struct_type(s);
}

static void here_as_a_struct_of_structs(struct damaged *s)
{
    retype(s, "place", rules_let(s, "same")->as.binary.left->type);
}

static void closure_without_its_context(struct damaged *s)
{
    struct type *t = arena_alloc(s->arena, sizeof *t);

    *t = *rules_literal(s)->type;
    t->context = false;
    rules_literal(s)->type = t;
    rules_literal(s)->to_context = true;
}

static void integer_of_a_struct_type(struct damaged *s)
{
    retype(s, "four", struct_type(s));
}

/* A literal that had the type `int` as one of a type parameter. */
static void literal_of_no_param(struct damaged *s)
{
    rules_let(s, "four")->param_type = int_type(s);
}

static void float_of_an_int_type(struct damaged *s)
{
    retype(s, "frac", int_type(s));
}

static void bool_of_an_int_type(struct damaged *s)
{
    retype(s, "yes", int_type(s));
}

static void string_of_an_int_type(struct damaged *s)
{
    retype(s, "text", int_type(s));
}

static void none_of_a_struct_type(struct damaged *s)
{
    retype(s, "nil", struct_type(s));
}

static void size_of_a_float_type(struct damaged *s)
{
    retype(s, "wide", float_type(s));
}

static void pattern_of_a_text_type(struct damaged *s)
{
    rules_let(s, "text")->kind = EXPR_PATTERN;
}

static void name_with_another_text(struct damaged *s)
{
    rules_let(s, "num")->as.name = rules_local(s, "sum")->name;
}

static void range_to_a_float(struct damaged *s)
{
    rules_stmt(s, STMT_FOR, 0)->as.for_loop.high = a_float(s);
}

/* The size 256 would be 0 in the `u8` the loop counts in, and the walk would
   never end. [S-18] */
static void step_past_the_type_of_the_range(struct damaged *s)
{
    rules_stmt(s, STMT_FOR, 1)->as.for_loop.step_value = 256;
}

static void written_result_of_another_type(struct damaged *s)
{
    generic_of(s->written, "rules")->result->type = float_type(s);
}

static void return_of_a_float(struct damaged *s)
{
    rules_stmt(s, STMT_RETURN, 0)->as.return_value = a_float(s);
}

static void fail_with_another_maker(struct damaged *s)
{
    (*rules_fail(s))->as.fail.make =
        rules_let(s, "plain")->as.call.callee->symbol;
}

static void fail_with_another_capture(struct damaged *s)
{
    CHECK((*rules_fail(s))->as.fail.capture != NULL);
    (*rules_fail(s))->as.fail.capture =
        rules_let(s, "plain")->as.call.callee->symbol;
}

static void fail_of_a_number(struct damaged *s)
{
    (*rules_fail(s))->as.fail.make = NULL;
    (*rules_fail(s))->as.fail.value = an_int(s);
}

/* The block of the handler of `let name` of `rpaths`. */
static struct block *paths_handler(struct damaged *s, const char *name)
{
    return let_stmt(s, "rpaths", name)->as.let.value->as.call.handler.body;
}

/* A handler without its `yield`, whose `let` then reads what nothing
   wrote. */
static void handler_that_reaches_its_end(struct damaged *s)
{
    rules_handler(s)->count = 1;
}

static void handler_without_a_statement(struct damaged *s)
{
    paths_handler(s, "last")->count = 0;
}

static void arm_that_reaches_its_end(struct damaged *s)
{
    struct stmt *arms = paths_handler(s, "arms")->stmts[0];
    struct stmt *first = arms->as.switch_stmt.arms[0].body;
    struct expr *one = first->as.yielded;

    CHECK(arms->kind == STMT_SWITCH && first->kind == STMT_YIELD);
    first->kind = STMT_EXPR;
    first->as.expr = one;
}

static void break_of_an_endless_loop(struct damaged *s)
{
    struct stmt *loop = paths_handler(s, "far")->stmts[0];

    CHECK(loop->kind == STMT_WHILE);
    loop->as.loop.body->stmts[0]->kind = STMT_BREAK;
}

/* A sum of a sum with itself, 60 times over, in a loop without an end. The
   reader takes each record once, so it comes to the arm after it. */
static void shared_sums_in_an_endless_loop(struct damaged *s)
{
    struct stmt *loop = paths_handler(s, "far")->stmts[0];
    struct expr *sum = fresh(s, rules_let(s, "sum"));
    int i;

    sum->as.binary.left = fresh(
        s, loop->as.loop.body->stmts[0]->as.expr->as.call.args[0]);
    sum->as.binary.right = sum->as.binary.left;
    for (i = 0; i < 60; i++) {
        struct expr *twice = fresh(s, sum);
        twice->as.binary.left = sum;
        twice->as.binary.right = sum;
        sum = twice;
    }
    loop->as.loop.body->stmts[0]->as.expr->as.call.args[0] = sum;
    arm_that_reaches_its_end(s);
}

static void else_that_reaches_its_end(struct damaged *s)
{
    let_stmt(s, "rpaths", "sure")->as.let.otherwise->count = 0;
}

static void function_without_its_return(struct damaged *s)
{
    generic_of(s->written, "rpaths")->body->count--;
}

static void literal_without_its_return(struct damaged *s)
{
    rules_closure(s)->body->count = 0;
}

static void end_of_a_function_that_never_returns(struct damaged *s)
{
    generic_of(s->written, "rstop")->body->count = 0;
}

/* A `switch` on an enum without `else` that leaves values out, so its
   handler goes on for them. */
static struct stmt *enum_switch(struct damaged *s)
{
    struct stmt *arms = paths_handler(s, "arms")->stmts[0];

    CHECK(arms->kind == STMT_SWITCH && arms->as.switch_stmt.count == 2);
    return arms;
}

static void switch_with_an_arm_less(struct damaged *s)
{
    enum_switch(s)->as.switch_stmt.count = 1;
}

static void switch_without_an_arm(struct damaged *s)
{
    enum_switch(s)->as.switch_stmt.count = 0;
}

static void switch_with_an_arm_twice(struct damaged *s)
{
    struct switch_arm *arms = enum_switch(s)->as.switch_stmt.arms;

    arms[1].values[0] = arms[0].values[0];
}

/* A `switch` whose value has the type of an enum with one value less than
   the enum of the parameter it names. */
static void switch_on_a_smaller_enum(struct damaged *s)
{
    struct stmt *arms = enum_switch(s);
    struct type *less = arena_alloc(s->arena, sizeof *less);

    *less = *arms->as.switch_stmt.value->type;
    CHECK(less->kind == TYPE_ENUM && less->field_count == 2);
    less->field_count = 1;
    arms->as.switch_stmt.value->type = less;
    arms->as.switch_stmt.arms[0].values[0]->type = less;
    arms->as.switch_stmt.count = 1;
}

/* The arm `RE3.A` with a constant of the value `B` as well, which lowering
   reads first. */
static void arm_of_a_value_and_a_constant(struct damaged *s)
{
    struct expr *arm = enum_switch(s)->as.switch_stmt.arms[0].values[0];
    struct symbol *sym = arena_alloc(s->arena, sizeof *sym);
    struct const_value *value = arena_alloc(s->arena, sizeof *value);

    CHECK(arm->kind == EXPR_FIELD && arm->as.field.enum_value == 1);
    memset(value, 0, sizeof *value);
    value->kind = CONST_INT;
    value->type = arm->type;
    value->as.integer = arm->type->fields[1].number;
    memset(sym, 0, sizeof *sym);
    sym->kind = SYMBOL_CONST;
    sym->name = arm->as.field.name;
    sym->type = arm->type;
    sym->value = value;
    sym->state = EVAL_DONE;
    arm->symbol = sym;
}

/* The call of `let got` with an argument in the place of its value, which
   the call then does not name. */
static void value_that_the_call_does_not_take(struct damaged *s)
{
    struct expr *call = rules_let(s, "got");
    struct expr **args = arena_alloc(s->arena, 2 * sizeof *args);

    args[0] = call->as.call.args[0];
    args[1] = fresh(s, rules_let(s, "near"));
    call->as.call.args = args;
    call->as.call.arg_count = 2;
    call->as.call.out = NULL;
    rules_handler(s)->count = 1;
}

/* A `T(args)` whose `construct` may fail and whose error nothing takes. */
static void build_without_its_handler(struct damaged *s)
{
    struct expr *made = rules_let(s, "made")->as.alloc.value;

    CHECK(made->kind == EXPR_CALL && made->as.call.builds != NULL);
    made->as.call.handler.kind = HANDLE_NONE;
    made->as.call.handler.body = NULL;
    made->as.call.handler.symbol = NULL;
}

/* The function type t as one that never returns. */
static struct type *endless(struct damaged *s, const struct type *t)
{
    struct type *never = arena_alloc(s->arena, sizeof *never);

    CHECK(t->kind == TYPE_FN && !t->never);
    *never = *t;
    never->never = true;
    return never;
}

/* A call of `rplain`, which returns, as the end of a handler. */
static void callee_marked_as_never(struct damaged *s)
{
    struct expr *call = fresh(s, rules_let(s, "plain"));
    struct stmt *stop = paths_handler(s, "last")->stmts[0];

    call->as.call.args = stop->as.expr->as.call.args + 1;
    call->as.call.callee = fresh(s, call->as.call.callee);
    call->as.call.callee->type = endless(s, call->as.call.callee->type);
    stop->as.expr = call;
}

/* A variable of a type that never returns with a function that does. */
static void variable_marked_as_never(struct damaged *s)
{
    struct symbol *f = let_stmt(s, "kinds", "f")->as.let.symbol;

    f->type = endless(s, f->type);
}

/* A call through an interface whose function returns. */
static void entry_marked_as_never(struct damaged *s)
{
    struct expr *callee = kinds_let(s, "size")->as.call.callee;

    callee->type = endless(s, callee->type);
}

/* `kz.zone()`, which never returns, through the entry of `zsize`. */
static void entry_of_another_function(struct damaged *s)
{
    struct expr *zone = stmt_of(s, "kinds", STMT_EXPR, 0)->as.expr;

    CHECK(zone->kind == EXPR_CALL && zone->as.call.callee->type->never);
    zone->as.call.entry = kinds_let(s, "zs")->as.call.entry;
}

/* `kc.width()` through the entry of `stop`. */
static void entry_of_another_function_of_a_class(struct damaged *s)
{
    struct expr *width = kinds_let(s, "width");

    CHECK(width->as.call.dispatch != NULL);
    width->as.call.entry.text = "stop";
    width->as.call.entry.length = 4;
}

/* `kc.width()`, which gives an int, through the entry of the root that
   gives nothing. */
static void entry_of_the_root(struct damaged *s)
{
    struct expr *width = kinds_let(s, "width");

    width->as.call.entry.text = "destruct";
    width->as.call.entry.length = 8;
}

/* The literal of `let add`, which returns, of a type that never does. */
static void literal_marked_as_never(struct damaged *s)
{
    struct stmt *add = let_stmt(s, "rules", "add");
    struct expr *literal = add->as.let.value->as.call.args[0];

    CHECK(literal->kind == EXPR_FN);
    literal->type = endless(s, literal->type);
    add->as.let.value = literal;
    add->as.let.symbol->type = literal->type;
}

/* `rcall`, which takes two arguments, where `rcall` calls with one. */
static void function_of_another_form_in_a_context(struct damaged *s)
{
    struct expr *call = rules_let(s, "add");
    struct expr *value = fresh(s, call->as.call.callee);

    CHECK(value->type->param_count == 2);
    value->to_context = true;
    call->as.call.args[0] = value;
}

/* `switch n` marked as the `if let` that the checker writes as a `let` and
   an `if`. */
static void switch_as_an_if_let(struct damaged *s)
{
    stmt_of(s, "kinds", STMT_SWITCH, 0)->as.switch_stmt.if_let = true;
}

static void fail_where_none_may(struct damaged *s)
{
    struct stmt *ret = rules_closure(s)->body->stmts[1];

    ret->kind = STMT_FAIL;
    ret->as = (*rules_fail(s))->as;
    ret->as.fail.value = fresh(s, ret->as.fail.value);
}

static void let_without_a_value(struct damaged *s)
{
    let_stmt(s, "rules", "four")->as.let.value = NULL;
}

static void local_as_a_constant(struct damaged *s)
{
    rules_local(s, "four")->kind = SYMBOL_CONST;
    rules_local(s, "four")->value = rules_local(s, "LAST")->value;
}

static void constant_as_a_local(struct damaged *s)
{
    rules_local(s, "LAST")->kind = SYMBOL_LOCAL;
}

static void yield_of_a_float(struct damaged *s)
{
    rules_handler(s)->stmts[1]->as.yielded = a_float(s);
}

/* `yield;` where the `let` takes the value of the call. */
static void yield_of_nothing(struct damaged *s)
{
    rules_handler(s)->stmts[1]->as.yielded = NULL;
}

/* The last call of `rules`, whose handler ends with `yield;`, as the value
   of the `return` after it: one record in both places. */
static void dropped_call_as_a_value(struct damaged *s)
{
    struct block *body = generic_of(s->written, "rules")->body;
    struct stmt *ret = body->stmts[body->count - 1];
    struct stmt *call = body->stmts[body->count - 2];

    CHECK(ret->kind == STMT_RETURN && call->kind == STMT_EXPR);
    ret->as.return_value = call->as.expr;
}

/* Two words where the result of `alloc RBox(n)` takes one. */
static void yield_of_an_interface(struct damaged *s)
{
    struct expr *build = rules_let(s, "made")->as.alloc.value;

    build->as.call.handler.body->stmts[0]->as.yielded =
        fresh(s, rules_let(s, "shape"));
}

static void assignment_to_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_ASSIGN, 0)->as.assign.target =
        fresh(s, rules_let(s, "four"));
}

static void assignment_of_a_float(struct damaged *s)
{
    rules_stmt(s, STMT_ASSIGN, 0)->as.assign.value = a_float(s);
}

static void if_on_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_IF, 0)->as.if_chain.branches[0].cond = an_int(s);
}

static void while_on_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_WHILE, 0)->as.loop.cond = an_int(s);
}

static void assert_on_a_number(struct damaged *s)
{
    rules_stmt(s, STMT_ASSERT, 0)->as.assertion.cond = an_int(s);
}

static void element_that_is_not_there(struct damaged *s)
{
    rules_let(s, "list")->as.array_lit.elements[1] = NULL;
}

static void statement_that_is_not_there(struct damaged *s)
{
    *rules_place(s, rules_stmt(s, STMT_ASSERT, 0)) = NULL;
}

/* The `return` reads `inner`, which ended with the block of the `if`. */
static void name_after_its_block(struct damaged *s)
{
    const struct block *body =
        rules_stmt(s, STMT_IF, 0)->as.if_chain.branches[0].body;

    rename_to(rules_stmt(s, STMT_RETURN, 0)->as.return_value,
              body->stmts[0]->as.let.symbol);
}

/* `m` in the closure, which captures `n` alone. */
static void name_the_closure_does_not_capture(struct damaged *s)
{
    struct expr *sum = rules_closure(s)->body->stmts[1]->as.return_value;

    rename_to(sum->as.binary.right,
              generic_of(s->written, "rules")->params[2].symbol);
}

static void closure_in_itself(struct damaged *s)
{
    rules_closure(s)->body->stmts[0]->as.expr = fresh(s, rules_literal(s));
}

/* Exchange the statement of the last `defer` with the one at at. */
static void defer_instead(struct damaged *s, struct stmt **at)
{
    struct stmt *defer = rules_stmt(s, STMT_DEFER, 0);
    struct stmt *deferred = defer->as.deferred;

    defer->as.deferred = *at;
    *at = deferred;
}

static void fail_in_a_defer(struct damaged *s)
{
    defer_instead(s, rules_fail(s));
}

static void try_in_a_defer(struct damaged *s)
{
    struct stmt *call = rules_stmt(s, STMT_EXPR, 1);

    CHECK(call->as.expr->as.call.handler.kind == HANDLE_TRY);
    defer_instead(s, rules_place(s, call));
}

static void break_out_of_a_defer(struct damaged *s)
{
    const struct stmt *loop = rules_stmt(s, STMT_FOR, 0);

    CHECK(loop->as.for_loop.body->stmts[0]->kind == STMT_DEFER);
    loop->as.for_loop.body->stmts[0]->as.deferred->kind = STMT_BREAK;
}

static void yield_out_of_a_defer(struct damaged *s)
{
    struct block *handler = rules_handler(s);
    struct expr *four = fresh(s, handler->stmts[1]->as.yielded);

    CHECK(handler->stmts[0]->kind == STMT_DEFER);
    handler->stmts[0]->as.deferred->kind = STMT_YIELD;
    handler->stmts[0]->as.deferred->as.yielded = four;
}

/* The base of `RHigh` under a name that lowering does not look up. */
static void base_under_another_name(struct damaged *s)
{
    const struct type *high = rules_let(s, "high")->type->element;

    CHECK(high->fields[0].name.length == 5);
    high->fields[0].name.text = "supex";
}

/* The value of `let num = n` with a symbol that names a type. */
static void name_of_a_type(struct damaged *s)
{
    struct expr *num = rules_let(s, "num");
    struct symbol *type = arena_alloc(s->arena, sizeof *type);

    *type = *num->symbol;
    type->kind = SYMBOL_STRUCT;
    num->symbol = type;
}

/* The `n` of `let num = n` as the value that the handler of `rfail(n)`
   yields: one record in the handler and outside it. */
static void name_in_and_out_of_a_handler(struct damaged *s)
{
    rules_handler(s)->stmts[1]->as.yielded = rules_let(s, "num");
}

/* `fn(k: int) -> int` marked `may fail` beside its type, which is not. */
static void function_that_fails_beside_its_type(struct damaged *s)
{
    struct item *it = rules_closure(s);

    CHECK(!it->may_fail && !it->symbol->type->may_fail);
    it->may_fail = true;
}

/* The `l` of `let (l, r) = pair` beside a symbol of another name. */
static void binding_under_another_name(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "kinds", STMT_LET, 9);

    CHECK(let->as.let.name_count == 2);
    let->as.let.names[0].name.text = "x";
}

/* A function of a constraint called on an element. T1160. */
static const char calls_source[] =
    "pub interface CWord { fn cword(self) -> int; }\n"
    "fn same<V>(v: V, n: int) -> V {\n"
    "    return v;\n"
    "}\n"
    "fn first<V>(vs: []V, f: fn(V) -> int) -> int {\n"
    "    return f(vs[0]);\n"
    "}\n"
    "fn rone(n: int) -> int { return n; }\n"
    "fn keeps<V>(v: V, vs: []V) -> ([]V, fn(int) -> int) {\n"
    "    return (vs, rone);\n"
    "}\n"
    "pub fn calls<T: CWord, U: CWord>(xs: []T, p: *T, u: *U, i: *CWord)"
    " -> int {\n"
    "    let n = xs[0].cword();\n"
    "    let k = i;\n"
    "    let s = same(xs[0], n);\n"
    "    let w = first(xs, fn(v: T) -> int { return 1; });\n"
    "    let g = keeps(xs[0], xs);\n"
    "    return n + u.cword();\n"
    "}\n";

/* The object of `xs[0].cword()`. */
static struct expr *calls_object(struct damaged *s)
{
    return stmt_of(s, "calls", STMT_LET, 0)->as.let.value->as.call.args[0];
}

static struct type *calls_param(struct damaged *s, size_t at)
{
    return generic_of(s->written, "calls")->params[at].symbol->type;
}

static void call_on_a_param_of_a_slice(struct damaged *s)
{
    calls_object(s)->param_type = calls_param(s, 0);
}

static void call_on_no_interface(struct damaged *s)
{
    calls_object(s)->type = calls_param(s, 1);
}

static void element_of_another_param(struct damaged *s)
{
    calls_object(s)->param_type = calls_param(s, 2)->element;
}

/* `let k = xs[0]`, whose value the copy pass makes a T and not a `*CWord`. */
static void object_of_a_call_in_a_let(struct damaged *s)
{
    stmt_of(s, "calls", STMT_LET, 1)->as.let.value = calls_object(s);
}

/* `same<[]T>(xs[0], n)`, whose copy takes and gives another type. */
static void call_of_another_copy(struct damaged *s)
{
    struct expr *call = stmt_of(s, "calls", STMT_LET, 2)->as.let.value;

    CHECK(call->as.call.copy_count == 1);
    call->as.call.copy_args[0] = calls_param(s, 0);
}

/* `first<[]T>(xs, ...)`, whose parameter stands inside other types. */
static void call_of_another_copy_inside(struct damaged *s)
{
    struct expr *call = stmt_of(s, "calls", STMT_LET, 3)->as.let.value;

    CHECK(call->as.call.copy_count == 1);
    call->as.call.copy_args[0] = calls_param(s, 0);
}

/* `keeps(...)`, which gives a function that returns in a tuple, as one that
   gives a function that never does. */
static void result_marked_as_never(struct damaged *s)
{
    struct stmt *let = stmt_of(s, "calls", STMT_LET, 4);
    struct expr *call = let->as.let.value;
    struct type *callee = arena_alloc(s->arena, sizeof *callee);
    struct type *pair = arena_alloc(s->arena, sizeof *pair);
    struct type **parts = arena_alloc(s->arena, 2 * sizeof *parts);

    *callee = *call->as.call.callee->type;
    *pair = *callee->result;
    CHECK(pair->kind == TYPE_TUPLE && pair->param_count == 2);
    parts[0] = pair->params[0];
    parts[1] = endless(s, pair->params[1]);
    pair->params = parts;
    callee->result = pair;
    call->as.call.callee->type = callee;
    call->type = pair;
    let->as.let.symbol->type = pair;
}

/* A direct call of `xs[0].cword()`, whose object no table is read from. */
static void object_of_a_direct_call(struct damaged *s)
{
    stmt_of(s, "calls", STMT_LET, 0)->as.let.value->as.call.dispatch = NULL;
}

/* T1440: an operand that carries the conversion to a `?T` where the operator
   reads the value of its own type. */
static const char wraps_source[] =
    "pub fn wraps<T>(x: T, a: int, b: int, m: ?int, mm: ??int, ok: bool,"
    " p: *int, np: ?*int) -> bool {\n"
    "    let one: ?int = a;\n"
    "    let two: ??int = m;\n"
    "    let flag: ?bool = ok;\n"
    "    let point: ??*int = np;\n"
    "    let left = m == none;\n"
    "    let right = none == m;\n"
    "    let deep = mm == none;\n"
    "    let less = a < b;\n"
    "    let same = a == b;\n"
    "    let both = ok && ok;\n"
    "    let either = ok || ok;\n"
    "    let sum = a + b;\n"
    "    let rest = a % b;\n"
    "    let shift = a << b;\n"
    "    let other = m ?? a;\n"
    "    let there = np ?? p;\n"
    "    return left;\n"
    "}\n";

static struct expr *wraps_let(struct damaged *s, const char *name)
{
    return let_stmt(s, "wraps", name)->as.let.value;
}

/* The operand e as the wrapped value of `let name`. */
static void wrap_as(struct damaged *s, struct expr **e, const char *name)
{
    *e = fresh(s, wraps_let(s, name));
    CHECK((*e)->to_optional != NULL &&
          (*e)->to_optional->kind == TYPE_OPTIONAL);
}

static void wrapped_int_against_none(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "left")->as.binary.left, "one");
}

static void none_against_a_wrapped_int(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "right")->as.binary.right, "one");
}

static void wrapped_optional_against_none(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "deep")->as.binary.left, "two");
}

static void less_with_a_wrapped_left(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "less")->as.binary.left, "one");
}

static void less_with_a_wrapped_right(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "less")->as.binary.right, "one");
}

static void less_with_two_wrapped(struct damaged *s)
{
    less_with_a_wrapped_left(s);
    less_with_a_wrapped_right(s);
}

static void equal_with_two_wrapped(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "same")->as.binary.left, "one");
    wrap_as(s, &wraps_let(s, "same")->as.binary.right, "one");
}

static void and_with_a_wrapped_left(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "both")->as.binary.left, "flag");
}

static void or_with_a_wrapped_right(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "either")->as.binary.right, "flag");
}

static void sum_with_a_wrapped_right(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "sum")->as.binary.right, "one");
}

static void remainder_with_a_wrapped_left(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "rest")->as.binary.left, "one");
}

static void shift_with_a_wrapped_right(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "shift")->as.binary.right, "one");
}

static void default_of_a_wrapped_optional(struct damaged *s)
{
    wrap_as(s, &wraps_let(s, "other")->as.binary.left, "two");
}

/* The whole becomes a `??*int`, as the wrapped left side is. */
static void default_of_a_wrapped_pointer(struct damaged *s)
{
    struct expr *there = wraps_let(s, "there");

    wrap_as(s, &there->as.binary.left, "point");
    there->as.binary.right = fresh(s, there->as.binary.left);
    there->type = there->as.binary.left->to_optional;
    let_stmt(s, "wraps", "there")->as.let.symbol->type = there->type;
}

/* T1442: an expression that carries the conversion to a `?T` in each place
   that reads the value of its own type. */
static const char places_source[] =
    "import anti.lang;\n"
    "pub extern fn printf(format: ?*byte, ...) -> i32;\n"
    "pub interface PI { fn size(self) -> int; }\n"
    "pub class PBox {\n"
    "    pub n: int = 1,\n"
    "    fn construct(self, n: int) may fail {\n"
    "        if n > 9 { fail \"big\"; }\n"
    "        self.n = n;\n"
    "    }\n"
    "}\n"
    "pub struct PP { a: int }\n"
    "pub struct PIt {\n"
    "    n: int,\n"
    "    operator fn next(self) -> ?int { return none; }\n"
    "}\n"
    "fn phelp(n: int) -> int { return n; }\n"
    "fn pshow(f: lang.Format) { }\n"
    "pub fn places<T>(x: T, a: int, ok: bool, xs: []int, ys: [3]int, p: *int, point: PP, maybe: ?int, i: *PI, f: fn(int) -> int, err: *lang.Error, box: *PBox, it: PIt, np: ?*int) -> int may fail {\n"
    "    let w_int: ?int = a;\n"
    "    let w_bool: ?bool = ok;\n"
    "    let w_slice: ?[]int = xs;\n"
    "    let w_array: ?[3]int = ys;\n"
    "    let w_pointer: ??*int = p;\n"
    "    let w_point: ?PP = point;\n"
    "    let w_maybe: ??int = maybe;\n"
    "    let w_iface: ??*PI = i;\n"
    "    let w_error: ??*lang.Error = err;\n"
    "    let w_box: ??*PBox = box;\n"
    "    let w_it: ?PIt = it;\n"
    "    let w_text: ?str = \"t\";\n"
    "    let g: ?fn(int) -> int = phelp;\n"
    "    let w_fn: ??fn(int) -> int = g;\n"
    "    let total = 0;\n"
    "    let negated = !ok;\n"
    "    let minus = -a;\n"
    "    let inverted = ~a;\n"
    "    let read = *p;\n"
    "    let cast = a as i32;\n"
    "    let item = xs[a];\n"
    "    let part = xs[a..a];\n"
    "    let parts = ys[0..1];\n"
    "    let many = alloc [a]int;\n"
    "    let one = alloc PP { a: 1 };\n"
    "    let field = point.a;\n"
    "    let called = f(a);\n"
    "    let size = i.size();\n"
    "    let made = []int { ptr: np, len: a };\n"
    "    let fill = [a; 3];\n"
    "    let taken = maybe else { return 0; };\n"
    "    let there = np else { return 0; };\n"
    "    let built = alloc PBox(a) catch e {\n"
    "        yield box;\n"
    "    };\n"
    "    if ok { total = 1; }\n"
    "    while ok do { break; }\n"
    "    assert(ok);\n"
    "    switch a {\n"
    "        1 => total = 2,\n"
    "        else => total = 3,\n"
    "    }\n"
    "    for k in 0..a { total = k; }\n"
    "    for k in xs { total = k; }\n"
    "    for k in ys { total = k; }\n"
    "    for k in it { total = k; }\n"
    "    total = a;\n"
    "    total += a;\n"
    "    printf(\"%d\".ptr, a);\n"
    "    phelp(a);\n"
    "    pshow(f\"{a}\");\n"
    "    delete(many);\n"
    "    delete(one);\n"
    "    if a > 8 { fail \"text\"; }\n"
    "    if a > 7 { fail err; }\n"
    "    return total;\n"
    "}\n";

/* Each place that takes a `T` for a `?T`, with one or two of them. */
static const char stores_source[] =
    "import anti.lang;\n"
    "pub struct HS { a: ?int, b: ??int }\n"
    "pub class HC {\n"
    "    pub v: ?int = none,\n"
    "    fn construct(self, v: ?int) { self.v = v; }\n"
    "}\n"
    "fn hfail(n: int) -> ?int may fail {\n"
    "    if n > 3 { fail \"big\"; }\n"
    "    return n;\n"
    "}\n"
    "fn htake(v: ?int, w: ?int = 3) -> bool { return v == w; }\n"
    "pub fn stores<T>(x: T, a: int, m: ?int) -> ?int {\n"
    "    const FIVE: ?int = 5;\n"
    "    let kept: ?int = a;\n"
    "    kept = a;\n"
    "    let deep: ??int = m;\n"
    "    let pair: (?int, ?T) = (a, x);\n"
    "    let list: [2]?int = [a, a];\n"
    "    let fill: [2]?int = [a; 2];\n"
    "    let made = HS { a: a, b: m };\n"
    "    let object = HC(a);\n"
    "    let other = alloc HC(a);\n"
    "    delete(other);\n"
    "    let asked = htake(a);\n"
    "    let equal = m == a;\n"
    "    let again = a == m;\n"
    "    let nested = deep ?? a;\n"
    "    let caught = hfail(a) catch e {\n"
    "        yield a;\n"
    "    };\n"
    "    let once: ?int = nested;\n"
    "    if asked && equal && again {\n"
    "        return caught;\n"
    "    }\n"
    "    return a;\n"
    "}\n";

static struct expr *places_let(struct damaged *s, const char *name)
{
    return let_stmt(s, "places", name)->as.let.value;
}

static struct stmt *places_stmt(struct damaged *s, enum stmt_kind kind,
                                size_t nth)
{
    return stmt_of(s, "places", kind, nth);
}

/* The body of the `f"{a}"` of `places`. */
static struct expr *places_format(struct damaged *s)
{
    const struct expr *call = places_stmt(s, STMT_EXPR, 2)->as.expr;
    const struct item *fn = call->as.call.args[0]->as.format.closure->as.fn;

    return fn->body->stmts[0]->as.expr;
}

/* The place e takes a copy of its expression that becomes the `?T` of
   `let name`. */
static void wrap_in(struct damaged *s, struct expr **e, const char *name)
{
    struct type *to = places_let(s, name)->to_optional;

    CHECK(to != NULL && to->kind == TYPE_OPTIONAL);
    *e = fresh(s, *e);
    (*e)->to_optional = to;
}

#define WRAPS(name, place, as)                                               \
    static void wrapped_##name(struct damaged *s)                            \
    {                                                                        \
        wrap_in(s, &(place), as);                                            \
    }

WRAPS(not, places_let(s, "negated")->as.unary.operand, "w_bool")
WRAPS(minus, places_let(s, "minus")->as.unary.operand, "w_int")
WRAPS(complement, places_let(s, "inverted")->as.unary.operand, "w_int")
WRAPS(dereference, places_let(s, "read")->as.unary.operand, "w_pointer")
WRAPS(cast, places_let(s, "cast")->as.cast.operand, "w_int")
WRAPS(index, places_let(s, "item")->as.index.index, "w_int")
WRAPS(index_base, places_let(s, "item")->as.index.base, "w_slice")
WRAPS(slice_low, places_let(s, "part")->as.slice.low, "w_int")
WRAPS(slice_high, places_let(s, "part")->as.slice.high, "w_int")
WRAPS(slice_base, places_let(s, "parts")->as.slice.base, "w_array")
WRAPS(alloc_count, places_let(s, "many")->as.alloc.count, "w_int")
WRAPS(alloc_value, places_let(s, "one")->as.alloc.value, "w_point")
WRAPS(field_base, places_let(s, "field")->as.field.base, "w_point")
WRAPS(object, places_let(s, "size")->as.call.args[0], "w_iface")
WRAPS(slice_pointer,
      places_let(s, "made")->as.slice_lit.fields[0].value,
      "w_pointer")
WRAPS(slice_length,
      places_let(s, "made")->as.slice_lit.fields[1].value,
      "w_int")
WRAPS(repeat_count, places_let(s, "fill")->as.array_repeat.count, "w_int")
WRAPS(let_else, let_stmt(s, "places", "taken")->as.let.value, "w_maybe")
WRAPS(let_else_pointer,
      let_stmt(s, "places", "there")->as.let.value,
      "w_pointer")
WRAPS(yield_of_a_build,
      places_let(s, "built")->as.alloc.value->as.call.handler.body
          ->stmts[0]->as.yielded,
      "w_box")
WRAPS(if, places_stmt(s, STMT_IF, 0)->as.if_chain.branches[0].cond, "w_bool")
WRAPS(while, places_stmt(s, STMT_WHILE, 0)->as.loop.cond, "w_bool")
WRAPS(assert, places_stmt(s, STMT_ASSERT, 0)->as.assertion.cond, "w_bool")
WRAPS(switch, places_stmt(s, STMT_SWITCH, 0)->as.switch_stmt.value, "w_int")
WRAPS(arm_value,
      places_stmt(s, STMT_SWITCH, 0)->as.switch_stmt.arms[0].values[0],
      "w_int")
WRAPS(range_low, places_stmt(s, STMT_FOR, 0)->as.for_loop.low, "w_int")
WRAPS(range_high, places_stmt(s, STMT_FOR, 0)->as.for_loop.high, "w_int")
WRAPS(walked_slice, places_stmt(s, STMT_FOR, 1)->as.for_loop.over, "w_slice")
WRAPS(walked_array, places_stmt(s, STMT_FOR, 2)->as.for_loop.over, "w_array")
WRAPS(iterator, places_stmt(s, STMT_FOR, 3)->as.for_loop.hooks.start, "w_it")
WRAPS(next, places_stmt(s, STMT_FOR, 3)->as.for_loop.hooks.step, "w_maybe")
WRAPS(target, places_stmt(s, STMT_ASSIGN, 0)->as.assign.target, "w_int")
WRAPS(compound_value,
      places_stmt(s, STMT_ASSIGN, 1)->as.assign.value,
      "w_int")
WRAPS(variadic_argument,
      places_stmt(s, STMT_EXPR, 0)->as.expr->as.call.args[1],
      "w_int")
WRAPS(statement, places_stmt(s, STMT_EXPR, 1)->as.expr, "w_int")
WRAPS(format_value, places_format(s)->as.format.parts[0].value, "w_int")
WRAPS(format_call, places_format(s)->as.format.parts[0].value_call, "w_int")
WRAPS(delete,
      places_stmt(s, STMT_EXPR, 3)->as.expr->as.delete_operand,
      "w_slice")
WRAPS(delete_pointer,
      places_stmt(s, STMT_EXPR, 4)->as.expr->as.delete_operand,
      "w_pointer")
WRAPS(fail_text,
      places_stmt(s, STMT_IF, 1)->as.if_chain.branches[0].body->stmts[0]
          ->as.fail.value,
      "w_text")
WRAPS(fail_error,
      places_stmt(s, STMT_IF, 2)->as.if_chain.branches[0].body->stmts[0]
          ->as.fail.value,
      "w_error")

WRAPS(callee, places_let(s, "called")->as.call.callee, "w_fn")

/* The value of `let w_bool`, which may be wrapped, is the operand as well.
   The walk reaches that place second. */
static void wrapped_value_in_two_places(struct damaged *s)
{
    places_let(s, "negated")->as.unary.operand = places_let(s, "w_bool");
}

static bool count_wrapped(void *data, const struct expr *e)
{
    size_t *count = data;

    if (e->to_optional != NULL && e->to_optional->kind == TYPE_OPTIONAL) {
        (*count)++;
    }
    return true;
}

/* The tree of `stores` as it is, which holds the wrapped values it names. */
static void stores_wrapped(struct damaged *s)
{
    struct ast_visitor v = {count_wrapped, NULL, NULL, NULL};
    size_t count = 0;

    v.data = &count;
    ast_walk_block(&v, generic_of(s->written, "stores")->body);
    CHECK(count == 19);
}

/* A tree that breaks one rule alone. */
struct rule_case {
    const char *rule;               /* the function that holds the rule */
    const char *source;
    void (*damage)(struct damaged *);
    const char *name;               /* the name of damage */
};

#define BREAKS(rule, source, damage) {rule, source, damage, #damage}

/* DESIGN: each function of antl_verify_types.c beside the trees that break
   its rule. A function without a row here has no test, and a new one gets
   its row. The rows after them break rules of antl_verify.c.
   damaged_trees and damaged_forms break others, and nothing here says that
   every rule of the walk has its tree. */
static const struct rule_case rule_cases[] = {
    BREAKS("converts", rules_source, optional_of_another_type),
    BREAKS("converts", rules_source, context_of_a_number),
    BREAKS("unary_types", rules_source, minus_of_a_pointer),
    BREAKS("unary_types", rules_source, dereference_of_a_number),
    BREAKS("unary_types", kinds_source, address_of_a_function),
    BREAKS("unary_types", kinds_source, address_of_a_constant),
    BREAKS("hook_calls", rules_source, equals_through_another_function),
    BREAKS("equality_types", kinds_source, equals_on_numbers),
    BREAKS("equality_types", kinds_source, structs_without_equals),
    BREAKS("binary_types", rules_source, sum_with_a_float),
    BREAKS("stands_as", wraps_source, wrapped_int_against_none),
    BREAKS("stands_as", wraps_source, none_against_a_wrapped_int),
    BREAKS("stands_as", wraps_source, wrapped_optional_against_none),
    BREAKS("stands_as", wraps_source, less_with_a_wrapped_left),
    BREAKS("stands_as", wraps_source, less_with_a_wrapped_right),
    BREAKS("stands_as", wraps_source, less_with_two_wrapped),
    BREAKS("stands_as", wraps_source, equal_with_two_wrapped),
    BREAKS("stands_as", wraps_source, and_with_a_wrapped_left),
    BREAKS("stands_as", wraps_source, or_with_a_wrapped_right),
    BREAKS("stands_as", wraps_source, sum_with_a_wrapped_right),
    BREAKS("stands_as", wraps_source, remainder_with_a_wrapped_left),
    BREAKS("stands_as", wraps_source, shift_with_a_wrapped_right),
    BREAKS("stands_as", wraps_source, default_of_a_wrapped_optional),
    BREAKS("stands_as", wraps_source, default_of_a_wrapped_pointer),
    BREAKS("stands_as", places_source, wrapped_not),
    BREAKS("stands_as", places_source, wrapped_value_in_two_places),
    BREAKS("stands_as", places_source, wrapped_minus),
    BREAKS("stands_as", places_source, wrapped_complement),
    BREAKS("stands_as", places_source, wrapped_dereference),
    BREAKS("stands_as", places_source, wrapped_cast),
    BREAKS("stands_as", places_source, wrapped_index),
    BREAKS("stands_as", places_source, wrapped_index_base),
    BREAKS("stands_as", places_source, wrapped_slice_low),
    BREAKS("stands_as", places_source, wrapped_slice_high),
    BREAKS("stands_as", places_source, wrapped_slice_base),
    BREAKS("stands_as", places_source, wrapped_alloc_count),
    BREAKS("stands_as", places_source, wrapped_alloc_value),
    BREAKS("stands_as", places_source, wrapped_callee),
    BREAKS("stands_as", places_source, wrapped_field_base),
    BREAKS("stands_as", places_source, wrapped_object),
    BREAKS("stands_as", places_source, wrapped_slice_pointer),
    BREAKS("stands_as", places_source, wrapped_slice_length),
    BREAKS("stands_as", places_source, wrapped_repeat_count),
    BREAKS("stands_as", places_source, wrapped_let_else),
    BREAKS("stands_as", places_source, wrapped_let_else_pointer),
    BREAKS("stands_as", places_source, wrapped_yield_of_a_build),
    BREAKS("stands_as", places_source, wrapped_if),
    BREAKS("stands_as", places_source, wrapped_while),
    BREAKS("stands_as", places_source, wrapped_assert),
    BREAKS("stands_as", places_source, wrapped_switch),
    BREAKS("stands_as", places_source, wrapped_arm_value),
    BREAKS("stands_as", places_source, wrapped_range_low),
    BREAKS("stands_as", places_source, wrapped_range_high),
    BREAKS("stands_as", places_source, wrapped_walked_slice),
    BREAKS("stands_as", places_source, wrapped_walked_array),
    BREAKS("stands_as", places_source, wrapped_iterator),
    BREAKS("stands_as", places_source, wrapped_next),
    BREAKS("stands_as", places_source, wrapped_target),
    BREAKS("stands_as", places_source, wrapped_compound_value),
    BREAKS("stands_as", places_source, wrapped_variadic_argument),
    BREAKS("stands_as", places_source, wrapped_statement),
    BREAKS("stands_as", places_source, wrapped_format_value),
    BREAKS("stands_as", places_source, wrapped_format_call),
    BREAKS("stands_as", places_source, wrapped_delete),
    BREAKS("stands_as", places_source, wrapped_delete_pointer),
    BREAKS("stands_as", places_source, wrapped_fail_text),
    BREAKS("stands_as", places_source, wrapped_fail_error),
    BREAKS("cast_types", rules_source, cast_to_a_struct),
    BREAKS("cast_types", kinds_source, cast_to_no_interface_of_it),
    BREAKS("handler_types", rules_source, handler_without_its_block),
    BREAKS("handler_types", rules_source, build_whose_callee_has_no_type),
    BREAKS("dispatch_types", kinds_source, dispatch_on_a_struct),
    BREAKS("dispatch_types", kinds_source, dispatch_on_a_class),
    BREAKS("dispatch_types", kinds_source, dispatch_on_no_entry),
    BREAKS("argument_types", kinds_source, untyped_callee_without_argument),
    BREAKS("argument_types", kinds_source, untyped_callee_with_a_struct),
    BREAKS("argument_types", rules_source, argument_of_another_type),
    BREAKS("construct_called", rules_source, build_with_another_construct),
    BREAKS("call_types", kinds_source, untyped_callee_of_a_constant),
    BREAKS("call_types", rules_source, call_marked_as_a_hash),
    BREAKS("call_types", rules_source, result_of_another_type),
    BREAKS("symbol_types", kinds_source, name_of_another_type),
    BREAKS("antl_verify_expr_types", kinds_source, constraint_of_no_param),
    BREAKS("antl_verify_expr_types", calls_source, call_on_a_param_of_a_slice),
    BREAKS("antl_verify_expr_types", calls_source, call_on_no_interface),
    BREAKS("index_types", calls_source, element_of_another_param),
    BREAKS("walk_at", calls_source, object_of_a_call_in_a_let),
    BREAKS("walk_at", calls_source, object_of_a_direct_call),
    BREAKS("copy_called", calls_source, call_of_another_copy),
    BREAKS("copy_called", calls_source, call_of_another_copy_inside),
    BREAKS("symbol_types", kinds_source, function_of_another_type),
    BREAKS("symbol_types", rules_source, function_as_a_number),
    BREAKS("field_types", rules_source, field_of_the_base_on_the_class),
    BREAKS("inits_types", rules_source, struct_with_a_float),
    BREAKS("slice_inits_types", rules_source, slice_with_a_float_length),
    BREAKS("elements_types", rules_source, array_with_a_float),
    BREAKS("elements_types", rules_source, array_short_of_an_element),
    BREAKS("tuple_types", rules_source, tuple_with_a_float),
    BREAKS("index_types", rules_source, index_by_a_float),
    BREAKS("slice_types", rules_source, slice_from_a_float),
    BREAKS("delete_types", rules_source, delete_that_gives_a_number),
    BREAKS("delete_types", rules_source, delete_of_a_number),
    BREAKS("alloc_types", rules_source, alloc_of_a_float),
    BREAKS("alloc_types", rules_source, alloc_of_a_float_count),
    BREAKS("alloc_types", rules_source, alloc_of_many_as_a_pointer),
    BREAKS("format_types", rules_source, format_parts_with_a_value),
    BREAKS("format_types", rules_source, format_of_a_struct),
    BREAKS("iteration_types", kinds_source, walk_from_a_bool),
    BREAKS("iteration_types", kinds_source, walk_without_start),
    BREAKS("iteration_types", kinds_source, kinds_without_step),
    BREAKS("iteration_types", kinds_source, walk_that_never_ends),
    BREAKS("location_types", rules_source, here_as_a_struct_of_structs),
    BREAKS("closure_types", rules_source, closure_without_its_context),
    BREAKS("antl_verify_expr_types", rules_source, integer_of_a_struct_type),
    BREAKS("antl_verify_expr_types", rules_source, literal_of_no_param),
    BREAKS("antl_verify_expr_types", rules_source, float_of_an_int_type),
    BREAKS("antl_verify_expr_types", rules_source, bool_of_an_int_type),
    BREAKS("antl_verify_expr_types", rules_source, string_of_an_int_type),
    BREAKS("antl_verify_expr_types", rules_source, none_of_a_struct_type),
    BREAKS("antl_verify_expr_types", rules_source, size_of_a_float_type),
    BREAKS("antl_verify_expr_types", rules_source, pattern_of_a_text_type),
    BREAKS("antl_verify_expr_types", rules_source, repeat_of_a_float),
    BREAKS("antl_verify_expr_types", rules_source, name_with_another_text),
    BREAKS("switch_types", kinds_source, switch_on_a_struct),
    BREAKS("switch_types", kinds_source, arm_value_of_another_type),
    BREAKS("switch_types", kinds_source, switch_on_a_bool),
    BREAKS("switch_types", kinds_source, switch_on_a_float),
    BREAKS("is_constant", kinds_source, arm_value_that_is_a_variable),
    BREAKS("may_be", kinds_source, arm_value_that_its_left_side_leaves_open),
    BREAKS("part_types", kinds_source, part_of_another_type),
    BREAKS("part_types", kinds_source, names_of_a_slice),
    BREAKS("hooks_types", kinds_source, walk_of_another_value),
    BREAKS("hooks_types", kinds_source, walk_with_half_a_watch),
    BREAKS("sequence_types", kinds_source, walk_with_a_struct_index),
    BREAKS("sequence_types", kinds_source, walk_without_a_step),
    BREAKS("sequence_types", kinds_source, walk_with_a_step_past_one),
    BREAKS("for_types", rules_source, range_to_a_float),
    BREAKS("for_types", rules_source, step_past_the_type_of_the_range),
    BREAKS("antl_verify_result", rules_source, written_result_of_another_type),
    BREAKS("return_types", rules_source, return_of_a_float),
    BREAKS("makes_error", rules_source, fail_with_another_maker),
    BREAKS("captures_stack", rules_source, fail_with_another_capture),
    BREAKS("fail_types", rules_source, fail_of_a_number),
    BREAKS("let_types", rules_source, let_without_a_value),
    BREAKS("let_types", rules_source, local_as_a_constant),
    BREAKS("antl_verify_yield_types", rules_source, yield_of_a_float),
    BREAKS("antl_verify_yield_types", rules_source, yield_of_an_interface),
    BREAKS("antl_verify_yield_types", rules_source, yield_of_nothing),
    BREAKS("antl_verify_stmt_types", kinds_source, assignment_to_a_constant),
    BREAKS("antl_verify_stmt_types", rules_source, constant_as_a_local),
    BREAKS("antl_verify_stmt_types", rules_source, assignment_to_a_number),
    BREAKS("antl_verify_stmt_types", rules_source, assignment_of_a_float),
    BREAKS("antl_verify_stmt_types", rules_source, if_on_a_number),
    BREAKS("antl_verify_stmt_types", rules_source, while_on_a_number),
    BREAKS("antl_verify_stmt_types", rules_source, assert_on_a_number),
    BREAKS("antl_verify_stmt_types", rules_source, fail_where_none_may),
    BREAKS("walk_stmt", kinds_source, defer_returns),
    BREAKS("walk_stmt", kinds_source, yield_without_a_handler),
    BREAKS("walk_at", rules_source, dropped_call_as_a_value),
    BREAKS("walk_stmt", rules_source, fail_in_a_defer),
    BREAKS("walk_handler", rules_source, try_in_a_defer),
    BREAKS("walk_handler", rules_source, handler_that_reaches_its_end),
    BREAKS("walk_handler", rules_source, handler_without_a_statement),
    BREAKS("walk_handler", rules_source, arm_that_reaches_its_end),
    BREAKS("walk_handler", rules_source, break_of_an_endless_loop),
    BREAKS("walk_handler", rules_source, shared_sums_in_an_endless_loop),
    BREAKS("walk_stmt", rules_source, else_that_reaches_its_end),
    BREAKS("walk_body", rules_source, function_without_its_return),
    BREAKS("walk_body", rules_source, literal_without_its_return),
    BREAKS("walk_body", rules_source, end_of_a_function_that_never_returns),
    BREAKS("check_stmt", kinds_source, switch_as_an_if_let),
    BREAKS("antl_verify_covers", rules_source, switch_with_an_arm_less),
    BREAKS("antl_verify_covers", rules_source, switch_without_an_arm),
    BREAKS("antl_verify_covers", rules_source, switch_with_an_arm_twice),
    BREAKS("field_types", rules_source, arm_of_a_value_and_a_constant),
    BREAKS("alike", rules_source, switch_on_a_smaller_enum),
    BREAKS("argued", calls_source, result_marked_as_never),
    BREAKS("handler_types", rules_source, value_that_the_call_does_not_take),
    BREAKS("handler_types", rules_source, build_without_its_handler),
    BREAKS("symbol_types", rules_source, callee_marked_as_never),
    BREAKS("alike", kinds_source, variable_marked_as_never),
    BREAKS("field_types", kinds_source, entry_marked_as_never),
    BREAKS("dispatch_types", kinds_source, entry_of_another_function),
    BREAKS("dispatch_types", kinds_source,
           entry_of_another_function_of_a_class),
    BREAKS("dispatch_types", kinds_source, entry_of_the_root),
    BREAKS("closure_types", rules_source, literal_marked_as_never),
    BREAKS("fits", rules_source, function_of_another_form_in_a_context),
    BREAKS("walk_deferred", rules_source, break_out_of_a_defer),
    BREAKS("walk_deferred", rules_source, yield_out_of_a_defer),
    BREAKS("walk_block", rules_source, statement_that_is_not_there),
    BREAKS("walk_block", rules_source, name_after_its_block),
    BREAKS("check_expr", rules_source, element_that_is_not_there),
    BREAKS("walk_at", rules_source, name_the_closure_does_not_capture),
    BREAKS("walk_at", rules_source, name_in_and_out_of_a_handler),
    BREAKS("stands_as", rules_source, name_of_a_type),
    BREAKS("bindings_set", kinds_source, binding_under_another_name),
    BREAKS("check_fn", rules_source, function_that_fails_beside_its_type),
    BREAKS("walk_fn", rules_source, closure_in_itself),
    BREAKS("field_type_fits", rules_source, base_under_another_name)
};

/* Whether the library of source written with damage reads after the file
   lang of anti.lang. The message stands in error when it does not. */
static bool rule_reads(const struct text *lang, const struct rule_case *c,
                       char *error, size_t error_size)
{
    struct text files[2] = {{0}, {0}};
    struct compilation s;
    struct ir_module program;
    struct interface *iface;
    bool built = false;
    bool reads = false;

    text_append_bytes(&files[0], lang->data, lang->length);
    compilation_open(&s);
    ir_module_init(&program, &s.arena, "main");
    iface = compilation_read(&s, (const uint8_t *)lang->data, lang->length,
                             &program, error, error_size);
    if (iface != NULL) {
        compilation_add(&s, iface);
        /* `here` is a word of the library alone, so the source stands in
           a module of its package. */
        built = build_damaged(&s, "anti.tr", c->source, c->damage, &files[1]);
    }
    ir_module_free(&program);
    compilation_close(&s);
    if (built) {
        compilation_open(&s);
        ir_module_init(&program, &s.arena, "main");
        reads = read_in_order(&s, &program, files, 2, error, error_size);
        ir_module_free(&program);
        compilation_close(&s);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    return reads;
}

static void damaged_rules(void)
{
    static const struct rule_case whole[] = {
        {"", kinds_source, NULL, "kinds_source"},
        {"", rules_source, NULL, "rules_source"},
        {"", calls_source, NULL, "calls_source"},
        {"", wraps_source, NULL, "wraps_source"},
        {"", places_source, NULL, "places_source"},
        {"", stores_source, stores_wrapped, "stores_source"}};
    struct compilation s;
    struct text lang = {0};
    char error[160];
    size_t i;

    compilation_open(&s);
    CHECK(build_library(&s, "anti.lang", text_cstr(&lang_text), &lang));
    compilation_close(&s);
    for (i = 0; i < sizeof whole / sizeof whole[0]; i++) {
        error[0] = '\0';
        CHECK(rule_reads(&lang, &whole[i], error, sizeof error));
        CHECK_STR(error, "");
    }
    for (i = 0; i < sizeof rule_cases / sizeof rule_cases[0]; i++) {
        const struct rule_case *c = &rule_cases[i];
        error[0] = '\0';
        if (rule_reads(&lang, c, error, sizeof error) ||
            strstr(error, "is damaged at byte") == NULL) {
            check_failures++;
            fprintf(stderr, "%s breaks %s, and the reader says `%s`\n",
                    c->name, c->rule, error);
        }
    }
    text_free(&lang);
}

/* Each enumeration of a tree one past its last value. */
static void token_past_kinds(struct damaged *s)
{
    tree_let(s, "neg")->as.unary.op = TOKEN_KIND_COUNT;
}

static void type_past_kinds(struct damaged *s)
{
    tree_let(s, "sl")->as.slice_lit.element->kind = TYPEX_OPTIONAL + 1;
}

static void state_past_states(struct damaged *s)
{
    tree_let(s, "sum")->as.binary.right->symbol->state = EVAL_DONE + 1;
}

static void expr_past_kinds(struct damaged *s)
{
    tree_let(s, "added")->kind = EXPR_PATTERN + 1;
}

static void stmt_past_kinds(struct damaged *s)
{
    tree_stmt(s, STMT_EXPR, 0)->kind = STMT_BLOCK + 1;
}

static void handler_past_kinds(struct damaged *s)
{
    tree_let(s, "caught")->as.call.handler.kind = HANDLE_TRY + 1;
}

/* The marks of a function of a class body take seven bits, the last for a
   `construct` that calls its base alone, and those of
   the function record of an extern symbol seven. Bit 4 and bit 2 marked
   `final`, which left with step B3 of v2, and the reader refuses a byte
   with a bit above the marks. The member `get` of `Box` stands with its
   name and its type before its marks, and the record of `thelper` with its
   flag of an item and its name before its flags. */
static void damaged_function_marks(void)
{
    static const char box_source[] =
        "pub class Box\n"
        "{\n"
        "    pub n: int = 0,\n"
        "\n"
        "    pub fn get(self) -> int\n"
        "    {\n"
        "        return self.n;\n"
        "    }\n"
        "}\n";
    static const uint8_t get[] = {3, 0, 0, 0, 'g', 'e', 't'};
    static const uint8_t helper[] = {1, 7, 0, 0, 0, 't', 'h', 'e', 'l',
                                     'p', 'e', 'r', 0, 0, 0};
    struct compilation s;
    struct text bytes = {0};
    size_t at;
    uint8_t marks;

    compilation_open(&s);
    if (build_library(&s, "gb", box_source, &bytes)) {
        CHECK(reads_file(&bytes));
        at = bytes_at(&bytes, get, sizeof get);
        if (at != SIZE_MAX) {
            at += sizeof get + 4;
            marks = (uint8_t)(bytes.data[at] | 64);
            refuses_poke(&bytes, at, &marks, 1);
            marks = (uint8_t)(bytes.data[at] | 128);
            refuses_poke(&bytes, at, &marks, 1);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
    compilation_open(&s);
    if (build_library(&s, "tt", tree_source, &bytes)) {
        CHECK(reads_file(&bytes));
        at = bytes_at(&bytes, helper, sizeof helper);
        if (at != SIZE_MAX) {
            at += sizeof helper - 3;
            marks = (uint8_t)(bytes.data[at] | 128);
            refuses_poke(&bytes, at, &marks, 1);
        }
    }
    text_free(&bytes);
    compilation_close(&s);
}

/* The bytes of a tree the writer never puts. The alignment and the kind
   of `{n:>7x}` take ASCII alone. */
static void damaged_ops_bytes(void)
{
    /* The alignment, `0`, the width 7, no precision and the kind. */
    static const uint8_t spec[] = {'>', 0, 7, 0, 0, 0, 0xff, 0xff, 0xff,
                                   0xff, 'x'};
    static const uint8_t wide = 200;
    struct text files[2] = {{0}, {0}};
    size_t i;

    if (build_ops(NULL, files)) {
        size_t at = bytes_at(&files[1], spec, sizeof spec);
        CHECK(ops_read(files, SIZE_MAX, NULL, 0));
        CHECK(!ops_read(files, at, &wide, 1));
        CHECK(!ops_read(files, at == SIZE_MAX ? at : at + 10, &wide, 1));
    }
    for (i = 0; i < 2; i++) {
        text_free(&files[i]);
    }
}

/* The literal of `show(f"{n:>7x}")`, and the node of its parts. */
static struct expr *tree_format(struct damaged *s)
{
    return tree_stmt(s, STMT_EXPR, 0)->as.expr->as.call.args[0];
}

static struct expr *format_parts(struct damaged *s)
{
    return tree_format(s)->as.format.closure->as.fn->body->stmts[0]->as.expr;
}

static void format_without_closure(struct damaged *s)
{
    tree_format(s)->as.format.closure = NULL;
}

static void format_with_text(struct damaged *s)
{
    tree_format(s)->as.format.text = tree_let(s, "added");
}

static void format_without_call(struct damaged *s)
{
    format_parts(s)->as.format.parts[0].value_call = NULL;
}

static void format_without_bound(struct damaged *s)
{
    format_parts(s)->as.format.parts[0].bound = NULL;
}

/* The name `<out>` in the place of the call, which stands there for a value
   of a type parameter under `Text` alone. */
static void format_open_on_a_number(struct damaged *s)
{
    struct format_part *part = &format_parts(s)->as.format.parts[0];

    part->value_call = part->value_call->as.call.args[0];
}

static void format_open_without_text(struct damaged *s)
{
    format_open_on_a_number(s);
    format_parts(s)->as.format.parts[0].bound->type =
        tree_of(s)->type_params[0].type;
}

/* `let text = "t"` as a pattern literal of the type `*Object`. A literal is a
   `*Regex` and nothing else. */
static void pattern_of_an_object(struct damaged *s)
{
    struct stmt *let = let_stmt(s, "tree", "text");
    struct type *t = arena_alloc(s->arena, sizeof *t);

    *t = *tree_let(s, "object")->type;
    t->nullable = false;
    let->as.let.value->kind = EXPR_PATTERN;
    let->as.let.value->type = t;
    let->as.let.symbol->type = t;
}

static void damaged_enums(void)
{
    void (*const damages[])(struct damaged *) = {
        expr_past_kinds, stmt_past_kinds, handler_past_kinds,
        format_without_closure, format_with_text, format_without_call,
        format_without_bound,   format_open_on_a_number,
        format_open_without_text};
    size_t i;

    tree_file(token_past_kinds, false);
    tree_file(type_past_kinds, false);
    tree_file(state_past_states, false);
    ops_file(NULL, true);
    ops_file(pattern_of_an_object, false);
    for (i = 0; i < sizeof damages / sizeof damages[0]; i++) {
        ops_file(damages[i], false);
    }
}

/* A generic of the library mu calls a function of the library mg, and
   is read beside a later file of mg that lacks the function. By "Answers
   of 2026-11-12" in docs/decisions.md the read of mu stops with expected,
   as it stops for a struct or a generic the later file lacks. mu is
   compiled against the first file of mg, as the driver compiles it. */
static void gone_from_later_file(const char *before, const char *after,
                                 const char *user, const char *expected)
{
    struct compilation a;
    struct compilation b;
    struct text files[2] = {{0}, {0}};
    struct text first = {0};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    compilation_open(&b);
    if (build_library(&a, "mg", before, &first) &&
        build_user(&first, "mu", user, NULL, &files[1]) &&
        build_library(&b, "mg", after, &files[0])) {
        struct compilation c;
        compilation_open(&c);
        ir_module_init(&program, &c.arena, "main");
        CHECK(!read_in_order(&c, &program, files, 2, error, sizeof error));
        CHECK_STR(error, expected);
        ir_module_free(&program);
        compilation_close(&c);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    text_free(&first);
    compilation_close(&b);
    compilation_close(&a);
}

static const char counter_before[] = "pub class Counter\n"
                                     "{\n"
                                     "    pub v: int = 0,\n"
                                     "    pub fn bump(self) -> int\n"
                                     "    {\n"
                                     "        return self.v + 1;\n"
                                     "    }\n"
                                     "}\n";
static const char counter_after[] = "pub class Counter\n"
                                    "{\n"
                                    "    pub v: int = 0,\n"
                                    "}\n";
static const char counter_user[] =
    "import mg;\n"
    "pub fn twice<T>(x: T, c: *mg.Counter) -> int {\n"
    "    return c.bump() + c.bump();\n"
    "}\n";

/* A function of a class of mg, which the later file of mg leaves out.
   The record of a function of a class read from a library file names no
   owner. */
static void member_gone(void)
{
    gone_from_later_file(counter_before, counter_after, counter_user,
                         "needs function `mg.Counter.bump`");
}

/* The record of a function of a class that names its owner, as the
   writer puts it for a class it compiled from source, with the home of
   the record turned from mu to mg. The reader looks the function up
   among the functions of the owner the later file of mg declares. */
static void owner_gone(void)
{
    static const uint8_t record[] = {12, 0, 0, 0, 'C', 'o', 'u', 'n', 't',
                                     'e', 'r', '.', 'b', 'u', 'm', 'p'};
    struct compilation a;
    struct compilation b;
    struct text files[2] = {{0}, {0}};
    struct text first = {0};
    struct ir_module program;
    char error[160] = "";

    compilation_open(&a);
    compilation_open(&b);
    if (build_library(&a, "mg", counter_before, &first) &&
        build_library(&a, "mu", counter_user, &files[1]) &&
        build_library(&b, "mg", counter_after, &files[0])) {
        struct compilation c;
        /* The name, the type and the length of the home. */
        size_t at = bytes_at(&files[1], record, sizeof record);
        size_t home = at + sizeof record + 4 + 4;
        if (at != SIZE_MAX && home + 2 <= files[1].length &&
            memcmp(files[1].data + home, "mu", 2) == 0) {
            files[1].data[home + 1] = 'g';
            antl_seal((uint8_t *)files[1].data, files[1].length);
        } else {
            check_failures++;
            fprintf(stderr, "no home `mu` after the record\n");
        }
        compilation_open(&c);
        ir_module_init(&program, &c.arena, "main");
        CHECK(!read_in_order(&c, &program, files, 2, error, sizeof error));
        CHECK_STR(error, "needs function `mg.Counter.bump`");
        ir_module_free(&program);
        compilation_close(&c);
    }
    text_free(&files[0]);
    text_free(&files[1]);
    text_free(&first);
    compilation_close(&b);
    compilation_close(&a);
}

/* The library file of source with bit turned in byte skip of the bytes record
   is refused as damaged. */
static void type_turned(const char *source, const uint8_t *record,
                        size_t count, size_t skip, uint8_t bit)
{
    struct compilation s;
    struct ir_module program;
    struct text file = {0};
    char error[160] = "";
    size_t at;

    compilation_open(&s);
    CHECK(build_library(&s, "mt", source, &file));
    compilation_close(&s);
    at = bytes_at(&file, record, count);
    CHECK(at != SIZE_MAX);
    if (at != SIZE_MAX) {
        file.data[at + skip] = (char)(file.data[at + skip] ^ bit);
        antl_seal((uint8_t *)file.data, file.length);
        compilation_open(&s);
        ir_module_init(&program, &s.arena, "main");
        CHECK(!read_in_order(&s, &program, &file, 1, error, sizeof error));
        CHECK(strstr(error, "is damaged at byte") != NULL);
        ir_module_free(&program);
        compilation_close(&s);
    }
    text_free(&file);
}

/* T1455. The type table gives a public function another type than the IR of
   the file. A caller lowers by that type, so antic crashed. */
static void item_types_agree_with_the_ir(void)
{
    /* The count of the types, `void`, and `fn()` with no parameter, its
       result and its flags. */
    static const uint8_t plain[] = {2, 0, 0, 0, TYPE_VOID, TYPE_FN, 0, 0, 0, 0,
                                    0, 0, 0, 0, 0};
    /* The count of the types, `i32`, and `fn(i32) -> i32`. */
    static const uint8_t of_c[] = {2, 0, 0, 0, TYPE_I32, TYPE_FN, 1, 0, 0, 0,
                                   0, 0, 0, 0, 0, 0, 0, 0, 0};
    static const char fn[] = "pub fn t() { }\n";
    static const char extern_fn[] = "pub extern fn e(x: i32) -> i32;\n";

    /* The result is a `c.ulong` or a `str` in place of nothing. */
    type_turned(fn, plain, sizeof plain, 4, TYPE_CULONG);
    type_turned(fn, plain, sizeof plain, 4, TYPE_STR);
    /* The function has a context, as a value of function type has. */
    type_turned(fn, plain, sizeof plain, 14, 16);
    type_turned(extern_fn, of_c, sizeof of_c, 18, 16);
    /* It never returns. */
    type_turned(fn, plain, sizeof plain, 14, 32);
    type_turned(extern_fn, of_c, sizeof of_c, 18, 32);
    /* The function of C takes and gives a `str`. */
    type_turned(extern_fn, of_c, sizeof of_c, 4, TYPE_I32 ^ TYPE_STR);
}

/* T1455. The mark `operator` stands on a function that is no hook: no hook has
   its name, or its signature is another. A call of it had no type, so antic
   crashed. */
static void operator_marks(void)
{
    static const uint8_t sum[] = {'s', 'u', 'm', 3, 0, 0, 0, 0};
    static const uint8_t eq[] = {2, 0, 0, 0, 'e', 'q', 3, 0, 0, 0, 0};

    type_turned("pub struct P { a: int, pub fn sum(self) -> int"
                " { return self.a; } }\n",
                sum, sizeof sum, 7, 16);
    type_turned("pub struct P { a: int, pub fn eq(self) -> int"
                " { return self.a; } }\n",
                eq, sizeof eq, 10, 16);
}

/* A function at module level of mg, which the later file of mg leaves
   out. */
static void item_gone(void)
{
    static const char before[] = "pub fn next(n: int) -> int {\n"
                                 "    return n + 1;\n"
                                 "}\n";
    static const char after[] = "pub fn other(n: int) -> int {\n"
                                "    return n + 2;\n"
                                "}\n";
    static const char user[] = "import mg;\n"
                               "pub fn plus<T>(x: T) -> int {\n"
                               "    return mg.next(1);\n"
                               "}\n";

    gone_from_later_file(before, after, user, "needs function `mg.next`");
}

static void damaged_ops(void)
{
    member_gone();
    owner_gone();
    item_gone();
    if (!files_read(ANTIC_SOURCE_DIR "/src/std/anti/lang.anti", &lang_text)) {
        check_failures++;
        fprintf(stderr, "cannot read the source of anti.lang\n");
        return;
    }
    damaged_enums();
    damaged_ops_bytes();
    damaged_rules();
    text_free(&lang_text);
}

void test_modules(void)
{
    damaged_ops();
    deep_ir_constants();
    merged_declarations();
    copies_declared_first();
    defined_twice();
    damaged_class_records();
    damaged_struct_entries();
    damaged_struct_functions();
    damaged_interfaces();
    damaged_enum_bodies();
    damaged_function_marks();
    damaged_item_marks();
    damaged_item_kind();
    damaged_keeps();
    keep_changes_the_file();
    damaged_param_roles();
    damaged_param_uses();
    damaged_type_entries();
    damaged_symbolic_ops();
    missing_struct();
    deep_types();
    copy_depths();
    deep_values();
    field_kinds();
    runtime_names();
    writer_keeps_trees();
    flag_bytes();
    wide_addresses();
    declared_types();
    damaged_trees();
    damaged_forms();
    damaged_ir_values();
    damaged_declarations();
    damaged_bytes();
    tree_counts();
    signed_numbers();
    truncated_trees();
    truncated_class_records();
    damaged_field_forms();
    deep_tables();
    imports();
    cycles();
    compilation_bound();
    lowers_imports();
    writes_format();
    round_trip();
    round_trip_class();
    class_literal_defaults();
    keeps_symbolic_sizes();
    package_and_docs();
    private_field_docs();
    module_paths();
    module_path_under_the_root();
    dotted_imports();
    unique_exports();
    keeps_extensions();
    keeps_effects();
    keeps_access_types();
    keeps_literals();
    keeps_constants();
    keeps_signatures();
    keeps_generic_marks();
    keeps_context_signatures();
    keeps_extern_aggregates();
    keeps_classes();
    one_struct_descriptor();
    dependencies();
    checksum_guards_every_byte();
    damaged_files();
    spelling_records();
    damaged_records();
    damaged_fields();
    damaged_constants();
    held_nones();
    damaged_facts();
    damaged_variables();
    damaged_relocations();
    damaged_signatures();
    item_types_agree_with_the_ir();
    operator_marks();
    pattern_lines();
}
