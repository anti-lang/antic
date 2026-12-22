/* The choice of what the module of a binding holds, bind_settle, and the
   writer of anti bind: the module and the shim. */

#include <string.h>

#include "bindmodel.h"

/* Where a type stands, which decides how an array and `void` read. */
enum place { AS_FIELD, AS_PARAM, AS_RESULT };

static bool spell(const struct bind_type *t, enum place place,
                  struct text *out);

/* A name as the module writes it. */
static void name_of(const char *name, struct text *out)
{
    bind_anti_name(name, out);
}

/* DESIGN: a C function pointer is an Anti function type, `?fn(...)`,
   since C lets any of them be NULL. A variadic one has no Anti type, and
   neither has one whose parameters have none. Both become `?*byte`, which
   has the size and the passing of every pointer. */
static void spell_function(const struct bind_type *f, struct text *out)
{
    struct text params = {0};
    struct text result = {0};
    size_t i;
    bool ok = !f->variadic;

    for (i = 0; ok && i < f->param_count; i++) {
        if (i > 0) {
            text_append(&params, ", ");
        }
        ok = spell(f->params[i], AS_PARAM, &params);
    }
    if (ok && f->to->kind != BIND_VOID) {
        ok = spell(f->to, AS_RESULT, &result);
    }
    if (!ok) {
        text_append(out, "?*byte");
    } else if (f->to->kind == BIND_VOID) {
        text_appendf(out, "?fn(%s)", text_cstr(&params));
    } else {
        text_appendf(out, "?fn(%s) -> %s", text_cstr(&params),
                     text_cstr(&result));
    }
    text_free(&params);
    text_free(&result);
}

/* DESIGN: every pointer of a binding is `?*T`, the rule for every
   pointer of an `extern fn`, because C lets each one be NULL. `char *`
   and `void *` are `?*byte`. A pointer to a type Anti cannot name is
   `?*byte` too, since a pointer passes the same whatever it points at. */
static void spell_pointer(const struct bind_type *to, struct text *out)
{
    struct text inner = {0};

    switch (to->kind) {
    case BIND_VOID:
    case BIND_OPAQUE:
    case BIND_UNSUPPORTED:
    case BIND_VALIST:
    case BIND_ARRAY:
        text_append(out, "?*byte");
        return;
    case BIND_SCALAR:
        if (strcmp(to->name, "c.char") == 0) {
            text_append(out, "?*byte");
            return;
        }
        break;
    case BIND_FUNCTION:
        spell_function(to, out);
        return;
    default:
        break;
    }
    if (spell(to, AS_FIELD, &inner)) {
        text_appendf(out, "?*%s", text_cstr(&inner));
    } else {
        text_append(out, "?*byte");
    }
    text_free(&inner);
}

static bool spell(const struct bind_type *t, enum place place,
                  struct text *out)
{
    switch (t->kind) {
    case BIND_SCALAR:
        text_append(out, t->name);
        return true;
    case BIND_ENUM:
        bind_module_name(t->name, out);
        return true;
    case BIND_BOOL:
        text_append(out, "bool");
        return true;
    case BIND_RECORD:
        if (!t->record->bound) {
            return false;
        }
        bind_module_name(t->record->name, out);
        return true;
    case BIND_POINTER:
        spell_pointer(t->to, out);
        return true;
    case BIND_ARRAY:
        /* An array parameter of C is a pointer to its first element. */
        if (place == AS_PARAM) {
            spell_pointer(t->to, out);
            return true;
        }
        if (place != AS_FIELD || t->length < 1) {
            return false;
        }
        text_appendf(out, "[%lld]", (long long)t->length);
        return spell(t->to, AS_FIELD, out);
    case BIND_FUNCTION:
        if (place != AS_PARAM) {
            return false;
        }
        spell_function(t, out);
        return true;
    case BIND_VALIST:
        /* DESIGN: a `va_list` parameter is a pointer on every target. It
           is a `char *` on macOS and Windows and an array that decays on
           x86-64 Linux. On ARM64 Linux it is a composite above 16 bytes,
           which AAPCS64 passes by reference. */
        if (place != AS_PARAM) {
            return false;
        }
        text_append(out, "?*byte");
        return true;
    default:
        return false;
    }
}

static bool record_fields_spell(const struct bind_record *r,
                                const char **why)
{
    struct text scratch = {0};
    size_t i;
    bool ok = true;

    for (i = 0; ok && i < r->field_count; i++) {
        scratch.length = 0;
        if (!spell(r->fields[i].type, AS_FIELD, &scratch)) {
            *why = r->fields[i].name != NULL ? r->fields[i].name : "_";
            ok = false;
        }
    }
    text_free(&scratch);
    return ok;
}

