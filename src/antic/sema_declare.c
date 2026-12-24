/* The passes that declare the items of a module, which sema_check of
   sema.c runs in order: the root, the imports and the direct imports,
   the items under their names, the bases, the values of the enums, the
   constants of the bodies, the fields,
   the types of the functions, the members of every body, and the
   defaults and the `own` parameters of the signatures. It checks the
   `link` lines, which stand at module level beside the items. */

#include <stdint.h>
#include <string.h>

#include "sema_checker.h"

/* Whether lib imports module, directly or through its own imports.
   searched holds the libraries met, none of which imports module, since
   the search ends at the first that does. Each library is searched once,
   so libraries that import each other end the search as well. The
   library count bounds how deep it goes. */
static bool imports_module(const struct checker *c,
                           const struct interface *lib,
                           const struct name *module,
                           struct ptr_set *searched)
{
    size_t i;

    if (!ptr_set_add(searched, lib)) {
        return false;
    }
    for (i = 0; i < lib->import_count; i++) {
        struct name imported;
        const struct interface *next;
        imported.text = lib->imports[i];
        imported.length = strlen(lib->imports[i]);
        if (types_same_name(&imported, module)) {
            return true;
        }
        next = sema_find_library(c, &imported);
        if (next != NULL && imports_module(c, next, module, searched)) {
            return true;
        }
    }
    return false;
}

static bool depends_on(const struct checker *c, const struct interface *lib,
                       const struct name *module)
{
    struct ptr_set searched;
    bool depends;

    memset(&searched, 0, sizeof searched);
    depends = imports_module(c, lib, module, &searched);
    ptr_set_free(&searched);
    return depends;
}

/* The width of a bitfield: a constant from 1 to the bits of its sized
   integer type. The field _ is the zero-width bitfield of C and has 0,
   as it does after an error. */
static uint8_t bitfield_width(struct checker *c, struct param *field,
                              struct type *t)
{
    struct const_value v;
    struct expr *e = field->bits;
    bool unit_break = field->name.length == 1 && field->name.text[0] == '_';

    if (sema_is_error(t)) {
        return 0;
    }
    if (unit_break && e == NULL) {
        sema_error_at(c, field->pos, "the field `_` is a zero-width bitfield, "
                      "written `_: T : 0`");
        return 0;
    }
    if (!types_is_integer(t) || types_is_target_sized(t)) {
        sema_error_at(c, field->type->pos,
                      "a bitfield has a sized integer type, "
                      "found `%s`", sema_tn(t));
        return 0;
    }
    if (sema_refuse_value_parts(c, e) ||
        !sema_require(c, e, sema_check_expr(c, e, sema_builtin(c, TYPE_I64)),
                      sema_builtin(c, TYPE_I64)) ||
        !sema_eval_const(c, e, &v)) {
        return 0;
    }
    if (unit_break && (v.kind == CONST_SYMBOLIC || v.as.integer != 0)) {
        sema_error_at(c, field->pos, "the field `_` is a zero-width bitfield, "
                      "written `_: T : 0`");
        return 0;
    }
    if (unit_break) {
        return 0;
    }
    if (v.kind == CONST_SYMBOLIC || sema_signed_bits(v.as.integer) < 1 ||
        v.as.integer > (uint64_t)types_bits(t)) {
        sema_error_at(c, e->pos, "a bitfield of `%s` has 1 to %d bits",
                      sema_tn(t),
                      types_bits(t));
        return 0;
    }
    return (uint8_t)v.as.integer;
}

/* The N of align(N): a constant power of two up to TYPES_ALIGN_MAX, or 0
   after an error. */
static uint64_t alignment(struct checker *c, struct expr *e)
{
    struct const_value v;

    if (sema_refuse_value_parts(c, e) ||
        !sema_require(c, e, sema_check_expr(c, e, sema_builtin(c, TYPE_I64)),
                      sema_builtin(c, TYPE_I64)) ||
        !sema_eval_const(c, e, &v)) {
        return 0;
    }
    if (v.kind == CONST_SYMBOLIC) {
        sema_error_at(c, e->pos,
                      "an alignment is a constant, not a value computed "
                      "from `size_of`");
        return 0;
    }
    if (sema_signed_bits(v.as.integer) < 1 ||
        (v.as.integer & (v.as.integer - 1)) != 0) {
        sema_error_at(c, e->pos, "an alignment is a power of two");
        return 0;
    }
    /* R051 of "Answers of 2026-10-18": the largest alignment is the
       size of a page. */
    if (v.as.integer > TYPES_ALIGN_MAX) {
        sema_error_at(c, e->pos, "an alignment is at most %d, found %lld",
                      TYPES_ALIGN_MAX, (long long)v.as.integer);
        return 0;
    }
    return v.as.integer;
}

/* The type `*anti.lang.Sink`. No name of a program reaches it here, so the
   module does not use `anti.lang` for it.

   DESIGN: a module checked without `anti.lang` gets an interface of that
   name without functions. The table of each of its classes names
   `Object.to_text`, whose declaration in the library file holds the two
   words of the sink as every other module declares them. No program has a
   value of that type to pass. */
static struct type *sink_pointer(struct checker *c)
{
    static const struct name module = {LANG_MODULE, sizeof LANG_MODULE - 1};
    static const struct name name = {LANG_SINK, sizeof LANG_SINK - 1};
    const struct interface *lib = sema_find_library(c, &module);
    const struct symbol *sym = lib != NULL ? sema_library_item(lib, &name)
                                           : NULL;

    if (types_same_name(&c->module_name, &module)) {
        sym = sema_lookup(c, &name);
    }
    if (sym == NULL || sym->kind != SYMBOL_STRUCT || sym->type == NULL ||
        sym->type->kind != TYPE_INTERFACE) {
        struct type *stand_in = types_struct(c->types, module, name);
        stand_in->kind = TYPE_INTERFACE;
        return types_pointer(c->types, stand_in);
    }
    return types_pointer(c->types, sym->type);
}

/* DESIGN: anti.lang.Object declares four public functions whose bodies
   live in the runtime. The checker builds one item per function, so
   `v.type_name()` resolves like any inherited call and lowering finds the
   runtime symbol behind it. The list is built once per session, from
   sema_root_fns, which the tables of sema_class.c read as well. */
