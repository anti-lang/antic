/* The pass over the whole program of src/antic/whole.c: what it reaches,
   the entries and the joined modules, devirtualisation and the facts of
   a table, the class registry, the singleton check, the used slots, the
   trampolines of reflection and the interfaces a library provides. */

#include "../binary_stdio.h"
#include "check.h"
#include "antl.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "ir.h"
#include "lexer.h"
#include "lower.h"
#include "optimize.h"
#include "parser.h"
#include "rt_abi.h"
#include "pipeline.h"
#include "sema.h"
#include "types.h"
#include "whole.h"

/* One program: its modules make one compilation and lower into one IR,
   as they do in antic. */
struct program {
    struct compilation front;
    struct ir_module ir;
};

static void open_program(struct program *p)
{
    compilation_open(&p->front);
    ir_module_init(&p->ir, &p->front.arena, "");
}

static void close_program(struct program *p)
{
    ir_module_free(&p->ir);
    compilation_close(&p->front);
}

/* Check and lower source as module name into out, with the options of
   lowering given. */
static struct module *compile_with(struct program *p, const char *name,
                                   const char *source, struct ir_module *out,
                                   unsigned options)
{
    bool ok;
    struct module *module =
        compilation_check(&p->front, name, source, true, &ok);

    if (!ok) {
        check_failures++;
        fprintf(stderr, "module %s does not compile: %s\n%s\n", name,
                p->front.diags.count > 0 ? p->front.diags.items[0].message
                                         : "",
                source);
        return NULL;
    }
    lower_as(module, name, out, options);
    return module;
}

/* Check and lower source as module name into out. */
static struct module *compile(struct program *p, const char *name,
                              const char *source, struct ir_module *out)
{
    return compile_with(p, name, source, out, 0);
}

/* Compile a library on its own, write its library file and read the
   file into the program. antic loads the files of its command line so. */
static void load_library(struct program *p, const char *name,
                         const char *source)
{
    struct ir_module ir;
    struct interface iface;
    struct text bytes = {0};
    struct module *module;
    struct antl_context in;
    char error[160] = "";

    ir_module_init(&ir, &p->front.arena, name);
    module = compile(p, name, source, &ir);
    if (module != NULL) {
        sema_interface(module, name, &p->front.arena, &iface);
        antl_write(&bytes, &iface, &ir, false);
        in.libraries = p->front.libraries;
        in.library_count = p->front.library_count;
        in.types = &p->front.types;
        in.arena = &p->front.arena;
        in.program = &p->ir;
        compilation_add(&p->front,
                        antl_read((const uint8_t *)bytes.data, bytes.length,
                                  &in, error, sizeof error));
        CHECK_STR(error, "");
    }
    text_free(&bytes);
    ir_module_free(&ir);
}

/* The global of a module that holds a definition, not a reference. */
static uint32_t global_named(const struct ir_module *m, const char *module,
                             const char *name)
{
    size_t i;

    for (i = 0; i < m->global_count; i++) {
        const struct ir_global *g = m->globals[i];
        if (!g->is_extern && g->module != NULL &&
            strcmp(g->module, module) == 0 && strcmp(g->name, name) == 0) {
            return (uint32_t)i;
        }
    }
    for (i = 0; i < m->global_count; i++) {
        if (m->globals[i]->module == NULL &&
            strcmp(m->globals[i]->name, name) == 0) {
            return (uint32_t)i;
        }
    }
    check_failures++;
    fprintf(stderr, "no global %s.%s\n", module, name);
    return 0;
}

/* The entries a table call reaches, as the names of their functions in
   the order the pass gives them, separated by spaces. */
static void check_entries(struct whole *w, const struct ir_module *m,
                          uint32_t descriptor, uint32_t slot,
                          const char *expected)
{
    const uint32_t *entries = NULL;
    size_t count = whole_entries(w, descriptor, slot, &entries);
    struct text names = {0};
    size_t i;

    for (i = 0; i < count; i++) {
        text_append(&names, i > 0 ? " " : "");
        text_append(&names, entries[i] == IR_NO_INDEX
                                ? "(none)"
                                : m->functions[entries[i]]->name);
    }
    CHECK_STR(text_cstr(&names), expected);
    text_free(&names);
}

static const char shapes[] =
    "pub abstract class Shape\n"
    "{\n"
    "    abstract fn area(self) -> int;\n"
    "    pub fn name(self) -> int\n"
    "    {\n"
    "        return 0;\n"
    "    }\n"
    "}\n"
    "pub abstract class Named\n"
    "{\n"
    "    abstract fn label(self) -> int;\n"
    "}\n"
    "pub class Square inherits Shape\n"
    "{\n"
    "    implements n: Named,\n"
    "    concrete fn area(self) -> int\n"
    "    {\n"
    "        return 1;\n"
    "    }\n"
    "    concrete fn label(self) -> int\n"
    "    {\n"
    "        return 2;\n"
    "    }\n"
    "}\n"
    "pub class Tile inherits Square\n"
    "{\n"
    "    concrete fn area(self) -> int\n"
    "    {\n"
    "        return 3;\n"
    "    }\n"
    "}\n";

/* The table facts of the program of main and of a library, after the
   passes run with release, plugin and library set as given. */
static bool table_facts(const char *library, const char *main_source,
                        bool release, bool plugin, bool for_c)
{
    struct program p;
    struct text errors = {0};
    struct whole_options options;
    bool facts;

    open_program(&p);
    if (library != NULL) {
        load_library(&p, "anti.mem", library);
    }
    compile(&p, "main", main_source, &p.ir);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.release = release;
    options.dev = !release;
    options.plugin = plugin;
    options.library = for_c;
    /* A plugin without a `provides` line is refused, and the facts are
       read all the same. */
    CHECK(whole_program(&p.ir, &options, &errors) || plugin);
    facts = p.ir.table_facts;
    text_free(&errors);
    close_program(&p);
    return facts;
}

/* DESIGN: the LLVM text of a whole program in release mode carries the
   table facts unless a function may give an object another table than the
   one it holds, a library file among them, a union holds a class value,
   or a class outside the standard library hands out memory as an
   allocator. A dev build, a plugin and a library for C are no whole
   program. */
static void decides_table_facts(void)
{
    static const char plain[] =
        "pub class Shape\n"
        "{\n"
        "    pub fn area(self) -> int\n"
        "    {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "pub class Circle inherits Shape\n"
        "{\n"
        "    concrete fn area(self) -> int\n"
        "    {\n"
        "        return 2;\n"
        "    }\n"
        "}\n"
        "fn main() -> int\n"
        "{\n"
        "    let s: *Shape = alloc Circle { };\n"
        "    return s.area();\n"
        "}\n";
    static const char rewrites[] =
        "pub class Shape\n"
        "{\n"
        "    pub n: int = 1,\n"
        "}\n"
        "pub fn reset(p: *Shape)\n"
        "{\n"
        "    *p = Shape { };\n"
        "}\n";
    static const char allocator[] =
        "pub abstract class Allocator\n"
        "{\n"
        "    abstract fn alloc(self, size: int, align: int) -> ?*byte;\n"
        "}\n";
    static const char reuses[] =
        "import anti.mem;\n"
        "class Reuse inherits mem.Allocator\n"
        "{\n"
        "    held: ?*byte = none,\n"
        "    concrete fn alloc(self, size: int, align: int) -> ?*byte\n"
        "    {\n"
        "        return self.held;\n"
        "    }\n"
        "}\n"
        "fn main() -> int\n"
        "{\n"
        "    let r = alloc Reuse { };\n"
        "    return 0;\n"
        "}\n";

    CHECK(table_facts(NULL, plain, true, false, false));
    CHECK(!table_facts(NULL, plain, false, false, false));
    CHECK(!table_facts(NULL, plain, true, true, false));
    CHECK(!table_facts(NULL, plain, true, false, true));
    CHECK(!table_facts(rewrites, "import anti.mem;\n"
                                 "fn main() -> int\n"
                                 "{\n"
                                 "    return 0;\n"
                                 "}\n",
                       true, false, false));
    CHECK(table_facts(allocator, "import anti.mem;\n"
                                 "fn main() -> int\n"
                                 "{\n"
                                 "    return 0;\n"
                                 "}\n",
                      true, false, false));
    CHECK(!table_facts(allocator, reuses, true, false, false));
    CHECK(!table_facts(NULL,
                       "class Shape\n"
                       "{\n"
                       "    pub n: int = 1,\n"
                       "}\n"
                       "union Either\n"
                       "{\n"
                       "    s: Shape,\n"
                       "    k: int,\n"
                       "}\n"
                       "fn main() -> int\n"
                       "{\n"
                       "    let e = Either { k: 1 };\n"
                       "    return e.k;\n"
                       "}\n",
                       true, false, false));
}

