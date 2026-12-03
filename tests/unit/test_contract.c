/* The layouts and the numbers that a module of the standard library and
   the runtime both write. A module declares in Anti what the runtime reads
   or fills in C, so neither side can name the other. These tests read the
   modules of src/std/ as antic compiles them and compare each layout and
   each number with the declaration of src/rt/, so a change on one side
   that the other lacks fails here on the host. */

#include "../../src/antic/platform.h"
#include "../binary_stdio.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "check.h"
#include "pipeline.h"
#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "files.h"
#include "ir.h"
#include "layout.h"
#include "lexer.h"
#include "lower.h"
#include "parser.h"
#include "rt_abi.h"
#include "sema.h"
#include "target.h"
#include "types.h"

#include "object.h"
#include "regex.h"
#include "trace.h"

/* The modules of the standard library compiled as antic compiles them,
   each against the interfaces of the ones before it, with the source, the
   IR and the name of each. */
struct library {
    struct compilation front;
    struct text sources[COMPILATION_MODULES];
    struct ir_module irs[COMPILATION_MODULES];
    const char *names[COMPILATION_MODULES];
    size_t count;
};

static void library_open(struct library *lib)
{
    memset(lib, 0, sizeof *lib);
    compilation_open(&lib->front);
    lib->front.package = "anti";
}

static void library_close(struct library *lib)
{
    size_t i;

    for (i = 0; i < lib->count; i++) {
        ir_module_free(&lib->irs[i]);
        text_free(&lib->sources[i]);
    }
    compilation_close(&lib->front);
}

/* Compile the module name of src/std/, with probe after its text, and add
   its interface. A probe names a private item of the module as a public
   constant, so the test reads a number the module keeps to itself. */
static bool library_load(struct library *lib, const char *name,
                         const char *probe)
{
    struct text path = {0};
    struct text *source;
    struct ir_module *ir;
    struct interface *iface;
    struct module *module;
    const char *c;
    bool ok;

    if (lib->count == COMPILATION_MODULES) {
        check_failures++;
        fprintf(stderr, "%s is one past the %d modules of a test\n", name,
                COMPILATION_MODULES);
        return false;
    }
    source = &lib->sources[lib->count];
    ir = &lib->irs[lib->count];
    iface = arena_alloc(&lib->front.arena, sizeof *iface);
    text_append(&path, ANTIC_SOURCE_DIR "/src/std/");
    for (c = name; *c != '\0'; c++) {
        text_appendf(&path, "%c", *c == '.' ? '/' : *c);
    }
    text_append(&path, ".anti");
    ok = files_read(text_cstr(&path), source);
    if (!ok) {
        fprintf(stderr, "cannot read %s\n", text_cstr(&path));
    }
    text_free(&path);
    if (ok && probe != NULL) {
        text_append(source, probe);
    }
    ir_module_init(ir, &lib->front.arena, name);
    lib->names[lib->count] = name;
    lib->count++;
    module = ok ? compilation_check(&lib->front, name, text_cstr(source),
                                    false, &ok)
                : NULL;
    if (!ok) {
        check_failures++;
        fprintf(stderr, "%s does not compile: %s\n", name,
                lib->front.diags.count > 0
                    ? lib->front.diags.items[0].message
                    : "");
        return false;
    }
    /* The generics leave the module before lowering, as in the driver. */
    sema_strip_generics(module, &lib->front.arena);
    lower_module(module, name, ir, false);
    sema_interface(module, name, &lib->front.arena, iface);
    iface->package.name = lib->front.package;
    compilation_add(&lib->front, iface);
    return true;
}

/* The item of the interface of module that is called name, or NULL. */
static const struct symbol *library_item(const struct library *lib,
                                         const char *module, const char *name)
{
    size_t i;
    size_t k;

    /* A load that fails ends the loads of a test, so the libraries and
       the names stand at the same index. */
    for (i = 0; i < lib->front.library_count; i++) {
        const struct interface *iface = lib->front.libraries[i];
        if (strcmp(lib->names[i], module) != 0) {
            continue;
        }
        for (k = 0; k < iface->item_count; k++) {
            const struct symbol *s = iface->items[k];
            if (s->name.length == strlen(name) &&
                memcmp(s->name.text, name, s->name.length) == 0) {
                return s;
            }
        }
    }
    fprintf(stderr, "%s declares no %s\n", module, name);
    return NULL;
}