void sema_declare_root(struct checker *c)
{
    const struct root_fn *root = sema_root_fns;
    struct type *object = types_object(c->types);
    struct type *sink = sink_pointer(c);
    struct item **members;
    size_t i;

    if (object->member_count > 0) {
        return;
    }
    members = types_alloc_array(c->arena, SEMA_ROOT_COUNT, sizeof *members);
    for (i = 0; i < SEMA_ROOT_COUNT; i++) {
        struct item *it = arena_alloc(c->arena, sizeof *it);
        struct symbol *sym = arena_alloc(c->arena, sizeof *sym);
        struct type **params = arena_alloc(c->arena, 2 * sizeof *params);
        params[0] = types_pointer(c->types, object);
        params[1] = sink;
        it->kind = ITEM_FN;
        it->pub = true;
        it->vis = VIS_PUB;
        it->has_self = true;
        it->runtime = root[i].name;
        it->name.text = root[i].name;
        it->name.length = strlen(root[i].name);
        it->symbol = sym;
        sym->kind = SYMBOL_FN;
        sym->name = it->name;
        sym->item = it;
        sym->type = types_fn(c->types, params, root[i].params + 1,
                             sema_builtin(c, root[i].result));
        members[i] = it;
    }
    object->members = members;
    object->member_count = SEMA_ROOT_COUNT;
}

/* DESIGN: the default of a parameter is a constant expression, which the
   checker evaluates once, or `here`, which each call fills with its own
   position. The parameters with a default end the list, because a call
   gives the others in order and leaves out only the last ones. An
   `extern fn` declares what C declares, and C has no default values. */
static void check_defaults(struct checker *c, struct item *it)
{
    const struct type *fn = it->symbol != NULL ? it->symbol->type : NULL;
    size_t extra = it->has_self ? 1 : 0;
    size_t count = it->param_count + extra;
    struct param_default *list = NULL;
    const struct param *first = NULL;
    size_t i;

    if (fn == NULL || sema_is_error(fn) || fn->kind != TYPE_FN ||
        fn->param_count < count) {
        return;
    }
    for (i = 0; i < it->param_count; i++) {
        struct param *p = &it->params[i];
        struct type *t = fn->params[i + extra];
        struct const_value *v;
        if (p->value == NULL) {
            if (first != NULL) {
                sema_error_at(c, p->pos, "`%.*s` has no default and follows "
                              "`%.*s`, which has one", (int)p->name.length,
                              p->name.text, (int)first->name.length,
                              first->name.text);
            }
            continue;
        }
        if (first == NULL) {
            first = p;
        }
        if (it->kind == ITEM_EXTERN_FN) {
            sema_error_at(c, p->value->pos, "an `extern fn` declares what C "
                          "declares, and C has no default values");
            continue;
        }
        if (!sema_require(c, p->value, sema_check_expr(c, p->value, t), t)) {
            continue;
        }
        if (list == NULL) {
            list = types_alloc_array(c->arena, count, sizeof *list);
        }
        if (p->value->kind == EXPR_HERE) {
            list[i + extra].here = true;
            continue;
        }
        v = arena_alloc(c->arena, sizeof *v);
        if (sema_eval_const(c, p->value, v)) {
            list[i + extra].value = v;
        }
    }
    it->symbol->defaults = list;
    it->symbol->default_count = list != NULL ? count : 0;
}

static enum symbol_kind item_symbol_kind(enum item_kind kind)
{
    switch (kind) {
    case ITEM_FN: return SYMBOL_FN;
    case ITEM_EXTERN_FN: return SYMBOL_EXTERN_FN;
    case ITEM_STRUCT:
    case ITEM_UNION:
    case ITEM_ENUM:
    case ITEM_CLASS:
    case ITEM_INTERFACE: return SYMBOL_STRUCT;
    case ITEM_VAR: return SYMBOL_GLOBAL;
    default: return SYMBOL_CONST;
    }
}

/* The import of the module of imp that stands before it in the file, or
   NULL. */
static const struct import *earlier_import(const struct checker *c,
                                           const struct import *imp)
{
    const struct import *it;

    for (it = c->module->imports; it != imp; it++) {
        if (types_same_name(&it->module, &imp->module)) {
            return it;
        }
    }
    return NULL;
}

/* An import declares the last segment of the module path, or its alias,
   at module level. A file imports a module once, by `P-2` of
   docs/v2-spec.md. The names of a second import are declared all the
   same where they are free, so a use of one gets no message as well. */
void sema_declare_import(struct checker *c, const struct import *imp)
{
    const struct name *module = &imp->module;
    const struct interface *lib;
    const struct import *earlier;
    struct symbol *sym;
    struct name local = *module;
    size_t i;

    for (i = 0; i < module->length; i++) {
        if (module->text[i] >= 'A' && module->text[i] <= 'Z') {
            sema_error_at(c, imp->module_pos, "the module path `%.*s` is not "
                          "lowercase", (int)module->length, module->text);
            return;
        }
        if (module->text[i] == '.') {
            local.text = module->text + i + 1;
            local.length = module->length - i - 1;
        }
    }
    if (types_same_name(module, &c->module_name)) {
        sema_error_at(c, imp->module_pos, "`%.*s` cannot import itself",
                      (int)module->length, module->text);
        return;
    }
    lib = sema_find_library(c, module);
    if (lib == NULL) {
        sema_error_at(c, imp->module_pos, "cannot find module `%.*s`",
                      (int)module->length, module->text);
        sema_note_lost(c, imp->alias.length > 0 ? &imp->alias : &local);
        for (i = 0; i < imp->name_count; i++) {
            sema_note_lost(c, &imp->names[i].name);
        }
        return;
    }
    if (depends_on(c, lib, &c->module_name)) {
        sema_error_at(c, imp->module_pos,
                      "`%.*s` depends on `%.*s`, so the import "
                      "forms a cycle", (int)module->length, module->text,
                      (int)c->module_name.length, c->module_name.text);
        return;
    }
    if (imp->alias.length > 0) {
        local = imp->alias;
    }
    earlier = earlier_import(c, imp);
    if (earlier != NULL) {
        sema_error_at(c, imp->module_pos, "`%.*s` is imported on line %d "
                      "already", (int)module->length, module->text,
                      earlier->module_pos.line);
        if (sema_scope_find_local(&c->module_scope, &local) != NULL) {
            return;
        }
    }
    sym = sema_declare(c, SYMBOL_MODULE, &local, imp->module_pos,
                       "`%.*s` is already declared");
    if (sym != NULL) {
        sym->home = lib;
    }
}

/* The names a direct import of `anti.c` lists. The parser resolves each
   one where it stands and refuses it as the name of a declaration, so the
   module scope holds none of them. */
static void check_c_names(struct checker *c, const struct import *imp)
{
    size_t i;
    size_t j;

    for (i = 0; i < imp->name_count; i++) {
        const struct import_name *n = &imp->names[i];
        if (types_find_c_name(n->name.text, n->name.length) ==
            TYPE_NAME_NONE) {
            sema_error_at(c, n->pos, "`%.*s` has no public item `%.*s`",
                          (int)imp->module.length, imp->module.text,
                          (int)n->name.length, n->name.text);
            sema_note_lost(c, &n->name);
        }
        for (j = 0; j < i; j++) {
            if (types_same_name(&imp->names[j].name, &n->name)) {
                sema_error_at(c, n->pos, "`%.*s` of `%.*s` is listed twice",
                              (int)n->name.length, n->name.text,
                              (int)imp->module.length, imp->module.text);
                break;
            }
        }
    }
}