/* A call through the table of a class reaches the entry at its slot in
   the table of every concrete class at or below it. A call through an
   interface reaches the tables of its sub-objects, and a call through
   the root reaches every table of the program. */
static void finds_entries(void)
{
    struct program p;
    struct whole *w;
    uint32_t shape;

    open_program(&p);
    compile(&p, "main", shapes, &p.ir);
    w = whole_build(&p.ir);
    shape = global_named(&p.ir, "main", "Shape.descriptor:written");
    check_entries(w, &p.ir, shape, 17, "Square.area Tile.area");
    check_entries(w, &p.ir, shape, 18, "Shape.name");
    check_entries(w, &p.ir,
                  global_named(&p.ir, "main", "Square.descriptor:written"), 17,
                  "Square.area Tile.area");
    check_entries(w, &p.ir,
                  global_named(&p.ir, "main", "Tile.descriptor:written"), 17,
                  "Tile.area");
    check_entries(w, &p.ir,
                  global_named(&p.ir, "main", "Named.descriptor:written"), 17,
                  "Square.n:label.thunk Tile.n:label.thunk");
    check_entries(w, &p.ir,
                  global_named(&p.ir, "main", "anti_lang_Object_descriptor"), 1,
                  "anti_lang_Object_type_name Square.n:type_name.thunk "
                  "Tile.n:type_name.thunk");
    whole_free(w);
    close_program(&p);
}

/* A module that implements an interface of a library names the
   library's descriptor through a reference of its own. The pass takes
   both for one class. */
static void joins_modules(void)
{
    struct program p;
    struct whole *w;

    open_program(&p);
    load_library(&p, "shapes", shapes);
    load_library(&p, "tags",
                 "import shapes;\n"
                 "pub class Tag\n"
                 "{\n"
                 "    implements n: shapes.Named,\n"
                 "    concrete fn label(self) -> int\n"
                 "    {\n"
                 "        return 4;\n"
                 "    }\n"
                 "}\n");
    w = whole_build(&p.ir);
    check_entries(w, &p.ir,
                  global_named(&p.ir, "shapes", "Named.descriptor:written"), 17,
                  "Square.n:label.thunk Tile.n:label.thunk "
                  "Tag.n:label.thunk");
    whole_free(w);
    close_program(&p);
}

/* The printed body of the function named name. */
static void print_function(struct text *out, const struct ir_module *m,
                           const char *name)
{
    struct text all = {0};
    const char *start;
    const char *end;
    char header[80];

    ir_print(&all, m);
    snprintf(header, sizeof header, "fn main.%s(", name);
    start = strstr(text_cstr(&all), header);
    end = start != NULL ? strstr(start, "\n}\n") : NULL;
    if (end != NULL) {
        text_append_bytes(out, start, (size_t)(end - start) + 3);
    }
    text_free(&all);
}

/* Run the passes over shapes and a function that calls through tables,
   and compare the printed function. */
static void passes(bool release, const char *expected)
{
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct text source = {0};
    struct whole_options options;

    text_append(&source, shapes);
    text_append(&source,
                "final class Dot\n"
                "{\n"
                "    pub fn size(self) -> int\n"
                "    {\n"
                "        return 5;\n"
                "    }\n"
                "}\n"
                "fn calls(s: *Shape, n: *Named, t: *Tile) -> int\n"
                "{\n"
                "    return s.area() + s.name() + n.label() + t.area();\n"
                "}\n");
    open_program(&p);
    compile(&p, "main", text_cstr(&source), &p.ir);
    memset(&options, 0, sizeof options);
    options.release = release;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    print_function(&out, &p.ir, "calls");
    CHECK_STR(text_cstr(&out), expected);
    text_free(&errors);
    text_free(&out);
    text_free(&source);
    close_program(&p);
}

/* Release mode calls a function directly when every table that the
   pointer may point at holds that one function at the slot. Two classes
   fill `area`, and two sub-objects give `label` a thunk each, so those
   two calls stay indirect. Dev mode changes no call. */
static void devirtualises(void)
{
    passes(true,
           "fn main.calls(%0: ptr nonnull deref(size_of main.Shape), %1: ptr nonnull deref(size_of main.Named), %2: ptr nonnull deref(size_of main.Tile)) -> i64 {\n"
           "b0:\n"
           "    %3 = load ptr %0 !table\n"
           "    %4 = mul i64 17, size_of ptr\n"
           "    %5 = ptradd %3, %4\n"
           "    %6 = load ptr %5 !entry\n"
           "    %7 = call i64 %6 via @main.fn.0(%0) table @main.Shape.descriptor:written 17\n"
           "    %8 = load ptr %0 !table\n"
           "    %9 = mul i64 18, size_of ptr\n"
           "    %10 = ptradd %8, %9\n"
           "    %11 = load ptr %10 !entry\n"
           "    %12 = call i64 @main.Shape.name(%0)\n"
           "    %13 = addov nsw i64 %7, %12\n"
           "    branchov %13, b1, b2\n"
           "b1:\n"
           "    %14 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%14, 22, 1, %7, %12)\n"
           "    unreachable\n"
           "b2:\n"
           "    %15 = load ptr %1 !table\n"
           "    %16 = mul i64 17, size_of ptr\n"
           "    %17 = ptradd %15, %16\n"
           "    %18 = load ptr %17 !entry\n"
           "    %19 = call i64 %18 via @main.fn.0(%1) table @main.Named.descriptor:written 17\n"
           "    %20 = addov nsw i64 %13, %19\n"
           "    branchov %20, b3, b4\n"
           "b3:\n"
           "    %21 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%21, 22, 1, %13, %19)\n"
           "    unreachable\n"
           "b4:\n"
           "    %22 = load ptr %2 !table\n"
           "    %23 = mul i64 17, size_of ptr\n"
           "    %24 = ptradd %22, %23\n"
           "    %25 = load ptr %24 !entry\n"
           "    %26 = call i64 @main.Tile.area(%2)\n"
           "    %27 = addov nsw i64 %20, %26\n"
           "    branchov %27, b5, b6\n"
           "b5:\n"
           "    %28 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%28, 22, 1, %20, %26)\n"
           "    unreachable\n"
           "b6:\n"
           "    ret i64 %27\n"
           "}\n");
    passes(false,
           "fn main.calls(%0: ptr nonnull deref(size_of main.Shape), %1: ptr nonnull deref(size_of main.Named), %2: ptr nonnull deref(size_of main.Tile)) -> i64 {\n"
           "b0:\n"
           "    %3 = load ptr %0 !table\n"
           "    %4 = mul i64 17, size_of ptr\n"
           "    %5 = ptradd %3, %4\n"
           "    %6 = load ptr %5 !entry\n"
           "    %7 = call i64 %6 via @main.fn.0(%0) table @main.Shape.descriptor:written 17\n"
           "    %8 = load ptr %0 !table\n"
           "    %9 = mul i64 18, size_of ptr\n"
           "    %10 = ptradd %8, %9\n"
           "    %11 = load ptr %10 !entry\n"
           "    %12 = call i64 %11 via @main.fn.0(%0) table @main.Shape.descriptor:written 18\n"
           "    %13 = addov nsw i64 %7, %12\n"
           "    branchov %13, b1, b2\n"
           "b1:\n"
           "    %14 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%14, 22, 1, %7, %12)\n"
           "    unreachable\n"
           "b2:\n"
           "    %15 = load ptr %1 !table\n"
           "    %16 = mul i64 17, size_of ptr\n"
           "    %17 = ptradd %15, %16\n"
           "    %18 = load ptr %17 !entry\n"
           "    %19 = call i64 %18 via @main.fn.0(%1) table @main.Named.descriptor:written 17\n"
           "    %20 = addov nsw i64 %13, %19\n"
           "    branchov %20, b3, b4\n"
           "b3:\n"
           "    %21 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%21, 22, 1, %13, %19)\n"
           "    unreachable\n"
           "b4:\n"
           "    %22 = load ptr %2 !table\n"
           "    %23 = mul i64 17, size_of ptr\n"
           "    %24 = ptradd %22, %23\n"
           "    %25 = load ptr %24 !entry\n"
           "    %26 = call i64 %25 via @main.fn.0(%2) table @main.Tile.descriptor:written 17\n"
           "    %27 = addov nsw i64 %20, %26\n"
           "    branchov %27, b5, b6\n"
           "b5:\n"
           "    %28 = addr @main.64\n"
           "    call void @anti_rt_check_failed(%28, 22, 1, %20, %26)\n"
           "    unreachable\n"
           "b6:\n"
           "    ret i64 %27\n"
           "}\n");
}

