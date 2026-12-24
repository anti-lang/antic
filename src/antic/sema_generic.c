/* The generics of the checker: type parameters and constraints, the
   copies of generic types, substitution and inference, and the strip of
   generics before the later passes. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* DESIGN: the checker's part of generics. A generic declares its type
   parameters, each a TYPE_PARAM that meets the hooks and the interfaces
   of its constraints. The body is checked once, against the parameters,
   so an operation the constraints do not give is an error where the
   generic is written. A use names a copy, whose arguments are checked
   against the constraints where it stands. A copy of a struct or a class
   is a type the checker builds by putting the arguments in
   place of the parameters. A call of a generic function puts them into
   its signature, from the written arguments or from the types of the
   values it is given. `sema_compile_copies` of `sema_copies.c` compiles
   every copy at the end of `sema_check`, and refuses a copy it cannot
   make yet with the reason. */

/* The hook table, in the order of the bits of a TYPE_PARAM: the twelve
   names of `C-20` of docs/v2-spec.md. */
static const char *const hook_names[] = {
    LANG_HOOK_EQ, LANG_HOOK_LT, LANG_HOOK_HASH, "add", "sub", "mul", "div",
    "neg", LANG_HOOK_INDEX, LANG_HOOK_SET_INDEX, LANG_HOOK_ITER,
    LANG_HOOK_NEXT
};

#define HOOK_COUNT (sizeof hook_names / sizeof hook_names[0])

_Static_assert(HOOK_COUNT == TYPE_PARAM_FLOAT_BIT,
               "TYPE_PARAM_FLOAT stands after the bits of the hook table");

/* The hooks of `anti.lang.Float` beside TYPE_PARAM_FLOAT: the arithmetic,
   `lt` and `eq`. */
static const char *const float_hooks[] = {
    "add", "sub", "mul", "div", "neg", "lt", "eq"
};

static int hook_index(const struct name *name)
{
    size_t i;

    for (i = 0; i < HOOK_COUNT; i++) {
        if (sema_name_is(name, hook_names[i])) {
            return (int)i;
        }
    }
    return -1;
}

bool sema_operator_named(const struct name *name)
{
    return hook_index(name) >= 0;
}

static int hook_of(const char *text)
{
    struct name name;

    name.text = text;
    name.length = strlen(text);
    return hook_index(&name);
}

bool sema_operator_signs(const struct name *name)
{
    int i = hook_index(name);

    /* The names before `index` in the list of the hooks. */
    return i >= 0 && i < hook_of(LANG_HOOK_INDEX);
}

/* Declarations */

/* The type parameter named name among the generics around the code
   being checked. Those are the function, the
   functions around an anonymous one and the classes around a type. */
struct symbol *sema_type_param_find(const struct checker *c,
                                    const struct name *name)
{
    const struct item *f;
    const struct item *w;
    size_t i;

    for (f = c->ctx.signature != NULL ? c->ctx.signature : c->ctx.function; f != NULL;
         f = f->enclosing) {
        for (i = 0; i < f->type_param_count; i++) {
            if (f->type_params[i].symbol != NULL &&
                types_same_name(&f->type_params[i].name, name)) {
                return f->type_params[i].symbol;
            }
        }
    }
    w = c->ctx.within;
    for (i = 0; w != NULL && i < w->type_param_count; i++) {
        if (w->type_params[i].symbol != NULL &&
            types_same_name(&w->type_params[i].name, name)) {
            return w->type_params[i].symbol;
        }
    }
    return NULL;
}

/* Whether the code being checked stands inside a generic, where a use
   names a copy only once the generic has one. */
static bool in_generic(const struct checker *c)
{
    const struct item *f;
    const struct item *w;

    for (f = c->ctx.signature != NULL ? c->ctx.signature : c->ctx.function; f != NULL;
         f = f->enclosing) {
        if (f->type_param_count > 0) {
            return true;
        }
    }
    w = c->ctx.within;
    return w != NULL && w->type_param_count > 0;
}

/* Give each type parameter of it its type and its symbol. */
static void declare_params(struct checker *c, struct item *it)
{
    size_t i;
    size_t j;

    for (i = 0; i < it->type_param_count; i++) {
        struct type_param *tp = &it->type_params[i];
        struct symbol *sym = arena_alloc(c->arena, sizeof *sym);
        for (j = 0; j < i; j++) {
            if (types_same_name(&it->type_params[j].name, &tp->name)) {
                sema_error_at(c, tp->pos, "`%.*s` names two type parameters "
                              "`%.*s`", (int)it->name.length, it->name.text,
                              (int)tp->name.length, tp->name.text);
            }
        }
        tp->type = types_param(c->types, tp->name);
        tp->type->param = tp;
        tp->type->declared_by = it;
        sym->name = tp->name;
        sym->pos = tp->pos;
        sym->kind = SYMBOL_STRUCT;
        sym->type = tp->type;
        tp->symbol = sym;
    }
}

void sema_declare_generics(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol == NULL) {
            continue;
        }
        declare_params(c, it);
        if (it->type_param_count > 0 && it->symbol->type != NULL) {
            struct type *g = it->symbol->type;
            g->type_param_count = it->type_param_count;
            g->type_params = types_alloc_array(c->arena, it->type_param_count,
                                               sizeof *g->type_params);
            for (j = 0; j < it->type_param_count; j++) {
                g->type_params[j] = it->type_params[j].type;
            }
        }
        for (j = 0; j < it->member_count; j++) {
            declare_params(c, it->members[j]);
        }
    }
}

static void add_iface(struct checker *c, struct type *p, struct type *iface)
{
    struct type **ifaces;
    size_t i;

    for (i = 0; i < p->iface_count; i++) {
        if (p->ifaces[i] == iface) {
            return;
        }
    }
    ifaces = types_alloc_array(c->arena, p->iface_count + 1, sizeof *ifaces);
    if (p->iface_count > 0) {
        memcpy(ifaces, p->ifaces, p->iface_count * sizeof *ifaces);
    }
    ifaces[p->iface_count++] = iface;
    p->ifaces = ifaces;
}

/* Add the constraint r to the set of p. */
static void add_constraint(struct checker *c, struct type *p,
                           const struct constraint_ref *r)
{
    struct type *t;
    struct symbol *sym;
    int hook;
    size_t i;

    if (r->module.length == 0 && (hook = hook_index(&r->name)) >= 0) {
        p->hooks |= 1u << hook;
        return;
    }
    if (r->module.length == 0) {
        sym = sema_module_find(c, &r->name);
        if (sym == NULL && sema_name_is(&r->name, LANG_FLOAT)) {
            for (i = 0; i < sizeof float_hooks / sizeof float_hooks[0]; i++) {
                p->hooks |= 1u << hook_of(float_hooks[i]);
            }
            p->hooks |= TYPE_PARAM_FLOAT;
            return;
        }
        if (sym == NULL && sema_name_is(&r->name, LANG_DEFAULT)) {
            p->hooks |= TYPE_PARAM_DEFAULT;
            return;
        }
        if (sym == NULL && sema_name_is(&r->name, LANG_TEXT)) {
            p->hooks |= TYPE_PARAM_TEXT;
            return;
        }
        if (sym == NULL && sema_is_lost(c, &r->name)) {
            return;
        }
        if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
            sema_error_at(c, r->pos, "`%.*s` is no hook of the operator "
                          "table, no interface and no constraint",
                          (int)r->name.length, r->name.text);
            return;
        }
        t = sym->type;
    } else {
        t = sema_interface_named(c, &r->module, &r->name, r->pos);
        if (t == NULL) {
            return;
        }
    }
    if (t == NULL || t->kind != TYPE_INTERFACE) {
        sema_error_at(c, r->pos, "`%.*s` is no hook of the operator table, no "
                      "interface and no constraint",
                      (int)r->name.length, r->name.text);
        return;
    }
    if (types_is_lang_text(t)) {
        p->hooks |= TYPE_PARAM_TEXT;
        return;
    }
    /* A generic interface is named with its type arguments, and the
       constraint is the copy they give. */
    if (t->type_param_count > 0 && r->type_arg_count == 0) {
        sema_error_at(c, r->pos, "`%.*s` is generic, and a constraint "
                      "writes its type arguments after its name",
                      (int)r->name.length, r->name.text);
        return;
    }
    if (r->type_arg_count > 0) {
        struct type *copy = sema_copy_of(c, t, r->type_args, r->type_arg_count,
                                         r->type_args_pos);
        if (sema_is_error(copy)) {
            return;
        }
        t = copy;
    }
    add_iface(c, p, t);
}

static void resolve_params(struct checker *c, struct item *it)
{
    struct context at;
    struct context saved;
    size_t i;
    size_t j;

    /* The type arguments of a constraint may name the parameters of the
       generic, or those of the class around a function. */
    if (it->kind == ITEM_FN) {
        at = sema_declaration_context(c, it->owner);
        at.signature = it;
    } else {
        at = sema_declaration_context(c, it);
    }
    sema_enter(c, &at, &saved);
    for (i = 0; i < it->type_param_count; i++) {
        struct type_param *tp = &it->type_params[i];
        for (j = 0; j < tp->constraint_count; j++) {
            add_constraint(c, tp->type, &tp->constraints[j]);
        }
    }
    sema_leave(c, &saved);
}

void sema_resolve_generics(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->symbol == NULL) {
            continue;
        }
        resolve_params(c, it);
        for (j = 0; j < it->member_count; j++) {
            resolve_params(c, it->members[j]);
        }
    }
}

/* Constraints */

/* Whether a type the language builds in has the hook of index hook, as
   its operators give it, by `G-4` of docs/v2-spec.md. An aggregate has
   `eq` and `hash` through sema_has_default, and a slice has neither. */
static bool builtin_meets(const struct type *t, const char *hook)
{
    bool numeric = types_is_numeric(t);

    if (strcmp(hook, LANG_HOOK_EQ) == 0 || strcmp(hook, LANG_HOOK_HASH) == 0) {
        return !types_has_fields(t) && t->kind != TYPE_ARRAY &&
               t->kind != TYPE_SLICE && t->kind != TYPE_VOID;
    }
    if (strcmp(hook, "lt") == 0) {
        return numeric || t->kind == TYPE_CHAR || t->kind == TYPE_STR;
    }
    if (strcmp(hook, "add") == 0 || strcmp(hook, "sub") == 0 ||
        strcmp(hook, "mul") == 0 || strcmp(hook, "div") == 0) {
        return numeric;
    }
    if (strcmp(hook, "neg") == 0) {
        return types_is_signed(t) || types_is_float(t);
    }
    return false;
}