/* DESIGN: a direct import puts each listed item of the module into the
   module scope under its own name, as `import anti.text.{Builder}` does
   for `Builder`. The entry holds the symbol of the library, the one `text.Builder`
   resolves to, so a use reads the same item either way. The import
   declares the name of the module as a plain one does. The listed names
   go in after the items of the module, so a clash with an item, with the
   name of a module or with a name of another list is found here. It is
   reported at the listed name and names both. */
void sema_declare_direct_names(struct checker *c, const struct import *imp)
{
    const struct interface *lib = sema_find_library(c, &imp->module);
    size_t i;

    if (lib == NULL) {
        return;
    }
    if (sema_name_is(&imp->module, C_MODULE)) {
        check_c_names(c, imp);
        return;
    }
    for (i = 0; i < imp->name_count; i++) {
        const struct import_name *n = &imp->names[i];
        struct symbol *item = sema_module_item(c, lib, &n->name);
        const struct symbol *held;
        if (item == NULL) {
            sema_error_at(c, n->pos, "`%.*s` has no public item `%.*s`",
                          (int)imp->module.length, imp->module.text,
                          (int)n->name.length, n->name.text);
            sema_note_lost(c, &n->name);
            continue;
        }
        held = sema_scope_find_local(&c->module_scope, &n->name);
        if (held != NULL && earlier_import(c, imp) != NULL) {
            continue;
        }
        if (held == NULL) {
            sema_scope_put(&c->module_scope, &n->name, item);
        } else if (held == item) {
            sema_error_at(c, n->pos, "`%.*s` of `%.*s` is listed twice",
                          (int)n->name.length, n->name.text,
                          (int)imp->module.length, imp->module.text);
        } else if (held->kind == SYMBOL_MODULE) {
            sema_error_at(c, n->pos, "`%.*s` of `%.*s` clashes with the "
                          "module `%.*s` imported on line %d",
                          (int)n->name.length, n->name.text,
                          (int)imp->module.length, imp->module.text,
                          (int)n->name.length, n->name.text, held->pos.line);
        } else if (sema_direct_item(held)) {
            sema_error_at(c, n->pos, "`%.*s` of `%.*s` clashes with `%.*s` "
                          "of `%s`", (int)n->name.length, n->name.text,
                          (int)imp->module.length, imp->module.text,
                          (int)n->name.length, n->name.text,
                          held->home->module);
        } else {
            sema_error_at(c, n->pos, "`%.*s` of `%.*s` clashes with `%.*s` "
                          "declared on line %d", (int)n->name.length,
                          n->name.text, (int)imp->module.length,
                          imp->module.text, (int)n->name.length,
                          n->name.text, held->pos.line);
        }
    }
}

/* A framework is named once, and its name is one name of Apple's SDK:
   no path and no empty text, since it becomes -framework <name>. */
void sema_check_frameworks(struct checker *c, const struct link_name *names,
                           size_t count)
{
    size_t i;
    size_t j;

    for (i = 0; i < count; i++) {
        const struct link_name *f = &names[i];
        if (f->name.length == 0) {
            sema_error_at(c, f->pos, "`link framework` names no framework");
        } else if (memchr(f->name.text, '/', f->name.length) ||
                   memchr(f->name.text, '\\', f->name.length) ||
                   memchr(f->name.text, ' ', f->name.length)) {
            sema_error_at(c, f->pos, "`link framework` names a framework of "
                          "Apple's SDK, and `%.*s` is none",
                          (int)f->name.length, f->name.text);
        }
        for (j = 0; j < i; j++) {
            if (types_same_name(&names[j].name, &f->name)) {
                sema_error_at(c, f->pos, "the framework `%.*s` is linked "
                              "twice", (int)f->name.length, f->name.text);
            }
        }
    }
}

/* Declare every item first, so each can be used before its
   declaration. */
void sema_declare_items(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        it->symbol = sema_declare(c, item_symbol_kind(it->kind), &it->name,
                                  it->name_pos, "`%.*s` is already declared");
        if (it->symbol == NULL) {
            continue;
        }
        it->symbol->item = it;
        it->symbol->variadic = it->variadic;
        it->symbol->worker = it->worker;
        it->symbol->may_fail = it->may_fail;
        it->symbol->exported = it->exported;
        it->symbol->doc = it->doc;
        if (it->kind == ITEM_STRUCT || it->kind == ITEM_UNION) {
            it->symbol->type = types_struct(c->types, c->module_name, it->name);
            it->symbol->type->is_union = it->kind == ITEM_UNION;
        } else if (it->kind == ITEM_CLASS) {
            it->symbol->type = types_struct(c->types, c->module_name, it->name);
            it->symbol->type->kind = TYPE_CLASS;
            it->symbol->type->has_abstract = it->is_abstract;
        } else if (it->kind == ITEM_INTERFACE) {
            it->symbol->type = types_struct(c->types, c->module_name, it->name);
            it->symbol->type->kind = TYPE_INTERFACE;
        } else if (it->kind == ITEM_ENUM) {
            /* DESIGN: the underlying type of an enum is c.int unless the
               declaration names one, as an unfixed C enum is an int. */
            struct type *base = it->base != NULL
                                    ? sema_resolve_type(c, it->base)
                                    : types_builtin(c->types, TYPE_I32);
            /* The values of an enum are integers, as the reader of a
               library file requires. A base that is no integer, or the
               enum itself, gave lowering a NULL or a struct to read (S10
               of the audit). The error keeps c.int in its place. */
            if (!types_is_integer(base)) {
                if (!sema_is_error(base)) {
                    sema_error_at(c, it->base->pos, "the underlying type of an "
                                  "enum is an integer type, found `%s`",
                                  sema_tn(base));
                }
                base = types_builtin(c->types, TYPE_I32);
            }
            it->symbol->type =
                types_enum(c->types, c->module_name, it->name, base);
        }
        if (it->symbol->type != NULL) {
            it->symbol->type->members = it->members;
            it->symbol->type->member_count = it->member_count;
        }
    }
}

/* DESIGN: C-4 of docs/v2-spec.md. A class of another module that
   leaves a private abstract function open cannot be inherited, since no
   class outside its module can fill it. One that fills it below, as a
   class of that module may, is inherited as any other. Returns whether
   it refused base. */