/* The printed lines of the program that start with prefix. */
static void print_lines(struct text *out, const struct ir_module *m,
                        const char *prefix)
{
    struct text all = {0};
    const char *line;

    ir_print(&all, m);
    for (line = text_cstr(&all); *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t length = (size_t)(end - line) + 1;
        if (strncmp(line, prefix, strlen(prefix)) == 0) {
            text_append_bytes(out, line, length);
        }
        line += length;
    }
    text_free(&all);
}

/* Run the passes over a program that reads the registry when reads is
   set, and compare the printed globals of the registry. */
static void registry(bool reads, bool reflect, bool bundled,
                     const char *expected)
{
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct text source = {0};
    struct whole_options options;

    text_append(&source, shapes);
    text_append(&source, "singleton class Only\n"
                         "{\n"
                         "    n: int = 1,\n"
                         "}\n");
    if (reads) {
        text_append(&source,
                    "extern fn anti_rt_reflect_new(name: ?*byte, length: int)"
                    " -> ?*Object;\n"
                    "fn make() -> ?*Object\n"
                    "{\n"
                    "    return anti_rt_reflect_new(\"Tile\".ptr, 4);\n"
                    "}\n");
    }
    open_program(&p);
    compile(&p, "main", text_cstr(&source), &p.ir);
    memset(&options, 0, sizeof options);
    options.reflect = reflect;
    options.bundled = bundled;
    CHECK(whole_program(&p.ir, &options, &errors));
    print_lines(&out, &p.ir, "global anti.rt.");
    print_lines(&out, &p.ir, "global anti_rt_registry");
    CHECK_STR(text_cstr(&out), expected);
    text_free(&errors);
    text_free(&out);
    text_free(&source);
    close_program(&p);
}

/* The registry lists every class that `reflect.new` may build. That is
   each complete class that is not a singleton, with its descriptor, the
   function that prepares an object and the path of its module. A program
   that never reads the registry gets none, and `--no-reflect` leaves it
   empty. A library with the runtime bundled holds the readers whatever it
   reads, and gets an empty one. */
static void writes_registry(void)
{
    registry(true, true, false,
             "global anti.rt.registry.0 size 5 align 1 bytes 6d 61 69 6e 00\n"
             "global anti.rt.registry.classes [2]anti.rt.Class { "
             "anti.rt.Class { @main.Square.descriptor:written, "
             "@main.Square.init:written, @anti.rt.registry.0, i64 4, i64 0 }, "
             "anti.rt.Class { @main.Tile.descriptor:written, "
             "@main.Tile.init:written, @anti.rt.registry.0, i64 4, i64 0 } }\n"
             "global anti_rt_registry anti.rt.Registry { i64 2, "
             "@anti.rt.registry.classes }\n");
    registry(true, false, false,
             "global anti_rt_registry anti.rt.Registry { i64 0, "
             "ptr 0 }\n");
    registry(false, true, false, "");
    registry(false, true, true,
             "global anti_rt_registry anti.rt.Registry { i64 0, "
             "ptr 0 }\n");
}

static const char board[] =
    "pub struct Spot\n"
    "{\n"
    "    x: int,\n"
    "    y: int,\n"
    "}\n"
    "pub singleton class Board\n"
    "{\n"
    "    pub mutable score: int = 0,\n"
    "    pub atomic hits: int = 0,\n"
    "    pub mutable spot: Spot = Spot { x: 0, y: 0 },\n"
    "}\n"
    "pub fn place()\n"
    "{\n"
    "    Board.get().spot.y = 1;\n"
    "}\n"
    "pub fn second() -> int\n"
    "{\n"
    "    let all = [Spot { x: 1, y: 2 }, Spot { x: 3, y: 4 }];\n"
    "    return all[1].y;\n"
    "}\n"
    "pub fn bump()\n"
    "{\n"
    "    Board.get().score = 1;\n"
    "}\n"
    "pub fn hit()\n"
    "{\n"
    "    Board.get().hits.add(1);\n"
    "}\n"
    "pub abstract class Task\n"
    "{\n"
    "    abstract fn run(self) -> int;\n"
    "}\n"
    "pub class Scoring inherits Task\n"
    "{\n"
    "    concrete fn run(self) -> int\n"
    "    {\n"
    "        return Board.get().score;\n"
    "    }\n"
    "}\n"
    "pub class Quiet inherits Task\n"
    "{\n"
    "    concrete fn run(self) -> int\n"
    "    {\n"
    "        return 0;\n"
    "    }\n"
    "}\n";

/* DESIGN: a `worker fn` may not reach a `mutable` field of a singleton,
   in any function it calls directly or through a table, in any module.
   The checker of each module walks its own functions. The pass sees
   what they call in the other modules and through the tables. */
static void checks_singletons(void)
{
    struct program p;
    struct text errors = {0};
    struct whole_options options;

    open_program(&p);
    load_library(&p, "board", board);
    compile(&p, "main",
            "import board;\n"
            "worker fn tally(part: []int) -> int\n"
            "{\n"
            "    board.bump();\n"
            "    return part.len;\n"
            "}\n"
            "worker fn spin(part: []int) -> int\n"
            "{\n"
            "    let s = board.Scoring { };\n"
            "    let t: *board.Task = &s;\n"
            "    return t.run() + part.len;\n"
            "}\n"
            "worker fn count(part: []int) -> int\n"
            "{\n"
            "    board.hit();\n"
            "    return part.len;\n"
            "}\n"
            "worker fn moves(part: []int) -> int\n"
            "{\n"
            "    board.place();\n"
            "    return part.len;\n"
            "}\n"
            "worker fn reads(part: []int) -> int\n"
            "{\n"
            "    return board.second() + part.len;\n"
            "}\n",
            &p.ir);
    memset(&options, 0, sizeof options);
    CHECK(!whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors),
              "`score` is `mutable` in singleton `Board` and `worker fn "
              "tally` reaches it\n"
              "`score` is `mutable` in singleton `Board` and `worker fn "
              "spin` reaches it\n"
              "`spot` is `mutable` in singleton `Board` and `worker fn "
              "moves` reaches it\n");
    text_free(&errors);
    close_program(&p);
}

/* The program keeps, per abstract class, the table slots that its calls
   can reach, as a bitmap with bit k for slot k. A call through a class
   reaches the slot in every abstract class at or below it, so a call
   through `*Object` marks every interface. A call in a function the
   entries never reach marks nothing. */
static void records_slots(void)
{
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct text source = {0};
    struct whole_options options;

    text_append(&source, shapes);
    text_append(&source,
                "fn calls(s: *Shape, n: *Named, o: *Object) -> int\n"
                "{\n"
                "    let t = o.to_text();\n"
                "    return s.area() + n.label() + t.len;\n"
                "}\n"
                "fn unused(s: *Shape) -> int\n"
                "{\n"
                "    return s.name();\n"
                "}\n"
                "fn main() -> int\n"
                "{\n"
                "    let t = Tile { };\n"
                "    return calls(&t, &t, &t);\n"
                "}\n");
    open_program(&p);
    compile(&p, "main", text_cstr(&source), &p.ir);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    CHECK(whole_program(&p.ir, &options, &errors));
    print_lines(&out, &p.ir, "global anti.rt.");
    print_lines(&out, &p.ir, "global anti_rt_slots");
    CHECK_STR(text_cstr(&out),
              "global anti.rt.slots.0 size 3 align 1 bytes 04 00 02\n"
              "global anti.rt.slots.1 size 3 align 1 bytes 04 00 02\n"
              "global anti.rt.slots.list [2]anti.rt.Slots { "
              "anti.rt.Slots { @main.Shape.descriptor:written, i64 18, "
              "@anti.rt.slots.0 }, "
              "anti.rt.Slots { @main.Named.descriptor:written, i64 18, "
              "@anti.rt.slots.1 } }\n"
              "global anti_rt_slots anti.rt.SlotTable { i64 2, "
              "@anti.rt.slots.list, i64 0 }\n");
    text_free(&errors);
    text_free(&out);
    text_free(&source);
    close_program(&p);
}

/* The part of anti.reflect that the trampolines read: the value, its
   kinds and the call into the runtime. */
static const char reflect_module[] =
    "pub enum ValueKind: u8 { None, Int, Uint, Float, Bool, Char, Str, Ptr }\n"
    "pub union Payload\n"
    "{\n"
    "    i: int,\n"
    "    u: uint,\n"
    "    f: f64,\n"
    "    b: bool,\n"
    "    c: char,\n"
    "    s: str,\n"
    "    p: *byte,\n"
    "}\n"
    "pub struct Value\n"
    "{\n"
    "    kind: ValueKind,\n"
    "    data: Payload,\n"
    "}\n"
    "extern fn anti_rt_reflect_call(object: ?*Object, index: int,\n"
    "    args: ?*Value, count: int, result: ?*Value) -> int;\n"
    "pub fn call(object: *Object, index: int, args: []Value,\n"
    "    result: *Value) -> int\n"
    "{\n"
    "    return anti_rt_reflect_call(object, index, args.ptr, args.len,\n"
    "        result);\n"
    "}\n";