static bool meets_hook(struct checker *c, struct type *t, const char *hook)
{
    int bit = hook_of(hook);

    if (t->kind == TYPE_PARAM) {
        return bit >= 0 && (t->hooks & (1u << bit)) != 0;
    }
    if (strcmp(hook, LANG_HOOK_ITER) == 0 ||
        strcmp(hook, LANG_HOOK_NEXT) == 0 ||
        strcmp(hook, LANG_HOOK_INDEX) == 0 ||
        strcmp(hook, LANG_HOOK_SET_INDEX) == 0) {
        return sema_hook(t, hook) != NULL;
    }
    if (types_has_fields(t) || t->kind == TYPE_ARRAY) {
        return sema_operator_item(t, hook) != NULL ||
               ((strcmp(hook, LANG_HOOK_EQ) == 0 ||
                 strcmp(hook, LANG_HOOK_HASH) == 0) &&
                sema_has_default(c, t, hook));
    }
    return builtin_meets(t, hook);
}

bool sema_meets_hook(struct checker *c, struct type *t, const char *hook)
{
    return meets_hook(c, t, hook);
}

/* Whether t meets the interface iface as a constraint. A pointer to a
   struct or a class meets what its type does, by `G-4` of docs/v2-spec.md,
   and a pointer to such a pointer meets nothing. */
static bool meets_iface(const struct type *t,
                        const struct type *iface)
{
    size_t i;

    if (t->kind == TYPE_POINTER && !t->nullable) {
        t = t->element;
    }
    if (t->kind == TYPE_PARAM) {
        for (i = 0; i < t->iface_count; i++) {
            if (t->ifaces[i] == iface) {
                return true;
            }
        }
        return false;
    }
    return types_implements(t, iface) != NULL;
}

/* Whether t meets the closed set of `Float` where p asks for it: an
   `f32`, an `f64` or a parameter that `Float` constrains. */
static bool meets_float(const struct type *t, const struct type *p)
{
    if ((p->hooks & TYPE_PARAM_FLOAT) == 0) {
        return true;
    }
    return t->kind == TYPE_F32 || t->kind == TYPE_F64 ||
           sema_float_param(t);
}

bool sema_float_param(const struct type *t)
{
    return t != NULL && t->kind == TYPE_PARAM &&
           (t->hooks & TYPE_PARAM_FLOAT) != 0;
}

static struct type *subst(struct checker *c, struct type *t,
                          const struct generic_map *map);

/* DESIGN: an interface of a constraint may name the parameters of its
   generic, `T: Before<T>`. The argument meets it with
   the arguments of the use in their place, as every other part of the
   copy has them, by T262 of docs/audit/tests-findings.md. map holds the
   arguments of the use, or is NULL where the generic names none. */
static struct type *constraint_iface(struct checker *c, const struct type *p,
                                     size_t i, const struct generic_map *map)
{
    return map != NULL ? subst(c, p->ifaces[i], map) : p->ifaces[i];
}

static const struct name *generic_name(const struct type *g);

/* The part of a constraint that `Float` is, for refused_before. */
static const char float_part = 0;

/* The part of a constraint that `Default` is, for the same. */
static const char default_part = 0;

/* The part of a constraint that `Text` is, for the same. */
static const char text_part = 0;

/* What `anti.thread` asks of the argument of its types, for the same. */
static const char thread_part = 0;

/* Whether the argument t of the generic named generic lacked part
   before and had its message there. */
static bool refused_for(const struct checker *c, const struct type *t,
                        const void *part, const struct name *generic)
{
    const struct refused_arg *r;

    for (r = c->refused_args; r != NULL; r = r->next) {
        if (r->type == t && r->part == part &&
            types_same_name(&r->generic, generic)) {
            return true;
        }
    }
    return false;
}

/* Whether an argument of the call checked now is a value of a copy, or
   a pointer to one, that holds t among its arguments and refused it for
   part. Such a call is a use of that copy. */
static bool takes_refused_copy(const struct checker *c, const struct type *t,
                               const void *part)
{
    const struct expr *call = c->meets_call;
    size_t i;
    size_t k;

    for (i = 0; call != NULL && i < call->as.call.arg_count; i++) {
        const struct type *a = call->as.call.args[i]->type;
        while (a != NULL &&
               (a->kind == TYPE_POINTER || a->kind == TYPE_OPTIONAL)) {
            a = a->element;
        }
        for (k = 0; a != NULL && a->generic != NULL &&
                    k < a->generic->type_param_count;
             k++) {
            if (a->args[k] == t &&
                refused_for(c, t, part, generic_name(a->generic))) {
                return true;
            }
        }
    }
    return false;
}

/* Whether the argument t of the generic named generic lacks part at a
   use whose message was given before. A refused type argument is one
   mistake, by item 4 of "Answers of 2026-11-24" in docs/decisions.md.
   The first use of a copy gets the message, and a later use of the same
   copy gets none, nor does a call that takes a value of it. The call
   records the argument, the part and the generic. */
static bool refused_before(struct checker *c, const struct type *t,
                           const void *part, const struct name *generic)
{
    struct refused_arg *r;
    bool before;

    if (refused_for(c, t, part, generic)) {
        return true;
    }
    before = takes_refused_copy(c, t, part);
    r = arena_alloc(c->arena, sizeof *r);
    r->type = t;
    r->part = part;
    r->generic = *generic;
    r->next = c->refused_args;
    c->refused_args = r;
    return before;
}

/* The first entry is the part of a class value that is copied,
   for refused_before, the next one of a value in the wrong form, then one
   of an abstract class, and the last one of a pointer out of a lock. */
static const char use_parts[4] = {0};

/* Write the generic that declares p as a message names it, `Map<K, V>`, with
   the type given in the place of p, or p itself where given is NULL. */
static void name_generic(struct text *out, const struct type *p,
                         const struct name *generic, const struct type *given)
{
    const struct item *it = p->declared_by;
    size_t i;

    text_appendf(out, "%.*s", (int)generic->length, generic->text);
    for (i = 0; it != NULL && i < it->type_param_count; i++) {
        const struct name *name = &it->type_params[i].name;

        text_append(out, i == 0 ? "<" : ", ");
        if (given != NULL && types_same_name(name, &p->name)) {
            text_append(out, sema_tn(given));
        } else {
            text_appendf(out, "%.*s", (int)name->length, name->text);
        }
    }
    if (it != NULL && it->type_param_count > 0) {
        text_append(out, ">");
    }
}

/* Whether `T { }`, or `T()` when called is set, makes a value of t, by
   `C-9` of docs/v2-spec.md. A class with a `construct` is made by the
   call, any other class and a struct by the literal, and no other type by
   either. By `T-15` the `construct` takes no parameters and cannot fail.
   refuse_hidden judged before whether the module reaches it. */
static bool made_by(const struct type *t, bool called)
{
    size_t i;

    if (sema_is_error(t) || (t->kind == TYPE_STRUCT && !t->is_union)) {
        return !called;
    }
    if (t->kind != TYPE_CLASS) {
        return false;
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && sema_name_is(&m->name, "construct") &&
            m->symbol != NULL && m->symbol->type != NULL) {
            return called && m->symbol->type->kind == TYPE_FN &&
                   m->symbol->type->param_count == 1 && !m->may_fail;
        }
    }
    return !called;
}

/* Whether t meets the constraints of the type parameter p, reporting
   nothing. map holds the arguments of the use, or is NULL. */
static bool meets_param(struct checker *c, struct type *t, const struct type *p,
                        const struct generic_map *map)
{
    size_t i;

    if (!meets_float(t, p) ||
        ((p->hooks & TYPE_PARAM_TEXT) != 0 && !sema_meets_text(c, t)) ||
        ((p->hooks & TYPE_PARAM_DEFAULT) != 0 && !sema_type_has_default(t))) {
        return false;
    }
    for (i = 0; i < HOOK_COUNT; i++) {
        if ((p->hooks & (1u << i)) != 0 && !meets_hook(c, t, hook_names[i])) {
            return false;
        }
    }
    for (i = 0; i < p->iface_count; i++) {
        if (!meets_iface(t, constraint_iface(c, p, i, map))) {
            return false;
        }
    }
    return true;
}

/* Name the copy of a generic type that holds pointers to the class t, as
   `, write `List<*Enemy>``, where a pointer meets the constraints of p. */
static void name_pointer_form(struct checker *c, struct text *out,
                              struct type *t, const struct type *p,
                              const struct name *generic,
                              const struct generic_map *map)
{
    const struct item *it = p->declared_by;
    struct type *pointer = types_pointer(c->types, t);

    if (it == NULL || it->kind == ITEM_FN || t->kind != TYPE_CLASS ||
        !meets_param(c, pointer, p, map)) {
        return;
    }
    text_append(out, ", write `");
    name_generic(out, p, generic, pointer);
    text_append(out, "`");
}

/* Whether the argument t may be refused where a generic hands its `T` out of a
   lock, by `M-14` of docs/v2-spec.md. A type that names a parameter counts for
   the pointers of its own, and the generic around it takes over the mark. */
static bool stays_behind_a_lock(const struct type *t)
{
    return !sema_is_error(t) && t->kind != TYPE_PARAM &&
           sema_holds_own_pointer(t) && !sema_guards_itself(t);
}

/* Refuse the argument t of the parameter p of the generic named generic at
   pos where the generic hands a `T` out of a lock and t holds a pointer. An
   argument that lacked another part had its message. */
static void refuse_unlocked(struct checker *c, const struct type *t,
                            const struct type *p, const struct name *generic,
                            struct pos pos)
{
    const struct name *in = &p->used_in[PARAM_UNLOCKED];
    const struct refused_arg *r;
    struct text label = {0};
    struct text form = {0};

    if ((p->uses & 1u << PARAM_UNLOCKED) == 0 || !stays_behind_a_lock(t)) {
        return;
    }
    for (r = c->refused_args; r != NULL; r = r->next) {
        if (r->type == t && types_same_name(&r->generic, generic)) {
            return;
        }
    }
    if (refused_before(c, t, &use_parts[3], generic)) {
        return;
    }
    name_generic(&label, p, generic, NULL);
    if (in->length > 0) {
        text_appendf(&form, " in `%.*s`", (int)in->length, in->text);
    }
    sema_error_at(c, pos, "`%s` hands a `%.*s` out of `with`%s, so `%s`, which "
                  "holds a pointer, is no type argument of it, use a number, a "
                  "struct without pointers or a `*Channel`",
                  text_cstr(&label), (int)p->name.length, p->name.text,
                  text_cstr(&form), sema_tn(t));
    text_free(&label);
    text_free(&form);
}

/* Refuse the argument t of the parameter p of the generic named generic at
   pos where the generic uses p as t does not allow, by `G-7` of
   docs/v2-spec.md. Returns whether it did. */