/* A warning of bind_settle names the file that declares what it leaves
   out, the header of several that holds it, by T274 of
   docs/audit/tests-findings.md. A declaration of no file keeps the source
   of the binding. */
static void settle_source(struct bind_module *b, const char *declared,
                          const char *source)
{
    b->source = declared != NULL ? declared : source;
}

void bind_settle(struct bind_module *b)
{
    struct text scratch = {0};
    const char *source = b->source;
    bool changed = true;
    size_t i;
    size_t j;

    for (i = 0; i < b->records.count; i++) {
        struct bind_record *r = b->records.items[i];
        r->bound = r->complete && r->field_count > 0;
    }
    /* A record whose field names a record that is left out is left out
       too, until nothing changes. */
    while (changed) {
        changed = false;
        for (i = 0; i < b->records.count; i++) {
            struct bind_record *r = b->records.items[i];
            const char *why;
            if (r->bound && !record_fields_spell(r, &why)) {
                r->bound = false;
                changed = true;
            }
        }
    }
    for (i = 0; i < b->records.count; i++) {
        struct bind_record *r = b->records.items[i];
        const char *why = NULL;
        if (!r->complete) {
            continue;
        }
        settle_source(b, r->source, source);
        if (r->field_count == 0) {
            bind_warn(b, "`%s` has no field and is left out", r->name);
        } else if (!r->bound && !record_fields_spell(r, &why)) {
            bind_warn(b, "`%s` is left out: Anti has no form for the type "
                      "of its field `%s`", r->name, why);
        }
    }
    for (i = 0; i < b->functions.count; i++) {
        struct bind_function *f = b->functions.items[i];
        const char *why = NULL;
        scratch.length = 0;
        /* One mistake gives one message, by T098. */
        if (f->left_out) {
            f->bound = false;
            continue;
        }
        if (bind_is_taken(f->name)) {
            why = "its name is a word of Anti";
        } else if (f->result->kind != BIND_VOID &&
                   !spell(f->result, AS_RESULT, &scratch)) {
            why = "Anti has no form for its result";
        } else if (f->shim != SHIM_NONE && f->variadic) {
            why = "a shim cannot pass on the arguments of `...`";
        } else if (f->shim == SHIM_STATIC && f->c_result != NULL &&
                   strchr(f->c_result, '(') != NULL) {
            why = "a shim cannot write a function that returns a function";
        }
        for (j = 0; why == NULL && j < f->param_count; j++) {
            scratch.length = 0;
            if (!spell(f->params[j].type, AS_PARAM, &scratch)) {
                why = "Anti has no form for the type of a parameter";
            }
        }
        f->bound = why == NULL;
        if (why != NULL) {
            settle_source(b, f->source, source);
            bind_warn(b, "`%s` is left out: %s", f->name, why);
        }
    }
    for (i = 0; i < b->consts.count; i++) {
        struct bind_const *c = b->consts.items[i];
        c->bound = c->record == NULL || c->record->bound;
        if (!c->bound) {
            settle_source(b, c->source, source);
            bind_warn(b, "`%s` is left out: its struct is left out", c->name);
        }
    }
    b->source = source;
    text_free(&scratch);
}

static void doc_of(const char *doc, const char *indent, struct text *out)
{
    const char *line = doc;

    if (doc == NULL || doc[0] == '\0') {
        return;
    }
    while (*line != '\0') {
        const char *end = strchr(line, '\n');
        size_t n = end != NULL ? (size_t)(end - line) : strlen(line);
        text_appendf(out, "%s/// %.*s\n", indent, (int)n, line);
        line += n;
        if (*line == '\n') {
            line++;
        }
    }
}

static void write_record(const struct bind_record *r, struct text *out)
{
    size_t i;
    size_t pads = 0;

    doc_of(r->doc, "", out);
    text_append(out, "pub ");
    if (r->packed) {
        text_append(out, "packed ");
    }
    text_appendf(out, "%s ", r->is_union ? "union" : "struct");
    bind_module_name(r->name, out);
    if (r->align > 0) {
        text_appendf(out, " align(%lld)", (long long)r->align);
    }
    text_append(out, "\n{\n");
    for (i = 0; i < r->field_count; i++) {
        const struct bind_field *f = &r->fields[i];
        if (f->c_type != NULL && strstr(f->c_type, "volatile") != NULL) {
            text_append(out, "\t// volatile in C\n");
        }
        text_append(out, "\t");
        /* `_` is the zero-width bitfield of Anti alone. Another unnamed
           bitfield of C keeps its width under a name C does not have,
           by the provisional entry of T439 under "The bind command" in
           docs/decisions.md. */
        if (f->name == NULL && f->bits == 0) {
            text_append(out, "_");
        } else if (f->name == NULL) {
            text_appendf(out, "pad%zu", pads++);
        } else {
            name_of(f->name, out);
        }
        text_append(out, ": ");
        spell(f->type, AS_FIELD, out);
        if (f->bits >= 0) {
            text_appendf(out, " : %lld", (long long)f->bits);
        }
        text_append(out, ",\n");
    }
    text_append(out, "}\n");
}