/* Run the passes over a program that calls through reflection when calls
   is set, and print what the passes wrote under prefix. */
static void reflect_calls(bool calls, bool reflect, const char *prefix,
                          const char *expected)
{
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct text source = {0};
    struct whole_options options;

    open_program(&p);
    load_library(&p, "anti.reflect", reflect_module);
    text_append(&source, "import anti.reflect;\n");
    text_append(&source, shapes);
    text_append(&source, "fn main() -> int\n"
                         "{\n"
                         "    let t = alloc Tile { };\n");
    if (calls) {
        text_append(&source,
                    "    let v = reflect.Value { kind: reflect.ValueKind.None,"
                    " data: reflect.Payload { i: 0 } };\n"
                    "    let no_args = []reflect.Value { ptr: none, len: 0 };\n"
                    "    reflect.call(t, 7, no_args, &v);\n");
    }
    text_append(&source, "    return 0;\n"
                         "}\n");
    /* `--no-reflect` drops the function lists where lowering writes
       them, and the pass then finds none. */
    compile_with(&p, "main", text_cstr(&source), &p.ir,
                 reflect ? 0 : LOWER_NO_REFLECT);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.reflect = reflect;
    CHECK(whole_program(&p.ir, &options, &errors));
    print_lines(&out, &p.ir, prefix);
    CHECK_STR(text_cstr(&out), expected);
    text_free(&errors);
    text_free(&out);
    text_free(&source);
    close_program(&p);
}

/* DESIGN: a program that calls through reflection gets one trampoline per
   signature that its function lists name. A table maps the text of each
   signature to its trampoline. A program that never calls gets none.
   `--no-reflect` drops the function lists and leaves the table empty. */
static void writes_trampolines(void)
{
    reflect_calls(true, true, "fn anti.rt.trampoline.",
                  "fn anti.rt.trampoline.str(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.bool.ptr(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.u64(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.void.ptr(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.void(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.void.str(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.void.str.ptr(%0: ptr, %1: ptr, "
                  "%2: ptr, %3: i64, %4: ptr) -> i8 {\n"
                  "fn anti.rt.trampoline.i64(%0: ptr, %1: ptr, %2: ptr, "
                  "%3: i64, %4: ptr) -> i8 {\n");
    reflect_calls(true, true, "global anti_rt_trampolines",
                  "global anti_rt_trampolines anti.rt.Trampolines "
                  "{ i64 8, @anti.rt.trampolines.list }\n");
    reflect_calls(false, true, "global anti_rt_trampolines", "");
    reflect_calls(true, false, "global anti_rt_trampolines",
                  "global anti_rt_trampolines anti.rt.Trampolines "
                  "{ i64 0, ptr 0 }\n");
}

/* The trampolines that the pass writes pass the verifier of the IR, as
   every function that lowering writes does: a comparison gives an i8,
   and a branch tests one. The optimizer and `--dump-opt` read the IR
   after the pass. The signatures of Gear hold a number, a text and an
   enum, whose trampoline checks the values it declares. */
static void trampolines_pass_the_verifier(void)
{
    static const char gears[] =
        "import anti.reflect;\n"
        "pub enum Speed: u8 { Off, Low = 4, High = 9 }\n"
        "pub class Gear\n"
        "{\n"
        "    pub fn level(self, s: Speed) -> int\n"
        "    {\n"
        "        return s as int;\n"
        "    }\n"
        "    pub fn named(self, s: str) -> str\n"
        "    {\n"
        "        return s;\n"
        "    }\n"
        "}\n"
        "fn main() -> int\n"
        "{\n"
        "    let g = alloc Gear { };\n"
        "    let v = reflect.Value { kind: reflect.ValueKind.None,"
        " data: reflect.Payload { i: 0 } };\n"
        "    let no_args = []reflect.Value { ptr: none, len: 0 };\n"
        "    reflect.call(g, 16, no_args, &v);\n"
        "    return 0;\n"
        "}\n";
    struct program p;
    struct text errors = {0};
    struct whole_options options;

    open_program(&p);
    load_library(&p, "anti.reflect", reflect_module);
    compile(&p, "main", gears, &p.ir);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.reflect = true;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK(ir_verify(&p.ir, &errors));
    CHECK_STR(text_cstr(&errors), "");
    text_free(&errors);
    close_program(&p);
}

/* DESIGN: a call through reflection may reach any slot of any interface,
   because it takes the slot at run time. The bitmaps hold the slots the
   program's own calls reach, and the flag `reflect` of the table says
   that reflection may reach the rest. The loader then fills such a slot
   with a stub rather than refusing the library. */
static void reflection_marks_the_table(void)
{
    reflect_calls(true, true, "global anti_rt_slots",
                  "global anti_rt_slots anti.rt.SlotTable { i64 0, "
                  "ptr 0, i64 1 }\n");
    reflect_calls(false, true, "global anti_rt_slots",
                  "global anti_rt_slots anti.rt.SlotTable { i64 0, "
                  "ptr 0, i64 0 }\n");
}

/* The ways a library file can damage the interface a plugin provides.
   The plugin copies the chain of the interface into its own image. It
   reads the length, the source, the size and the version from the
   descriptor. */
enum damage {
    INTACT,
    CHAIN_TOO_LONG,         /* the length passes the items of the chain. */
    CHAIN_NOT_ADDRESS,      /* the chain is an integer, no global. */
    CHAIN_NO_VALUE,         /* the chain names a global of bytes. */
    CHAIN_ITEM_ADDRESS,     /* a hash of the chain is an address. */
    SIZE_FLOAT,             /* the size of the interface is a float. */
    FIELDS_ADDRESS,         /* the field count is an address. */
    VERSION_TOO_LONG,       /* the version length passes its bytes. */
    CHAIN_EMPTY,            /* the length of the chain is zero. */
    LENGTH_FLOAT,           /* the length of the chain is a float. */
    VERSIONS_INTEGER,       /* the record of the versions is an integer. */
    VERSION_INTEGER,        /* the version of the package is no text. */
    NO_INIT,                /* the class that provides has no init. */
    VERSION_LENGTH_FLOAT,   /* the length of the version is a float. */
    VERSION_NO_BYTES,       /* the text of the version has no bytes. */
    RECORD_SHORT,           /* the record of the versions lacks a length. */
    CHAIN_SCALAR,           /* the chain is one integer, no array. */
    DESCRIPTOR_SHORT        /* the descriptor ends before its size. */
};

/* The global named name that holds a constant. */
static struct ir_global *value_named(const struct ir_module *m,
                                     const char *name)
{
    size_t i;

    for (i = 0; i < m->global_count; i++) {
        if (m->globals[i]->value != NULL &&
            strcmp(m->globals[i]->name, name) == 0) {
            return m->globals[i];
        }
    }
    check_failures++;
    fprintf(stderr, "no global %s with a value\n", name);
    return NULL;
}

/* The first global that holds bytes and no constant. The reader bounds
   every address of a library file, so a damaged chain still names a
   global of the program. */
static uint32_t bytes_global(const struct ir_module *m)
{
    size_t i;

    for (i = 0; i < m->global_count; i++) {
        if (m->globals[i]->value == NULL) {
            return (uint32_t)i;
        }
    }
    check_failures++;
    fprintf(stderr, "no global of bytes\n");
    return 0;
}

/* Build a plugin that provides the interface of a library, with the
   descriptor of the interface damaged as damage says. A damaged one
   is reported and read no further. */