static bool refuse_private_abstract(struct checker *c, const struct item *it,
                                    const struct type *base)
{
    const struct type *home = base->generic != NULL ? base->generic : base;
    const struct type *level;
    size_t i;

    if (types_same_name(&home->module, &c->module_name)) {
        return false;
    }
    for (level = base; level != NULL; level = sema_inherited(level)) {
        for (i = 0; i < level->member_count; i++) {
            const struct item *m = level->members[i];
            if (m->kind != ITEM_FN || m->contract != FN_ABSTRACT ||
                m->vis != VIS_PRIVATE ||
                types_primary_member(base, &m->name) != m) {
                continue;
            }
            sema_error_at(c, it->base_pos, "`%s` leaves the private abstract "
                          "function `%.*s` open and cannot be inherited "
                          "outside `%.*s`", sema_tn(base),
                          (int)m->name.length, m->name.text,
                          (int)home->module.length, home->module.text);
            return true;
        }
    }
    return false;
}

/* DESIGN: a class names its base in its header. The base is nested
   whole at offset 0, so the checker resolves it before the fields,
   which put the base at index 0. A base that is not a class is
   refused. A class without `inherits` takes the root
   `anti.lang.Object`, which the compiler declares and which a header
   may name as well. */
static void resolve_base(struct checker *c, struct item *it)
{
    struct symbol *base;
    struct type *base_type;

    if (it->base_name.length == 0) {
        it->symbol->type->base = types_object(c->types);
        return;
    }
    /* A qualified base is a public class of an imported module. */
    if (it->base_module.length > 0) {
        base_type = sema_imported_struct(c, &it->base_module, &it->base_name,
                                         it->base_pos);
        if (sema_is_error(base_type)) {
            return;
        }
    } else {
        base = sema_module_find(c, &it->base_name);
        base_type = base == NULL ? types_declared(c->types, &it->base_name)
                    : base->kind == SYMBOL_STRUCT ? base->type
                                                  : NULL;
    }
    /* A generic base is named with its arguments,
       `inherits Source<T>`. */
    if (base_type != NULL && !sema_is_error(base_type) &&
        (base_type->type_param_count > 0 || it->base_arg_count > 0)) {
        base_type = sema_copy_of(c, base_type, it->base_args,
                                 it->base_arg_count, it->base_pos);
        if (sema_is_error(base_type)) {
            return;
        }
    }
    if (base_type == NULL || base_type->kind != TYPE_CLASS) {
        if (it->base_module.length > 0) {
            sema_error_at(c, it->base_pos, "`%.*s.%.*s` is not a class",
                          (int)it->base_module.length, it->base_module.text,
                          (int)it->base_name.length, it->base_name.text);
        } else if (base_type != NULL || !sema_is_lost(c, &it->base_name)) {
            sema_error_at(c, it->base_pos, "`%.*s` is not a class",
                          (int)it->base_name.length, it->base_name.text);
        }
        return;
    }
    /* The bases of the module are set in the order of the items.
       A chain therefore ends at a base not yet set. A cycle is found
       at the class that would close it, which keeps the root, so
       every walk up a chain ends. */
    if (sema_descends_from(base_type, it->symbol->type)) {
        sema_error_at(c, it->base_pos, "class `%.*s` inherits itself",
                      (int)it->name.length, it->name.text);
        it->symbol->type->base = types_object(c->types);
        return;
    }
    if (refuse_private_abstract(c, it, base_type)) {
        return;
    }
    it->symbol->type->base = base_type;
}

void sema_resolve_bases(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->kind == ITEM_CLASS && it->symbol != NULL) {
            struct context outer;
            sema_enter_within(c, it, &outer);
            resolve_base(c, it);
            sema_leave(c, &outer);
        }
    }
}

/* The interfaces that the header of it names, in their order. A name
   that is no interface is refused, and so is one named twice, by `C-14`
   of docs/v2-spec.md. */
static void resolve_implements(struct checker *c, struct item *it)
{
    struct type *t = it->symbol->type;
    size_t i;

    t->implements = types_alloc_array(c->arena, it->implement_count + 1,
                                      sizeof *t->implements);
    for (i = 0; i < it->implement_count; i++) {
        struct type_expr *x = it->implements[i];
        struct type *iface = sema_resolve_pointee(c, x);
        if (sema_is_error(iface)) {
            continue;
        }
        if (iface->kind != TYPE_INTERFACE) {
            sema_error_at(c, x->pos, "`%s` is no interface", sema_tn(iface));
            continue;
        }
        if (types_implements(t, iface) != NULL) {
            sema_error_at(c, x->pos, "`%s` implements `%s` twice", sema_tn(t),
                          sema_tn(iface));
            continue;
        }
        t->implements[t->implement_count++] = iface;
    }
}

void sema_resolve_implements(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct context outer;
        if (it->symbol == NULL) {
            continue;
        }
        sema_enter_within(c, it, &outer);
        if (it->implement_count > 0) {
            resolve_implements(c, it);
        }
        if (it->kind == ITEM_INTERFACE) {
            sema_generic_ready(c, it->symbol->type);
        }
        sema_leave(c, &outer);
    }
}

/* Whether the number after before, the bits of a value of base, is
   still a value of base. */
static bool follows_in(const struct type *base, uint64_t before)
{
    int bits = types_bits(base);
    uint64_t top;

    if (types_is_signed(base)) {
        top = bits < 64 ? ((uint64_t)1 << (bits - 1)) - 1 : INT64_MAX;
        return sema_signed_bits(before) < (int64_t)top;
    }
    top = bits < 64 ? ((uint64_t)1 << bits) - 1 : UINT64_MAX;
    return before < top;
}

/* Whether the name e is the value of the enum checked now whose
   expression holds it, or a value after it, which it refuses. */
bool sema_later_enum_value(struct checker *c, const struct expr *e)
{
    const struct item *it = c->enum_item;
    size_t k;

    for (k = c->enum_value; it != NULL && k < it->param_count; k++) {
        if (types_same_name(&it->params[k].name, &e->as.name)) {
            sema_error_at(c, e->pos, "a value of `%.*s` names the values "
                          "before it alone, and `%.*s` is not one",
                          (int)it->name.length, it->name.text,
                          (int)e->as.name.length, e->as.name.text);
            return true;
        }
    }
    return false;
}

/* DESIGN: R054 of "Answers of 2026-10-18". The expression of a value of
   an enum names the values before it by their bare names, as
   `All = Read | Write`. Each is a constant of the base of the enum that
   holds its number, so the operators of integers take it, and a later
   value is refused, so no cycle forms. The names live in a scope of the
   expression alone. */
static void check_enum_value(struct checker *c, struct item *it,
                             const struct struct_field *values, size_t j,
                             struct const_value *v, bool *folded)
{
    struct type *base = it->symbol->type->base;
    struct expr *e = it->params[j].value;
    struct scope earlier;
    size_t k;