static bool refuse_use(struct checker *c, struct type *t, const struct type *p,
                       const struct name *generic, struct pos pos,
                       const struct generic_map *map)
{
    struct text label = {0};
    struct text form = {0};
    struct text hint = {0};
    const struct name *in;
    enum param_use use;

    /* The arguments that the body of another generic hands on are judged
       where that generic is used, since its flag follows from this one. */
    if (t->kind == TYPE_PARAM) {
        return false;
    }
    if ((p->uses & 1u << PARAM_COPIED) != 0 && sema_class_of_value(t) != NULL) {
        use = PARAM_COPIED;
    } else if ((p->uses & 1u << PARAM_LITERAL) != 0 && !made_by(t, false)) {
        use = PARAM_LITERAL;
    } else if ((p->uses & 1u << PARAM_CALL) != 0 && !made_by(t, true)) {
        use = PARAM_CALL;
    } else if ((p->uses & 1u << PARAM_HELD) != 0 &&
               sema_has_no_value(sema_class_of_value(t))) {
        if (!refused_before(c, t, &use_parts[2], generic)) {
            sema_refuse_abstract_value(c, pos, "an inline field",
                                       sema_class_of_value(t));
        }
        return true;
    } else {
        return false;
    }
    if (refused_before(c, t, &use_parts[use == PARAM_COPIED ? 0 : 1],
                       generic)) {
        return true;
    }
    name_generic(&label, p, generic, NULL);
    if (use == PARAM_COPIED) {
        name_pointer_form(c, &hint, t, p, generic, map);
    }
    text_appendf(&form, "%s `%.*s`", use == PARAM_COPIED ? "copies" : "makes",
                 (int)p->name.length, p->name.text);
    if (use != PARAM_COPIED) {
        text_appendf(&form, " with `%.*s%s`", (int)p->name.length,
                     p->name.text, use == PARAM_CALL ? "()" : " { }");
    }
    in = &p->used_in[use];
    if (in->length > 0) {
        text_appendf(&form, " in `%.*s`", (int)in->length, in->text);
    }
    sema_error_at(c, pos, "`%s` %s, so `%s` is no type argument of it%s",
                  text_cstr(&label), text_cstr(&form), sema_tn(t),
                  text_cstr(&hint));
    text_free(&hint);
    text_free(&label);
    text_free(&form);
    return true;
}

/* Add the check of the argument t of the parameter p to a list of checks
   that wait, and give its entry. */
static struct pending_check *queue_check(struct pending_check **list,
                                         size_t *count, size_t *capacity,
                                         struct type *t, const struct type *p,
                                         const struct type *of,
                                         const struct name *generic,
                                         struct pos pos,
                                         const struct generic_map *map)
{
    struct pending_check *pc;

    *list = alloc_grow(*list, capacity, *count, sizeof **list);
    pc = &(*list)[(*count)++];
    pc->type = t;
    pc->param = p;
    pc->of = of;
    pc->generic = *generic;
    pc->pos = pos;
    memset(&pc->map, 0, sizeof pc->map);
    if (map != NULL) {
        pc->map = *map;
    }
    pc->call = NULL;
    pc->unlocked = false;
    return pc;
}

bool sema_argument_refused(const struct checker *c, const struct type *t)
{
    const struct refused_arg *r;
    size_t i;

    for (r = c->refused_args; t->generic != NULL && r != NULL; r = r->next) {
        for (i = 0; i < t->generic->type_param_count; i++) {
            if (r->type == t->args[i] &&
                types_same_name(&r->generic, &t->generic->name)) {
                return true;
            }
        }
    }
    return false;
}

/* Refuse the argument t of a parameter with `Default` where its default
   value runs a `construct` that this module does not reach. */
static bool refuse_hidden(struct checker *c, const struct type *t,
                          const struct name *generic, struct pos pos)
{
    const struct type *hidden = sema_hidden_in_argument(c, t);

    if (hidden == NULL) {
        return false;
    }
    /* A refused argument inside t is the same mistake. */
    if (!refused_before(c, t, &default_part, generic) &&
        !sema_argument_refused(c, t)) {
        sema_error_at(c, pos, "`%s` has a `construct` private to `%.*s`",
                      sema_tn(hidden), (int)hidden->module.length,
                      hidden->module.text);
    }
    return true;
}

/* Check the argument t of the parameter p of the generic named by
   generic at pos, and report the first hook or interface it lacks. of is
   the generic when it is a type, and NULL for a function. map holds the
   arguments of the use, as constraint_iface reads it. */
static void check_meets(struct checker *c, struct type *t,
                        const struct type *p, const struct type *of,
                        const struct name *generic,
                        struct pos pos, const struct generic_map *map)
{
    size_t i;

    if (sema_is_error(t)) {
        return;
    }
    if (of != NULL && !sema_thread_takes(of, t)) {
        if (!refused_before(c, t, &thread_part, generic)) {
            sema_refuse_thread_argument(c, pos, of, t);
        }
        return;
    }
    /* DESIGN: an argument with a pointer waits for the bodies as well, by
       `M-14`, but every other check of it runs where the use stands. */
    if (!c->placing_done && stays_behind_a_lock(t)) {
        struct pending_check *pc =
            queue_check(&c->placing, &c->placing_count, &c->placing_capacity, t,
                        p, of, generic, pos, map);
        pc->call = c->meets_call;
        pc->unlocked = true;
    }
    /* DESIGN: a class value is an argument of a parameter that is in place
       alone, by `G-7` of docs/v2-spec.md. The bodies of the module decide
       that, and a use may stand in any of them, in a field type or in a
       constraint. A class, and a value that `alloc T { }` may make, waits
       until sema_find_uses has read every body. */
    if (!c->placing_done && (sema_class_of_value(t) != NULL ||
                             (p->hooks & TYPE_PARAM_DEFAULT) != 0)) {
        queue_check(&c->placing, &c->placing_count, &c->placing_capacity, t, p,
                    of, generic, pos, map)
            ->call = c->meets_call;
        return;
    }
    /* DESIGN: a class with a `construct` private to another module has no
       `Default` for a module that writes it as an argument, by `C-4` of
       docs/v2-spec.md. So the body of the generic needs no such check. */
    if ((p->hooks & TYPE_PARAM_DEFAULT) != 0 && refuse_hidden(c, t, generic,
                                                              pos)) {
        return;
    }
    if (refuse_use(c, t, p, generic, pos, map)) {
        return;
    }
    if (!meets_float(t, p)) {
        if (refused_before(c, t, &float_part, generic)) {
            return;
        }
        sema_error_at(c, pos, "`%s` is no `%s`, which `%.*s` needs for "
                      "`%.*s`: `%s` takes `f32` and `f64` alone", sema_tn(t),
                      LANG_FLOAT, (int)generic->length, generic->text,
                      (int)p->name.length, p->name.text, LANG_FLOAT);
        return;
    }
    if ((p->hooks & TYPE_PARAM_DEFAULT) != 0 && !sema_type_has_default(t)) {
        if (!refused_before(c, t, &default_part, generic)) {
            sema_error_at(c, pos, "`%s` has no default, which `%.*s` needs "
                          "for `%.*s`", sema_tn(t), (int)generic->length,
                          generic->text, (int)p->name.length, p->name.text);
        }
        return;
    }
    if ((p->hooks & TYPE_PARAM_TEXT) != 0 && !sema_meets_text(c, t)) {
        if (!refused_before(c, t, &text_part, generic)) {
            sema_error_at(c, pos, "`%s` has no `" LANG_TEXT "`, which `%.*s` "
                          "needs for `%.*s`", sema_tn(t), (int)generic->length,
                          generic->text, (int)p->name.length, p->name.text);
        }
        return;
    }
    for (i = 0; i < HOOK_COUNT; i++) {
        if ((p->hooks & (1u << i)) != 0 && !meets_hook(c, t, hook_names[i])) {
            if (refused_before(c, t, hook_names[i], generic)) {
                return;
            }
            sema_error_at(c, pos, "`%s` has no `%s`, which `%.*s` needs for "
                          "`%.*s`%s", sema_tn(t), hook_names[i],
                          (int)generic->length, generic->text,
                          (int)p->name.length, p->name.text,
                          sema_no_order(t, hook_names[i]));
            return;
        }
    }
    for (i = 0; i < p->iface_count; i++) {
        struct type *iface = constraint_iface(c, p, i, map);
        if (!meets_iface(t, iface)) {
            if (refused_before(c, t, iface, generic)) {
                return;
            }
            sema_error_at(c, pos, "`%s` has no `%s`, which `%.*s` needs for "
                          "`%.*s`", sema_tn(t), sema_tn(iface),
                          (int)generic->length, generic->text,
                          (int)p->name.length, p->name.text);
            return;
        }
    }
}

/* DESIGN: a copy may be named in a field or a signature before the
   functions of the module have their types. It is checked against its
   constraints once they do, since an `operator fn` gives a hook. Every
   check after that runs where the use stands. */
static void meets(struct checker *c, struct type *t, const struct type *p,
                  const struct type *of, const struct name *generic,
                  struct pos pos, const struct generic_map *map)
{
    if (c->pending_done) {
        check_meets(c, t, p, of, generic, pos, map);
        return;
    }
    queue_check(&c->pending, &c->pending_count, &c->pending_capacity, t, p, of,
                generic, pos, map);
}

void sema_run_pending(struct checker *c)
{
    size_t i;

    c->pending_done = true;
    for (i = 0; i < c->pending_count; i++) {
        check_meets(c, c->pending[i].type, c->pending[i].param,
                    c->pending[i].of, &c->pending[i].generic, c->pending[i].pos,
                    &c->pending[i].map);
    }
    free(c->pending);
    c->pending = NULL;
    c->pending_count = 0;
    c->pending_capacity = 0;
}

void sema_run_placing(struct checker *c)
{
    const struct expr *was = c->meets_call;
    size_t i;

    c->placing_done = true;
    for (i = 0; i < c->placing_count; i++) {
        const struct pending_check *pc = &c->placing[i];
        c->meets_call = pc->call;
        if (pc->unlocked) {
            refuse_unlocked(c, pc->type, pc->param, &pc->generic, pc->pos);
            continue;
        }
        check_meets(c, pc->type, pc->param, pc->of, &pc->generic, pc->pos,
                    &pc->map);
    }
    c->meets_call = was;
    free(c->placing);
    c->placing = NULL;
    c->placing_count = 0;
    c->placing_capacity = 0;
}

/* Substitution */

/* Whether t names the type parameter param, or any where it is NULL.
   answered holds the tuples, the function types and the copies met so far,
   each of which names none, since the walk ends at the first that does. A copy
   may name another twice, as `Pair<T, T>` does, and a chain of them would be
   walked once per path through it. */