static void provides_from_library(enum damage damage)
{
    static const char greet[] =
        "pub abstract class Greeter\n"
        "{\n"
        "    pub abstract fn words(self) -> int;\n"
        "}\n";
    static const char fancy[] =
        "import greet;\n"
        "\n"
        "provides greet.Greeter as Fancy;\n"
        "\n"
        "pub class Fancy\n"
        "{\n"
        "    implements g: greet.Greeter,\n"
        "\n"
        "    pub concrete fn words(self) -> int\n"
        "    {\n"
        "        return 1;\n"
        "    }\n"
        "}\n";
    struct program p;
    struct text errors = {0};
    struct whole_options options;
    struct ir_global *versions;
    struct ir_global *descriptor;
    struct ir_const *record;
    struct ir_const *chain;
    const char *expected;
    size_t i;
    bool ok;

    open_program(&p);
    load_library(&p, "greet", greet);
    compile(&p, "fancy", fancy, &p.ir);
    versions = value_named(&p.ir, "Greeter.versions:written");
    descriptor = value_named(&p.ir, "Greeter.descriptor:written");
    if (versions == NULL || descriptor == NULL) {
        close_program(&p);
        return;
    }
    record = versions->value;
    chain = p.ir.globals[record->items[0].global]->value;
    switch (damage) {
    case INTACT:
        break;
    case CHAIN_TOO_LONG:
        record->items[1].integer = 1000;
        break;
    case CHAIN_NOT_ADDRESS:
        record->items[0].kind = IR_CONST_INT;
        break;
    case CHAIN_NO_VALUE:
        record->items[0].global = bytes_global(&p.ir);
        break;
    case CHAIN_ITEM_ADDRESS:
        chain->items[1].kind = IR_CONST_ADDR;
        break;
    case SIZE_FLOAT:
        descriptor->value->items[3].kind = IR_CONST_FLOAT;
        break;
    case FIELDS_ADDRESS:
        descriptor->value->items[6].kind = IR_CONST_ADDR;
        break;
    case VERSION_TOO_LONG:
        descriptor->value->items[13].integer = 1000;
        break;
    case CHAIN_EMPTY:
        record->items[1].integer = 0;
        break;
    case LENGTH_FLOAT:
        record->items[1].kind = IR_CONST_FLOAT;
        break;
    case VERSIONS_INTEGER:
        descriptor->value->items[RT_DESCRIPTOR_VERSIONS].kind = IR_CONST_INT;
        break;
    case VERSION_INTEGER:
        descriptor->value->items[RT_DESCRIPTOR_VERSION].kind = IR_CONST_INT;
        break;
    case VERSION_LENGTH_FLOAT:
        descriptor->value->items[RT_DESCRIPTOR_VERSION_LENGTH].kind =
            IR_CONST_FLOAT;
        break;
    case VERSION_NO_BYTES:
        p.ir.globals[descriptor->value->items[RT_DESCRIPTOR_VERSION].global]
            ->bytes = NULL;
        break;
    case RECORD_SHORT:
        record->item_count = RT_VERSIONS_CHAIN_LENGTH;
        break;
    case CHAIN_SCALAR:
        chain->kind = IR_CONST_INT;
        break;
    case DESCRIPTOR_SHORT:
        descriptor->value->item_count = RT_DESCRIPTOR_SIZE;
        break;
    case NO_INIT:
        for (i = 0; i < p.ir.class_count; i++) {
            if (strcmp(p.ir.classes[i]->name, "Fancy") == 0) {
                p.ir.classes[i]->init = IR_NO_INDEX;
            }
        }
        break;
    }
    memset(&options, 0, sizeof options);
    options.entry = "fancy";
    options.library = true;
    options.plugin = true;
    ok = whole_program(&p.ir, &options, &errors);
    CHECK(ok == (damage == INTACT));
    switch (damage) {
    case INTACT:
        expected = "";
        break;
    case VERSIONS_INTEGER:
    case VERSION_INTEGER:
    case VERSION_NO_BYTES:
    case RECORD_SHORT:
    case DESCRIPTOR_SHORT:
        expected = "`fancy.Fancy` provides `greet.Greeter`, and this build "
                   "reads no version of it\n"
                   "a plugin has at least one `provides` line\n";
        break;
    case NO_INIT:
        expected = "`fancy.Fancy` provides `greet.Greeter` and is no such "
                   "interface\n"
                   "a plugin has at least one `provides` line\n";
        break;
    default:
        expected = "`fancy.Fancy` provides `greet.Greeter`, and the "
                   "library file that describes it is damaged\n"
                   "a plugin has at least one `provides` line\n";
        break;
    }
    CHECK_STR(text_cstr(&errors), expected);
    text_free(&errors);
    close_program(&p);
}

static void checks_provided_interfaces(void)
{
    provides_from_library(INTACT);
    provides_from_library(CHAIN_TOO_LONG);
    provides_from_library(CHAIN_NOT_ADDRESS);
    provides_from_library(CHAIN_NO_VALUE);
    provides_from_library(CHAIN_ITEM_ADDRESS);
    provides_from_library(SIZE_FLOAT);
    provides_from_library(FIELDS_ADDRESS);
    provides_from_library(VERSION_TOO_LONG);
    provides_from_library(CHAIN_EMPTY);
    provides_from_library(LENGTH_FLOAT);
    provides_from_library(VERSIONS_INTEGER);
    provides_from_library(VERSION_INTEGER);
    provides_from_library(NO_INIT);
    provides_from_library(VERSION_LENGTH_FLOAT);
    provides_from_library(VERSION_NO_BYTES);
    provides_from_library(RECORD_SHORT);
    provides_from_library(CHAIN_SCALAR);
    provides_from_library(DESCRIPTOR_SHORT);
}

/* Whether the program holds a global of that name without a module. */
static bool has_runtime_global(const struct ir_module *m, const char *name)
{
    size_t i;

    for (i = 0; i < m->global_count; i++) {
        if (m->globals[i]->module == NULL &&
            strcmp(m->globals[i]->name, name) == 0) {
            return true;
        }
    }
    return false;
}

/* Whether the program holds a function of that module and name. */
static bool has_function(const struct ir_module *m, const char *module,
                         const char *name)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        const struct ir_function *f = m->functions[i];
        if (((module == NULL && f->module == NULL) ||
             (module != NULL && f->module != NULL &&
              strcmp(f->module, module) == 0)) &&
            strcmp(f->name, name) == 0) {
            return true;
        }
    }
    return false;
}

/* A function of module, made in unit, that calls the runtime's reader
   of the registry. */
static struct ir_function *reads_registry_in(struct ir_module *m,
                                             const char *module,
                                             const char *name,
                                             const char *unit)
{
    struct ir_function *reader =
        ir_extern_add(m, "anti_rt_reflect_new", IR_PTR, false);
    struct ir_function *f = ir_function_add(m, module, name, IR_PTR,
                                            IR_NO_AGG);
    struct ir_block *b = ir_block_add(f);
    struct ir_operand args[2];
    uint32_t v;

    f->unit = unit;
    args[0] = ir_int_op(IR_PTR, 0);
    args[1] = ir_int_op(IR_I64, 0);
    v = ir_call(f, b, IR_PTR, ir_func_op(reader), args, 2);
    ir_ret(f, b, IR_PTR, ir_temp_op(f, v));
    return f;
}

/* The pass over the whole program and the optimizer agree on what the
   program reaches. Module main names the datum `lib.hook` through a
   declaration of its own, beside the definition that lib wrote, and
   only that definition names the function that reads the registry. The
   optimizer keeps the function, so the pass writes the registry. */
static void reach_follows_declarations(void)
{
    static const uint8_t zero[8];
    struct arena arena = {0};
    struct ir_module m;
    struct ir_function *helper;
    struct ir_function *main_fn;
    struct ir_global *definition;
    struct ir_global *declaration;
    struct ir_block *b;
    struct whole_options options;
    struct text errors = {0};

    ir_module_init(&m, &arena, "main");
    helper = reads_registry_in(&m, "lib", "helper", NULL);
    definition = ir_global_add(&m, "lib", "hook", zero, 8, 8);
    ir_global_reloc_fn(&m, definition, 0, helper->index);
    declaration = ir_global_add(&m, "lib", "hook", NULL, 0, 8);
    declaration->is_extern = true;
    main_fn = ir_function_add(&m, "main", "main", IR_PTR, IR_NO_AGG);
    b = ir_block_add(main_fn);
    ir_ret(main_fn, b, IR_PTR, ir_global_op(declaration));
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.release = true;
    CHECK(whole_program(&m, &options, &errors));
    CHECK(has_runtime_global(&m, "anti_rt_registry"));
    optimize_program(&m, "main");
    CHECK(has_function(&m, "lib", "helper"));
    text_free(&errors);
    ir_module_free(&m);
    arena_free(&arena);
}

/* A library without main has every function of its unit as an entry,
   a copy of a generic made in that unit included, whose module is the
   generic's. The optimizer keeps the copy, so the pass writes the
   registry it reads. */
static void reach_takes_the_unit(void)
{
    struct arena arena = {0};
    struct ir_module m;
    struct whole_options options;
    struct text errors = {0};

    ir_module_init(&m, &arena, "lib");
    reads_registry_in(&m, "anti.collection.list", "List<int>.make", "lib");
    memset(&options, 0, sizeof options);
    options.entry = "lib";
    options.release = true;
    options.library = true;
    CHECK(whole_program(&m, &options, &errors));
    CHECK(has_runtime_global(&m, "anti_rt_registry"));
    optimize_program(&m, "lib");
    CHECK(has_function(&m, "anti.collection.list", "List<int>.make"));
    text_free(&errors);
    ir_module_free(&m);
    arena_free(&arena);
}