    memset(&earlier, 0, sizeof earlier);
    sema_enter_scope(c, &earlier);
    for (k = 0; k < j; k++) {
        struct symbol *sym;
        struct const_value *number;
        if (sema_scope_find_local(&earlier, &values[k].name) != NULL) {
            continue;
        }
        sym = sema_declare(c, SYMBOL_CONST, &values[k].name, values[k].pos,
                           "`%.*s` is already declared in this block");
        number = arena_alloc(c->arena, sizeof *number);
        memset(number, 0, sizeof *number);
        number->kind = CONST_INT;
        number->type = base;
        number->as.integer = values[k].number;
        sym->type = base;
        sym->value = number;
        sym->state = EVAL_DONE;
    }
    c->enum_item = it;
    c->enum_value = j;
    *folded = !sema_refuse_value_parts(c, e) &&
              sema_require(c, e, sema_check_expr(c, e, base), base) &&
              sema_eval_const(c, e, v);
    c->enum_item = NULL;
    sema_leave_scope(c, &earlier);
}

/* DESIGN: the values of an enum live in its fields, each with the
   enum as its type. A value without `=` follows the one before it,
   starting at 0, as C numbers an enumerator. */
static void declare_enum_values(struct checker *c, struct item *it)
{
    struct struct_field *values;
    size_t j;

    values = types_alloc_array(c->arena, it->param_count + 1, sizeof *values);
    for (j = 0; j < it->param_count; j++) {
        size_t k;
        values[j].name = it->params[j].name;
        values[j].pos = it->params[j].pos;
        values[j].doc = it->params[j].doc;
        values[j].type = it->symbol->type;
        values[j].value = it->params[j].value;
        /* DESIGN: a value without `=` follows the one before it and
           the first is 0, as C numbers an enumerator. It must fit the
           base, as a value written with `=` must. */
        values[j].number = j == 0 ? 0 : values[j - 1].number + 1;
        if (j > 0 && it->params[j].value == NULL &&
            !follows_in(it->symbol->type->base, values[j - 1].number)) {
            sema_error_at(c, values[j].pos,
                          "`%.*s` follows `%.*s` and does not fit `%s`",
                          (int)values[j].name.length, values[j].name.text,
                          (int)values[j - 1].name.length,
                          values[j - 1].name.text,
                          sema_tn(it->symbol->type->base));
        }
        if (it->params[j].value != NULL) {
            struct const_value v;
            bool folded;
            /* DESIGN: every value of an enum is a number the checker
               knows, since `switch` covers the values and the C header
               writes them. A value computed from `size_of` differs per
               target and is refused as the N of `align(N)` is, by T021
               of `docs/audit/tests-findings.md`. */
            check_enum_value(c, it, values, j, &v, &folded);
            if (folded) {
                if (v.kind == CONST_INT) {
                    values[j].number = v.as.integer;
                } else if (v.kind == CONST_SYMBOLIC) {
                    sema_error_at(c, it->params[j].value->pos,
                                  "a value of an enum is a constant, not a "
                                  "value computed from `size_of`");
                }
            }
        }
        for (k = 0; k < j; k++) {
            if (types_same_name(&values[k].name, &values[j].name)) {
                sema_error_at(c, values[j].pos, "enum `%.*s` has two values "
                              "named `%.*s`", (int)it->name.length,
                              it->name.text, (int)values[j].name.length,
                              values[j].name.text);
            }
        }
    }
    types_set_fields(c->types, it->symbol->type, values, it->param_count);
}

/* DESIGN: the value of an enum may name a value of an enum declared
   later in the module, directly or through a constant, by T206 of
   docs/audit/tests-findings.md. The values of that enum are declared
   where the name reaches them, in the context of its declaration, so
   the values of the enum checked now are not in scope there. A value
   that reaches its own enum again depends on itself. */
static void declare_enum(struct checker *c, struct item *it)
{
    struct context at = sema_declaration_context(c, it);
    struct context outer;
    const struct item *item = c->enum_item;
    size_t value = c->enum_value;

    ptr_set_add(&c->enums_started, it->symbol->type);
    sema_enter(c, &at, &outer);
    declare_enum_values(c, it);
    sema_leave(c, &outer);
    c->enum_item = item;
    c->enum_value = value;
    ptr_set_add(&c->enums_declared, it->symbol->type);
}

/* Whether the values of the enum t can be read at use. An enum of the
   module whose values are not declared yet has them declared here. One
   whose values are being declared depends on itself, which is
   reported. An enum of another module has its values already. */
bool sema_enum_values_ready(struct checker *c, const struct type *t,
                            struct pos use)
{
    const struct module *module = c->module;
    size_t i;

    if (c->enums_ready || ptr_set_has(&c->enums_declared, t)) {
        return true;
    }
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol == NULL || it->kind != ITEM_ENUM ||
            it->symbol->type != t) {
            continue;
        }
        if (ptr_set_has(&c->enums_started, t)) {
            sema_error_at(c, use, "`%.*s` depends on itself",
                          (int)it->name.length, it->name.text);
            return false;
        }
        declare_enum(c, it);
        return true;
    }
    return true;
}

void sema_declare_enums(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL && it->kind == ITEM_ENUM &&
            !ptr_set_has(&c->enums_started, it->symbol->type)) {
            declare_enum(c, it);
        }
    }
    c->enums_ready = true;
}

/* DESIGN: `own` says the object deletes what the field holds, by `M-8` of
   docs/v2-spec.md, so the field has a type that `delete` takes. A `List`, a
   `Map` and a `Set` stand inline, and `own` there covers their elements. Any
   other class value is torn down with the object already. */
static void check_own_field(struct checker *c, const struct struct_field *f)
{
    const struct type *ft = f->type;

    if (!f->owned || sema_is_error(ft)) {
        return;
    }
    if (ft->kind != TYPE_POINTER && ft->kind != TYPE_SLICE &&
        ft->kind != TYPE_STR && !sema_is_collection(ft)) {
        sema_error_at(c, f->pos, "`own` stands on a field of a class");
    }
}

/* The declared fields of it, each with its type and bitfield width,
   refusing a name used twice. */
static void resolve_fields(struct checker *c, struct item *it,
                           struct struct_field *fields)
{
    struct context next = c->ctx;
    struct context sized;
    size_t j;