static bool has_param(const struct type *t, const struct type *param,
                      struct ptr_set *answered)
{
    size_t i;

    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_PARAM:
        return param == NULL || t == param;
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_OPTIONAL:
        return has_param(t->element, param, answered);
    case TYPE_ARRAY:
        return has_param(t->element, param, answered);
    case TYPE_FN:
    case TYPE_TUPLE:
        if (!ptr_set_add(answered, t)) {
            return false;
        }
        for (i = 0; i < t->param_count; i++) {
            if (has_param(t->params[i], param, answered)) {
                return true;
            }
        }
        return t->kind == TYPE_FN && has_param(t->result, param, answered);
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        if (t->generic != NULL && !ptr_set_add(answered, t)) {
            return false;
        }
        for (i = 0; t->generic != NULL && i < t->generic->type_param_count;
             i++) {
            if (has_param(t->args[i], param, answered)) {
                return true;
            }
        }
        for (i = 0; i < t->type_param_count; i++) {
            if (param == NULL || t->type_params[i] == param) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

bool sema_has_params(const struct type *t)
{
    struct ptr_set answered;
    bool found;

    memset(&answered, 0, sizeof answered);
    found = has_param(t, NULL, &answered);
    ptr_set_free(&answered);
    return found;
}

/* DESIGN: a generic whose copy names one with its own parameter inside the
   argument, as `G<T>` names `G<(T, T)>`, grows at every copy without end,
   since each copy of a body names the next. antic says so in the refusal of
   a long name. An optional counts as no growth, since `?T` of a `?*U` may be
   one type with it. Two generics that grow through each other are not told
   from a name that is only long, and get the words without the reason. */
bool sema_grows(const struct type *arg, const struct type *param)
{
    struct ptr_set answered;
    bool grows;

    while (arg != NULL && arg->kind == TYPE_OPTIONAL) {
        arg = arg->element;
    }
    if (arg == NULL || arg == param) {
        return false;
    }
    memset(&answered, 0, sizeof answered);
    grows = has_param(arg, param, &answered);
    ptr_set_free(&answered);
    return grows;
}

/* Whether t is a copy of the generic that map gives the arguments of, and
   deeper than it. */
static bool grows_here(const struct type *t, const struct generic_map *map)
{
    const struct type *g = t->generic;
    bool grows = false;
    size_t i;

    for (i = 0; i < g->type_param_count; i++) {
        if (i >= map->count || map->params[i] != g->type_params[i]) {
            return false;
        }
        grows = grows || sema_grows(t->args[i], g->type_params[i]);
    }
    return grows;
}

/* DESIGN: a generic of a library file has no position, since its source is
   not read, so a refusal of its copies stands where the module asks for the
   first of them, as T095 has it for the body of a copy. */
struct pos sema_generic_pos(const struct checker *c, struct pos pos)
{
    return pos.line > 0 ? pos : c->copy_at;
}

/* The place of a refusal of the copies of the generic type g. */
static struct pos type_pos(const struct checker *c, const struct type *g)
{
    return sema_generic_pos(c, g->type_params[0]->param->pos);
}

/* Refuse the copy of generic, whose name was cut, once. */
static void refuse_name(struct checker *c, const struct type *generic)
{
    c->copy_name_refused = true;
    if (c->growing_type != NULL) {
        generic = c->growing_type;
        sema_error_at(c, type_pos(c, generic),
                      "a copy of `%s` has a name longer than %d bytes, since "
                      "its copies name ever deeper copies of it",
                      sema_tn(generic), COPY_NAME_MAX);
        return;
    }
    sema_error_at(c, type_pos(c, generic),
                  "a copy of `%s` has a name longer than %d bytes",
                  sema_tn(generic), COPY_NAME_MAX);
}

static struct type *subst(struct checker *c, struct type *t,
                          const struct generic_map *map);

struct type *sema_subst(struct checker *c, struct type *t,
                        const struct generic_map *map)
{
    return subst(c, t, map);
}

static const struct symbolic *subst_symbolic(struct checker *c,
                                             const struct symbolic *s,
                                             const struct generic_map *map)
{
    struct symbolic key;

    if (s == NULL) {
        return NULL;
    }
    key = *s;
    key.next = NULL;
    switch (s->kind) {
    case SYMBOLIC_INT:
        return s;
    case SYMBOLIC_SIZE_OF:
        key.of = subst(c, s->of, map);
        break;
    case SYMBOLIC_UNARY:
    case SYMBOLIC_CAST:
    case SYMBOLIC_BINARY:
        key.a = subst_symbolic(c, s->a, map);
        key.b = subst_symbolic(c, s->b, map);
        break;
    }
    return types_symbolic(c->types, &key);
}

static struct type *copy_named(struct checker *c, struct type *generic,
                               struct type **args);

const struct symbolic *sema_subst_symbolic(struct checker *c,
                                           const struct symbolic *s,
                                           const struct generic_map *map)
{
    return subst_symbolic(c, s, map);
}

static struct type *subst(struct checker *c, struct type *t,
                          const struct generic_map *map)
{
    struct type *element;
    struct type **params;
    struct type *result;
    struct type *fn;
    const struct type *growing = c->growing_type;
    bool changed = false;
    size_t i;

    if (t == NULL) {
        return NULL;
    }
    if (t == map->from && map->to != NULL) {
        return map->to;
    }
    switch (t->kind) {
    case TYPE_PARAM:
        for (i = 0; i < map->count; i++) {
            if (map->params[i] == t && map->args[i] != NULL) {
                return map->args[i];
            }
        }
        return t;
    case TYPE_POINTER:
        element = subst(c, t->element, map);
        if (element == t->element) {
            return t;
        }
        return types_pointer_of(c->types, element, t->nullable);
    case TYPE_SLICE:
        element = subst(c, t->element, map);
        return element == t->element ? t : types_slice(c->types, element);
    /* `?T` with a pointer or a function type for T is the `?*U` or the
       `?fn(...)` of it, one word with `none` as zero. */
    case TYPE_OPTIONAL:
        element = subst(c, t->element, map);
        return element == t->element ? t : types_with_none(c->types, element);
    case TYPE_ARRAY: {
        const struct symbolic *length = subst_symbolic(c, t->length_of, map);
        element = subst(c, t->element, map);
        if (element == t->element && length == t->length_of) {
            return t;
        }
        if (length == NULL) {
            return types_array(c->types, element, t->length);
        }
        return types_array_symbolic(c->types, element, length);
    }
    case TYPE_FN:
        params = types_alloc_array(c->arena, t->param_count + 1,
                                   sizeof *params);
        for (i = 0; i < t->param_count; i++) {
            params[i] = subst(c, t->params[i], map);
            changed = changed || params[i] != t->params[i];
        }
        result = subst(c, t->result, map);
        if (!changed && result == t->result) {
            return t;
        }
        fn = types_fn_flagged(c->types, params, t->param_count, result,
                              t->may_fail, t->has_out);
        if (t->never) {
            fn = types_fn_never(c->types, fn);
        }
        if (t->worker) {
            fn = types_fn_worker(c->types, fn, true);
        }
        if (t->context) {
            fn = types_fn_form(c->types, fn, true);
        }
        return t->nullable ? types_with_none(c->types, fn) : fn;
    case TYPE_TUPLE:
        params = types_alloc_array(c->arena, t->param_count + 1,
                                   sizeof *params);
        for (i = 0; i < t->param_count; i++) {
            params[i] = subst(c, t->params[i], map);
            changed = changed || params[i] != t->params[i];
        }
        return changed ? types_tuple(c->types, params, t->param_count) : t;
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        if (t->generic == NULL) {
            return t;
        }
        params = types_alloc_array(c->arena, t->generic->type_param_count + 1,
                                   sizeof *params);
        if (growing == NULL && grows_here(t, map)) {
            c->growing_type = t->generic;
        }
        for (i = 0; i < t->generic->type_param_count; i++) {
            params[i] = subst(c, t->args[i], map);
            changed = changed || params[i] != t->args[i];
        }
        result = changed ? copy_named(c, t->generic, params) : t;
        c->growing_type = growing;
        return result;
    default:
        return t;
    }
}

/* Copies */

/* DESIGN: the name of a copy spells its arguments, so `Pair<A, A>` holds
   the name of A twice, and a chain of copies doubles it at each step. A
   name is cut at COPY_NAME_MAX bytes and ends in three periods. Every name
   then stays below a few times the bound, so a chain that the depth bound
   below refuses costs little memory on the way. A copy is found by its
   arguments and never by its name, so a cut name finds no other copy. A
   cut name is refused once, since the symbols of two copies could then be
   one and a symbol spells the arguments in full. Outside a chain of copies
   it is refused at once. Inside one it is refused when the chain ends,
   unless the chain was refused for its depth. */

/* The name of a copy that out holds, cut as the DESIGN above says, in
   the arena of c. Frees out and sets whether it cut the name. The copies
   of types and of functions are both named here. */
struct name sema_copy_name(struct checker *c, struct text *out, bool *cut)
{
    struct name name;
    size_t length;
    char *text;

    *cut = out->length > COPY_NAME_MAX;
    length = *cut ? COPY_NAME_MAX : out->length;
    text = arena_alloc(c->arena, length + 4);
    memcpy(text, text_cstr(out), length);
    memcpy(text + length, *cut ? "..." : "", *cut ? 4 : 1);
    text_free(out);
    name.text = text;
    name.length = strlen(text);
    return name;
}

/* The name of a copy of a type as a program writes it, `Pair<int, str>`,
   and whether it was cut. */
static struct name copy_name(struct checker *c, const struct type *generic,
                             struct type *const *args, bool *cut)
{
    struct text out = {0};

    types_copy_name(&out, generic, args, false, COPY_NAME_MAX);
    return sema_copy_name(c, &out, cut);
}

struct generic_map sema_copy_map(const struct type *copy)
{
    struct generic_map map;

    memset(&map, 0, sizeof map);
    map.from = copy->generic;
    /* The substitution gives to as the type it makes, and the type
       table hands out every type as a mutable handle, so the const of
       the caller's view goes here. */
    map.to = (struct type *)copy;
    map.params = copy->generic->type_params;
    map.args = copy->args;
    map.count = copy->generic->type_param_count;
    return map;
}

/* DESIGN: the default of a field of a generic may name a type parameter,
   as `size_of(T)` and `Cell<T> { }` do in `class Row<T>`. A copy takes the
   value with its arguments in place, as it takes the types of
   its fields, by R045 of "Rules of 2026-10-13". A repeated array holds
   its value once and takes its count from the type of the field, which
   the copy has substituted. The result says whether out differs from v:
   a value that names no parameter is left to the expression its
   declaration wrote. */
static bool subst_value(struct checker *c, const struct const_value *v,
                        const struct generic_map *map,
                        struct const_value *out)
{
    bool changed = v->kind == CONST_REPEAT;
    size_t i;

    *out = *v;
    out->type = subst(c, v->type, map);
    /* A value whose type names a parameter changes with it, as the
       literal `Cell<T> { }` of a default does, by T126 of
       docs/audit/tests-findings.md. */
    changed = changed || out->type != v->type;
    if (v->kind == CONST_SYMBOLIC) {
        out->as.symbolic = subst_symbolic(c, v->as.symbolic, map);
        return changed || out->as.symbolic != v->as.symbolic;
    }
    if (v->kind != CONST_ARRAY && v->kind != CONST_STRUCT &&
        v->kind != CONST_REPEAT) {
        return false;
    }
    out->as.aggregate.items =
        types_alloc_array(c->arena, v->as.aggregate.count + 1,
                          sizeof *out->as.aggregate.items);
    for (i = 0; i < v->as.aggregate.count; i++) {
        if (subst_value(c, &v->as.aggregate.items[i], map,
                        &out->as.aggregate.items[i])) {
            changed = true;
        }
    }
    return changed;
}

/* The constant v with the arguments of map in place, as a copy reads
   it. */
const struct const_value *sema_subst_const(struct checker *c,
                                           const struct const_value *v,
                                           const struct generic_map *map)
{
    struct const_value *out;

    if (v == NULL) {
        return NULL;
    }
    out = arena_alloc(c->arena, sizeof *out);
    subst_value(c, v, map, out);
    return out;
}

/* Write the default of `T-15` of docs/v2-spec.md for the type t into out,
   and give whether it is a constant whatever the rest of the module
   declares: one of a single value, and a tuple of them. */
static bool plain_default(struct checker *c, const struct type *t,
                          struct const_value *out)
{
    size_t i;

    if (t->kind != TYPE_TUPLE) {
        return sema_single_default(t, out);
    }
    memset(out, 0, sizeof *out);
    out->type = (struct type *)t;
    out->kind = CONST_STRUCT;
    out->as.aggregate.count = t->param_count;
    out->as.aggregate.items = types_alloc_array(
        c->arena, t->param_count + 1, sizeof *out->as.aggregate.items);
    for (i = 0; i < t->param_count; i++) {
        if (!plain_default(c, t->params[i], &out->as.aggregate.items[i])) {
            return false;
        }
    }
    return true;
}

/* DESIGN: a class that holds a value of a type parameter in place names no
   default for it, since the parameter has none. Each copy takes the
   default of its argument, as an inline class field does by `C-3`, so
   `Locked<int> { }` holds 0. Every other argument with a default of
   `T-15`, an array, a slice, a struct and a class among them, is written
   from its type, by sema_field_takes_literal. A field of a type without a
   default stays required. */
static void give_default(struct checker *c, const struct type *g,
                         const struct struct_field *of, struct struct_field *f)
{
    struct const_value *v;

    if (g->kind != TYPE_CLASS || of->form != FIELD_PLAIN ||
        of->type->kind != TYPE_PARAM || of->value != NULL ||
        of->constant != NULL) {
        return;
    }
    v = arena_alloc(c->arena, sizeof *v);
    if (plain_default(c, f->type, v)) {
        f->constant = v;
    }
}

/* Give the copy the fields and the base of its generic with the
   arguments in place. */
static void fill_copy(struct checker *c, struct type *copy)
{
    const struct type *g = copy->generic;
    struct generic_map map = sema_copy_map(copy);
    struct struct_field *fields;
    size_t i;

    copy->base = subst(c, g->base, &map);
    copy->packed = g->packed;
    copy->align = g->align;
    copy->has_abstract = g->has_abstract;
    copy->implements = types_alloc_array(c->arena, g->implement_count + 1,
                                         sizeof *copy->implements);
    for (i = 0; i < g->implement_count; i++) {
        copy->implements[i] = subst(c, g->implements[i], &map);
    }
    copy->implement_count = g->implement_count;
    fields = types_alloc_array(c->arena, g->field_count + 1, sizeof *fields);
    for (i = 0; i < g->field_count; i++) {
        fields[i] = g->fields[i];
        fields[i].type = subst(c, g->fields[i].type, &map);
        if (g->fields[i].constant != NULL) {
            struct const_value *v = arena_alloc(c->arena, sizeof *v);
            if (subst_value(c, g->fields[i].constant, &map, v)) {
                fields[i].constant = v;
                fields[i].value = NULL;
            }
        }
        if (fields[i].type != NULL) {
            give_default(c, g, &g->fields[i], &fields[i]);
        }
    }
    types_set_fields(c->types, copy, fields, g->field_count);
}

/* DESIGN: the passes that refuse a class that inherits itself and a
   type that contains itself run over the items of the module. A copy
   of a generic filled after them has a base and fields of its own, and
   is checked when it is filled. Each cycle through copies closes when
   its last copy is filled, so the check of that copy finds it. The
   base of a copy that still names a type parameter may be a generic, as
   in `class A<T> inherits B<T>` with `class B<T> inherits A<T>`, and it
   is checked as well. Its fields belong to the body of a generic, which
   the pass over the items checks. The message stands at the first type
   parameter of the generic, as the refusal of a chain of copies does. */
static void check_copy(struct checker *c, struct type *copy)
{
    struct pos pos = type_pos(c, copy->generic);
    const struct type *b;
    size_t i;

    for (b = copy->base; b != NULL; b = b->base) {
        if (b == copy) {
            sema_error_at(c, pos, "class `%s` inherits itself", sema_tn(copy));
            copy->base = NULL;
            for (i = 0; i < copy->field_count; i++) {
                if (copy->fields[i].form == FIELD_BASE) {
                    copy->fields[i].type = NULL;
                }
            }
            break;
        }
    }
    if (!sema_has_params(copy) && types_has_fields(copy)) {
        sema_check_nesting(c, copy, pos);
    }
}

/* DESIGN: filling a copy may name another copy, which is filled in
   turn. A generic may name a copy of itself with other arguments, as
   `W<T>` holding a `W<Box<T>>` does. It names new copies without end, so
   a chain of copies past COPY_DEPTH_MAX is refused once. The message
   stands at the first type parameter of the generic the chain began
   with. A generic that names two such copies names twice as many at
   each step, so no copy is filled after a refusal. */
static void fill_one(struct checker *c, struct type *copy)
{
    const struct type *growing = c->growing_type;
    struct pos at = c->copy_at;

    if (c->copy_refused) {
        return;
    }
    if (c->copy_depth == 0 && copy->asked.line > 0) {
        c->copy_at = copy->asked;
    }
    if (c->copy_depth >= COPY_DEPTH_MAX) {
        c->copy_refused = true;
        sema_error_at(c, type_pos(c, c->copy_root),
                      "the copies of `%s` name ever deeper copies of it",
                      sema_tn(c->copy_root));
        return;
    }
    if (c->copy_depth == 0) {
        c->copy_root = copy->generic;
    }
    c->copy_depth++;
    c->growing_type = NULL;
    fill_copy(c, copy);
    copy->unfilled = false;
    c->copy_depth--;
    check_copy(c, copy);
    if (c->copy_depth == 0) {
        sema_refuse_deep(c, type_pos(c, copy->generic),
                         &copy->generic->name);
    }
    /* The chain ends here, and it was not refused. */
    if (c->copy_depth == 0 && c->copy_cut != NULL && !c->copy_refused &&
        !c->copy_name_refused) {
        refuse_name(c, c->copy_cut);
    }
    if (c->copy_depth == 0) {
        c->copy_cut = NULL;
    }
    c->growing_type = growing;
    c->copy_at = at;
}

void sema_generic_ready(struct checker *c, struct type *generic)
{
    struct type *copy;

    if (generic == NULL || generic->type_param_count == 0) {
        return;
    }
    generic->generic_ready = true;
    for (copy = generic->copies; copy != NULL; copy = copy->next_copy) {
        fill_one(c, copy);
    }
}

/* DESIGN: a copy of a generic is filled with the fields of the generic
   once the generic has them, and the defaults of every type of the file
   are checked after all fields, T265 of docs/audit/tests-findings.md. A
   copy filled before the defaults of its generic were evaluated takes
   their values here, with the arguments in place, as fill_copy gives
   them to a copy filled later. */
void sema_generic_defaults(struct checker *c, struct type *generic)
{
    struct type *copy;
    size_t i;

    if (generic == NULL || generic->type_param_count == 0) {
        return;
    }
    for (copy = generic->copies; copy != NULL; copy = copy->next_copy) {
        struct generic_map map;
        if (copy->unfilled) {
            continue;
        }
        map = sema_copy_map(copy);
        for (i = 0; i < generic->field_count && i < copy->field_count; i++) {
            struct const_value *v;
            if (generic->fields[i].constant == NULL ||
                copy->fields[i].constant != NULL) {
                continue;
            }
            /* A default that names no parameter is the value of the
               generic itself, which subst_value leaves as it is, by T367
               of docs/audit/tests-findings.md. */
            v = arena_alloc(c->arena, sizeof *v);
            if (subst_value(c, generic->fields[i].constant, &map, v)) {
                copy->fields[i].constant = v;
                copy->fields[i].value = NULL;
            } else {
                copy->fields[i].constant = generic->fields[i].constant;
            }
        }
    }
}

/* The copy of generic with these arguments, one type for every use that
   names the same ones. A copy whose arguments are the parameters of the
   generic itself is the generic, as `List<T>` is in the body of
   `List`. */
static struct type *copy_named(struct checker *c, struct type *generic,
                               struct type **args)
{
    struct type *copy;
    size_t count = generic->type_param_count;
    bool itself = true;
    bool cut;
    size_t i;

    for (i = 0; i < count; i++) {
        itself = itself && args[i] == generic->type_params[i];
    }
    if (itself) {
        return generic;
    }
    for (copy = generic->copies; copy != NULL; copy = copy->next_copy) {
        bool same = true;
        for (i = 0; i < count && same; i++) {
            same = copy->args[i] == args[i];
        }
        if (same) {
            return copy;
        }
    }
    /* The arguments of a copy in a generic take the arguments of the
       copy around it, so a chain of copies builds a type deeper than
       the program writes. */
    if (types_depth_above(args, count) > TYPES_NEST_MAX) {
        if (!c->copy_refused && !c->copy_name_refused) {
            sema_error_at(c, type_pos(c, generic),
                          "a copy of `%s` nests deeper than %d levels",
                          sema_tn(generic), TYPES_NEST_MAX);
        }
        c->copy_refused = true;
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: the copies a module names are bounded in number as well
       as in depth. `G<T>` holding a `H<A<T>>` and a `H<B<T>>`, and each
       generic after it the same, names twice as many copies at each
       generic, which no chain of COPY_DEPTH_MAX reaches. */
    if (c->copy_count >= COPY_COUNT_MAX) {
        if (!c->copy_refused) {
            c->copy_refused = true;
            sema_error_at(c, type_pos(c, generic),
                          "the module names more than %d copies of "
                          "generic types", COPY_COUNT_MAX);
        }
        return sema_builtin(c, TYPE_ERROR);
    }
    copy = types_struct(c->types, generic->module,
                        copy_name(c, generic, args, &cut));
    copy->depth = types_depth_above(args, count);
    if (cut && c->copy_depth > 0 && c->copy_cut == NULL) {
        c->copy_cut = generic;
    }
    if (cut && c->copy_depth == 0 && !c->copy_name_refused) {
        refuse_name(c, generic);
    }
    c->copy_count++;
    copy->kind = generic->kind;
    copy->unfilled = true;
    copy->generic = generic;
    copy->args = args;
    copy->asked = c->copy_at;
    copy->members = generic->members;
    copy->member_count = generic->member_count;
    copy->item_exported = generic->item_exported;
    /* DESIGN: a field may name a slice of the copy before the copy is filled,
       and sema_slice_of refuses one of an abstract class there. The word
       `abstract` marks the generic before any type is resolved. A generic with
       an open function and without the word is marked later, and is refused
       itself. */
    copy->has_abstract = generic->has_abstract;
    copy->next_copy = generic->copies;
    generic->copies = copy;
    if (generic->generic_ready) {
        fill_one(c, copy);
    }
    return copy;
}

struct type *sema_copy_named(struct checker *c, struct type *generic,
                             struct type **args)
{
    return copy_named(c, generic, args);
}

/* The name of the item that declares the generic g, for a message. */
static const struct name *generic_name(const struct type *g)
{
    return &g->name;
}

/* Check each argument of a copy of generic against its parameter, and
   make the copy. */
static struct type *make_copy(struct checker *c, struct type *generic,
                              struct type **args, struct pos pos)
{
    struct generic_map map;
    struct type *copy;
    struct pos at = c->copy_at;
    size_t count = generic->type_param_count;
    size_t i;

    /* The arguments go into memory of the checker, since a check that
       waits for the types of the module reads them after the caller's
       arrays are gone. */
    memset(&map, 0, sizeof map);
    map.types = c->types;
    map.params = generic->type_params;
    map.count = count;
    map.args = types_alloc_array(c->arena, count + 1, sizeof *map.args);
    for (i = 0; i < count; i++) {
        map.args[i] = args[i];
    }
    for (i = 0; i < count; i++) {
        if (args[i] != NULL) {
            meets(c, args[i], generic->type_params[i], generic,
                  generic_name(generic), pos, &map);
        }
    }
    c->copy_at = pos;
    copy = copy_named(c, generic, args);
    c->copy_at = at;
    return copy;
}

/* DESIGN: a function type is no type argument, by `F-10` of
   docs/v2-spec.md. A generic stores and returns the values of its
   parameter, and a function parameter is called or passed on alone.
   Returns whether it reported. */
static bool refuse_fn_arg(struct checker *c, struct pos pos,
                          const struct type *t)
{
    if (t->kind != TYPE_FN) {
        return false;
    }
    sema_error_at(c, pos, "`%s` is no type argument", sema_tn(t));
    return true;
}

/* The type argument written at a. */
static bool resolve_arg(struct checker *c, const struct type_expr *a,
                        struct type **type)
{
    *type = sema_resolve_type(c, (struct type_expr *)a);
    return !sema_is_error(*type) && !refuse_fn_arg(c, a->pos, *type);
}

struct type *sema_copy_of(struct checker *c, struct type *generic,
                          struct type_expr *const *written, size_t count,
                          struct pos pos)
{
    size_t want = generic->type_param_count;
    struct type **args;
    bool ok = true;
    size_t i;

    if (want == 0) {
        sema_error_at(c, pos, "`%s` is not generic", sema_tn(generic));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (count != want) {
        sema_error_at(c, pos, "`%s` takes %zu type argument%s, found %zu",
                      sema_tn(generic), want, want == 1 ? "" : "s", count);
        return sema_builtin(c, TYPE_ERROR);
    }
    args = types_alloc_array(c->arena, want + 1, sizeof *args);
    for (i = 0; i < want; i++) {
        ok = resolve_arg(c, written[i], &args[i]) && ok;
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    return make_copy(c, generic, args, pos);
}

/* The type a member of the copy has there: the type fn of the member of
   its generic with the arguments in place. */
struct type *sema_member_type(struct checker *c, struct type *fn,
                              const struct type *copy)
{
    struct generic_map map;

    if (copy == NULL || copy->generic == NULL) {
        return fn;
    }
    map = sema_copy_map(copy);
    return subst(c, fn, &map);
}

/* The type fn of a function that the class of the item owner declares,
   as the class s reaches it. That is through the copy of owner in the
   chain of s, or through s itself when owner is no generic. */
struct type *sema_member_type_in(struct checker *c, struct type *fn,
                                 const struct item *owner, struct type *s)
{
    struct type *level;

    if (owner != NULL && owner->type_param_count > 0 && owner->symbol != NULL &&
        (level = sema_copy_in_chain(s, owner->symbol->type)) != NULL) {
        return sema_member_type(c, fn, level);
    }
    return sema_member_type(c, fn, s);
}

/* Uses in expressions */

void sema_refuse_type_args(struct checker *c, const struct expr *e,
                           const struct name *name)
{
    sema_error_at(c, e->type_args_pos, "`%.*s` is not generic. Put the "
                  "comparison in parentheses", (int)name->length, name->text);
}

/* The type a name of a struct or a class stands for at e, with
   the arguments e writes after it. A generic without them takes the
   copy the context expects. */
struct type *sema_generic_named(struct checker *c, struct expr *e,
                                struct type *t, const struct name *name,
                                struct type *expected)
{
    struct type *s = expected != NULL ? sema_struct_of(expected) : NULL;

    if (sema_is_error(t)) {
        return t;
    }
    if (t->type_param_count == 0) {
        if (e->type_arg_count > 0) {
            sema_refuse_type_args(c, e, name);
            return sema_builtin(c, TYPE_ERROR);
        }
        return t;
    }
    if (e->type_arg_count > 0) {
        return sema_copy_of(c, t, e->type_args, e->type_arg_count,
                            e->type_args_pos);
    }
    if (s != NULL && (s == t || s->generic == t)) {
        return s;
    }
    if (in_generic(c) && sema_checking_class(c) == t) {
        return t;
    }
    sema_error_at(c, e->pos, "`%s` is generic, and nothing gives its type "
                  "arguments here. Write them out after its name",
                  sema_tn(t));
    return sema_builtin(c, TYPE_ERROR);
}

/* Whether a literal e of the generic t gets no type arguments from what
   it writes or from the context, so that sema_generic_named refuses it. */
bool sema_generic_open(struct checker *c, const struct expr *e,
                       const struct type *t, struct type *expected)
{
    struct type *s = expected != NULL ? sema_struct_of(expected) : NULL;

    return !sema_is_error(t) && t->type_param_count > 0 &&
           e->type_arg_count == 0 &&
           !(s != NULL && (s == t || s->generic == t)) &&
           !(in_generic(c) && sema_checking_class(c) == t);
}

/* Inference */

/* Bind the parameters in param to the parts of arg that stand where they
   stand. A parameter already bound keeps its argument. */
static void unify(struct type *param, struct type *arg,
                  const struct generic_map *map)
{
    size_t i;

    if (param == NULL || arg == NULL || sema_is_error(arg) ||
        arg->kind == TYPE_NONE) {
        return;
    }
    if (param->kind == TYPE_PARAM) {
        for (i = 0; i < map->count; i++) {
            if (map->params[i] == param && map->args[i] == NULL) {
                map->args[i] = arg;
            }
        }
        return;
    }
    /* A `?T` takes a `?U`, a `?*U` and a plain value of U, and each
       gives T the U. */
    if (param->kind == TYPE_OPTIONAL) {
        if (arg->kind == TYPE_OPTIONAL) {
            unify(param->element, arg->element, map);
        } else {
            unify(param->element, types_without_none(map->types, arg), map);
        }
        return;
    }
    if (param->kind != arg->kind) {
        return;
    }
    switch (param->kind) {
    case TYPE_POINTER:
    case TYPE_SLICE:
        unify(param->element, arg->element, map);
        return;
    case TYPE_ARRAY:
        unify(param->element, arg->element, map);
        return;
    case TYPE_FN:
    case TYPE_TUPLE:
        if (param->param_count != arg->param_count) {
            return;
        }
        for (i = 0; i < param->param_count; i++) {
            unify(param->params[i], arg->params[i], map);
        }
        if (param->kind == TYPE_FN) {
            unify(param->result, arg->result, map);
        }
        return;
    default:
        /* DESIGN: in the body of a generic class, `self` has the generic
           itself as its type, which stands for the copy of its own
           parameters. A parameter of the generic itself takes the
           arguments of the copy that stands there, so `v.scale(2.0)` against
           `fn scale(self, k: T)` of a `Vec<f64>` gives the literal
           the type `f64`, T234 of docs/audit/tests-findings.md. */
        if (param->generic == NULL && param->type_param_count > 0) {
            struct type *copy = param->kind == TYPE_CLASS
                                    ? sema_copy_in_chain(arg, param)
                                    : arg;
            if (copy != NULL && copy->generic == param) {
                for (i = 0; i < param->type_param_count; i++) {
                    unify(param->type_params[i], copy->args[i], map);
                }
            }
            return;
        }
        /* DESIGN: Q19 of "Answers of 2026-10-24". A class gives the
           type arguments of the first class up its `inherits` chain that
           is a copy of the generic the parameter names. Inheritance is
           single, so the walk has one path. An `implements` line gives
           none, since a class may implement more than one. */
        if (param->generic != NULL && param->kind == TYPE_CLASS) {
            arg = sema_copy_in_chain(arg, param->generic);
            if (arg == NULL) {
                return;
            }
        }
        /* DESIGN: a value of the class in the body of a generic class has
           the generic itself as its type, which stands for the copy of its
           own parameters. A copy of the class as a parameter then takes
           those parameters, so `plus(*self, *self)` against `b: Vec<U>`
           binds `U` to `T`, T235 of docs/audit/tests-findings.md. */
        if (param->generic != NULL && arg == param->generic) {
            for (i = 0; i < arg->type_param_count; i++) {
                unify(param->args[i], arg->type_params[i], map);
            }
            return;
        }
        if (param->generic != NULL && param->generic == arg->generic) {
            for (i = 0; i < param->generic->type_param_count; i++) {
                unify(param->args[i], arg->args[i], map);
            }
        }
        return;
    }
}

/* The copy of the generic g that the type t, or the type a pointer t
   points to, is or inherits, or NULL. Inside the body of g a value of it
   has g itself as its type, which this gives as well. An interface stands
   alone, with no chain. */
struct type *sema_copy_in_chain(struct type *t, const struct type *g)
{
    struct type *at = t != NULL && t->kind == TYPE_POINTER ? t->element : t;

    if (at != NULL && at->kind == TYPE_INTERFACE) {
        return at == g || at->generic == g ? at : NULL;
    }
    for (t = t != NULL ? sema_struct_of(t) : NULL; t != NULL;
         t = t->kind == TYPE_CLASS ? t->base : NULL) {
        if (t == g || t->generic == g) {
            return t;
        }
    }
    return NULL;
}

/* Whether t names the type parameter param: the walk of has_params, for
   one parameter. answered holds the function types, the tuples and the
   copies met so far, none of which names it. */
static bool names_param(const struct type *t, const struct type *param,
                        struct ptr_set *answered)
{
    size_t i;

    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_PARAM:
        return t == param;
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_OPTIONAL:
    case TYPE_ARRAY:
        return names_param(t->element, param, answered);
    case TYPE_FN:
    case TYPE_TUPLE:
        if (!ptr_set_add(answered, t)) {
            return false;
        }
        for (i = 0; i < t->param_count; i++) {
            if (names_param(t->params[i], param, answered)) {
                return true;
            }
        }
        return t->kind == TYPE_FN && names_param(t->result, param, answered);
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        if (t->generic != NULL && !ptr_set_add(answered, t)) {
            return false;
        }
        for (i = 0; t->generic != NULL && i < t->generic->type_param_count;
             i++) {
            if (t->args[i] != NULL &&
                names_param(t->args[i], param, answered)) {
                return true;
            }
        }
        for (i = 0; i < t->type_param_count; i++) {
            if (t->type_params[i] == param) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

static bool names_param_in(const struct type *t, const struct type *param)
{
    struct ptr_set answered;
    bool found;

    memset(&answered, 0, sizeof answered);
    found = names_param(t, param, &answered);
    ptr_set_free(&answered);
    return found;
}

/* DESIGN: inference binds a type parameter from an argument that stands
   where a parameter of the function names it. An argument of another
   shape binds nothing, `first(1)` for `values: []T`, and the message that
   nothing gives `T` then sends the reader to the wrong place. R065 of
   "Rules of 2026-10-13" names the parameter and the shape it needs. open
   is the index in map of the parameter nothing gave. True when it
   reported. */
static bool refuse_shape(struct checker *c, struct expr *e,
                         const struct type *fn, const struct item *it,
                         size_t fixed, struct generic_map *map, size_t open,
                         const struct generic_call *g)
{
    size_t skipped = fn->param_count >= it->param_count
                         ? fn->param_count - it->param_count
                         : 0;
    size_t j;

    for (j = fixed; j < e->as.call.arg_count && j < fn->param_count; j++) {
        struct type *given = g->prechecked[j];
        const struct param *named;
        if (given == NULL || sema_is_error(given) ||
            given->kind == TYPE_NONE || j < skipped ||
            !names_param_in(fn->params[j], map->params[open])) {
            continue;
        }
        named = &it->params[j - skipped];
        sema_error_at(c, e->as.call.args[j]->pos,
                      "`%.*s` of `%.*s` takes `%s`, found `%s`",
                      (int)named->name.length, named->name.text,
                      (int)it->name.length, it->name.text,
                      sema_tn(fn->params[j]), sema_tn(given));
        return true;
    }
    return false;
}

/* The refusal of a call that leaves the parameter p of the generic named
   of without an argument. */
static void refuse_unbound(struct checker *c, struct pos pos,
                           const struct type *p, const struct name *of)
{
    sema_error_at(c, pos, "nothing in the arguments gives `%.*s` of `%.*s`, "
                  "so the call writes it out after the name",
                  (int)p->name.length, p->name.text, (int)of->length,
                  of->text);
}

/* Check each argument of map against the constraints of its parameter,
   which the generic named of declares. outer is the generic class of the
   function called, and NULL for a function of its own parameters. */
static void meets_all(struct checker *c, const struct generic_map *map,
                      const struct type *outer, const struct name *of,
                      struct pos pos)
{
    size_t i;

    for (i = 0; i < map->count; i++) {
        if (map->args[i] != NULL) {
            check_meets(c, map->args[i], map->params[i], outer, of, pos, map);
        }
    }
}

/* Record the arguments of map on the call for its copy, which the copy of
   the function that holds the call puts its own arguments into, and give
   the signature fn of the copy. */
static struct type *record_copy(struct checker *c, struct expr *call,
                                struct type *fn, struct generic_map *map)
{
    call->as.call.copy_args = map->args;
    call->as.call.copy_count = map->count;
    return subst(c, fn, map);
}

/* Lay out map, with no argument yet, for the parameters of the type outer
   that declares a function, or for those of the generic function it where
   outer is NULL. */
static void open_map(struct checker *c, struct generic_map *map,
                     const struct type *outer, const struct item *it)
{
    size_t count = outer != NULL ? outer->type_param_count
                                 : it->type_param_count;
    struct type **params = types_alloc_array(c->arena, count + 1,
                                             sizeof *params);
    size_t i;

    memset(map, 0, sizeof *map);
    map->types = c->types;
    map->count = count;
    map->params = params;
    map->args = types_alloc_array(c->arena, count + 1, sizeof *map->args);
    for (i = 0; i < count; i++) {
        params[i] = outer != NULL ? outer->type_params[i]
                                  : it->type_params[i].type;
    }
}

/* The class of the call gives its own parameters: the copy that
   `List<int>.new()` names, or the copy the receiver is. A receiver of the
   generic itself is `self` in its body, whose parameters stand as they
   are. `List.new()` leaves them to inference. Fills the arguments of map
   and gives the class the call names, outer
   itself for `self`, or NULL when inference gives them. */
static struct type *class_args(struct generic_map *map, struct type *outer,
                               size_t fixed, const struct generic_call *g)
{
    struct type *copy =
        g->owner != NULL ? sema_copy_in_chain(g->owner, outer) : NULL;
    size_t i;

    if (copy == outer && fixed == 0) {
        copy = NULL;
    }
    if (copy != NULL && copy != outer) {
        for (i = 0; i < map->count; i++) {
            map->args[i] = copy->args[i];
        }
        map->from = outer;
        map->to = copy;
    } else if (copy == outer) {
        for (i = 0; i < map->count; i++) {
            map->args[i] = outer->type_params[i];
        }
    }
    return copy;
}

/* The turn in which inference reads the value e. */
enum infer_turn {
    INFER_TYPED,        /* the value has a type of its own */
    INFER_LITERAL,      /* number literals, which take a type */
    INFER_CLOSURE,      /* a function literal that leaves a type out */
    INFER_TURNS
};

/* Whether e is built from number literals and operators alone whose result
   has the type of the operands. It takes a type as one literal does. */
static bool literals_alone(const struct expr *e)
{
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_MINUS) {
        return literals_alone(e->as.unary.operand);
    }
    if (e->kind == EXPR_BINARY) {
        switch (e->as.binary.op) {
        case TOKEN_PLUS:
        case TOKEN_MINUS:
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_PERCENT:
            return literals_alone(e->as.binary.left) &&
                   literals_alone(e->as.binary.right);
        default:
            return false;
        }
    }
    return e->kind == EXPR_INT || e->kind == EXPR_FLOAT;
}

static enum infer_turn infer_turn(const struct expr *e)
{
    size_t i;

    if (e->kind == EXPR_FN) {
        for (i = 0; i < e->as.fn->param_count; i++) {
            if (e->as.fn->params[i].type == NULL) {
                return INFER_CLOSURE;
            }
        }
        return INFER_TYPED;
    }
    if (e->kind == EXPR_ARRAY_LIT && e->as.array_lit.count > 0) {
        for (i = 0; i < e->as.array_lit.count; i++) {
            if (infer_turn(e->as.array_lit.elements[i]) != INFER_LITERAL) {
                return INFER_TYPED;
            }
        }
        return INFER_LITERAL;
    }
    return literals_alone(e) || e->kind == EXPR_NONE ? INFER_LITERAL
                                                     : INFER_TYPED;
}

/* Whether the type p of a parameter or a field still names a parameter
   that map leaves open. */
static bool names_open(const struct type *p, const struct generic_map *map)
{
    size_t k;

    for (k = 0; k < map->count; k++) {
        if (map->args[k] == NULL) {
            return p != NULL && sema_has_params(p);
        }
    }
    return false;
}

/* DESIGN: inference reads the arguments of the call, and never the body or
   a later use of the result. The values with a type of their own come
   first, in order. A literal then binds a parameter that none of them
   gives, so it takes the type the other arguments fix whatever its place,
   by `G-9` of docs/v2-spec.md. A function literal that leaves the type of a
   parameter out takes it from the ones before, so it comes last. An
   argument whose parameter names an unbound parameter is checked without a
   type expected, and its type binds what stands in the same place. The receiver of a generic
   function called as `v.f(args)` is its first argument. by_receiver is
   false for a function of a generic class, whose class gives its own
   parameters. Gives the type of an argument that failed its check, or
   NULL. */
static struct type *infer(struct checker *c, struct expr *e,
                          const struct type *fn, size_t fixed,
                          bool by_receiver,
                          const struct generic_map *map,
                          const struct generic_call *g)
{
    size_t last = e->as.call.arg_count < fn->param_count
                      ? e->as.call.arg_count
                      : fn->param_count;
    int turn;
    size_t i;

    for (i = 0; by_receiver && i < fixed && i < fn->param_count; i++) {
        unify(fn->params[i], e->as.call.args[i]->type, map);
    }
    for (turn = 0; turn < INFER_TURNS; turn++) {
        for (i = fixed; i < last; i++) {
            struct expr *arg = e->as.call.args[i];
            struct type *p = subst(c, fn->params[i], map);
            struct type *t;
            /* `none` takes its type from its parameter and gives nothing,
               as in the field of a literal, by T283 of
               docs/audit/tests-findings.md. */
            if (arg->kind == EXPR_NONE || (int)infer_turn(arg) != turn ||
                !names_open(p, map)) {
                continue;
            }
            /* A function literal takes its types from a parameter of
               function type, and is refused at any other. */
            t = sema_check_fn_place(
                c, arg,
                arg->kind == EXPR_FN && p->kind != TYPE_FN ? p : NULL);
            g->prechecked[i] = t;
            if (sema_is_error(t)) {
                return t;
            }
            if (sema_refuse_void(c, arg, t)) {
                return sema_builtin(c, TYPE_ERROR);
            }
            unify(p, t, map);
        }
    }
    return NULL;
}

/* DESIGN: a `*I` of an interface binds the parameter of a `*T` to `I`,
   which no value has, by `C-13` of docs/v2-spec.md. Inference refuses it
   as the argument written out is refused, since the body of a generic may
   hold and copy a `T`. It refuses a function type so as well. Returns
   whether it reported. */
static bool refuse_inferred(struct checker *c, const struct generic_map *map,
                            struct pos pos)
{
    size_t i;

    for (i = 0; i < map->count; i++) {
        if (map->args[i] != NULL &&
            (sema_refuse_interface_value(c, pos, map->args[i]) ||
             refuse_fn_arg(c, pos, map->args[i]))) {
            return true;
        }
    }
    return false;
}

/* The type of the field of t named name, or NULL. */
static struct type *field_of(const struct type *t, const struct name *name)
{
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        if (types_same_name(&t->fields[i].name, name)) {
            return t->fields[i].type;
        }
    }
    return NULL;
}

/* DESIGN: R066 of "Answers of 2026-10-18". A literal of a generic
   struct that writes no type arguments, where the context gives none,
   takes them from its field values, as a call takes them from its
   arguments. Each value of a field whose type names a parameter is
   checked with no type expected and binds what stands in the same place. A
   number literal comes after the others, as in a call, and one whose field
   they fix is left to the check of the fields.
   Gives the copy, the type of a value that failed its check, or NULL
   where the fields leave a parameter open. *given receives the type of
   each value checked, for the check of the fields that follows. */
struct type *sema_infer_literal(struct checker *c, struct expr *e,
                                struct type *t, struct type ***given)
{
    size_t count = e->as.struct_lit.field_count;
    struct type **checked =
        types_alloc_array(c->arena, count + 1, sizeof *checked);
    struct generic_map map;
    int turn;
    size_t i;

    open_map(c, &map, t, NULL);
    for (turn = 0; turn < INFER_TURNS; turn++) {
        for (i = 0; i < count; i++) {
            struct expr *value = e->as.struct_lit.fields[i].value;
            struct type *field = field_of(t, &e->as.struct_lit.fields[i].name);
            struct type *open = field != NULL ? subst(c, field, &map) : NULL;
            /* `none` takes its type from the field, so it gives nothing
               here. */
            if (value->kind == EXPR_NONE ||
                (int)infer_turn(value) != turn || field == NULL ||
                !sema_has_params(field) ||
                (turn == INFER_LITERAL && !names_open(open, &map))) {
                continue;
            }
            sema_place_class(c, value);
            checked[i] = sema_check_expr(c, value, NULL);
            if (sema_is_error(checked[i])) {
                return checked[i];
            }
            if (sema_refuse_void(c, value, checked[i])) {
                return sema_builtin(c, TYPE_ERROR);
            }
            unify(field, checked[i], &map);
        }
    }
    if (refuse_inferred(c, &map, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    *given = checked;
    for (i = 0; i < map.count; i++) {
        if (map.args[i] == NULL) {
            return NULL;
        }
    }
    return make_copy(c, t, map.args, e->pos);
}

/* A copy of the class outer that inference completed replaces the class
   in the signature, `List.new()` of `*List<T>` among them. */
static void complete_class(struct checker *c, struct generic_map *map,
                           struct type *outer, struct pos pos)
{
    struct type **args =
        types_alloc_array(c->arena, map->count + 1, sizeof *args);
    size_t i;

    for (i = 0; i < map->count; i++) {
        args[i] = map->args[i];
    }
    map->from = outer;
    map->to = make_copy(c, outer, args, pos);
}

struct type *sema_generic_call(struct checker *c, struct expr *e,
                               struct type *fn, const struct symbol *sym,
                               size_t fixed, const struct generic_call *g)
{
    const struct item *it = sym != NULL ? sym->item : NULL;
    const struct item *owner = it != NULL ? it->owner : NULL;
    struct type *outer = owner != NULL && owner->type_param_count > 0 &&
                                 owner->symbol != NULL
                             ? owner->symbol->type
                             : NULL;
    size_t own = it != NULL ? it->type_param_count : 0;
    struct type *copy = NULL;
    struct type *failed;
    struct generic_map map;
    const struct name *of;
    const struct expr *was;
    size_t i;

    if (own == 0 && g->count > 0) {
        sema_refuse_type_args(c, g->written_at, g->name);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (own == 0 && outer == NULL) {
        return fn;
    }
    of = outer != NULL ? &outer->name : &it->name;
    if (g->count > 0 && g->count != own) {
        sema_error_at(c, g->written_at->type_args_pos,
                      "`%.*s` takes %zu type argument%s, found %zu",
                      (int)of->length, of->text, own,
                      own == 1 ? "" : "s", g->count);
        return sema_builtin(c, TYPE_ERROR);
    }
    open_map(c, &map, outer, it);
    if (outer != NULL) {
        copy = class_args(&map, outer, fixed, g);
    }
    for (i = 0; i < g->count; i++) {
        if (!resolve_arg(c, g->written[i], &map.args[i])) {
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    failed = infer(c, e, fn, fixed, outer == NULL, &map, g);
    if (failed != NULL) {
        return failed;
    }
    if (refuse_inferred(c, &map, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    for (i = 0; i < map.count; i++) {
        if (map.args[i] == NULL) {
            const struct type *p = map.params[i];
            if (refuse_shape(c, e, fn, it, fixed, &map, i, g)) {
                return sema_builtin(c, TYPE_ERROR);
            }
            refuse_unbound(c, e->pos, p, of);
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    was = c->meets_call;
    c->meets_call = e;
    meets_all(c, &map, outer, of, e->pos);
    c->meets_call = was;
    if (outer != NULL && map.to == NULL && copy != outer) {
        complete_class(c, &map, outer, e->pos);
    }
    return record_copy(c, e, fn, &map);
}

/* Operators on a type parameter */

void sema_param_lacks(struct checker *c, struct pos pos, const char *form,
                      const struct type *p, const char *hook)
{
    const struct item *by = p->declared_by;

    /* The value a hook gives has no constraints that could name one. */
    if (p->param == NULL) {
        sema_error_at(c, pos, "`%.*s` uses `%s` on `%.*s`, which no "
                      "constraint gives", by != NULL ? (int)by->name.length : 0,
                      by != NULL ? by->name.text : "", form,
                      (int)p->name.length, p->name.text);
        return;
    }
    sema_error_at(c, pos, "`%.*s` uses `%s` on `%.*s`, which its "
                  "constraints do not give. Add `%s` to them",
                  by != NULL ? (int)by->name.length : 0,
                  by != NULL ? by->name.text : "", form, (int)p->name.length,
                  p->name.text, hook);
}

static bool has_hook(const struct type *p, const char *hook)
{
    int bit = hook_of(hook);

    return bit >= 0 && (p->hooks & (1u << bit)) != 0;
}

bool sema_param_operator(struct checker *c, struct expr *e,
                         enum token_kind op, const char *hook,
                         struct type *operand)
{
    char spelling[OP_TEXT];

    if (has_hook(operand, hook)) {
        return true;
    }
    sema_param_lacks(c, e->pos, sema_op_text(op, spelling), operand, hook);
    return false;
}

/* DESIGN: the constraints of a parameter name a hook and not the types
   it takes and gives. The value a walk of the parameter gives and the
   value `e[i]` reads are each a type parameter without constraints of
   their own, `C.next` and `C.index`, made once per parameter. Such a
   value can be stored, copied and passed on, as an unconstrained
   parameter can. The index and the value `e[i] = v` writes are checked
   without a type expected. Each copy checks the types the hooks of its
   argument name. */
static struct type *hook_value(struct checker *c, struct type *p,
                               const char *hook)
{
    struct type *t;
    struct name name;
    size_t length = p->name.length + 1 + strlen(hook);
    char *text = arena_alloc(c->arena, length + 1);

    memcpy(text, p->name.text, p->name.length);
    text[p->name.length] = '.';
    memcpy(text + p->name.length + 1, hook, strlen(hook) + 1);
    name.text = text;
    name.length = length;
    t = types_param(c->types, name);
    t->declared_by = p->declared_by;
    t->hook_owner = p;
    return t;
}

/* A `for` over a value of the parameter p, which its constraints allow
   through `iter` or `next`. */
bool sema_param_iterate(struct checker *c, struct expr *e, struct type *p,
                        struct type **element)
{
    if (!has_hook(p, LANG_HOOK_ITER) && !has_hook(p, LANG_HOOK_NEXT)) {
        sema_param_lacks(c, e->pos, "for", p, LANG_HOOK_ITER);
        *element = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    if (p->walked == NULL) {
        p->walked = hook_value(c, p, LANG_HOOK_NEXT);
    }
    *element = p->walked;
    return true;
}

/* `e[i]` on a value of the parameter p, a read through `index` or a
   write through `set_index`. The index is e's. */
struct type *sema_param_index(struct checker *c, struct expr *e,
                              struct type *p, bool write)
{
    const char *hook = write ? LANG_HOOK_SET_INDEX : LANG_HOOK_INDEX;
    const struct name name = {hook, strlen(hook)};
    struct type *index = sema_check_expr(c, e->as.index.index, NULL);

    if (!has_hook(p, hook)) {
        sema_param_lacks(c, e->pos, write ? "e[i] = v" : "e[i]", p, hook);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_is_error(index)) {
        return index;
    }
    if (!sema_param_receiver(c, e->as.index.base, p, &name)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (p->indexed == NULL) {
        p->indexed = hook_value(c, p, LANG_HOOK_INDEX);
    }
    return p->indexed;
}

bool sema_param_has(const struct type *p, const char *hook)
{
    return has_hook(p, hook);
}

/* `x.hash()` on a value of the parameter p, which its constraints allow
   through `hash`. */
bool sema_param_hash(struct checker *c, struct expr *e, const struct type *p)
{
    if (has_hook(p, LANG_HOOK_HASH)) {
        return true;
    }
    sema_param_lacks(c, e->pos, "hash", p, LANG_HOOK_HASH);
    return false;
}

/* The interface among the constraints of the parameter p that declares
   a function name, or NULL. */
struct type *sema_param_iface(const struct type *p, const struct name *name)
{
    size_t i;

    for (i = 0; i < p->iface_count; i++) {
        if (sema_find_member(p->ifaces[i], name) != NULL) {
            return p->ifaces[i];
        }
    }
    return NULL;
}

/* Declarations the checker refuses */

void sema_check_generic_item(struct checker *c, const struct item *it)
{
    if (it->exported && it->type_param_count > 0) {
        sema_error_at(c, it->name_pos, "`export` takes a function, a struct, "
                      "a union, an enum or a constant, and `%.*s` is "
                      "generic", (int)it->name.length, it->name.text);
    }
}

void sema_strip_generics(struct module *module, struct arena *arena)
{
    size_t kept = 0;
    size_t i;

    module->stripped = types_alloc_array(arena, module->item_count + 1,
                                         sizeof *module->stripped);
    module->stripped_count = 0;
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        if (it->type_param_count > 0) {
            module->stripped[module->stripped_count++] = it;
            continue;
        }
        module->items[kept++] = it;
    }
    module->item_count = kept;
}

const char *sema_no_order(const struct type *t, const char *hook)
{
    if (strcmp(hook, LANG_HOOK_LT) != 0 ||
        (t->kind != TYPE_STRUCT && t->kind != TYPE_CLASS)) {
        return "";
    }
    return ". A struct or a class has no default order and declares "
           "`operator fn lt`";
}
