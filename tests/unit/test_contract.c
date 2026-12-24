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
#include "antl.h"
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
#include "shape.h"
#include "trace.h"

/* The modules of the standard library compiled as antic compiles them,
   each against the library files of the ones before it, with the source,
   the library file, the IR and the name of each. The files are read into
   one program, as in the driver. */
struct library {
    struct compilation front;
    struct text sources[COMPILATION_MODULES];
    struct text files[COMPILATION_MODULES];
    struct ir_module irs[COMPILATION_MODULES];
    struct ir_module program;
    const char *names[COMPILATION_MODULES];
    size_t count;
};

static void library_open(struct library *lib)
{
    memset(lib, 0, sizeof *lib);
    compilation_open(&lib->front);
    ir_module_init(&lib->program, &lib->front.arena, "program");
}

static void library_close(struct library *lib)
{
    size_t i;

    for (i = 0; i < lib->count; i++) {
        ir_module_free(&lib->irs[i]);
        text_free(&lib->sources[i]);
        text_free(&lib->files[i]);
    }
    ir_module_free(&lib->program);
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
    struct text *file;
    char error[256];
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
    file = &lib->files[lib->count];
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
    /* The copies of the generics that a module calls stand in its file, as
       the driver writes it. */
    lib->front.compile_copies = true;
    module = ok ? compilation_check(&lib->front, name, text_cstr(source), &ok)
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
    iface->package.name = "anti";
    /* A class of a later module finds the functions of its base through
       the module that a library file names. */
    antl_write(file, iface, ir, false);
    iface = compilation_read(&lib->front, (const uint8_t *)file->data,
                             file->length, &lib->program, error,
                             sizeof error);
    if (iface == NULL) {
        check_failures++;
        fprintf(stderr, "the library file of %s: %s\n", name, error);
        return false;
    }
    compilation_add(&lib->front, iface);
    return true;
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

/* DESIGN: anti.regex holds a match and the walk over the matches, which
   src/rt/patterns.c reads and writes as struct anti_match and struct
   anti_matches of src/rt/regex.h. */
static void regex_contract(void)
{
    static const struct c_member match[] = {
        C_MEMBER(anti_match, text),
        C_MEMBER(anti_match, start),
        C_MEMBER(anti_match, end),
        C_MEMBER(anti_match, pattern),
        C_MEMBER(anti_match, subject),
        C_MEMBER(anti_match, from),
        C_MEMBER(anti_match, options),
        C_MEMBER(anti_match, run_end)
    };
    static const struct c_member matches[] = {
        C_MEMBER(anti_matches, pattern),
        C_MEMBER(anti_matches, subject),
        C_MEMBER(anti_matches, at),
        C_MEMBER(anti_matches, options),
        C_MEMBER(anti_matches, run_end)
    };
    static const struct c_struct match_c = C_STRUCT(anti_match, match);
    static const struct c_struct matches_c = C_STRUCT(anti_matches, matches);
    struct library lib;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL) &&
        library_load(&lib, "anti.regex", NULL)) {
        layout_is(&lib, "anti.regex", "Match", &match_c);
        layout_is(&lib, "anti.regex", "Matches", &matches_c);
    }
    library_close(&lib);
}

/* DESIGN: anti.json declares the state of the writer and of the reader as
   classes, and the record of a type argument, which src/rt/json_write.c,
   src/rt/json_read.c and src/rt/object.c fill as the structs of shape.h and
   object.h. The first member of a class is its table. */
static void json_contract(void)
{
    static const struct c_member writer[] = {
        C_MEMBER(anti_json_writer, table),
        C_MEMBER(anti_json_writer, out),
        C_MEMBER(anti_json_writer, object),
        C_MEMBER(anti_json_writer, shape),
        C_MEMBER(anti_json_writer, started)
    };
    static const struct c_member reader[] = {
        C_MEMBER(anti_json_reader, table),
        C_MEMBER(anti_json_reader, scan.at),
        C_MEMBER(anti_json_reader, scan.end),
        C_MEMBER(anti_json_reader, arena),
        C_MEMBER(anti_json_reader, place),
        C_MEMBER(anti_json_reader, object),
        C_MEMBER(anti_json_reader, shape),
        C_MEMBER(anti_json_reader, reason),
        C_MEMBER(anti_json_reader, path),
        C_MEMBER(anti_json_reader, path_length),
        C_MEMBER(anti_json_reader, error),
        C_MEMBER(anti_json_reader, depth),
        C_MEMBER(anti_json_reader, closers),
        C_MEMBER(anti_json_reader, started),
        C_MEMBER(anti_json_reader, owned)
    };
    static const struct c_member arg[] = {
        C_MEMBER(anti_field, name),
        C_MEMBER(anti_field, name_length),
        C_MEMBER(anti_field, offset),
        C_MEMBER(anti_field, type),
        C_MEMBER(anti_field, owned),
        C_MEMBER(anti_field, descriptor)
    };
    static const struct c_struct writer_c = C_STRUCT(anti_json_writer, writer);
    static const struct c_struct reader_c = C_STRUCT(anti_json_reader, reader);
    static const struct c_struct arg_c = C_STRUCT(anti_field, arg);
    struct library lib;

    library_open(&lib);
    if (library_load(&lib, "anti.lang", NULL) &&
        library_load(&lib, "anti.mem", NULL) &&
        library_load(&lib, "anti.text", NULL) &&
        library_load(&lib, "anti.json", NULL)) {
        layout_is(&lib, "anti.json", "Writer", &writer_c);
        layout_is(&lib, "anti.json", "Reader", &reader_c);
        layout_is(&lib, "anti.json", "Arg", &arg_c);
    }
    library_close(&lib);
}

void test_contract(void)
{
    lang_frames();
    json_contract();
    regex_contract();
}