    next.target_sized = true;
    next.plain_fns = it->exported;
    for (j = 0; j < it->param_count; j++) {
        size_t k;
        fields[j].name = it->params[j].name;
        fields[j].pos = it->params[j].pos;
        fields[j].name_pos = it->params[j].name_pos.line != 0
                                 ? it->params[j].name_pos
                                 : it->params[j].pos;
        fields[j].doc = it->params[j].doc;
        fields[j].form = it->params[j].form;
        fields[j].vis = it->params[j].vis;
        fields[j].owned = it->params[j].owned;

        if (it->kind == ITEM_CLASS && sema_name_is(&fields[j].name, "super")) {
            sema_error_at(c, fields[j].name_pos, "`super` is the base of the "
                          "class `%.*s`, so no member takes its name",
                          (int)it->name.length, it->name.text);
        }
        fields[j].value = it->params[j].value;
        sema_enter(c, &next, &sized);
        fields[j].type = sema_resolve_type(c, it->params[j].type);
        sema_leave(c, &sized);
        if (it->kind != ITEM_CLASS &&
            sema_refuse_class_part(c, fields[j].pos,
                                   it->kind == ITEM_UNION ? "a union"
                                                          : "a struct",
                                   fields[j].type)) {
            fields[j].type = sema_builtin(c, TYPE_ERROR);
        }
        if (it->params[j].bits != NULL ||
            types_field_is_unit_break(&fields[j])) {
            fields[j].bits = bitfield_width(c, &it->params[j],
                                            fields[j].type);
        }
        if (it->kind == ITEM_UNION && types_field_is_unit_break(&fields[j])) {
            sema_error_at(c, fields[j].pos, "a union holds no zero-width "
                          "bitfield");
        }
        for (k = 0; k < j && !types_field_is_unit_break(&fields[j]); k++) {
            if (types_same_name(&fields[k].name, &fields[j].name)) {
                sema_error_at(c, fields[j].pos, "%s `%.*s` has two fields "
                              "named `%.*s`",
                              it->kind == ITEM_UNION   ? "union"
                              : it->kind == ITEM_CLASS ? "class"
                                                       : "struct",
                              (int)it->name.length, it->name.text,
                              (int)fields[j].name.length, fields[j].name.text);
            }
        }
    }
}

/* The fields of a struct, union or class, with their checks, their
   defaults and the layout attributes of the item. */
static void declare_fields(struct checker *c, struct item *it)
{
    struct struct_field *fields;
    size_t base_fields;
    size_t j;

    /* DESIGN: a class carries its base as field 0, named `super`.
       resolve_fields refuses the name for a declared field of a class,
       and `self.super` is then ordinary field access. The base is
       nested whole, so the C rules of struct layout place it at
       offset 0 and the class's own fields after it. */
    base_fields = it->kind == ITEM_CLASS ? 1 : 0;
    fields = types_alloc_array(c->arena, it->param_count + base_fields,
                               sizeof *fields);
    if (base_fields != 0) {
        static const char super_text[] = "super";
        fields[0].name.text = super_text;
        fields[0].name.length = sizeof super_text - 1;
        fields[0].pos = it->name_pos;
        fields[0].form = FIELD_BASE;
        /* A base that resolve_base refused leaves no base type. The
           field then has the error type, so a use of `self.super` gives
           no second message and reads no base. */
        fields[0].type = it->symbol->type->base != NULL
                             ? it->symbol->type->base
                             : sema_builtin(c, TYPE_ERROR);
    }
    fields += base_fields;
    resolve_fields(c, it, fields);
    for (j = 0; j < it->param_count; j++) {
        check_own_field(c, &fields[j]);
    }
    types_set_fields(c->types, it->symbol->type, fields - base_fields,
                     it->param_count + base_fields);
    it->symbol->type->unfilled = false;
    it->symbol->type->packed = it->packed;
    if (it->align != NULL) {
        it->symbol->type->align = alignment(c, it->align);
    }
    sema_generic_ready(c, it->symbol->type);
}

/* The defaults of the fields of a struct, union or class, once every
   type of the file has its fields. A default is checked against the
   type of its field, so the value that lowering writes is complete and
   typed. It is a constant expression, and its value is kept for the
   library file. It takes a length computed from `size_of`, as the type
   of its field does, by R043 of "Rules of 2026-10-13". The copies of a
   generic that were filled with its fields take the values of its
   defaults after them. */
bool sema_field_default(struct checker *c, struct item *it, size_t j)
{
    struct type *t = it->symbol->type;
    size_t base_fields = it->kind == ITEM_CLASS ? 1 : 0;
    struct struct_field *f;
    struct const_value *v;
    struct context sized;
    struct context outer;

    if (j >= it->param_count || base_fields + j >= t->field_count) {
        return false;
    }
    f = &t->fields[base_fields + j];
    /* A default whose fold reaches its own field names itself, which no
       order of the file folds. Where the way back passes through a
       constant, the constant is the cycle. */
    if (f->default_state == 1 && c->folding != NULL) {
        sema_error_at(c, it->params[j].value->pos, "`%.*s` depends on itself",
                      (int)c->folding->name.length, c->folding->name.text);
        return false;
    }
    if (f->default_state == 1) {
        sema_error_at(c, it->params[j].value->pos, "the default of `%.*s` "
                      "depends on itself", (int)f->name.length, f->name.text);
        return false;
    }
    if (f->default_state == 2) {
        return f->constant != NULL;
    }
    if (it->params[j].value == NULL ||
        sema_refuse_runtime_parts(c, it->params[j].value)) {
        f->default_state = 2;
        return false;
    }
    /* The check of a name of a function finds no type before the
       functions have theirs, so check_function_defaults takes such a
       default after them, by T395 of docs/audit/tests-findings.md. */
    if (sema_names_function(c, it->params[j].value)) {
        return false;
    }
    f->default_state = 1;
    sema_enter_within(c, it, &outer);
    sema_enter_sized(c, &sized);
    sema_place_class(c, it->params[j].value);
    if (sema_require(c, it->params[j].value,
                     sema_check_expr(c, it->params[j].value, f->type),
                     f->type)) {
        v = arena_alloc(c->arena, sizeof *v);
        if (sema_eval_const(c, it->params[j].value, v) &&
            !sema_bitfield_constant(c, it->params[j].value, f) &&
            !(f->owned &&
              sema_refuse_owned_default(c, it->params[j].value, v))) {
            f->constant = v;
        }
    }
    sema_leave(c, &sized);
    sema_leave(c, &outer);
    f->default_state = 2;
    return f->constant != NULL;
}

static void check_field_defaults(struct checker *c, struct item *it)
{
    size_t j;

    for (j = 0; j < it->param_count; j++) {
        sema_field_default(c, it, j);
    }
    sema_generic_defaults(c, it->symbol->type);
}

/* The defaults of the fields of it that name a function, which
   check_field_defaults leaves until the functions have their types. Each
   is checked against the type of its field. A name of a function is no
   constant, so lowering writes it from the expression. A function that a
   library file cannot carry is refused. */