/* The value of the integer constant name of module, which must be value. */
static void constant_is(const struct library *lib, const char *module,
                        const char *name, int64_t value)
{
    const struct symbol *s = library_item(lib, module, name);

    if (s == NULL || s->kind != SYMBOL_CONST || s->value == NULL ||
        s->value->kind != CONST_INT) {
        check_failures++;
        fprintf(stderr, "%s.%s is no integer constant\n", module, name);
        return;
    }
    if ((int64_t)s->value->as.integer != value) {
        check_failures++;
        fprintf(stderr, "%s.%s is %lld in the module and %lld in src/rt/\n",
                module, name, (long long)(int64_t)s->value->as.integer,
                (long long)value);
    }
}

/* One member of a C struct: its offset and its size. */
struct c_member {
    size_t offset;
    size_t size;
};

#define C_MEMBER(type, member)                                             \
    {offsetof(struct type, member), sizeof(((struct type *)0)->member)}

/* The layout of a C struct: each member in the order the Anti struct
   declares its fields, and the size of the whole. */
struct c_struct {
    const struct c_member *members;
    size_t count;
    size_t size;
};

/* The struct name of module, laid out for the host, has the offsets and
   the size of c. */
static void layout_is(const struct library *lib, const char *module,
                      const char *name, const struct c_struct *c)
{
    struct text full = {0};
    const struct ir_module *ir = NULL;
    struct layouts layouts;
    const struct layout *l;
    char error[256];
    enum target host;
    uint32_t agg;
    size_t i;

    for (i = 0; i < lib->count; i++) {
        if (strcmp(lib->names[i], module) == 0) {
            ir = &lib->irs[i];
        }
    }
    text_appendf(&full, "%s.%s", module, name);
    agg = ir != NULL ? ir_agg_find(ir, text_cstr(&full)) : IR_NO_AGG;
    if (agg == IR_NO_AGG || !target_host(&host)) {
        check_failures++;
        fprintf(stderr, "%s is no struct the module lowers\n",
                text_cstr(&full));
        text_free(&full);
        return;
    }
    if (ir->aggs[agg]->field_count != c->count) {
        check_failures++;
        fprintf(stderr, "%s has %zu fields, src/rt/ %zu members\n",
                text_cstr(&full), ir->aggs[agg]->field_count, c->count);
    }
    CHECK(layout_init(&layouts, host, ir, error, sizeof error));
    l = layout_agg(&layouts, agg);
    if (l->size != c->size) {
        check_failures++;
        fprintf(stderr, "%s: %llu bytes in the module, %zu in src/rt/\n",
                text_cstr(&full), (unsigned long long)l->size, c->size);
    }
    for (i = 0; i < c->count && i < ir->aggs[agg]->field_count; i++) {
        uint64_t bytes = layout_size(&layouts, ir->aggs[agg]->fields[i].type);
        if (l->offsets[i] != c->members[i].offset ||
            bytes != c->members[i].size) {
            check_failures++;
            fprintf(stderr, "%s.%s: offset %llu and %llu bytes in the "
                    "module, %zu and %zu in src/rt/\n", text_cstr(&full),
                    ir->aggs[agg]->fields[i].name,
                    (unsigned long long)l->offsets[i],
                    (unsigned long long)bytes, c->members[i].offset,
                    c->members[i].size);
        }
    }
    layout_free(&layouts);
    text_free(&full);
}

#define C_STRUCT(name, members)                                            \
    {members, sizeof members / sizeof members[0], sizeof(struct name)}

/* DESIGN: anti.lang declares the two frames of a stack trace, and
   src/rt/trace.h fills them as struct anti_raw_frame and struct
   anti_frame. */
static void lang_frames(void)
{
    static const struct c_member raw[] = {
        C_MEMBER(anti_raw_frame, address),
        C_MEMBER(anti_raw_frame, module),
        C_MEMBER(anti_raw_frame, build_id),
        C_MEMBER(anti_raw_frame, base)
    };
    static const struct c_member named[] = {
        C_MEMBER(anti_frame, address),
        C_MEMBER(anti_frame, function),
        C_MEMBER(anti_frame, file),
        C_MEMBER(anti_frame, line)
    };
    static const struct c_struct raw_c = C_STRUCT(anti_raw_frame, raw);
    static const struct c_struct named_c = C_STRUCT(anti_frame, named);
    struct library lib;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL)) {
        layout_is(&lib, "anti.lang", "RawFrame", &raw_c);
        layout_is(&lib, "anti.lang", "Frame", &named_c);
    }
    library_close(&lib);
}