/* The index of the function of module main named name. */
static uint32_t function_index(const struct ir_module *m, const char *name)
{
    size_t i;

    for (i = 0; i < m->function_count; i++) {
        const struct ir_function *f = m->functions[i];
        if (f->module != NULL && strcmp(f->module, "main") == 0 &&
            strcmp(f->name, name) == 0) {
            return (uint32_t)i;
        }
    }
    check_failures++;
    fprintf(stderr, "no function main.%s\n", name);
    return 0;
}

/* DESIGN: a release build keeps one of each set of copies whose code is
   identical. The two copies of `width` differ in their type argument
   alone, a pointer each, and the length of the array of Pack is a
   product of two symbolic values. Every reference to the second copy
   then names the first, the address a global holds among them, which
   only a library file written by hand gives the IR before the back end
   lays it out. */
static void merges_copies(void)
{
    static const uint8_t zero[8];
    struct program p;
    struct text errors = {0};
    struct whole_options options;
    struct ir_global *hook;
    uint32_t first;
    uint32_t second;

    open_program(&p);
    /* antic compiles the copies of every build that dumps no types. */
    p.front.compile_copies = true;
    compile(&p, "main",
            "struct Pack<T>\n"
            "{\n"
            "    items: [size_of(T) * 2]u8,\n"
            "}\n"
            "fn width<T>(p: ?*Pack<T>) -> int\n"
            "{\n"
            "    return size_of(Pack<T>);\n"
            "}\n"
            "fn main() -> int\n"
            "{\n"
            "    return width<*int>(none) + width<*u8>(none);\n"
            "}\n",
            &p.ir);
    first = function_index(&p.ir, "width<*int>");
    second = function_index(&p.ir, "width<*byte>");
    hook = ir_global_add(&p.ir, "main", "hook", zero, 8, 8);
    ir_global_reloc_fn(&p.ir, hook, 0, second);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.release = true;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    CHECK(hook->reloc_count == 1 && hook->relocs[0].fn &&
          hook->relocs[0].global == first);
    text_free(&errors);
    close_program(&p);
}

/* DESIGN of merge_copies: two copies merge when their code is identical
   in every part. Each way below makes the second copy of `width`, or a
   global it names, differ from the first in one part, which a library
   file written by hand may give the IR. The copies then stay apart. */
enum unlike {
    UNLIKE_SYM_KIND,
    UNLIKE_SYM_TYPE,
    UNLIKE_SYM_OP,
    UNLIKE_AGG_SIMD,
    UNLIKE_FIELD_EXT,
    UNLIKE_VARIADIC,
    UNLIKE_PARAM_TEMP,
    UNLIKE_BLOCK_FAIL,
    UNLIKE_INST_TYPE,
    UNLIKE_INST_RESULT,
    UNLIKE_OPERAND_TYPE,
    UNLIKE_GLOBAL_VALUE,
    UNLIKE_FIRST_RELOC,
    UNLIKE_SECOND_RELOC,
    UNLIKE_FIRST_MUTABLE,
    UNLIKE_SECOND_MUTABLE,
    UNLIKE_FIRST_EXPORTED,
    UNLIKE_SECOND_EXPORTED,
    UNLIKE_FIRST_EXTERN,
    UNLIKE_SECOND_EXTERN,
    UNLIKE_ALIGN,
    /* The ways that keep the copies alike: two records of one symbolic
       value, two globals of the same bytes and two globals of none. */
    LIKE_SYM_RECORDS,
    LIKE_GLOBALS,
    LIKE_EMPTY_GLOBALS
};

/* The source of merges_copies, whose two copies of `width` merge. */
static const char packs[] =
    "struct Pack<T>\n"
    "{\n"
    "    items: [size_of(T) * 2]u8,\n"
    "}\n"
    "fn width<T>(p: ?*Pack<T>) -> int\n"
    "{\n"
    "    return size_of(Pack<T>);\n"
    "}\n"
    "fn main() -> int\n"
    "{\n"
    "    return width<*int>(none) + width<*u8>(none);\n"
    "}\n";

/* The aggregate named name. */
static struct ir_aggtype *agg_named(struct ir_module *m, const char *name)
{
    size_t i;

    for (i = 0; i < m->agg_count; i++) {
        if (strcmp(m->aggs[i]->name, name) == 0) {
            return m->aggs[i];
        }
    }
    check_failures++;
    fprintf(stderr, "no aggregate %s\n", name);
    return m->aggs[0];
}

/* The value `size_of(Pack<*byte>)` that the second copy returns, the
   one symbolic value it names. */
static struct ir_sym *returned_sym(struct ir_module *m, uint32_t second)
{
    const struct ir_inst *ret = &m->functions[second]->blocks[0]->insts[0];

    CHECK(ret->a.kind == IR_SYM && ret->a.as.index < m->sym_count);
    return &m->syms[ret->a.as.index];
}

/* Both copies return the address of a global of their own, of size
   bytes, in place of the size of Pack. */
static void name_globals(struct ir_module *m, uint32_t first, uint32_t second,
                         uint64_t size, struct ir_global **globals)
{
    static const uint8_t zero[8];

    globals[0] = ir_global_add(m, "main", "ga", zero, size, 8);
    globals[1] = ir_global_add(m, "main", "gb", zero, size, 8);
    m->functions[first]->blocks[0]->insts[0].a = ir_global_op(globals[0]);
    m->functions[second]->blocks[0]->insts[0].a = ir_global_op(globals[1]);
}

/* Make the copies of `width` differ, or stay alike, by way. */
static void make_unlike(struct program *p, uint32_t first, uint32_t second,
                        enum unlike way)
{
    struct ir_module *m = &p->ir;
    struct ir_function *g = m->functions[second];
    struct ir_global *globals[2] = {NULL, NULL};
    struct ir_const *none;
    uint32_t length;

    if (way >= UNLIKE_GLOBAL_VALUE && way != LIKE_SYM_RECORDS) {
        name_globals(m, first, second, way == LIKE_EMPTY_GLOBALS ? 0 : 8,
                     globals);
    }
    switch (way) {
    case UNLIKE_SYM_KIND:
        returned_sym(m, second)->kind = IR_SYM_INT;
        break;
    case UNLIKE_SYM_TYPE:
        returned_sym(m, second)->type = IR_I32;
        break;
    case UNLIKE_SYM_OP:
        /* The length of the array of Pack<*byte> as the sum of the
           operands of the product that the other array names. */
        length = agg_named(m, "[size_of(T) * 2]byte")->length;
        m->syms[length] =
            m->syms[agg_named(m, "[size_of(*int) * 2]byte")->length];
        m->syms[length].op = IR_ADD;
        agg_named(m, "[size_of(*byte) * 2]byte")->length = length;
        break;
    case UNLIKE_AGG_SIMD:
        agg_named(m, "main.Pack<*byte>")->simd = true;
        break;
    case UNLIKE_FIELD_EXT:
        agg_named(m, "main.Pack<*byte>")->fields[0].ext = IR_EXT_SIGN;
        break;
    case UNLIKE_VARIADIC:
        g->variadic = true;
        break;
    case UNLIKE_PARAM_TEMP:
        g->params[0].temp++;
        break;
    case UNLIKE_BLOCK_FAIL:
        g->blocks[0]->fail = IR_FAIL_CHECK;
        break;
    case UNLIKE_INST_TYPE:
        g->blocks[0]->insts[0].type = IR_I32;
        break;
    case UNLIKE_INST_RESULT:
        g->blocks[0]->insts[0].result = 0;
        break;
    case UNLIKE_OPERAND_TYPE:
        g->blocks[0]->insts[0].a.type = IR_I32;
        break;
    case UNLIKE_GLOBAL_VALUE:
        none = arena_alloc(&p->front.arena, sizeof *none);
        memset(none, 0, sizeof *none);
        none->kind = IR_CONST_NONE;
        none->scalar = IR_I64;
        globals[1]->value = none;
        break;
    case UNLIKE_FIRST_RELOC:
        ir_global_reloc(m, globals[0], 0, globals[1]->index);
        break;
    case UNLIKE_SECOND_RELOC:
        ir_global_reloc(m, globals[1], 0, globals[0]->index);
        break;
    case UNLIKE_FIRST_MUTABLE:
        globals[0]->mutable = true;
        break;
    case UNLIKE_SECOND_MUTABLE:
        globals[1]->mutable = true;
        break;
    case UNLIKE_FIRST_EXPORTED:
        globals[0]->exported = true;
        break;
    case UNLIKE_SECOND_EXPORTED:
        globals[1]->exported = true;
        break;
    case UNLIKE_FIRST_EXTERN:
        globals[0]->is_extern = true;
        break;
    case UNLIKE_SECOND_EXTERN:
        globals[1]->is_extern = true;
        break;
    case UNLIKE_ALIGN:
        globals[1]->align = 16;
        break;
    case LIKE_SYM_RECORDS:
        /* The length of the array of Pack<*byte> as a second record of
           the product that the array of Pack<*int> names. The record of
           the generic's own array becomes that copy. */
        length = agg_named(m, "[size_of(T) * 2]byte")->length;
        m->syms[length] =
            m->syms[agg_named(m, "[size_of(*int) * 2]byte")->length];
        agg_named(m, "[size_of(*byte) * 2]byte")->length = length;
        break;
    case LIKE_GLOBALS:
    case LIKE_EMPTY_GLOBALS:
        break;
    }
}