static void check_function_defaults(struct checker *c, struct item *it)
{
    struct type *t = it->symbol->type;
    size_t base_fields = it->kind == ITEM_CLASS ? 1 : 0;
    size_t j;

    for (j = 0; j < it->param_count && base_fields + j < t->field_count;
         j++) {
        struct expr *value = it->params[j].value;
        struct type *ft = t->fields[base_fields + j].type;
        struct context sized;
        if (value == NULL || !sema_names_function(c, value)) {
            continue;
        }
        /* DESIGN: a field of a struct takes a constant default, by `T-6`
           of docs/v2-spec.md, and a function is no constant expression,
           by `S-10`. A class field keeps the named function that `F-8`
           gives it. */
        if (it->kind == ITEM_STRUCT) {
            sema_error_at(c, value->pos, "a field of a struct takes a "
                          "constant default, and a function is none");
            continue;
        }
        sema_enter_sized(c, &sized);
        sema_place_class(c, value);
        if (sema_require(c, value, sema_check_expr(c, value, ft), ft)) {
            sema_refuse_uncarried_function(c, value);
        }
        sema_leave(c, &sized);
    }
}

/* Refuse a struct, a union or a class t that contains
   itself or nests deeper than TYPES_NEST_MAX levels, at pos. The field
   that closes it takes the type error. */
void sema_check_nesting(struct checker *c, struct type *t, struct pos pos)
{
    const char *kind = t->kind == TYPE_CLASS ? "class"
                       : t->is_union         ? "union"
                                             : "struct";
    enum nest_result nest = types_nest(t, sema_builtin(c, TYPE_ERROR));

    if (nest == NEST_CYCLE) {
        sema_error_at(c, pos, "%s `%s` contains itself", kind, sema_tn(t));
    } else if (nest == NEST_DEEP) {
        sema_error_at(c, pos, "the values of %s `%s` nest deeper than %d "
                      "levels", kind, sema_tn(t), TYPES_NEST_MAX);
    }
}

/* Whether it declares a struct, a union or a class. */
static bool declares_fields(const struct item *it)
{
    return it->symbol != NULL &&
           (it->kind == ITEM_STRUCT || it->kind == ITEM_UNION ||
            it->kind == ITEM_CLASS);
}

/* A field `Cell<N>` of N fills the copy before N has its fields, and the
   check of the copy would keep a height that lacks them. */
void sema_open_fields(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        if (declares_fields(module->items[i])) {
            module->items[i]->symbol->type->unfilled = true;
        }
    }
}

/* How many types whose fields need each other stand in one chain. Each
   takes a frame of the checker's own stack. */
#define FIELDS_DEPTH_MAX 64

/* Declare the fields of it in the context of its declaration, wherever
   they are first asked for. */
static void start_fields(struct checker *c, struct item *it)
{
    struct context at = sema_declaration_context(c, it);
    struct context outer;
    const struct item *item = c->enum_item;

    ptr_set_add(&c->fields_started, it->symbol->type);
    /* The value of an enum may ask, and its own names are not in scope
       here. */
    c->enum_item = NULL;
    c->fields_depth++;
    sema_enter(c, &at, &outer);
    declare_fields(c, it);
    sema_leave(c, &outer);
    c->fields_depth--;
    c->enum_item = item;
    ptr_set_add(&c->fields_declared, it->symbol->type);
}

/* DESIGN: a length, a width or an alignment may read a constant whose
   type the file declares later, so the fields of that type are declared
   where its value or its field is read, by T1188 of
   docs/audit/tests-findings.md. The values of an enum are declared the
   same way. A type whose fields are being declared depends on itself,
   which is reported at use. A copy has the place of its generic, and a
   class needs the fields of its bases as well. A type of another module
   has its fields already. */
bool sema_fields_ready(struct checker *c, const struct type *t,
                       struct pos use)
{
    const struct module *module = c->module;
    size_t i;

    for (; t != NULL && !c->fields_ready;
         t = t->kind == TYPE_CLASS ? t->base : NULL) {
        const struct type *own = t->generic != NULL ? t->generic : t;
        if (ptr_set_has(&c->fields_declared, own)) {
            continue;
        }
        if (ptr_set_has(&c->fields_started, own)) {
            sema_error_at(c, use, "`%s` depends on itself", sema_tn(t));
            return false;
        }
        for (i = 0; i < module->item_count; i++) {
            struct item *it = module->items[i];
            if (!declares_fields(it) || it->symbol->type != own) {
                continue;
            }
            if (c->fields_depth >= FIELDS_DEPTH_MAX) {
                sema_error_at(c, use, "`%s` needs a chain of more than %d "
                              "types", sema_tn(t), FIELDS_DEPTH_MAX);
                return false;
            }
            start_fields(c, it);
            break;
        }
    }
    return true;
}

/* DESIGN: the fields of every struct, union and class of the file are
   declared first, in the order of the file or where a length asks for
   them, and every field default is checked and evaluated after them. A
   default may then name a type the file declares later, with the fields
   its literal names, T265 of docs/audit/tests-findings.md. A class
   literal in a default holds one item per field of its class, so the
   library file carries a whole value, T149. The order of the types in a
   file never matters for a default, by "Answers of 2026-11-17" in
   docs/decisions.md. The refusal of a type that contains itself or nests
   too deep follows. */
void sema_declare_all_fields(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (declares_fields(it) &&
            !ptr_set_has(&c->fields_started, it->symbol->type)) {
            start_fields(c, it);
        }
    }
    c->fields_ready = true;
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (declares_fields(it)) {
            struct context outer;
            sema_enter_within(c, it, &outer);
            check_field_defaults(c, it);
            sema_leave(c, &outer);
        }
    }
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (declares_fields(it)) {
            sema_check_nesting(c, it->symbol->type, it->name_pos);
        }
    }
}

void sema_declare_function_types(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL &&
            (it->kind == ITEM_FN || it->kind == ITEM_EXTERN_FN)) {
            it->symbol->type = sema_function_type(c, it);
        }
    }
}

/* DESIGN: a function of a struct body carries the name `T.f`, so its
   symbol is `module.T.f`, one segment more than a free function. It
   is not declared in the module scope, because it is reached through
   its type. */