/* The private numbers of anti.regex that the runtime gives. */
static const char regex_probe[] =
    "\npub const PROBE_EXPENSIVE: int = EXPENSIVE;\n"
    "pub const PROBE_MISFIT: int = MISFIT;\n"
    "pub const PROBE_MISSING: int = MISSING;\n";

/* DESIGN: anti.regex holds the walk over the matches and the bytes that
   grow, which src/rt/patterns.c reads and writes as struct anti_cursor
   and struct anti_growing of src/rt/regex.h. The numbers a search and
   `patch` give below zero stand in regex.h as well. */
static void regex_contract(void)
{
    static const struct c_member cursor[] = {
        C_MEMBER(anti_cursor, pattern),
        C_MEMBER(anti_cursor, subject),
        C_MEMBER(anti_cursor, at),
        C_MEMBER(anti_cursor, options),
        C_MEMBER(anti_cursor, last),
        C_MEMBER(anti_cursor, skip),
        C_MEMBER(anti_cursor, left)
    };
    static const struct c_member growing[] = {
        C_MEMBER(anti_growing, bytes),
        C_MEMBER(anti_growing, length),
        C_MEMBER(anti_growing, capacity)
    };
    static const struct c_struct cursor_c = C_STRUCT(anti_cursor, cursor);
    static const struct c_struct growing_c = C_STRUCT(anti_growing, growing);
    struct library lib;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL) &&
        library_load(&lib, "anti.regex", regex_probe)) {
        layout_is(&lib, "anti.regex", "Cursor", &cursor_c);
        layout_is(&lib, "anti.regex", "Growing", &growing_c);
        constant_is(&lib, "anti.regex", "PROBE_EXPENSIVE",
                    ANTI_RT_REGEX_EXPENSIVE);
        constant_is(&lib, "anti.regex", "PROBE_MISFIT",
                    ANTI_RT_REGEX_MISFIT);
        constant_is(&lib, "anti.regex", "PROBE_MISSING",
                    ANTI_RT_REGEX_MISSING);
    }
    library_close(&lib);
}

/* The lowered module calls the C function name, the form in which antic
   finds it in the IR of a program. */
static void declares_extern(const struct library *lib, const char *module,
                            const char *name)
{
    size_t i;
    size_t k;

    for (i = 0; i < lib->count; i++) {
        const struct ir_module *ir = &lib->irs[i];
        if (strcmp(lib->names[i], module) != 0) {
            continue;
        }
        for (k = 0; k < ir->function_count; k++) {
            if (ir->functions[k]->module == NULL &&
                strcmp(ir->functions[k]->name, name) == 0) {
                return;
            }
        }
    }
    check_failures++;
    fprintf(stderr, "%s declares no extern fn %s\n", module, name);
}

/* DESIGN: antic finds one runtime function by name that a module of the
   standard library declares with `extern fn`, which RT_FUNCTIONS leaves
   out. src/antic/rt_abi.h names it once, and the module declares the name
   antic looks for. */
static void library_names(void)
{
    struct library lib;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL) &&
        library_load(&lib, "anti.mem", NULL)) {
        declares_extern(&lib, "anti.mem", MEM_ALLOC);
    }
    library_close(&lib);
}

/* DESIGN: the copy that antic writes for anti.lang.Error calls a private
   function of the class by the name LANG_ERROR_OWN_TEXT of types.h, so the
   copy owns the bytes of its message, by T471. antic writes the copy
   without the call where the class has no such function, so the two sides
   must name one. */
static void error_copy_owns_its_text(void)
{
    struct library lib;
    bool calls = false;
    size_t i;
    size_t b;
    size_t k;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL)) {
        const struct ir_module *ir = &lib.irs[0];
        for (i = 0; i < ir->function_count; i++) {
            const struct ir_function *f = ir->functions[i];
            if (strcmp(f->name, LANG_ERROR ".copy") != 0) {
                continue;
            }
            for (b = 0; b < f->block_count; b++) {
                for (k = 0; k < f->blocks[b]->count; k++) {
                    const struct ir_inst *inst = &f->blocks[b]->insts[k];
                    calls = calls ||
                            (inst->op == IR_CALL && inst->a.kind == IR_FUNC &&
                             strcmp(ir->functions[inst->a.as.index]->name,
                                    LANG_ERROR "." LANG_ERROR_OWN_TEXT) == 0);
                }
            }
        }
    }
    CHECK(calls);
    library_close(&lib);
}

void test_contract(void)
{
    lang_frames();
    error_copy_owns_its_text();
    regex_contract();
    library_names();
}