/* Whether the copies of `width` merge once they differ by way. A data
   address beside the function address in hook stays as it is. */
static bool copies_merge(enum unlike way)
{
    static const uint8_t zero[16];
    struct program p;
    struct text errors = {0};
    struct whole_options options;
    struct ir_global *hook;
    uint32_t first;
    uint32_t second;
    bool merged;

    open_program(&p);
    p.front.compile_copies = true;
    compile(&p, "main", packs, &p.ir);
    first = function_index(&p.ir, "width<*int>");
    second = function_index(&p.ir, "width<*byte>");
    hook = ir_global_add(&p.ir, "main", "hook", zero, 16, 8);
    ir_global_reloc_fn(&p.ir, hook, 0, second);
    ir_global_reloc(&p.ir, hook, 8, hook->index);
    make_unlike(&p, first, second, way);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.release = true;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    CHECK(hook->reloc_count == 2 && hook->relocs[0].fn &&
          !hook->relocs[1].fn && hook->relocs[1].global == hook->index);
    merged = hook->relocs[0].global == first;
    CHECK(merged || hook->relocs[0].global == second);
    text_free(&errors);
    close_program(&p);
    return merged;
}

static void keeps_unlike_copies(void)
{
    int way;

    for (way = UNLIKE_SYM_KIND; way <= LIKE_EMPTY_GLOBALS; way++) {
        bool merged = copies_merge((enum unlike)way);
        if (merged != (way >= LIKE_SYM_RECORDS)) {
            check_failures++;
            fprintf(stderr, "way %d of enum unlike: merged %d\n", way,
                    (int)merged);
        }
    }
}

/* Rewrite the text of the global whose bytes are from, with its NUL, to
   to, which has the same length. */
static void rewrite_text(struct ir_module *m, const char *from,
                         const char *to)
{
    size_t length = strlen(from) + 1;
    size_t i;

    for (i = 0; i < m->global_count; i++) {
        struct ir_global *g = m->globals[i];
        if (g->bytes != NULL && g->size == length &&
            memcmp(g->bytes, from, length) == 0) {
            memcpy(g->bytes, to, length);
            return;
        }
    }
    check_failures++;
    fprintf(stderr, "no global holds the text %s\n", from);
}

/* How damaged_signature damages the record of `odd` of the class Odd, or
   the descriptor of Odd, before the pass. */
enum signature_damage {
    SIGNATURE_INTACT,
    SIGNATURE_NO_BYTES,     /* the text of the signature has no bytes. */
    SIGNATURE_EMPTY,        /* the text of the signature is empty. */
    SIGNATURE_NO_NUL,       /* the text of the signature ends in no NUL. */
    SIGNATURE_RECORD_SCALAR, /* the record of the function is an integer. */
    SIGNATURE_RECORD_SHORT, /* the record of the function lacks the text. */
    SIGNATURE_NOT_ADDRESS,  /* the text of the signature is an integer. */
    FUNCTIONS_NOT_ADDRESS,  /* the function list of Odd is an integer. */
    FUNCTIONS_SHORT         /* the descriptor of Odd lacks its list. */
};

/* The record of the public function of Odd whose signature is text, in
   the function list of its descriptor. */
static struct ir_const *odd_record(struct ir_module *m, const char *text)
{
    size_t i;
    size_t k;

    for (i = 0; i < m->class_count; i++) {
        const struct ir_class *c = m->classes[i];
        struct ir_const *list;
        if (strcmp(c->name, "Odd") != 0) {
            continue;
        }
        list = m->globals[m->globals[c->descriptor]
                              ->value->items[RT_DESCRIPTOR_FUNCTIONS]
                              .global]
                   ->value;
        for (k = 0; k < list->item_count; k++) {
            struct ir_global *g =
                m->globals[list->items[k].items[RT_FUNCTION_SIGNATURE].global];
            if (g->bytes != NULL && strcmp((const char *)g->bytes, text) == 0) {
                return &list->items[k];
            }
        }
    }
    check_failures++;
    fprintf(stderr, "no record of Odd with the signature %s\n", text);
    return NULL;
}

/* The function list of a descriptor may come from a library file written
   by hand, so a record or a text that the pass cannot read names no
   signature, and the pass writes no trampoline for it. The signature of
   `odd` is the one no other function of the program has. */
static void damaged_signature(enum signature_damage damage)
{
    static const char odd[] =
        "import anti.reflect;\n"
        "pub class Odd\n"
        "{\n"
        "    pub fn odd(self, a: f32, b: f32) -> f64\n"
        "    {\n"
        "        return (a + b) as f64;\n"
        "    }\n"
        "}\n"
        "fn main() -> int\n"
        "{\n"
        "    let o = alloc Odd { };\n"
        "    let v = reflect.Value { kind: reflect.ValueKind.None,"
        " data: reflect.Payload { i: 0 } };\n"
        "    let no_args = []reflect.Value { ptr: none, len: 0 };\n"
        "    reflect.call(o, 16, no_args, &v);\n"
        "    return 0;\n"
        "}\n";
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct whole_options options;
    struct ir_const *record;
    struct ir_global *text;
    struct ir_const *descriptor = NULL;
    size_t i;

    open_program(&p);
    load_library(&p, "anti.reflect", reflect_module);
    compile(&p, "main", odd, &p.ir);
    record = odd_record(&p.ir, "f64.f32.f32");
    for (i = 0; i < p.ir.class_count; i++) {
        if (strcmp(p.ir.classes[i]->name, "Odd") == 0) {
            descriptor = p.ir.globals[p.ir.classes[i]->descriptor]->value;
        }
    }
    if (record == NULL || descriptor == NULL) {
        close_program(&p);
        return;
    }
    text = p.ir.globals[record->items[RT_FUNCTION_SIGNATURE].global];
    switch (damage) {
    case SIGNATURE_INTACT:
        break;
    case SIGNATURE_NO_BYTES:
        text->bytes = NULL;
        text->size = 0;
        break;
    case SIGNATURE_EMPTY:
        text->size = 0;
        break;
    case SIGNATURE_NO_NUL:
        text->bytes[text->size - 1] = 'x';
        break;
    case SIGNATURE_RECORD_SCALAR:
        record->kind = IR_CONST_INT;
        break;
    case SIGNATURE_RECORD_SHORT:
        record->item_count = RT_FUNCTION_SIGNATURE;
        break;
    case SIGNATURE_NOT_ADDRESS:
        record->items[RT_FUNCTION_SIGNATURE].kind = IR_CONST_INT;
        break;
    case FUNCTIONS_NOT_ADDRESS:
        descriptor->items[RT_DESCRIPTOR_FUNCTIONS].kind = IR_CONST_INT;
        break;
    case FUNCTIONS_SHORT:
        descriptor->item_count = RT_DESCRIPTOR_FUNCTIONS;
        break;
    }
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.reflect = true;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    print_lines(&out, &p.ir, "fn anti.rt.trampoline.f64");
    CHECK_STR(text_cstr(&out),
              damage == SIGNATURE_INTACT
                  ? "fn anti.rt.trampoline.f64.f32.f32(%0: ptr, %1: ptr, "
                    "%2: ptr, %3: i64, %4: ptr) -> i8 {\n"
                  : "");
    text_free(&errors);
    text_free(&out);
    close_program(&p);
}

static void skips_damaged_signatures(void)
{
    damaged_signature(SIGNATURE_INTACT);
    damaged_signature(SIGNATURE_NO_BYTES);
    damaged_signature(SIGNATURE_EMPTY);
    damaged_signature(SIGNATURE_NO_NUL);
    damaged_signature(SIGNATURE_RECORD_SCALAR);
    damaged_signature(SIGNATURE_RECORD_SHORT);
    damaged_signature(SIGNATURE_NOT_ADDRESS);
    damaged_signature(FUNCTIONS_NOT_ADDRESS);
    damaged_signature(FUNCTIONS_SHORT);
}

/* DESIGN: a signature that a reflect.Value cannot carry has no text, and
   reflect.call refuses its function. The pass writes no trampoline for a
   text that names more than the result and 63 parameters, or a name that
   no Value carries. Lowering writes no such text, and a library file
   written by hand does, which the two texts rewritten here stand for:
   `i9` is no name, and `void` names no parameter. The functions of
   `Object` keep their trampolines, and those of Odd get none. */