static void declare_members(struct checker *c, struct item *it)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        struct item *m = it->members[j];
        struct symbol *sym = m->symbol != NULL
                                 ? m->symbol
                                 : arena_alloc(c->arena, sizeof *sym);
        struct name text;
        bool clashes;
        size_t k;
        if (it->kind == ITEM_CLASS && sema_name_is(&m->name, "super")) {
            sema_error_at(c, m->name_pos, "`super` is the base of the class "
                          "`%.*s`, so no member takes its name",
                          (int)it->name.length, it->name.text);
        }
        /* A second `construct` has the message of check_one_construct,
           which names the static function that stands for another
           maker. */
        for (k = 0; k < j && !sema_name_is(&m->name, "construct"); k++) {
            if (types_same_name(&it->members[k]->name, &m->name)) {
                sema_error_at(c, m->name_pos, "`%.*s` declares `%.*s` twice",
                              (int)it->name.length, it->name.text,
                              (int)m->name.length, m->name.text);
            }
        }
        /* DESIGN: `c.size` names one member, the field or a function a
           call reaches, by "Functions" in docs/anti-object-model.md. A
           field and a function of one name in one body could be neither
           for certain, so the function declares the name twice, by T185
           of docs/audit/tests-findings.md. `E.low` names a value of an
           enum, so a function or a constant of its body with the name of
           a value could never be reached, and declares the name twice as
           well. */
        clashes = ((it->kind == ITEM_CLASS || it->kind == ITEM_STRUCT) &&
                   m->kind == ITEM_FN) ||
                  it->kind == ITEM_ENUM;
        for (k = 0; clashes && k < it->param_count; k++) {
            if (types_same_name(&it->params[k].name, &m->name)) {
                sema_error_at(c, m->name_pos, "`%.*s` declares `%.*s` twice",
                              (int)it->name.length, it->name.text,
                              (int)m->name.length, m->name.text);
            }
        }
        text = types_member_symbol(c->arena, &it->name, m);
        if (m->contract == FN_ABSTRACT && it->kind == ITEM_CLASS) {
            it->symbol->type->has_abstract = true;
        }
        /* A constant of a body is folded where it is named. */
        /* DESIGN: every public function of an exported struct or enum has
           the C symbol `Type_fn`, because the generated header declares
           a prototype for each one. A hook has none, since C has no
           operators, by `P-10` of docs/v2-spec.md. */
        if (it->exported && m->kind == ITEM_FN && m->pub && !m->is_operator) {
            m->exported = true;
        }
        sym->kind = m->kind != ITEM_CONST  ? SYMBOL_FN
                                           : SYMBOL_CONST;
        sym->name = text;
        sym->pos = m->name_pos;
        sym->item = m;
        sym->exported = m->exported;
        sym->may_fail = m->may_fail;
        sym->doc = m->doc;

        m->symbol = sym;
        if (m->kind == ITEM_FN) {
            sym->type = sema_function_type(c, m);
        }
    }
}

/* DESIGN: the default of a field is checked with the fields, before
   the members of a body are declared, and it may name a constant of a
   class, `Name.NAME`, by T019 of docs/audit/tests-findings.md. The
   symbol of every constant of a body is therefore made first, and
   declare_members fills in the rest of it. A constant is folded where
   it is named, so the symbol needs nothing more. */
void sema_declare_body_constants(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol == NULL || it->symbol->type == NULL) {
            continue;
        }
        for (j = 0; j < it->member_count; j++) {
            struct item *m = it->members[j];
            struct symbol *sym;
            if (m->kind != ITEM_CONST) {
                continue;
            }
            sym = arena_alloc(c->arena, sizeof *sym);
            sym->kind = SYMBOL_CONST;
            sym->name = types_member_symbol(c->arena, &it->name, m);
            sym->pos = m->name_pos;
            sym->item = m;
            m->symbol = sym;
        }
    }
}

/* The members of every body, the export mark of every type and the
   constants of the module. */
void sema_declare_all_members(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL && it->symbol->type != NULL) {
            struct context outer;
            sema_enter_within(c, it, &outer);
            declare_members(c, it);
            sema_leave(c, &outer);
        }
    }
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL &&
            (it->kind == ITEM_STRUCT || it->kind == ITEM_UNION ||
             it->kind == ITEM_CLASS || it->kind == ITEM_ENUM)) {
            it->symbol->type->item_exported = it->exported;
        }
    }
    c->fns_typed = true;
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL && it->kind == ITEM_CONST) {
            sema_const_symbol(c, it->symbol, it->name_pos);
        } else if (it->symbol != NULL && it->kind == ITEM_VAR) {
            sema_module_variable(c, it->symbol);
        }
    }
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol != NULL && it->symbol->type != NULL &&
            (it->kind == ITEM_STRUCT || it->kind == ITEM_UNION ||
             it->kind == ITEM_CLASS)) {
            struct context outer;
            sema_enter_within(c, it, &outer);
            check_function_defaults(c, it);
            sema_leave(c, &outer);
        }
    }
    /* DESIGN: a constant of a body holds a value of the program
       text, as a constant of the module does. It is checked whether or
       not code reads it, by T057 of
       docs/audit/tests-findings.md, so a value that is no constant
       expression is refused in a constant that nothing reads. A body of a
       generic type folds it with its type parameters open, as its
       first copy did, and each copy puts its arguments into the value.
       A library file then carries it, by T202 of
       docs/audit/tests-findings.md. */
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        size_t j;
        if (it->symbol == NULL || it->symbol->type == NULL) {
            continue;
        }
        for (j = 0; j < it->member_count; j++) {
            struct item *m = it->members[j];
            if (m->kind == ITEM_CONST && m->symbol != NULL) {
                sema_const_symbol(c, m->symbol, m->name_pos);
            }
        }
    }
}

/* Refuse `keep` on a parameter whose type holds no pointer, by `M-13` of
   docs/v2-spec.md. The parameter of a struct type is read here, once the
   fields of every struct are declared. */
static void check_keeps(struct checker *c, const struct item *it)
{
    const struct type *fn = it->symbol != NULL ? it->symbol->type : NULL;
    size_t extra = it->has_self ? 1 : 0;
    size_t i;

    if (fn == NULL || fn->kind != TYPE_FN) {
        return;
    }
    /* The object ends with the call, so no reference to it outlives it. */
    if (it->keep_self && it->owner != NULL && it->owner->kind == ITEM_CLASS &&
        sema_name_is(&it->name, "destruct")) {
        sema_error_at(c, it->name_pos, "`destruct` keeps no `self`, since the "
                      "object ends with it");
    }
    for (i = 0; i < it->param_count && i + extra < fn->param_count; i++) {
        const struct type *t = fn->params[i + extra];
        /* W-1 and W-2: the call alone has the value. */
        if (it->params[i].keep && types_is_format(t)) {
            sema_error_at(c, it->params[i].pos,
                          "no function stores a `" LANG_FORMAT
                          "`, so `keep` does not stand on one");
        } else if (it->params[i].keep && !sema_holds_pointer(t)) {
            sema_error_at(c, it->params[i].pos,
                          "`keep` stands on a parameter that holds a pointer");
        }
    }
}

/* Every body calls with the defaults, so they are known before the first
   body is checked. */
void sema_check_signatures(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct context outer;
        if (it->kind == ITEM_FN || it->kind == ITEM_EXTERN_FN) {
            check_defaults(c, it);
            check_keeps(c, it);
        }
        if (it->kind == ITEM_FN && it->worker) {
            sema_check_worker(c, it);
        }
        sema_enter_within(c, it, &outer);
        for (j = 0; it->symbol != NULL && j < it->member_count; j++) {
            if (it->members[j]->kind == ITEM_FN) {
                check_defaults(c, it->members[j]);
                check_keeps(c, it->members[j]);
            }
        }
        sema_leave(c, &outer);
    }
}