static void write_enum(const struct bind_enum *e, struct text *out)
{
    size_t i;

    doc_of(e->doc, "", out);
    text_append(out, "pub enum ");
    bind_module_name(e->name, out);
    if (e->base != NULL) {
        text_appendf(out, ": %s", e->base);
    }
    text_append(out, "\n{\n");
    for (i = 0; i < e->value_count; i++) {
        doc_of(e->values[i].doc, "\t", out);
        text_append(out, "\t");
        name_of(e->values[i].name, out);
        if (e->base != NULL && strcmp(e->base, "c.ulonglong") == 0) {
            text_appendf(out, " = %llu,\n",
                         (unsigned long long)e->values[i].value);
        } else {
            text_appendf(out, " = %lld,\n", (long long)e->values[i].value);
        }
    }
    text_append(out, "}\n");
}

static void write_function(const struct bind_function *f, struct text *out)
{
    size_t i;
    bool volatile_param = false;

    doc_of(f->doc, "", out);
    for (i = 0; i < f->param_count; i++) {
        if (f->params[i].c_type != NULL &&
            strstr(f->params[i].c_type, "volatile") != NULL) {
            volatile_param = true;
        }
    }
    if (volatile_param) {
        text_append(out, "// A parameter is volatile in C.\n");
    }
    text_appendf(out, "pub extern fn %s(", f->name);
    for (i = 0; i < f->param_count; i++) {
        if (i > 0) {
            text_append(out, ", ");
        }
        if (f->params[i].name != NULL && f->params[i].name[0] != '\0') {
            name_of(f->params[i].name, out);
        } else {
            text_appendf(out, "p%zu", i);
        }
        text_append(out, ": ");
        spell(f->params[i].type, AS_PARAM, out);
    }
    if (f->variadic) {
        text_append(out, f->param_count > 0 ? ", ..." : "...");
    }
    text_append(out, ")");
    if (f->result->kind != BIND_VOID) {
        text_append(out, " -> ");
        spell(f->result, AS_RESULT, out);
    }
    text_append(out, ";\n");
}

void bind_write_module(const struct bind_module *b, struct text *out)
{
    const char *const *frameworks;
    const char *const *libraries;
    size_t count = bind_frameworks(b->library, &frameworks);
    size_t linux_count = bind_linux_libraries(b->library, &libraries);
    size_t i;

    text_appendf(out, "//! The binding of %s, which `anti bind` wrote from ",
                 b->library);
    for (i = 0; i < b->header_count; i++) {
        text_appendf(out, "%s`%s`",
                     i == 0                       ? ""
                     : i + 1 == b->header_count ? " and "
                                                : ", ",
                     b->headers[i]);
    }
    text_append(out, ".\n//! Nothing in it is written by hand. Run `anti "
                "bind` again to change it.\n\nimport anti.c;\n");
    if (count + linux_count > 0) {
        text_append(out, "\n");
        for (i = 0; i < count; i++) {
            text_appendf(out, "link framework \"%s\";\n", frameworks[i]);
        }
        for (i = 0; i < linux_count; i++) {
            text_appendf(out, "link linux \"%s\";\n", libraries[i]);
        }
    }
    for (i = 0; i < b->consts.count; i++) {
        const struct bind_const *c = b->consts.items[i];
        if (!c->bound) {
            continue;
        }
        text_append(out, "\n");
        doc_of(c->doc, "", out);
        text_append(out, "pub const ");
        bind_module_name(c->name, out);
        text_appendf(out, ": %s = %s;\n", c->type, c->value);
    }
    for (i = 0; i < b->enums.count; i++) {
        text_append(out, "\n");
        write_enum(b->enums.items[i], out);
    }
    for (i = 0; i < b->records.count; i++) {
        const struct bind_record *r = b->records.items[i];
        if (r->bound) {
            text_append(out, "\n");
            write_record(r, out);
        }
    }
    for (i = 0; i < b->functions.count; i++) {
        const struct bind_function *f = b->functions.items[i];
        if (f->bound) {
            text_append(out, "\n");
            write_function(f, out);
        }
    }
}