static void skips_signatures(void)
{
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct text source = {0};
    struct whole_options options;
    size_t i;

    text_append(&source, "import anti.reflect;\n"
                         "struct Pair\n"
                         "{\n"
                         "    a: int,\n"
                         "}\n"
                         "pub class Odd\n"
                         "{\n"
                         "    pub fn take(self, p: Pair) -> int\n"
                         "    {\n"
                         "        return p.a;\n"
                         "    }\n"
                         "    pub fn pick(self, a: f32, b: u16) -> i8\n"
                         "    {\n"
                         "        return 1;\n"
                         "    }\n"
                         "    pub fn mark(self, a: u32, b: i16) -> u8\n"
                         "    {\n"
                         "        return 2;\n"
                         "    }\n"
                         "    pub fn wide(self");
    for (i = 0; i < 64; i++) {
        text_appendf(&source, ", a%zu: int", i);
    }
    text_append(&source, ") -> int\n"
                         "    {\n"
                         "        return a0;\n"
                         "    }\n"
                         "}\n"
                         "fn main() -> int\n"
                         "{\n"
                         "    let t = alloc Odd { };\n"
                         "    let v = reflect.Value { kind: "
                         "reflect.ValueKind.None, data: reflect.Payload "
                         "{ i: 0 } };\n"
                         "    let no_args = []reflect.Value { ptr: none, "
                         "len: 0 };\n"
                         "    reflect.call(t, 7, no_args, &v);\n"
                         "    return 0;\n"
                         "}\n");
    open_program(&p);
    load_library(&p, "anti.reflect", reflect_module);
    compile(&p, "main", text_cstr(&source), &p.ir);
    rewrite_text(&p.ir, "i8.f32.u16", "i9.f32.u16");
    rewrite_text(&p.ir, "u8.u32.i16", "u8.void.i1");
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.reflect = true;
    CHECK(whole_program(&p.ir, &options, &errors));
    print_lines(&out, &p.ir, "fn anti.rt.trampoline.");
    CHECK_STR(text_cstr(&out),
              "fn anti.rt.trampoline.str(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.bool.ptr(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.u64(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.void.ptr(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.void(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.void.str(%0: ptr, %1: ptr, %2: ptr, "
              "%3: i64, %4: ptr) -> i8 {\n"
              "fn anti.rt.trampoline.void.str.ptr(%0: ptr, %1: ptr, "
              "%2: ptr, %3: i64, %4: ptr) -> i8 {\n");
    text_free(&errors);
    text_free(&out);
    text_free(&source);
    close_program(&p);
}

/* DESIGN: lowering writes the slot of an interface where a module
   injects it, and a program whose slot is missing, as one read from a
   library file written by hand may be, gets the slot from the pass. The
   slot here is renamed, so the pass adds one of the right name and
   fills it with the provider. */
static void adds_a_missing_slot(void)
{
    static const char *const inject[] = {"main.Clock=main.Watch"};
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct whole_options options;
    size_t i;

    open_program(&p);
    compile(&p, "main",
            "abstract class Clock\n"
            "{\n"
            "    abstract fn now(self) -> int;\n"
            "}\n"
            "singleton class Watch inherits Clock\n"
            "{\n"
            "    concrete fn now(self) -> int\n"
            "    {\n"
            "        return 12;\n"
            "    }\n"
            "}\n"
            "class Timer\n"
            "{\n"
            "    inject clock: *Clock,\n"
            "    pub fn now(self) -> int\n"
            "    {\n"
            "        return self.clock.now();\n"
            "    }\n"
            "}\n"
            "fn main() -> int\n"
            "{\n"
            "    let t = Timer { };\n"
            "    return t.now();\n"
            "}\n",
            &p.ir);
    for (i = 0; i < p.ir.global_count; i++) {
        struct ir_global *g = p.ir.globals[i];
        if (g->module != NULL && strcmp(g->module, RUNTIME_MODULE) == 0 &&
            strcmp(g->name, INJECT_SLOT_PREFIX "main.Clock") == 0) {
            g->name = "renamed.main.Clock";
        }
    }
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.inject = inject;
    options.inject_count = 1;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    print_lines(&out, &p.ir, "global anti.rt.inject.");
    CHECK_STR(text_cstr(&out), "global anti.rt.inject.main.Clock "
                               "anti.rt.InjectSlot { @main.Watch.get }\n");
    text_free(&errors);
    text_free(&out);
    close_program(&p);
}

/* DESIGN: the reach that decides the default of the backtraces is taken
   again with the table of the injections in it, by T104. The provider
   alone reads whether backtraces are on, as a provider that may fail
   does, and a program whose start reaches every function, one that can
   host a plugin, never gets this far. The pass writes the default from
   the second reach. */
static void defaults_backtraces_for_a_provider(void)
{
    static const char *const inject[] = {"main.Clock=main.the_clock"};
    struct program p;
    struct text errors = {0};
    struct whole_options options;

    open_program(&p);
    compile(&p, "main",
            "extern fn anti_rt_backtrace_on() -> bool;\n"
            "abstract class Clock\n"
            "{\n"
            "    abstract fn now(self) -> int;\n"
            "}\n"
            "singleton class Watch inherits Clock\n"
            "{\n"
            "    concrete fn now(self) -> int\n"
            "    {\n"
            "        return 12;\n"
            "    }\n"
            "}\n"
            "fn the_clock() -> *Clock\n"
            "{\n"
            "    if anti_rt_backtrace_on() {\n"
            "        return Watch.get();\n"
            "    }\n"
            "    return Watch.get();\n"
            "}\n"
            "class Timer\n"
            "{\n"
            "    inject clock: *Clock,\n"
            "    pub fn now(self) -> int\n"
            "    {\n"
            "        return self.clock.now();\n"
            "    }\n"
            "}\n"
            "fn main() -> int\n"
            "{\n"
            "    let t = Timer { };\n"
            "    return t.now();\n"
            "}\n",
            &p.ir);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.release = true;
    options.closed = true;
    options.inject = inject;
    options.inject_count = 1;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    CHECK(has_runtime_global(&p.ir, "anti_rt_backtrace_default"));
    text_free(&errors);
    close_program(&p);
}

/* A provider that is a copy of a generic function holds a dot inside its
   type argument. The part before that dot names no class, so the pass
   takes the copy as a function of its module. */
static void takes_a_copy_as_provider(void)
{
    static const char *const inject[] = {
        "main.Clock=main.provide<main.Watch>"};
    struct program p;
    struct text errors = {0};
    struct text out = {0};
    struct whole_options options;

    open_program(&p);
    p.front.compile_copies = true;
    compile(&p, "main",
            "abstract class Clock\n"
            "{\n"
            "    abstract fn now(self) -> int;\n"
            "}\n"
            "singleton class Watch inherits Clock\n"
            "{\n"
            "    concrete fn now(self) -> int\n"
            "    {\n"
            "        return 12;\n"
            "    }\n"
            "}\n"
            "fn provide<T>() -> *Clock\n"
            "{\n"
            "    return Watch.get();\n"
            "}\n"
            "class Timer\n"
            "{\n"
            "    inject clock: *Clock,\n"
            "    pub fn now(self) -> int\n"
            "    {\n"
            "        return self.clock.now();\n"
            "    }\n"
            "}\n"
            "fn main() -> int\n"
            "{\n"
            "    let t = Timer { };\n"
            "    let c = provide<Watch>();\n"
            "    return t.now() + c.now();\n"
            "}\n",
            &p.ir);
    memset(&options, 0, sizeof options);
    options.entry = "main";
    options.inject = inject;
    options.inject_count = 1;
    CHECK(whole_program(&p.ir, &options, &errors));
    CHECK_STR(text_cstr(&errors), "");
    print_lines(&out, &p.ir, "global anti.rt.inject.");
    CHECK_STR(text_cstr(&out), "global anti.rt.inject.main.Clock "
                               "anti.rt.InjectSlot "
                               "{ @main.provide<main.Watch> }\n");
    text_free(&errors);
    text_free(&out);
    close_program(&p);
}

void test_whole(void)
{
    reach_follows_declarations();
    reach_takes_the_unit();
    finds_entries();
    joins_modules();
    devirtualises();
    decides_table_facts();
    writes_registry();
    checks_singletons();
    records_slots();
    writes_trampolines();
    trampolines_pass_the_verifier();
    reflection_marks_the_table();
    checks_provided_interfaces();
    merges_copies();
    keeps_unlike_copies();
    skips_signatures();
    skips_damaged_signatures();
    adds_a_missing_slot();
    defaults_backtraces_for_a_provider();
    takes_a_copy_as_provider();
}