bool bind_needs_shim(const struct bind_module *b)
{
    size_t i;

    for (i = 0; i < b->functions.count; i++) {
        const struct bind_function *f = b->functions.items[i];
        if (f->bound && f->shim != SHIM_NONE) {
            return true;
        }
    }
    return false;
}

/* The prefix that a `static` function of the header takes in the shim,
   so that the wrapper can have its name. */
#define SHIM_PREFIX "anti_inline_"

/* A declaration of C: the spelling of a type with a name placed where C
   wants it. `void (*)(int)` and `a` give `void (*a)(int)`, and `float[4]`
   gives `float a[4]`. */
static void declare(const char *c_type, const char *name, struct text *out)
{
    const char *group = strstr(c_type, "(*");
    const char *bracket = strchr(c_type, '[');

    if (group != NULL) {
        text_appendf(out, "%.*s%s%s", (int)(group + 2 - c_type), c_type, name,
                     group + 2);
    } else if (bracket != NULL) {
        size_t n = (size_t)(bracket - c_type);
        while (n > 0 && c_type[n - 1] == ' ') {
            n--;
        }
        text_appendf(out, "%.*s %s%s", (int)n, c_type, name, bracket);
    } else {
        size_t n = strlen(c_type);
        text_appendf(out, "%s%s%s", c_type,
                     n > 0 && c_type[n - 1] == '*' ? "" : " ", name);
    }
}

/* Include every header of b in order, as the binding read them. */
static void write_includes(const struct bind_module *b, struct text *out)
{
    size_t i;

    for (i = 0; i < b->header_count; i++) {
        text_appendf(out, "#include \"%s\"\n", b->headers[i]);
    }
}

static void write_defines(const struct bind_module *b, struct text *out)
{
    size_t i;

    for (i = 0; i < b->define_count; i++) {
        const char *d = b->defines[i];
        const char *eq = strchr(d, '=');
        if (eq != NULL) {
            text_appendf(out, "#define %.*s %s\n", (int)(eq - d), d, eq + 1);
        } else {
            text_appendf(out, "#define %s\n", d);
        }
    }
}

/* DESIGN: a `static` function is renamed by a macro around the include
   and gets a wrapper of its own name that calls it. A C99 `inline`
   definition has an external definition in the translation unit that
   declares it `extern` (C11 6.7.4p7). The shim declares it, and the
   definition of the header becomes the symbol. The shim then holds no
   copy of a body and follows the header on every change. */
void bind_write_shim(const struct bind_module *b, struct text *out)
{
    size_t i;
    size_t j;

    text_appendf(out, "/* The shim of %s, which anti bind wrote from %s. It "
                 "gives every\n   inline function of the header a symbol. "
                 "Nothing in it is written by\n   hand. */\n", b->library,
                 b->sources);
    write_defines(b, out);
    for (i = 0; i < b->functions.count; i++) {
        const struct bind_function *f = b->functions.items[i];
        if (f->bound && f->shim == SHIM_STATIC) {
            text_appendf(out, "#define %s " SHIM_PREFIX "%s\n", f->name,
                         f->name);
        }
    }
    write_includes(b, out);
    for (i = 0; i < b->functions.count; i++) {
        const struct bind_function *f = b->functions.items[i];
        if (f->bound && f->shim == SHIM_STATIC) {
            text_appendf(out, "#undef %s\n", f->name);
        }
    }
    for (i = 0; i < b->functions.count; i++) {
        const struct bind_function *f = b->functions.items[i];
        if (!f->bound || f->shim == SHIM_NONE) {
            continue;
        }
        text_append(out, "\n");
        if (f->shim == SHIM_INLINE) {
            text_appendf(out, "extern __typeof__(%s) %s;\n", f->name,
                         f->name);
            continue;
        }
        text_appendf(out, "%s %s(", f->c_result, f->name);
        if (f->param_count == 0) {
            text_append(out, "void");
        }
        for (j = 0; j < f->param_count; j++) {
            struct text name = {0};
            text_appendf(&name, "a%zu", j);
            if (j > 0) {
                text_append(out, ", ");
            }
            declare(f->params[j].c_type, text_cstr(&name), out);
            text_free(&name);
        }
        text_appendf(out, ")\n{\n    %s" SHIM_PREFIX "%s(",
                     f->result->kind == BIND_VOID ? "" : "return ", f->name);
        for (j = 0; j < f->param_count; j++) {
            text_appendf(out, "%sa%zu", j > 0 ? ", " : "", j);
        }
        text_append(out, ");\n}\n");
    }
}
