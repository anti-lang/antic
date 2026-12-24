/* The checks of calls and members: fields, functions of a class,
   visibility, `construct`, errors and their handlers, and the
   cases and the field inits of a literal. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

static struct symbol *function_symbol(const struct expr *callee)
{
    if ((callee->kind == EXPR_NAME || callee->kind == EXPR_FIELD) &&
        callee->symbol != NULL &&
        (callee->symbol->kind == SYMBOL_FN ||
         callee->symbol->kind == SYMBOL_EXTERN_FN)) {
        return callee->symbol;
    }
    return NULL;
}

/* The struct or class behind a value of type T or *T, or NULL. */
struct type *sema_struct_of(struct type *t)
{
    if (t->kind == TYPE_POINTER) {
        t = t->element;
    }
    return types_has_fields(t) ? t : NULL;
}

/* DESIGN: an abstract function has no body, and no function of the IR
   stands for it. A direct use of one, `self.super.f()` or `T.f`, would
   reach the function at index 0 of the module, so the checker refuses
   it. A use through a table reads the entry the object's class filled.
   Returns whether it reported. */
static bool refuse_abstract_call(struct checker *c, struct pos pos,
                                 const struct type *t, const struct item *m)
{
    const struct type *level;

    if (m == NULL || m->kind != ITEM_FN || m->contract != FN_ABSTRACT) {
        return false;
    }
    level = types_member_level(t, m);
    sema_error_at(c, pos, "`%.*s` is abstract in `%s` and has no body to call",
                  (int)m->name.length, m->name.text,
                  sema_tn(level != NULL ? level : t));
    return true;
}

bool sema_refuse_root(struct checker *c, struct pos pos, const struct type *t)
{
    if (!types_is_declared(t)) {
        return false;
    }
    sema_error_at(c, pos, "`" LANG_OBJECT "` is never made");
    return true;
}

/* DESIGN: a class with an open function is never a complete value. It
   appears as a base and behind a pointer, and nowhere else. A local, a
   plain field, an `alloc` and a literal of it are all refused. So is one of
   `Object`, which has no open function and is never made, by `C-19` of
   docs/v2-spec.md. */
bool sema_refuse_abstract_value(struct checker *c, struct pos pos,
                                const char *what, const struct type *t)
{
    if (sema_refuse_root(c, pos, t)) {
        return true;
    }
    if (!types_has_fields(t) || !t->has_abstract) {
        return false;
    }
    sema_error_at(c, pos, "`%s` is abstract and has no complete value, and %s "
                  "needs one", sema_tn(t), what);
    return true;
}

/* The class that t inherits, or NULL. */
const struct type *sema_inherited(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS ? t->base : NULL;
}

/* DESIGN: an `inherits` base promotes the names of its chain onto the
   class that holds it. The checker rewrites `v.x` into `v.super.x` and
   `v.f(args)` into `T.f(&v.super, args)`, so nothing below the checker
   knows about promotion. The containing class's own names win. The base
   promotes what the class itself may see, because the chain is one
   namespace. The field `super` of s when its base promotes name, and NULL
   otherwise. */
static const struct struct_field *promoting_field(const struct type *s,
                                                  const struct name *name)
{
    const struct type *t;
    size_t i;

    for (t = sema_inherited(s); t != NULL; t = sema_inherited(t)) {
        const struct item *m = sema_find_member(t, name);
        if (types_find_field(t, name) != NULL || (m != NULL && m->pub)) {
            break;
        }
    }
    for (i = 0; t != NULL && i < s->field_count; i++) {
        if (s->fields[i].form == FIELD_BASE) {
            return &s->fields[i];
        }
    }
    return NULL;
}

/* Replace the base of e with `base.name`, the promoting field, so the
   next check sees the value that really holds the name. The base is
   checked already, and the next check reads the new field alone. */
static void promote_base(struct checker *c, struct expr *e,
                         const struct struct_field *f)
{
    struct expr *inner = sema_new_node(c, EXPR_FIELD, e->as.field.base->pos);

    inner->as.field.base = e->as.field.base;
    inner->as.field.name = f->name;
    inner->as.field.promoted = true;
    inner->as.field.checked = true;
    e->as.field.base = inner;
    e->as.field.checked = false;
}

/* The class a member or field belongs to, or NULL. */
const struct type *sema_declaring_class(const struct item *m)
{
    return m != NULL && m->owner != NULL && m->owner->symbol != NULL
               ? m->owner->symbol->type
               : NULL;
}

/* The class whose function is being checked, or NULL outside one. */
const struct type *sema_checking_class(const struct checker *c)
{
    const struct item *named = sema_named_function(c);
    const struct item *owner = named != NULL ? named->owner : NULL;
    return owner != NULL && owner->symbol != NULL ? owner->symbol->type : NULL;
}

/* DESIGN: C-4 of docs/v2-spec.md gives two levels. A public member is
   visible everywhere. A private one is visible in the whole module that
   declares it, its `tests` block and its operators included, and in no
   other. A copy of a generic of a library is checked as part of the
   module of its generic, which the home of the function names. The level
   costs nothing at run time. */
static bool level_allows(const struct checker *c, enum visibility vis,
                         const struct type *declared_in)
{
    if (vis == VIS_PUB || declared_in == NULL) {
        return true;
    }
    return sema_checks_as_part_of(c, declared_in->module.text,
                                  declared_in->module.length);
}

void sema_refuse_hidden(struct checker *c, struct pos pos,
                        const struct name *name, const struct type *owner)
{
    sema_error_at(c, pos, "`%.*s` is private to `%.*s`", (int)name->length,
                  name->text, (int)owner->module.length, owner->module.text);
}

/* DESIGN: a `construct` is a member as every other, by `C-4` of
   docs/v2-spec.md. One without `pub` makes a value in its module alone,
   and a class of another module calls it from no `construct` of its own.
   So a module that keeps its `construct` private gives its values out
   through functions of its own. */
static bool member_visible(const struct checker *c, const struct type *t,
                           const struct item *m)
{
    const struct type *declared_in = sema_declaring_class(m);

    /* DESIGN: antic calls the function that makes the pattern of a literal
       from the module of the literal, so its library file carries it as
       `pub`. A program that called it with a malformed pattern would stop,
       where `compile` fails, so for a program it is private to its module. */
    if (sema_name_is(&m->name, REGEX_LITERAL) && types_is_regex(t)) {
        return sema_name_is(&c->module_name, REGEX_MODULE);
    }
    /* DESIGN: a function or a constant of a struct or an enum body is
       `pub` or private to its module, by `C-4` of docs/v2-spec.md. A
       module reaches its own wherever it names them, and another module
       finds the private ones among the names its library file carries
       without a type. */
    if (declared_in != NULL && declared_in->kind != TYPE_CLASS &&
        (m->vis == VIS_PUB ||
         types_same_name(&declared_in->module, &c->module_name))) {
        return true;
    }
    /* A member read from a library file names no owner, so the level of
       the chain of t that declares it gives its module. */
    if (declared_in == NULL && t != NULL && t->kind == TYPE_CLASS) {
        declared_in = types_member_level(t, m);
    }
    if (declared_in == NULL) {
        declared_in = t;
    }
    return level_allows(c, sema_member_visibility(m), declared_in);
}

struct item *sema_construct_of(const struct type *t)
{
    static const struct name construct_name = {"construct", 9};
    struct item *m = NULL;
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        if (t->members[i]->kind == ITEM_FN &&
            types_same_name(&t->members[i]->name, &construct_name)) {
            m = t->members[i];
        }
    }
    return m;
}

/* The field f of a copy of a generic class as the generic declares it,
   whose type names the type parameters, or NULL for any other field. */
static const struct struct_field *open_field(const struct struct_field *f)
{
    const struct type *generic = f->home != NULL ? f->home->generic : NULL;
    size_t i;

    for (i = 0; generic != NULL && i < generic->field_count; i++) {
        if (types_same_name(&generic->fields[i].name, &f->name)) {
            return generic->fields[i].type != NULL ? &generic->fields[i]
                                                   : NULL;
        }
    }
    return NULL;
}

/* DESIGN: a value made without arguments runs the `construct` of each
   class it holds, and the module that chose a class must reach its
   `construct`, by `C-4` of docs/v2-spec.md. A module chooses the type it
   writes and the arguments of a generic in it. What a class declares in
   its own fields and in its base was chosen by its module, which its
   declaration answers for, so `a.Pool { }` is taken where `a` gives
   `Pool` a field `Locked<Node>` with a private `Node`. The walk
   therefore goes beside each type through its form, the type as its
   generic writes it, and judges the parts that stand for a parameter
   which the asking module filled. */

/* DESIGN: a type with the parts of it that the asking module chose. An
   array has the part of its element, and a copy of a generic a part per
   argument, NULL where nothing in it was chosen. Two equal parts are one
   node, so a visit is remembered by its node: the copy together with
   what was chosen in each argument. The copy alone would not do, since
   the same copy may stand under two choices. Without the memory a
   generic that holds two copies of another, level after level, would
   double the walk at each. */
struct chosen_part {
    const struct type *type;
    bool whole;                     /* the asking module wrote it all */
    const struct chosen_part **parts;
    size_t count;
    struct chosen_part *next;       /* the other parts of the same type */
    struct chosen_part *made;       /* the part made before this one */
};

struct hidden_walk {
    const struct name *module;      /* the module that asks */
    struct ptr_map parts;           /* the parts of each type */
    struct chosen_part *made;
    struct ptr_set seen;            /* the parts whose fields were walked */
    const struct field_init *inits; /* the fields the literal names */
    size_t init_count;
};

/* The one part of t with these parts, which the walk owns from here. */
static const struct chosen_part *share_part(struct hidden_walk *w,
                                            const struct type *t, bool whole,
                                            const struct chosen_part **parts,
                                            size_t count)
{
    struct chosen_part *first = ptr_map_get(&w->parts, t);
    struct chosen_part *p;

    for (p = first; p != NULL; p = p->next) {
        if (p->whole == whole && p->count == count &&
            (count == 0 ||
             memcmp(p->parts, parts, count * sizeof *parts) == 0)) {
            free(parts);
            return p;
        }
    }
    p = alloc_zeroed(1, sizeof *p);
    p->type = t;
    p->whole = whole;
    p->parts = parts;
    p->count = count;
    p->next = first;
    p->made = w->made;
    w->made = p;
    ptr_map_put(&w->parts, t, p);
    return p;
}

/* The part of a type that the asking module wrote. A type that holds no
   class in place has none. */
static const struct chosen_part *whole_part(struct hidden_walk *w,
                                            const struct type *t)
{
    return t->kind == TYPE_CLASS || t->kind == TYPE_ARRAY
               ? share_part(w, t, true, NULL, 0)
               : NULL;
}

/* The part of t, which a generic writes as form, where scope holds the
   parts of the arguments of the copy the form stands in. */
static const struct chosen_part *part_of(struct hidden_walk *w,
                                         const struct type *t,
                                         const struct type *form,
                                         const struct chosen_part *scope)
{
    const struct type *generic = scope->type->generic;
    const struct chosen_part **parts;
    bool chosen = false;
    size_t count;
    size_t i;

    if (form->kind == TYPE_PARAM) {
        for (i = 0; i < scope->count; i++) {
            if (generic->type_params[i] == form) {
                return scope->parts[i];
            }
        }
        return NULL;
    }
    if (form->kind == TYPE_ARRAY && t->kind == TYPE_ARRAY) {
        count = 1;
    } else if (form->kind == TYPE_CLASS && form->generic != NULL &&
               t->generic == form->generic) {
        count = t->generic->type_param_count;
    } else {
        return NULL;
    }
    parts = alloc_zeroed(count, sizeof *parts);
    for (i = 0; i < count; i++) {
        parts[i] = form->kind == TYPE_ARRAY
                       ? part_of(w, t->element, form->element, scope)
                       : part_of(w, t->args[i], form->args[i], scope);
        chosen = chosen || parts[i] != NULL;
    }
    if (!chosen) {
        free(parts);
        return NULL;
    }
    return share_part(w, t, false, parts, count);
}

/* The copy t with every argument chosen, or NULL where t is no copy or
   no argument holds a class. */
static const struct chosen_part *arguments_part(struct hidden_walk *w,
                                                const struct type *t)
{
    const struct chosen_part **parts;
    bool chosen = false;
    size_t count;
    size_t i;

    if (t->generic == NULL) {
        return NULL;
    }
    count = t->generic->type_param_count;
    parts = alloc_zeroed(count, sizeof *parts);
    for (i = 0; i < count; i++) {
        parts[i] = whole_part(w, t->args[i]);
        chosen = chosen || parts[i] != NULL;
    }
    if (!chosen) {
        free(parts);
        return NULL;
    }
    return share_part(w, t, false, parts, count);
}

static bool names_field(const struct hidden_walk *w,
                        const struct struct_field *f)
{
    size_t i;

    for (i = 0; i < w->init_count; i++) {
        if (types_same_name(&w->inits[i].name, &f->name)) {
            return true;
        }
    }
    return false;
}

static const struct type *hidden_in(struct hidden_walk *w,
                                    const struct chosen_part *p);

/* The fields of the copy p and of its bases that take the default of
   their type and whose type names a parameter. */
static const struct type *hidden_in_levels(struct hidden_walk *w,
                                           const struct chosen_part *p)
{
    const struct type *found;
    const struct type *t;
    size_t i;

    for (; p != NULL && ptr_set_add(&w->seen, p);
         p = t->base != NULL && t->generic->base != NULL
                 ? part_of(w, t->base, t->generic->base, p)
                 : NULL) {
        t = p->type;
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            const struct struct_field *open = open_field(f);
            size_t named = w->init_count;

            if (open == NULL || f->form != FIELD_PLAIN || f->value != NULL ||
                f->constant != NULL || f->type == NULL || names_field(w, f)) {
                continue;
            }
            w->init_count = 0;
            found = hidden_in(w, part_of(w, f->type, open->type, p));
            w->init_count = named;
            if (found != NULL) {
                return found;
            }
        }
    }
    return NULL;
}

/* The class in p with a `construct` that the asking module chose and
   does not reach, or NULL. */
static const struct type *hidden_in(struct hidden_walk *w,
                                    const struct chosen_part *p)
{
    const struct type *t;
    const struct item *m;

    while (p != NULL && p->type->kind == TYPE_ARRAY) {
        p = p->whole ? whole_part(w, p->type->element) : p->parts[0];
    }
    if (p == NULL || !p->whole) {
        return hidden_in_levels(w, p);
    }
    t = p->type;
    m = sema_construct_of(t);
    if (m != NULL && m->vis != VIS_PUB &&
        !types_same_name(&t->module, w->module)) {
        return t;
    }
    return hidden_in_levels(w, arguments_part(w, t));
}

static void end_walk(struct hidden_walk *w)
{
    while (w->made != NULL) {
        struct chosen_part *p = w->made;

        w->made = p->made;
        free(p->parts);
        free(p);
    }
    ptr_map_free(&w->parts);
    ptr_set_free(&w->seen);
}

/* The class whose `construct` a value of type t would run, which module
   writes and does not reach, or NULL. */
static const struct type *hidden_class(const struct type *t,
                                       const struct name *module)
{
    struct hidden_walk w;
    const struct type *found;

    memset(&w, 0, sizeof w);
    w.module = module;
    found = hidden_in(&w, whole_part(&w, t));
    end_walk(&w);
    return found;
}

static bool refuse_hidden_class(struct checker *c, struct pos pos,
                                const struct type *found)
{
    if (found == NULL) {
        return false;
    }
    sema_refuse_hidden(c, pos, &sema_construct_of(found)->name, found);
    return true;
}

bool sema_refuse_hidden_construct(struct checker *c, struct pos pos,
                                  const struct type *t)
{
    return !sema_argument_refused(c, t) &&
           refuse_hidden_class(c, pos, hidden_class(t, &c->module_name));
}

bool sema_refuse_hidden_fields(struct checker *c, struct pos pos,
                               const struct type *t,
                               const struct field_init *inits, size_t count)
{
    struct hidden_walk w;
    const struct type *found;

    /* A refused argument is one mistake and has its message. */
    if (sema_argument_refused(c, t)) {
        return false;
    }
    memset(&w, 0, sizeof w);
    w.module = &c->module_name;
    w.inits = inits;
    w.init_count = count;
    found = hidden_in_levels(&w, arguments_part(&w, t));
    end_walk(&w);
    return refuse_hidden_class(c, pos, found);
}

const struct type *sema_hidden_in_argument(const struct checker *c,
                                           const struct type *t)
{
    return hidden_class(t, &c->module_name);
}

/* The class whose `construct` the type of the field f runs, as its class
   writes it, and that the module of the class does not reach, or NULL. */
static const struct type *hidden_by_field(const struct struct_field *f)
{
    const struct struct_field *open = open_field(f);

    return f->home != NULL ? hidden_class(open != NULL ? open->type : f->type,
                                          &f->home->module)
                           : NULL;
}

/* DESIGN: an inline class field without a default takes `T { }` when a
   literal of T may leave every field out. Each field of its chain then
   has a default, written or taken this way, or T has none. A class with
   a `construct` gives `T()` where that takes no arguments and cannot
   fail, by `T-15` of docs/v2-spec.md, since the `construct` sets every
   field without a default. Any other such field is required in a
   literal, like any field without a default, and so is one whose type
   runs a `construct` that is private to another module. answered holds the classes
   met in this walk. Each of them may leave every field out, since the
   walk ends at the first that may not, and classes that hold another
   twice are walked once. */
static bool takes_literal(const struct struct_field *f,
                          struct ptr_set *answered);

static bool literal_complete(const struct type *t, struct ptr_set *answered)
{
    const struct type *up;
    const struct item *made;
    size_t i;

    /* DESIGN: a struct has a default when each of its fields has one,
       and a union has none, by `T-15` of docs/v2-spec.md. A field of a
       struct without a default is named in every literal, by `T-6`, so
       its type gives no default here. */
    if (t != NULL && t->kind == TYPE_STRUCT && !t->is_union) {
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].value == NULL && t->fields[i].constant == NULL &&
                !types_field_is_unit_break(&t->fields[i])) {
                return false;
            }
        }
        return t->field_count > 0;
    }
    if (t == NULL || t->kind != TYPE_CLASS || t->has_abstract) {
        return false;
    }
    made = sema_construct_of(t);
    if (made != NULL) {
        return made->param_count == 0 && !made->may_fail;
    }
    if (!ptr_set_add(answered, t)) {
        return true;
    }
    for (up = t; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if (f->form == FIELD_BASE || f->form == FIELD_TABLE ||
                types_field_is_unit_break(f)) {
                continue;
            }
            if (f->value == NULL && f->constant == NULL &&
                !takes_literal(f, answered)) {
                return false;
            }
        }
    }
    return true;
}

bool sema_single_default(const struct type *t, struct const_value *out)
{
    memset(out, 0, sizeof *out);
    out->type = (struct type *)t;
    switch (t->kind) {
    case TYPE_BOOL:
        out->kind = CONST_BOOL;
        return true;
    case TYPE_CHAR:
        out->kind = CONST_CHAR;
        return true;
    case TYPE_F32: case TYPE_F64:
        out->kind = CONST_FLOAT;
        return true;
    case TYPE_ENUM:
        out->kind = CONST_INT;
        out->as.integer = t->field_count > 0 ? t->fields[0].number : 0;
        return t->field_count > 0;
    case TYPE_STR:
        out->kind = CONST_TEXT;
        out->as.text.bytes = "";
        return true;
    case TYPE_POINTER: case TYPE_FN:
        out->kind = CONST_NULL;
        return t->nullable;
    case TYPE_OPTIONAL:
        out->kind = CONST_NULL;
        return true;
    default:
        out->kind = CONST_INT;
        return types_is_integer(t);
    }
}

/* Whether the type t has a default of `T-15` of docs/v2-spec.md. */
static bool has_default(const struct type *t, struct ptr_set *answered)
{
    struct const_value single;
    size_t i;

    switch (t->kind) {
    case TYPE_PARAM:
        return (t->hooks & TYPE_PARAM_DEFAULT) != 0;
    case TYPE_ARRAY:
        return has_default(t->element, answered);
    case TYPE_SLICE:
        return true;
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (!has_default(t->params[i], answered)) {
                return false;
            }
        }
        return true;
    case TYPE_STRUCT: case TYPE_CLASS:
        return literal_complete(t, answered);
    default:
        return sema_single_default(t, &single);
    }
}

bool sema_type_has_default(const struct type *t)
{
    struct ptr_set answered;
    bool has;

    memset(&answered, 0, sizeof answered);
    has = has_default(t, &answered);
    ptr_set_free(&answered);
    return has;
}

/* The type of an element of t, through every array around it, and t itself
   where it is no array. */
static const struct type *element_of(const struct type *t)
{
    while (t->kind == TYPE_ARRAY) {
        t = t->element;
    }
    return t;
}

/* Whether f is a field of a copy of a generic class whose type is the
   argument of a type parameter, as `value` of `Locked<[3]int>` is, or an
   array of it. */
static bool holds_argument(const struct struct_field *f)
{
    const struct struct_field *open = open_field(f);

    return open != NULL && element_of(open->type)->kind == TYPE_PARAM;
}

/* DESIGN: an array takes one default per element, by `T-15` of
   docs/v2-spec.md, so a field of an array asks the type of its elements.
   Lowering writes them in place in a loop, first to last.
   The type of f is asked once: a class that has no default stands in
   answered from then on, and a second question would find it there and
   say yes. */
static bool takes_literal(const struct struct_field *f,
                          struct ptr_set *answered)
{
    return f->value == NULL && f->constant == NULL && f->type != NULL &&
           (f->home == NULL || f->home->kind == TYPE_CLASS) &&
           f->form == FIELD_PLAIN &&
           hidden_by_field(f) == NULL &&
           (holds_argument(f) ? has_default(f->type, answered)
                              : literal_complete(element_of(f->type), answered));
}

/* Whether f is the field of a type parameter, or of an array of one, in a
   class. Each copy settles its default. */
bool sema_field_is_open(const struct struct_field *f)
{
    return f->type != NULL && element_of(f->type)->kind == TYPE_PARAM &&
           f->form == FIELD_PLAIN && f->home != NULL &&
           f->home->kind == TYPE_CLASS;
}

/* Whether f holds an abstract type argument. A literal that leaves f out
   says nothing of it, since the refusal of the argument is the one message
   of that use. */
static bool holds_abstract_argument(const struct struct_field *f)
{
    const struct type *t = sema_class_of_value(f->type);

    return t != NULL && t->has_abstract && holds_argument(f);
}

const struct struct_field *sema_missing_field(const struct type *t,
                                              const struct field_init *inits,
                                              size_t count)
{
    const struct struct_field *f;
    size_t i;
    size_t j;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->field_count; i++) {
            f = &t->fields[i];
            for (j = 0; j < count; j++) {
                if (types_same_name(&f->name, &inits[j].name)) {
                    break;
                }
            }
            if (j == count && f->form == FIELD_PLAIN && f->value == NULL &&
                f->constant == NULL && f->type != NULL &&
                !sema_is_error(f->type) && !sema_field_takes_literal(f) &&
                !holds_abstract_argument(f)) {
                return f;
            }
        }
    }
    return NULL;
}

/* Why the class of the field f, or of its elements, has no default of
   `T-15` of docs/v2-spec.md. Returns false for a field of any other type. */
static bool say_lack(struct text *lack, const struct struct_field *f)
{
    const struct type *t = sema_class_of_value(f->type);
    const struct type *hidden;
    const struct struct_field *missing;
    const struct item *made;

    if (t == NULL) {
        return false;
    }
    hidden = hidden_by_field(f);
    made = sema_construct_of(t);
    if (hidden != NULL) {
        text_appendf(lack, "`%s` has a `construct` private to `%.*s`",
                     sema_tn(hidden), (int)hidden->module.length,
                     hidden->module.text);
    } else if (made != NULL) {
        text_appendf(lack, "`%s` has a `construct` %s", sema_tn(t),
                     made->param_count > 0 ? "with parameters"
                                           : "that may fail");
    } else {
        missing = sema_missing_field(t, NULL, 0);
        if (missing == NULL) {
            return false;
        }
        text_appendf(lack, "`%s` has a field `%.*s` without a default",
                     sema_tn(t), (int)missing->name.length,
                     missing->name.text);
    }
    return true;
}

void sema_refuse_left_out(struct checker *c, struct pos pos,
                          const char *type_name, const struct struct_field *f)
{
    struct text lack = {0};

    if (say_lack(&lack, f)) {
        sema_error_at(c, pos, "the field `%.*s` needs a value, %s",
                      (int)f->name.length, f->name.text, text_cstr(&lack));
    } else {
        sema_error_at(c, pos, "the literal of `%s` misses the field `%.*s`",
                      type_name, (int)f->name.length, f->name.text);
    }
    text_free(&lack);
}

bool sema_field_takes_literal(const struct struct_field *f)
{
    struct ptr_set answered;
    bool takes;

    memset(&answered, 0, sizeof answered);
    takes = takes_literal(f, &answered);
    ptr_set_free(&answered);
    return takes;
}

/* DESIGN: every field of a struct is readable and writable everywhere,
   because a struct is the bytes C declares. A field of a class carries
   the level its declaration gave it. The base and the table pointer are
   the checker's own fields and belong to the class that holds them. */
static bool field_visible(const struct checker *c, const struct type *s,
                          const struct struct_field *f)
{
    /* DESIGN: the base and the table pointer carry no level of their
       own. They are the shape of the class
       rather than data it hides. What they promote keeps its own
       level. */
    if (s->kind != TYPE_CLASS || f->form != FIELD_PLAIN) {
        return true;
    }
    return level_allows(c, f->vis, f->home != NULL ? f->home : s);
}

/* DESIGN: a name on a value resolves in the body of its type alone, by
   `F-12` of docs/v2-spec.md. A free function of the module is called as
   `f(&v)`. */
struct symbol *sema_method_symbol(const struct checker *c,
                                  const struct type *s,
                                  const struct name *name)
{
    struct item *m = sema_find_member(s, name);

    return m != NULL && m->kind == ITEM_FN && member_visible(c, s, m)
               ? m->symbol
               : NULL;
}

/* The import that the base of module.name refers to, or NULL when the
   base is not the name of a module. */
static const struct symbol *module_qualifier(const struct checker *c,
                                             const struct expr *field)
{
    const struct expr *base = field->as.field.base;
    const struct symbol *sym;

    if (base->kind != EXPR_NAME) {
        return NULL;
    }
    /* A name the checker resolved keeps its symbol, as the one a copy of a
       generic walks. The scope of the use may hold a module of that name,
       by T680 of docs/audit/tests-findings.md. */
    sym = base->symbol != NULL ? base->symbol
                               : sema_lookup(c, &base->as.name);
    return sym != NULL && sym->kind == SYMBOL_MODULE ? sym : NULL;
}

/* Rewrite module.name into a plain name of the imported item. A callee
   may name a variadic extern fn, which has no function pointer type. */
static struct type *check_qualified(struct checker *c, struct expr *e,
                                    const struct symbol *module, bool callee)
{
    struct name base = e->as.field.base->as.name;
    struct name name = e->as.field.name;
    struct symbol *item = sema_module_item(c, module->home, &name);
    const char *home = module->home->module;
    bool type = strcmp(home, C_MODULE) == 0
                    ? types_find_c_name(name.text, name.length) !=
                          TYPE_NAME_NONE
                    : strcmp(home, LANG_MODULE) == 0 &&
                          types_find_name(name.text, name.length) !=
                              TYPE_NAME_NONE;

    if (item == NULL && !type) {
        sema_error_at(c, e->pos, "`%.*s` has no public item `%.*s`",
                      (int)base.length, base.text, (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (item == NULL || item->kind == SYMBOL_STRUCT) {
        sema_error_at(c, e->pos, "`%.*s.%.*s` is a type, not a value",
                      (int)base.length, base.text, (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!callee && item->kind == SYMBOL_EXTERN_FN && item->variadic) {
        sema_error_at(c, e->pos, "a variadic function has no function pointer "
                      "type");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_is_module_variable(item) &&
        sema_refuse_worker_variable(c, e->pos, &name)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    e->kind = EXPR_NAME;
    e->as.name = name;
    e->symbol = item;
    e->qualified = true;
    return item->type;
}

/* Whether a is b, a class below b, or a copy of the generic b or of a
   class below it. A function of b then takes a as `self`. So does a
   generic function whose first parameter is a copy of the generic of a,
   as `operator fn add<T>(a: Money<T>, b: Money<T>)` is. Its call infers
   the arguments. */
static bool descends_or_copies(const struct type *a, const struct type *b)
{
    for (; a != NULL; a = a->kind == TYPE_CLASS ? a->base : NULL) {
        if (a == b || (a->generic != NULL && a->generic == b) ||
            (b != NULL && a->generic != NULL && a->generic == b->generic &&
             sema_has_params(b))) {
            return true;
        }
    }
    return false;
}

static bool method_call(struct checker *c, struct expr *call);
static struct type *body_of(struct type *t);
static bool takes_address(const struct type *t);

/* Whether s has a field named name that is no function and a function
   of the same name, which the declaration of s refuses. */
static bool field_shadows_function(const struct type *s,
                                   const struct name *name)
{
    const struct struct_field *f = types_find_field(s, name);
    const struct item *m = sema_find_member(s, name);

    return f != NULL && f->type != NULL && f->type->kind != TYPE_FN &&
           m != NULL && m->kind == ITEM_FN;
}

/* DESIGN: v.f(args) calls the function that the field f of the class of
   v holds, or the field f of a class of its chain, which the derived
   class keeps, by T238 of docs/audit/tests-findings.md. A function of
   the name that a call reaches takes the call instead, as it does over
   a field of the class itself that holds no function. */
static bool calls_field(const struct type *s, const struct name *name)
{
    const struct type *level;
    const struct item *m;

    if (types_find_field(s, name) != NULL) {
        return !field_shadows_function(s, name);
    }
    for (level = s->kind == TYPE_CLASS ? s->base : NULL; level != NULL;
         level = level->kind == TYPE_CLASS ? level->base : NULL) {
        if (types_find_field(level, name) != NULL) {
            m = sema_find_member(s, name);
            return m == NULL || m->kind != ITEM_FN;
        }
    }
    return false;
}

/* The type of the chain of t whose library file names name among its
   private functions and constants, NULL for none. The file names those of
   a copy under its generic. */
static const struct type *private_owner(const struct type *t,
                                        const struct name *name)
{
    const struct type *level;
    size_t i;

    for (level = t; level != NULL;
         level = level->kind == TYPE_CLASS ? level->base : NULL) {
        const struct type *held =
            level->generic != NULL ? level->generic : level;
        for (i = 0; i < held->private_name_count; i++) {
            if (types_same_name(&held->private_names[i], name)) {
                return level;
            }
        }
    }
    return NULL;
}

/* Reports name as private to the class of the chain of t that hides
   it, by R139. Returns false where no class of another module does. */
static bool private_of_library(struct checker *c, struct pos pos,
                               const struct type *t,
                               const struct name *name)
{
    const struct type *owner = private_owner(t, name);

    if (owner == NULL) {
        return false;
    }
    sema_refuse_hidden(c, pos, name, owner);
    return true;
}

/* A function m without `self` named on a value of s, called or not. It
   is reached through its class, by T077 and T279 of
   docs/audit/tests-findings.md. */
static void refuse_static_on_value(struct checker *c, struct pos pos,
                                   const struct type *s, const struct item *m)
{
    const struct type *owner = sema_declaring_class(m);
    const char *in = sema_tn(owner != NULL ? owner : s);

    sema_error_at(c, pos, "`%.*s` is a static function of `%s`, called as "
                  "`%s.%.*s()`", (int)m->name.length, m->name.text, in, in,
                  (int)m->name.length, m->name.text);
}

/* v.f(args) where the module declares no function f that takes the
   struct s of v first. A field of s that promotes f takes the call,
   and otherwise it is refused. Returns false after reporting an error.
   DESIGN: a `construct` replaces none above it, so a class may keep one
   private below a `pub` one. The call is of the private one, by `C-4` and
   `C-10` of docs/v2-spec.md, and never goes past it to the one above. */
static bool no_method_call(struct checker *c, struct expr *call,
                           struct type *s)
{
    struct expr *field = call->as.call.callee;
    const struct item *hidden = sema_find_member(s, &field->as.field.name);
    bool refused = hidden != NULL && !member_visible(c, s, hidden);
    const struct struct_field *through =
        refused && sema_name_is(&hidden->name, "construct")
            ? NULL
            : promoting_field(s, &field->as.field.name);

    if (through != NULL) {
        promote_base(c, field, through);
        sema_check_expr(c, field->as.field.base, NULL);
        return !sema_is_error(field->as.field.base->type) &&
               method_call(c, call);
    }
    if (refused) {
        const struct type *owner = sema_declaring_class(hidden);
        sema_refuse_hidden(c, field->pos, &field->as.field.name,
                           owner != NULL ? owner : s);
        /* A `construct` refused here is called, so no message says that
           the body leaves the call out. */
        if (sema_name_is(&hidden->name, "construct")) {
            c->saw_construct = true;
        }
        return false;
    }
    if (private_of_library(c, field->pos, s, &field->as.field.name)) {
        return false;
    }
    /* A function without `self` is reached through its class, by T077
       of docs/audit/tests-findings.md. */
    if (hidden != NULL && hidden->kind == ITEM_FN && !hidden->has_self) {
        refuse_static_on_value(c, field->pos, s, hidden);
        return false;
    }
    sema_error_at(c, field->pos, "`%s` has no function `%.*s`", sema_tn(s),
                  (int)field->as.field.name.length,
                  field->as.field.name.text);
    return false;
}

/* The first argument of a call of f, whose first parameter has type
   first, on receiver of type t: the address of receiver, the value it
   points at, or receiver itself. NULL after reporting an error. */
static struct expr *method_receiver(struct checker *c, struct expr *receiver,
                                    struct type *t, struct type *first,
                                    const struct symbol *f)
{
    /* A function reads `self`, so a pointer that may be `none` is no
       receiver, by T720 of docs/audit/tests-findings.md. */
    if (types_is_nullable(t) && t->kind == TYPE_POINTER &&
        !types_is_nullable(first)) {
        sema_error_may_be_none(c, receiver, t);
        return NULL;
    }
    /* DESIGN: a call result or a literal may be the receiver. It lives
       to the end of its statement, as a temporary of C++ does, so a
       pointer the function gives out into it stays good there. */
    if (first->kind == TYPE_POINTER && takes_address(t)) {
        struct expr *address = sema_new_node(c, EXPR_UNARY, receiver->pos);
        if (!sema_is_receiver(receiver)) {
            sema_error_at(c, receiver->pos, "calling `%.*s` needs a place",
                          (int)f->name.length, f->name.text);
            return NULL;
        }
        /* A value of the statement has no variable to mark. */
        sema_mark_address_taken(receiver);
        address->as.unary.op = TOKEN_AMP;
        address->as.unary.operand = receiver;
        address->type = first;
        receiver = address;
    } else if (types_has_fields(first) && t->kind == TYPE_POINTER) {
        struct expr *deref = sema_new_node(c, EXPR_UNARY, receiver->pos);
        deref->as.unary.op = TOKEN_STAR;
        deref->as.unary.operand = receiver;
        deref->type = first;
        receiver = deref;
    }
    return receiver;
}

/* Whether e is `self.super`, or `self.super.super` and so on. */
static bool names_super_of_self(const struct expr *e)
{
    bool super = false;

    while (e->kind == EXPR_FIELD && sema_name_is(&e->as.field.name, "super")) {
        super = true;
        e = e->as.field.base;
    }
    return super && e->kind == EXPR_NAME && sema_name_is(&e->as.name, "self");
}

/* Refuse a call of `destruct` or `construct` that the program may not
   write, member being the function the call names. Returns true after
   reporting an error. */
static bool refuse_lifecycle_call(struct checker *c, const struct expr *call,
                                  const struct item *member)
{
    const struct expr *field = call->as.call.callee;

    /* `destruct` is the one function a program never calls itself. The
       compiler chains it, so `delete` is the spelling.
       That holds for the `destruct` of the root and for one the program
       cannot see, which `self.super.destruct()` of a private one reached
       through the root before, by T068 of docs/audit/tests-findings.md. */
    if (member != NULL && sema_name_is(&field->as.field.name, "destruct")) {
        sema_error_at(c, field->pos, "`destruct` is never called directly, use "
                      "`delete`");
        return true;
    }
    /* `construct` runs where `T(...)` makes an object. A base with
       arguments is reached through `self.super`, and nowhere else, so
       the `super` of another object is refused as well. The receiver as
       written is checked, since the call takes its address above. */
    if (member != NULL && sema_name_is(&field->as.field.name, "construct")) {
        c->saw_construct = true;
    }
    if (member != NULL && sema_name_is(&field->as.field.name, "construct") &&
        !names_super_of_self(field->as.field.base)) {
        sema_error_at(c, field->pos,
                      "`construct` runs where `T(...)` makes an object, "
                      "and is not called directly");
        return true;
    }
    /* DESIGN: the `construct` below calls the one of its base at the top
       of its body, as the first statement. The compiler cannot know the
       arguments. The base part is then complete before the body below
       reads it, and a base that fails stops the body there. A call
       anywhere else, or in any other function, is refused. */
    if (member != NULL && sema_name_is(&field->as.field.name, "construct") &&
        (call != c->top_call || c->ctx.function == NULL ||
         !sema_name_is(&c->ctx.function->name, "construct"))) {
        sema_error_at(c, field->pos, "`self.super.construct` is called at the "
                      "top of the body of `construct`");
        return true;
    }
    return false;
}

/* Make call a call of f by name, with receiver before its arguments. */
static void call_by_name(struct checker *c, struct expr *call,
                         struct symbol *f, struct expr *receiver)
{
    struct expr *callee = sema_new_node(c, EXPR_NAME,
                                        call->as.call.callee->pos);
    struct expr **args;

    callee->as.name = f->name;
    callee->symbol = f;
    callee->type = f->type;
    args = types_alloc_array(c->arena, call->as.call.arg_count + 1,
                             sizeof *args);
    args[0] = receiver;
    /* A call without arguments holds no array to copy. */
    if (call->as.call.arg_count > 0) {
        memcpy(args + 1, call->as.call.args,
               call->as.call.arg_count * sizeof *args);
    }
    call->as.call.callee = callee;
    call->as.call.args = args;
    call->as.call.arg_count++;
}

/* The struct, class, tuple, `?T` or enum whose body a call on a value of
   type t, or on a pointer to one, reaches. NULL for any other type. */
static struct type *body_of(struct type *t)
{
    if (t != NULL && t->kind == TYPE_POINTER) {
        t = t->element;
    }
    return types_has_fields(t) ||
                   (t != NULL &&
                    (t->kind == TYPE_ENUM || t->kind == TYPE_INTERFACE))
               ? t
               : NULL;
}

/* Whether a call of a function of the body of a value of type t passes
   the address of the value, which a struct, a class or an enum takes as
   `self`. */
static bool takes_address(const struct type *t)
{
    return types_has_fields(t) || t->kind == TYPE_ENUM;
}

/* Rewrite v.f(args) into f(receiver, args). The struct, class or enum T
   of v has no field f, and its body declares a function f with `self`,
   or the module declares an `operator fn f` whose first parameter is T or
   *T. Returns false after reporting an error. */
static bool method_call(struct checker *c, struct expr *call)
{
    struct expr *field = call->as.call.callee;
    struct expr *receiver = field->as.field.base;
    struct type *t = receiver->type;
    struct type *s = body_of(t);
    struct symbol *f;
    const struct item *member = s != NULL
                                    ? sema_find_member(s, &field->as.field.name)
                                    : NULL;
    struct type *first;

    if (member != NULL && sema_name_is(&field->as.field.name, "destruct") &&
        refuse_lifecycle_call(c, call, member)) {
        return false;
    }
    /* The refusal of the signature is the one message, T434 of
       docs/audit/tests-findings.md. */
    if (sema_is_hook(s, member) && !sema_hook_well_formed(member)) {
        return false;
    }
    f = sema_method_symbol(c, s, &field->as.field.name);
    /* DESIGN: `v.f()` calls a function of the body of the type of v, by
       `T-7` and `F-12` of docs/v2-spec.md. A free function of the module
       is called as `f(&v)`, by row 31 of docs/v2-feature-ledger.md. */
    if (f == NULL || (f->kind != SYMBOL_FN && f->kind != SYMBOL_EXTERN_FN) ||
        sema_is_error(f->type) || f->type->param_count == 0 ||
        !descends_or_copies(s, body_of(f->type->params[0]))) {
        return no_method_call(c, call, s);
    }
    first = sema_member_type_in(c, f->type->params[0],
                                f->item != NULL ? f->item->owner : NULL, s);
    /* A generic function takes the receiver as it stands, and its call
       infers the arguments from it. */
    if (sema_has_params(first) && f->item != NULL &&
        f->item->type_param_count > 0 && f->item->owner == NULL) {
        first = first->kind == TYPE_POINTER
                    ? types_pointer(c->types, types_has_fields(t) ? t : s)
                    : s;
    }
    receiver = method_receiver(c, receiver, t, first, f);
    if (receiver == NULL || refuse_lifecycle_call(c, call, member)) {
        return false;
    }
    /* DESIGN: a call on a class reached through a pointer goes through
       the table. The object may be of a class below the static type. A
       value has its concrete type, so it calls directly. A hook on `*p`
       goes through the table as `*p == *q` does, so two equal objects hash
       alike.

       DESIGN: a call is never made direct because no class replaces the
       function. The checker reads one module, and a class of a module
       that imports this one replaces what this one cannot see. Such a
       direct call is a miscompile, so the whole-program pass alone makes
       one. */
    if ((t->kind == TYPE_POINTER ||
         (sema_is_hook(s, member) &&
          sema_reached_by_pointer(field->as.field.base))) &&
        s->kind == TYPE_CLASS && member != NULL && member->pub &&
        types_holds_entry(s, member)) {
        call->as.call.dispatch = s;
        call->as.call.entry = field->as.field.name;
    }
    /* A call through an interface pointer goes through its table, by
       `C-16` of docs/v2-spec.md. */
    if (s->kind == TYPE_INTERFACE) {
        call->as.call.dispatch = s;
        call->as.call.entry = field->as.field.name;
    }
    if (call->as.call.dispatch == NULL &&
        refuse_abstract_call(c, field->pos, s, member)) {
        return false;
    }
    call_by_name(c, call, f, receiver);
    return true;
}

/* DESIGN: a variadic argument is a type C passes as it is: an integer
   of 32 or 64 bits, `c.long` and `c.ulong` among them, an `f64` or a
   pointer. C promotes a smaller integer and an `f32`, so those take
   `as`, by R128 of "Rules of 2026-10-13". A pointer to an interface is two
   words, which C reads as no argument. */
static bool variadic_ok(const struct type *t)
{
    switch (t->kind) {
    case TYPE_I32:
    case TYPE_U32:
    case TYPE_I64:
    case TYPE_U64:
    case TYPE_CLONG:
    case TYPE_CULONG:
    case TYPE_F64:
        return true;
    case TYPE_POINTER:
        return !types_is_interface_pointer(t);
    default:
        return false;
    }
}

static struct type *check_type_member(struct checker *c, struct expr *e,
                                      struct type *t);

/* DESIGN: `fail "text";` leaves with a new `Error` of code 0 whose message
   is a heap copy of the text, by `E-1` of docs/v2-spec.md. `of_format`
   writes an `f"..."` into memory of the error, and `of_copy` copies any other
   `str`. Code zero means "no code", and `fatal` turns it into exit status 1.
   The statement keeps the maker rather than a rewritten call. Lowering then
   emits one direct call and the checker resolves one name. */
struct symbol *sema_error_maker(struct checker *c, struct pos pos,
                                bool format)
{
    static const struct name of_format = {LANG_ERROR_OF_FORMAT,
                                          sizeof LANG_ERROR_OF_FORMAT - 1};
    static const struct name of_copy = {LANG_ERROR_OF_COPY,
                                        sizeof LANG_ERROR_OF_COPY - 1};
    const struct name *maker = format ? &of_format : &of_copy;
    struct type *t = sema_error_class(c, pos);
    const struct item *m = t != NULL ? sema_find_member(t, maker) : NULL;

    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL ||
        m->symbol->type->param_count != 1) {
        sema_error_at(c, pos,
                      "`fail` with a text calls `" LANG_MODULE "." LANG_ERROR
                      ".%.*s`, which takes the text",
                      (int)maker->length, maker->text);
        return NULL;
    }
    return m->symbol;
}

/* `anti.lang.StackTrace.capture`, which a `fail` calls with the count of
   frames to skip, or NULL after an error at pos. */
static struct symbol *trace_capture(struct checker *c, struct pos pos)
{
    static const struct name module = {LANG_MODULE, sizeof LANG_MODULE - 1};
    static const struct name class_name = {LANG_STACK_TRACE,
                                           sizeof LANG_STACK_TRACE - 1};
    static const struct name capture = {LANG_TRACE_CAPTURE,
                                        sizeof LANG_TRACE_CAPTURE - 1};
    struct symbol *sym = sema_std_item(c, &module, &class_name, true);
    const struct item *m =
        sym != NULL ? sema_find_member(sym->type, &capture) : NULL;

    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL ||
        m->symbol->type->kind != TYPE_FN ||
        m->symbol->type->param_count != 1) {
        sema_error_at(c, pos,
                      "`fail` captures the frames with `" LANG_MODULE "."
                      LANG_STACK_TRACE "." LANG_TRACE_CAPTURE
                      "`, which takes the count of frames to skip");
        return NULL;
    }
    return m->symbol;
}

/* Resolve what a `fail` writes into the error it gives: the position in
   `at` and the frames in `frames` of `anti.lang.Error`. */
void sema_resolve_origin(struct checker *c, struct stmt *s)
{
    static const struct name at = {LANG_ERROR_AT, sizeof LANG_ERROR_AT - 1};
    static const struct name frames = {LANG_ERROR_FRAMES,
                                       sizeof LANG_ERROR_FRAMES - 1};
    struct type *error = sema_error_class(c, s->pos);
    const struct struct_field *where =
        error != NULL ? types_find_field(error, &at) : NULL;

    if (error == NULL) {
        return;
    }
    if (where == NULL || types_find_field(error, &frames) == NULL ||
        where->type != sema_location_type(c)) {
        sema_error_at(c, s->pos, "`fail` writes `" LANG_ERROR_AT "` and `"
                      LANG_ERROR_FRAMES "` of `" LANG_MODULE "." LANG_ERROR
                      "`, which this `" LANG_MODULE "` lacks");
        return;
    }
    s->as.fail.error = error;
    s->as.fail.capture = trace_capture(c, s->pos);
}

/* The `*Error` a handler binds, from the `?*Error` a failing function
   returns. */
struct type *sema_caught_error(struct checker *c, struct type *result)
{
    return result != NULL && types_is_nullable(result)
               ? types_pointer(c->types, result->element)
               : result;
}

/* Declare the name the handler h binds, in the scope entered last, as a
   read-only local of type t that holds the caught error. A handler
   without a name declares nothing. */
static void declare_caught(struct checker *c, struct handler *h,
                           struct type *t)
{
    if (h->name.length == 0) {
        return;
    }
    sema_warn_catch_shadow(c, &h->name, h->pos);
    h->symbol = sema_declare(c, SYMBOL_LOCAL, &h->name, h->pos,
                             "`%.*s` is already declared in this block");
    if (h->symbol != NULL) {
        h->symbol->type = t;
        h->symbol->read_only = true;
        h->symbol->caught = true;
    }
}

/* DESIGN: a function fails when it is written `may fail`, and never
   because of its result type. A function that returns `*Error` or
   `?*Error` without the marking gives an error as a value, and its call
   needs no handler. The marking travels in the function type, so a call
   through a value of `fn(A) -> R may fail` is handled as a direct call
   is, and a `may fail` function converts to that type alone. */
static bool is_failing(const struct type *fn)
{
    return fn != NULL && fn->kind == TYPE_FN && fn->may_fail;
}

/* Whether the function whose body is checked may fail. */
bool sema_in_failing_function(const struct checker *c)
{
    return c->ctx.function != NULL && c->ctx.function->may_fail;
}

/* DESIGN: the error a `catch` binds belongs to the handler, which ends
   it, so no error outlives the block that owns it. */
void sema_refuse_escaping_error(struct checker *c, const struct expr *e)
{
    if (e != NULL && e->kind == EXPR_NAME && e->symbol != NULL &&
        e->symbol->caught) {
        sema_error_at(c, e->pos, "`%.*s` outlives its `catch`",
                      (int)e->as.name.length, e->as.name.text);
    }
}

/* The value a handled call gives: what the out parameter points at, or
   nothing when the function writes no result. */
static struct type *handled_result(struct checker *c, const struct expr *e,
                                   const struct type *fn)
{
    if (e->as.call.builds != NULL) {
        return e->as.call.on_heap
                   ? types_pointer(c->types, e->as.call.builds)
                   : e->as.call.builds;
    }
    return e->as.call.out != NULL
               ? fn->params[fn->param_count - 1]->element
               : sema_builtin(c, TYPE_VOID);
}

/* Whether a diagnostic from the one at first on is an error. */
static bool errors_since(const struct diagnostics *d, size_t first)
{
    size_t i;

    for (i = first; i < d->count; i++) {
        if (!d->items[i].warning) {
            return true;
        }
    }
    return false;
}

/* DESIGN: decision 20 of "Decisions of 2026-10-11". The handler of a
   value gives the value that takes the place of the result, so a
   handler that can reach its end without `yield`, `fail`, `return` or
   a call that never returns is refused: the binding would hold what
   stood in its memory. `break` and `continue` leave the statement that
   takes the value and pass as well. A body with an error of its own
   gets no second message. */
static void refuse_handler_end(struct checker *c, const struct handler *h,
                               size_t first)
{
    const struct block *b = h->body;

    if (b == NULL ||
        (b->count > 0 && sema_ends_path(b->stmts[b->count - 1], NULL)) ||
        errors_since(c->diags, first)) {
        return;
    }
    sema_error_at(c, h->at, "the handler of a value can reach its end "
                  "without `yield`");
}

/* Check the block of the handler h, whose `yield` gives a value of type
   yields. The state of the handler around it comes back afterwards, so
   each `yield` belongs to the innermost handler that holds it. With
   dropped set the call stands as a statement. Otherwise a handler of a
   call that gives a value must not reach its end. unfit and gives are those
   of the state. */
static void check_handler(struct checker *c, struct handler *h,
                          struct type *yields, bool dropped, bool unfit,
                          struct type *gives)
{
    struct handler_state outer = c->handler;
    size_t first = c->diags->count;

    c->handler.yields = yields;
    c->handler.depth = outer.depth + 1;
    c->handler.deferring = c->deferring;
    c->handler.dropped = dropped;
    c->handler.unfit = unfit;
    c->handler.gives = gives;
    sema_check_block(c, h->body);
    c->handler = outer;
    if (!dropped && yields->kind != TYPE_VOID && !sema_is_error(yields)) {
        refuse_handler_end(c, h, first);
    }
}

/* DESIGN: E-3 of docs/v2-spec.md gives a failing call four places: a
   statement, the value of a `let`, the right side of `=` and after
   `return`. The statement marks the call that is its whole value, so a call
   without the mark stands in an operand, an argument or a condition. Of
   `alloc T(args)` the marked call is the one of its `construct`. */
void sema_place_failing(struct expr *e)
{
    if (e != NULL && e->kind == EXPR_ALLOC) {
        e = e->as.alloc.value;
    }
    if (e != NULL && e->kind == EXPR_CALL) {
        e->as.call.handler.placed = true;
    }
}

/* Whether the place of the failing call e, which takes a value of type
   expected or any where it is NULL, takes the result of the call. The caller
   reports one that does not fit. */
static bool fits_place(struct checker *c, const struct expr *e,
                       struct type *result, struct type *expected)
{
    struct expr probe = *e;
    struct context quiet;
    bool fits;

    if (result->kind == TYPE_VOID) {
        return false;
    }
    if (expected == NULL) {
        return true;
    }
    sema_enter_quiet(c, &quiet);
    fits = sema_require(c, &probe, result, expected);
    sema_leave(c, &quiet);
    return fits;
}

/* Check the handler of a call that can fail. Every such call carries
   one, because an error that nothing reads is a bug the checker can
   see. */
static struct type *check_handled(struct checker *c, struct expr *e,
                                  struct type *fn, struct type *expected)
{
    struct handler *h = &e->as.call.handler;
    struct type *result = handled_result(c, e, fn);
    const struct symbol *callee = function_symbol(e->as.call.callee);
    struct type *yields = NULL;
    struct scope scope;
    struct type *gives = result;
    bool dropped = c->discarded == e;
    bool unfit;

    if (!h->placed) {
        sema_error_at(c, e->pos, "a failing call stands as a statement, a "
                      "`let`, an assignment or after `return`");
        /* A `try` in the wrong place still answers `never-fails`, so the
           mistake gives one message. */
        c->saw_fail = c->saw_fail || h->kind == HANDLE_TRY;
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: `yield` gives the value that takes the place of the
       result, so it is checked against the type the binding holds. A
       `let n: ?*T = alloc T(args) catch e { yield none; }` names that
       type, and the handler yields `none` against it. A `let` of a `?*B`
       of a base of the class takes the `?*T` of the
       result, which converts to it as the `*T` does, so the handler
       yields `none` there too, by T278 of docs/audit/tests-findings.md. A
       `?T` has an element as well, and a `*T` is no value of it, by T1444. */
    if (expected != NULL && types_is_nullable(expected) &&
        expected->kind == TYPE_POINTER && result->kind == TYPE_POINTER &&
        result->element == expected->element) {
        result = expected;
    } else if (expected != NULL && types_is_nullable(expected) &&
               expected->kind == TYPE_POINTER && result->kind == TYPE_POINTER &&
               !result->nullable &&
               sema_descends_from(result->element, expected->element)) {
        result = types_pointer_nullable(c->types, result->element);
        /* The handler yields any value of the binding, by D of "Answers
           of 2026-11-19" in docs/decisions.md. */
        yields = expected;
    } else if (expected != NULL && expected->kind == TYPE_POINTER &&
               !expected->nullable && result->kind == TYPE_POINTER &&
               !result->nullable && result->element != expected->element &&
               sema_descends_from(result->element, expected->element)) {
        /* At a `return` or a `let` of a `*Base` that may not be `none`,
           the handler yields any `*Base`, by item 8 of "Answers of
           2026-11-29", as D gives a `?*Base` any `?*Base`. */
        yields = expected;
    } else if (types_is_interface_pointer(expected) &&
               result->kind == TYPE_POINTER &&
               (types_is_nullable(expected) || !types_is_nullable(result)) &&
               types_implements(result->element, expected->element) != NULL) {
        /* At a place of a `*I` or a `?*I` of an interface the handler
           yields any value of the place, as at one of a base. */
        yields = expected;
    }
    if (yields == NULL) {
        yields = result;
    }

    if (h->kind == HANDLE_TRY && sema_refuse_in_deferred(c, h->pos, "try")) {
        c->saw_fail = true;
        return sema_builtin(c, TYPE_ERROR);
    }
    switch (h->kind) {
    case HANDLE_NONE:
        if (callee != NULL) {
            sema_error_at(c, e->pos,
                          "`%.*s` may fail and its error is not handled",
                          (int)callee->name.length, callee->name.text);
        } else {
            sema_error_at(c, e->pos, "this call may fail and its error is not "
                          "handled");
        }
        return sema_builtin(c, TYPE_ERROR);
    case HANDLE_TRY:
        if (!sema_in_failing_function(c)) {
            sema_error_at(c, h->pos, "`try` outside a function that may fail");
            return sema_builtin(c, TYPE_ERROR);
        }
        /* `try` forwards the error, so the function does fail and the
           `may fail` warning has its answer. */
        c->saw_fail = true;
        return result;
    case HANDLE_FATAL:
        return result;
    case HANDLE_BLOCK:
        sema_enter_scope(c, &scope);
        /* DESIGN: a failing function returns `?*Error`, `none` on
           success. The handler runs on the failure alone, so the error it
           binds is the `*Error` of that result and needs no check of its
           own. */
        declare_caught(c, h, sema_caught_error(c, fn->result));
        unfit = !dropped && !fits_place(c, e, result, expected);
        if (unfit && result->kind == TYPE_VOID) {
            yields = sema_builtin(c, TYPE_ERROR);
            gives = yields;
        } else if (unfit) {
            yields = expected;
        }
        /* The value of an expression statement is taken by nothing,
           and its handler may reach its end. */
        check_handler(c, h, yields, dropped, unfit, gives);
        sema_leave_scope(c, &scope);
        return result;
    }
    return result;
}

/* The fewest parameters of the type that a call of sym gives, which is
   every parameter before the first with a default. */
static size_t required_params(const struct symbol *sym, size_t count)
{
    size_t i;

    for (i = 0; sym != NULL && sym->defaults != NULL &&
                i < sym->default_count; i++) {
        if (sym->defaults[i].value != NULL || sym->defaults[i].here) {
            return i;
        }
    }
    return count;
}

/* How many parameters after the first `given` the defaults of sym fill,
   when every one after them has a default. The count is in the
   parameters of the type, `self` included. */
static size_t filled_by_defaults(const struct symbol *sym, size_t given)
{
    size_t i;

    if (sym == NULL || sym->defaults == NULL || given >= sym->default_count) {
        return 0;
    }
    for (i = given; i < sym->default_count; i++) {
        if (sym->defaults[i].value == NULL && !sym->defaults[i].here) {
            return 0;
        }
    }
    return sym->default_count - given;
}

/* The argument of a parameter that the call leaves out. A constant reads
   as a name of it, and `here` is the position of the call. Both carry
   their type already, so neither is checked again. */
static struct expr *default_argument(struct checker *c, const struct expr *call,
                                     const struct param_default *d,
                                     struct type *t)
{
    struct expr *arg = sema_new_node(c, d->here ? EXPR_HERE : EXPR_NAME,
                                     call->pos);
    struct symbol *value;

    sema_note_type(c, t);
    arg->type = t;
    if (d->here) {
        return arg;
    }
    value = arena_alloc(c->arena, sizeof *value);
    value->kind = SYMBOL_CONST;
    value->type = t;
    value->value = d->value;
    value->state = EVAL_DONE;
    arg->symbol = value;
    return arg;
}

/* Append the arguments of the `filled` parameters after the first
   `given`, which count in the parameters of the type. */
static void append_defaults(struct checker *c, struct expr *e,
                            const struct symbol *sym, const struct type *fn,
                            size_t given, size_t filled)
{
    size_t have = e->as.call.arg_count;
    struct expr **args =
        types_alloc_array(c->arena, have + filled, sizeof *args);
    size_t i;

    if (have > 0) {
        memcpy(args, e->as.call.args, have * sizeof *args);
    }
    for (i = 0; i < filled; i++) {
        sema_note_value(c, sym, given + i);
        args[have + i] = default_argument(c, e, &sym->defaults[given + i],
                                          fn->params[given + i]);
    }
    e->as.call.args = args;
    e->as.call.arg_count = have + filled;
}

/* DESIGN: C-9 of docs/v2-spec.md gives each class one way to be made. A
   class with a `construct` is made by `T(args)` alone, in its own module and
   its own functions as well, so no object escapes its `construct`. */
bool sema_refuse_made_by_literal(struct checker *c, struct pos pos,
                                 const struct type *t)
{
    if (t->kind != TYPE_CLASS || sema_construct_of(t) == NULL) {
        return false;
    }
    sema_error_at(c, pos, "`%s` has a `construct`, write `%s(...)`",
                  sema_tn(t), sema_tn(t));
    return true;
}

/* DESIGN: `Circle(2.0)` builds a value and runs the `construct` of the
   class with those arguments. The defaults are written first, so the
   body sees a complete object. A `construct` that can fail makes the
   whole expression a failing call, which needs a handler like any
   other. The `construct` is the one the class declares. A class that
   declares none is made by its literal, whatever its base declares. */
static struct type *check_construct(struct checker *c, struct expr *e,
                                    struct type *t, struct type *expected)
{
    const struct item *m = sema_construct_of(t);
    struct type *fn;
    size_t given;
    size_t filled;
    size_t i;
    bool ok = true;

    if (sema_refuse_root(c, e->as.call.callee->pos, t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m == NULL) {
        sema_error_at(c, e->pos, "`%s` has no `construct`, write `%s { ... }`",
                      sema_tn(t), sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A `construct` that check_one_construct refused has its message. */
    if (m->symbol == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_refuse_abstract_value(c, e->pos, "a value", t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_refuse_hidden_construct(c, e->pos, t)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    fn = m->symbol->type;
    /* A parameter of an unknown type leaves construct without a function
       type. That type had its message, and the call has no count to
       compare. */
    if (fn == NULL || fn->kind != TYPE_FN) {
        return sema_builtin(c, TYPE_ERROR);
    }
    fn = sema_member_type(c, fn, t);
    e->as.call.builds = t;
    e->as.call.callee->symbol = m->symbol;
    e->as.call.callee->type = fn;
    given = e->as.call.arg_count;
    filled = filled_by_defaults(m->symbol, given + 1);
    if (given + filled + 1 != fn->param_count) {
        size_t least =
            required_params(m->symbol, fn->param_count) - 1;
        size_t n = given < least ? least : fn->param_count - 1;
        sema_error_at(c, e->pos,
                      "`%s.construct` takes %s%zu argument%s, found %zu",
                      sema_tn(t),
                      least == fn->param_count - 1 ? ""
                      : given < least              ? "at least "
                                                   : "at most ",
                      n, n == 1 ? "" : "s", given);
        return sema_builtin(c, TYPE_ERROR);
    }
    for (i = 0; i < given; i++) {
        struct expr *arg = e->as.call.args[i];
        struct type *got = sema_check_fn_place(c, arg, fn->params[i + 1]);
        ok = sema_require(c, arg, got, fn->params[i + 1]) && ok;
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (filled > 0) {
        append_defaults(c, e, m->symbol, fn, given + 1, filled);
    }
    if (m->may_fail) {
        return check_handled(c, e, fn, expected);
    }
    return handled_result(c, e, fn);
}

/* The pub class of another module that a dotted path names. The
   qualifier names that module by its alias or by its whole path. NULL
   when neither answers. */
struct type *sema_interface_named(struct checker *c,
                                  const struct name *qualifier,
                                  const struct name *name, struct pos pos)
{
    const struct interface *lib;
    struct symbol *sym;

    sym = sema_module_find(c, qualifier);
    lib = sym != NULL && sym->kind == SYMBOL_MODULE
              ? sym->home
              : sema_find_library(c, qualifier);
    if (lib == NULL) {
        sema_error_at(c, pos, "cannot find module `%.*s`",
                      (int)qualifier->length,
                      qualifier->text);
        return NULL;
    }
    sym = sema_module_item(c, lib, name);
    if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
        sema_error_at(c, pos, "`%.*s` has no public class `%.*s`",
                      (int)qualifier->length, qualifier->text,
                      (int)name->length,
                      name->text);
        return NULL;
    }
    return sym->type;
}

static struct type *check_call(struct checker *c, struct expr *e,
                              struct type *expected, struct generic_call *g);

/* Refuse the field name of a value of type t that e reads. */
static void refuse_field(struct checker *c, const struct expr *e,
                         const struct type *t, const struct name *name)
{
    /* A copy that a refused chain of copies left unfilled has no
       fields, and the refusal is the one message. */
    if (t->generic != NULL && t->unfilled && c->copy_refused) {
        return;
    }
    sema_error_at(c, e->pos, "`%s` has no field `%.*s`", sema_tn(t),
                  (int)name->length, name->text);
}

struct type *sema_check_call(struct checker *c, struct expr *e,
                             struct type *expected)
{
    struct expr *callee = e->as.call.callee;
    const struct expr *saved = c->callee;
    struct generic_call g;
    struct type *t;

    memset(&g, 0, sizeof g);
    g.written = callee->type_args;
    g.count = callee->type_arg_count;
    g.written_at = callee;
    g.name = callee->kind == EXPR_FIELD ? &callee->as.field.name
                                        : &callee->as.name;
    g.prechecked = types_alloc_array(c->arena, e->as.call.arg_count + 2,
                                     sizeof *g.prechecked);
    c->callee = callee;
    if (callee->kind == EXPR_FIELD &&
        sema_name_is(&callee->as.field.name, "write")) {
        c->format_written = callee->as.field.base;
    }
    t = check_call(c, e, expected, &g);
    c->callee = saved;
    return t;
}

/* What the callee of a call gives the check of its arguments. A function
   that resolves the callee returns true when the call ends there, with
   its type in result. */
struct callee_form {
    struct expr *callee;        /* the callee, after any rewrite */
    struct type *fn;            /* the type of the callee */
    size_t fixed;               /* the arguments a rewrite put first */
    bool variadic;              /* takes the variadic arguments of C */
    struct type *result;        /* the type of a call that ends early */
};

/* `T.f(args)` and `m.T.f(args)` on the struct or class owner. */
static bool type_callee(struct checker *c, struct type *owner,
                        struct generic_call *g, struct callee_form *form)
{
    struct expr *callee = form->callee;

    /* `List<int>.new()` and `m.List<int>.new()` name a copy, and
       `List.new()` leaves the arguments of the class to the call. */
    if (callee->as.field.base->type_arg_count > 0) {
        owner = sema_copy_of(c, owner, callee->as.field.base->type_args,
                             callee->as.field.base->type_arg_count,
                             callee->as.field.base->type_args_pos);
        if (sema_is_error(owner)) {
            form->result = owner;
            return true;
        }
    }
    g->owner = owner;
    /* T.f(args) calls a function of the body of T, of this module or of
       another, which takes no self. An enum value is not callable. */
    form->fn = check_type_member(c, callee, owner);
    callee->type = form->fn;
    if (sema_is_error(form->fn)) {
        form->result = form->fn;
        return true;
    }
    if (form->fn->kind == TYPE_ENUM) {
        sema_error_at(c, callee->pos, "`%s.%.*s` is an enum value, not a "
                      "function", sema_tn(owner),
                      (int)callee->as.field.name.length,
                      callee->as.field.name.text);
        form->result = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    if (form->fn->kind != TYPE_FN) {
        sema_error_at(c, callee->pos, "`%s` is not a function",
                      sema_tn(form->fn));
        form->result = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    return false;
}

/* Whether the pointer t reaches a function name through an interface: the
   one it points to, or one that constrains the type parameter it points
   to. */
static bool interface_gives(const struct type *t, const struct name *name)
{
    if (t->kind != TYPE_POINTER) {
        return false;
    }
    if (t->element->kind == TYPE_PARAM) {
        return sema_param_iface(t->element, name) != NULL;
    }
    return t->element->kind == TYPE_INTERFACE &&
           sema_find_member(t->element, name) != NULL;
}

static bool value_callee(struct checker *c, struct expr *e,
                         struct generic_call *g, struct callee_form *form,
                         struct type *base);

/* DESIGN: a member of a value that may be `none` is looked up in the value
   inside first. A member that the inner type lacks, hides or reaches
   another way gets the message of the inner type, and one that it has gets
   the message that the value may be `none`. The program then reads the one
   mistake it made, and one message stands for it. */

/* `v.f(args)` on v of type t, a `?T` or a `?*T` of a type parameter. */
static void maybe_callee(struct checker *c, struct expr *e,
                         struct generic_call *g, struct callee_form *form,
                         struct type *t)
{
    struct expr *callee = form->callee;
    struct expr *written = callee->as.field.base;
    struct type *inner = types_without_none(c->types, t);
    size_t first = c->diags->count;
    bool ended;

    form->result = sema_builtin(c, TYPE_ERROR);
    if (t->kind == TYPE_OPTIONAL && inner->kind != TYPE_PARAM &&
        body_of(inner) == NULL) {
        sema_error_at(c, callee->pos, "`%s` has no function `%.*s`",
                      sema_tn(inner), (int)callee->as.field.name.length,
                      callee->as.field.name.text);
        return;
    }
    written->type = inner;
    callee->as.field.checked = true;
    ended = value_callee(c, e, g, form, inner);
    if (c->diags->count == first &&
        !(ended && sema_is_error(form->result)) && !sema_is_error(form->fn)) {
        sema_error_may_be_none(c, written, t);
    }
    form->result = sema_builtin(c, TYPE_ERROR);
}

/* `v.f(args)` on a value: a function of its type, a hook, or a function
   pointer in field f. */
static bool method_callee(struct checker *c, struct expr *e,
                          struct generic_call *g, struct callee_form *form)
{
    struct expr *callee = form->callee;
    struct type *base =
        callee->as.field.checked
            ? callee->as.field.base->type
            : sema_check_expr(c, callee->as.field.base, NULL);

    if (sema_is_error(base)) {
        form->result = base;
        return true;
    }
    /* `x.hash()` on a type without a function of that name is its
       default hash, and on a type parameter the hook. An interface that
       declares a `hash` has it as any other function, by `C-16` of
       docs/v2-spec.md. */
    if (e->as.call.arg_count == 0 &&
        !interface_gives(base, &callee->as.field.name) &&
        sema_name_is(&callee->as.field.name, LANG_HOOK_HASH) &&
        (base->kind == TYPE_PARAM || sema_struct_of(base) == NULL ||
         types_find_field(sema_struct_of(base),
                          &callee->as.field.name) == NULL)) {
        if (sema_hash_call(c, e, base, &form->result)) {
            return true;
        }
    }
    if (base->kind == TYPE_OPTIONAL ||
        (types_is_nullable(base) && base->kind == TYPE_POINTER &&
         base->element->kind == TYPE_PARAM)) {
        maybe_callee(c, e, g, form, base);
        return true;
    }
    return value_callee(c, e, g, form, base);
}

/* `v.f(args)` on v of type base, which is no `?T`. */
static bool value_callee(struct checker *c, struct expr *e,
                         struct generic_call *g, struct callee_form *form,
                         struct type *base)
{
    struct expr *callee = form->callee;
    struct type *s;

    /* A value of a type parameter reaches the functions of the
       interfaces its constraints name, as a pointer to the one that
       declares the function. */
    if (base->kind == TYPE_PARAM ||
        (base->kind == TYPE_POINTER &&
         base->element->kind == TYPE_PARAM)) {
        const struct type *p =
            base->kind == TYPE_PARAM ? base : base->element;
        struct type *iface = sema_param_iface(p, &callee->as.field.name);
        if (iface == NULL && (p->hooks & TYPE_PARAM_TEXT) != 0 &&
            sema_name_is(&callee->as.field.name, ROOT_TO_TEXT)) {
            sema_error_at(c, callee->pos, "`Text` gives no call of `to_text` "
                          "on a `%s`, and `f\"{x}\"` writes such a value",
                          sema_tn(p));
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        if (iface == NULL) {
            sema_error_at(c, callee->pos, "`%s` has no function `%.*s`, "
                          "since no interface of its constraints "
                          "declares one", sema_tn(p),
                          (int)callee->as.field.name.length,
                          callee->as.field.name.text);
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        if (base->kind == TYPE_PARAM &&
            !sema_param_receiver(c, callee->as.field.base, p,
                                 &callee->as.field.name)) {
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        base = types_pointer(c->types, iface);
        callee->as.field.base->param_type = callee->as.field.base->type;
        callee->as.field.base->type = base;
        callee->as.field.checked = true;
    }
    g->owner = base;
    s = body_of(base);
    /* DESIGN: a union has no methods, so v.f(args) on a union is
       always a call of the function pointer in field f. A field and a
       function of one name are refused where the function is declared,
       by T185 of docs/audit/tests-findings.md, and the call then reaches
       the function rather than give a second message. */
    if (s != NULL && !s->is_union &&
        (s->kind == TYPE_ENUM || s->kind == TYPE_INTERFACE ||
         !calls_field(s, &callee->as.field.name))) {
        if (!method_call(c, e)) {
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        form->callee = e->as.call.callee;
        form->fn = form->callee->type;
        form->fixed = 1;
    } else {
        callee->as.field.checked = true;
        form->fn = sema_check_expr(c, callee, NULL);
    }
    return false;
}

/* `f(args)` on a name: a function, a function value, or a class whose
   name in the place of a function builds a value. */
static bool name_callee(struct checker *c, struct expr *e,
                        struct type *expected, struct callee_form *form)
{
    struct expr *callee = form->callee;
    struct symbol *sym = sema_lookup(c, &callee->as.name);

    callee->symbol = sym;
    /* A class name in the place of a function builds a value. */
    if (sym != NULL && sym->kind == SYMBOL_STRUCT &&
        sym->type != NULL && sym->type->kind == TYPE_CLASS) {
        struct type *built = sema_generic_named(c, callee, sym->type,
                                                &callee->as.name,
                                                expected);
        form->result = sema_is_error(built)
                           ? built
                           : check_construct(c, e, built, expected);
        return true;
    }
    if (sym != NULL && sym->kind == SYMBOL_EXTERN_FN) {
        form->fn = sym->type;
        callee->type = form->fn;
        form->variadic = sym->variadic;
    } else {
        form->fn = sema_check_expr(c, callee, NULL);
    }
    return false;
}

/* Resolve the callee of e by its form: a function of an imported module,
   a function of the body of a type, a static function of `Object`, a
   method with a pattern, a function of a value, a name, or any other
   expression of function type. */
static bool resolve_callee(struct checker *c, struct expr *e,
                           struct type *expected, struct generic_call *g,
                           struct callee_form *form)
{
    struct expr *callee = form->callee;
    struct symbol *sym;
    const struct symbol *module;

    if (callee->kind == EXPR_FIELD &&
        (module = module_qualifier(c, callee)) != NULL) {
        /* `m.C(args)` builds a class of another module, as `C(args)`
           does, by T030. */
        struct symbol *item =
            sema_module_item(c, module->home, &callee->as.field.name);
        if (item != NULL && item->kind == SYMBOL_STRUCT &&
            item->type != NULL && item->type->kind == TYPE_CLASS) {
            struct name name = callee->as.field.name;
            struct type *built;
            callee->kind = EXPR_NAME;
            callee->as.name = name;
            callee->symbol = item;
            built = sema_generic_named(c, callee, item->type,
                                       &callee->as.name, expected);
            form->result = sema_is_error(built)
                               ? built
                               : check_construct(c, e, built, expected);
            return true;
        }
        form->fn = check_qualified(c, callee, module, true);
        callee->type = form->fn;
        if (!sema_is_error(form->fn) &&
            callee->symbol->kind == SYMBOL_EXTERN_FN) {
            form->variadic = callee->symbol->variadic;
        }
        return false;
    }
    if (callee->kind == EXPR_FIELD &&
        callee->as.field.base->kind == EXPR_NAME &&
        (sym = sema_lookup(c, &callee->as.field.base->as.name)) != NULL &&
        sym->kind == SYMBOL_STRUCT) {
        struct type *owner = sym->type;
        if (sema_is_error(owner)) {
            form->result = owner;
            return true;
        }
        return type_callee(c, owner, g, form);
    }
    if (callee->kind == EXPR_NAME &&
        sema_lookup(c, &callee->as.name) == NULL &&
        sema_name_is(&callee->as.name, LANG_OBJECT)) {
        sema_error_at(c, callee->pos, "`" LANG_OBJECT "` is never made");
        form->result = sema_builtin(c, TYPE_ERROR);
        return true;
    }
    if (callee->kind == EXPR_FIELD &&
        callee->as.field.base->kind == EXPR_NAME &&
        sema_lookup(c, &callee->as.field.base->as.name) == NULL &&
        sema_name_is(&callee->as.field.base->as.name, LANG_OBJECT)) {
        /* `Object.f(args)` calls a static function of the root. */
        struct type *root = types_object(c->types);
        form->fn = check_type_member(c, callee, root);
        callee->type = form->fn;
        if (sema_is_error(form->fn)) {
            form->result = form->fn;
            return true;
        }
        return false;
    }
    if (callee->kind == EXPR_FIELD &&
        callee->as.field.base->kind == EXPR_FIELD &&
        (module = module_qualifier(c, callee->as.field.base)) != NULL &&
        (sym = sema_module_item(c, module->home,
                 &callee->as.field.base->as.field.name)) != NULL &&
        sym->kind == SYMBOL_STRUCT) {
        return type_callee(c, sym->type, g, form);
    }
    if (callee->kind == EXPR_FIELD) {
        sema_group_call(c, e, g);
        return method_callee(c, e, g, form);
    }
    if (callee->kind == EXPR_NAME) {
        return name_callee(c, e, expected, form);
    }
    form->fn = sema_check_expr(c, callee, NULL);
    return false;
}

/* Refuse a call of fn whose count of arguments does not fit, naming the
   fewest or the most it takes. */
static void refuse_count(struct checker *c, const struct expr *e,
                         const struct symbol *sym, const struct type *fn,
                         const struct callee_form *form)
{
    size_t given = e->as.call.arg_count;
    size_t fixed = form->fixed;
    size_t least = required_params(sym, fn->param_count);
    size_t most = sym != NULL && sym->defaults != NULL
                      ? sym->default_count
                      : fn->param_count;
    size_t n = (given < least ? least : most) - fixed;
    const char *bound = form->variadic || (least < most && given < least)
                            ? "at least "
                        : least < most ? "at most "
                                       : "";
    if (sym != NULL) {
        sema_error_at(c, e->pos, "`%.*s` takes %s%zu argument%s, found %zu",
                      (int)sym->name.length, sym->name.text, bound, n,
                      n == 1 ? "" : "s", given - fixed);
    } else {
        sema_error_at(c, e->pos, "the call takes %zu argument%s, found %zu",
                      n,
                      n == 1 ? "" : "s", given - fixed);
    }
}

/* DESIGN: decision 21 of "Decisions of 2026-10-11". `try` forwards the
   error of a call that fails, and `none` is no error, so `try` on an
   optional is refused with the two forms that test one. */
void sema_refuse_try_on_optional(struct checker *c, struct pos at)
{
    sema_error_at(c, at, "`try` forwards an error, and a value that may be "
                  "`none` has none: use `let ... else` or `??`");
}

/* The type of a call of fn that cannot fail, which takes no handler. */
static struct type *unfailing_result(struct checker *c, struct expr *e,
                                     const struct type *fn)
{
    if (e->as.call.handler.kind == HANDLE_TRY &&
        types_is_nullable(fn->result)) {
        sema_refuse_try_on_optional(c, e->as.call.handler.pos);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.call.handler.kind != HANDLE_NONE) {
        sema_error_at(c, e->as.call.handler.pos,
                      "this call cannot fail, so it has no error to handle");
        return sema_builtin(c, TYPE_ERROR);
    }
    return fn->result;
}

/* DESIGN: a call carries what a generic needs from it past the rewrites
   of the checker. That is the type arguments written after the callee's
   name, and the class or the receiver the callee is reached through. The
   callee is the name checked now, so a generic function named there is
   a call and not a value. */
/* Refuse a literal text that the call e of sym puts into a collection under
   `own`. DESIGN: the receiver names the field, and the mark `keep` says which
   arguments the collection stores, so nothing follows a collection that a local
   or a parameter points at. */
static void refuse_owned_elements(struct checker *c, const struct expr *e,
                                  const struct symbol *sym)
{
    const struct expr *into;
    size_t i;

    if (e->as.call.arg_count == 0) {
        return;
    }
    into = e->as.call.args[0];
    if (into->kind == EXPR_UNARY && into->as.unary.op == TOKEN_AMP) {
        into = into->as.unary.operand;
    }
    if (!sema_is_own_place(into) || !sema_is_collection(into->type)) {
        return;
    }
    for (i = 1; i < e->as.call.arg_count; i++) {
        if (sema_keeps(sym, i)) {
            sema_refuse_owned_literal(c, e->as.call.args[i]);
        }
    }
}

/* Append e as a program writes it inside an `f"..."`: a name, a path of
   fields, a number or a `bool`, and `...` for anything longer. */
static void write_part(struct text *out, const struct expr *e)
{
    const struct expr *of =
        e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_MINUS
            ? e->as.unary.operand
            : e;

    if (of->kind == EXPR_INT || of->kind == EXPR_FLOAT) {
        text_append(out, of != e ? "-" : "");
        text_append_bytes(out, of->spelling.bytes, of->spelling.length);
    } else if (e->kind == EXPR_BOOL) {
        text_append(out, e->as.boolean ? "true" : "false");
    } else if (!sema_spell(out, e)) {
        text_append(out, "...");
    }
}

/* Refuse arg of type t at a parameter of type format, where an `f"..."` takes
   the value. The message writes the `f"..."`, inside the call of written where
   arg is its one argument. False where t passes or no `f"..."` takes it. */
static bool refuse_bare_value(struct checker *c, const struct expr *written,
                              bool only, const struct expr *arg,
                              struct type *t, const struct type *format)
{
    struct text form = {0};
    bool named;

    if (!types_is_format(format) || sema_is_error(t) || t == format ||
        t->kind == TYPE_STR) {
        return false;
    }
    if (!sema_meets_text(c, t)) {
        const char *advice = sema_optional_advice(c, t);
        if (advice[0] == '\0') {
            return false;
        }
        sema_error_at(c, arg->pos, "expected `%s`, found `%s`%s",
                      sema_tn(format), sema_tn(t), advice);
        return true;
    }
    named = only && sema_spell(&form, written);
    text_append(&form, named ? "(f\"{" : "f\"{");
    write_part(&form, arg);
    text_append(&form, named ? "}\")" : "}\"");
    sema_error_at(c, arg->pos, "expected `%s`, found `%s`, write `%s`",
                  sema_tn(format), sema_tn(t), text_cstr(&form));
    text_free(&form);
    return true;
}

static struct type *check_call(struct checker *c, struct expr *e,
                               struct type *expected, struct generic_call *g)
{
    /* The callee before a module or a base is written out of it. */
    const struct expr written = *e->as.call.callee;
    struct callee_form form;
    struct expr *callee;
    struct type *fn;
    struct symbol *sym;
    size_t given;
    size_t filled;
    size_t i;
    bool ok = true;

    memset(&form, 0, sizeof form);
    form.callee = e->as.call.callee;
    if (resolve_callee(c, e, expected, g, &form)) {
        return form.result;
    }
    callee = form.callee;
    fn = form.fn;
    if (sema_is_error(fn)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (fn->kind != TYPE_FN) {
        sema_error_at(c, e->pos, "cannot call `%s`", sema_tn(fn));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A `?fn(...)` holds no function until the program has checked it. */
    fn = sema_usable_pointer(c, callee, fn);
    sym = function_symbol(callee);
    /* The parameters at the end that the call leaves out take their
       defaults, which are appended once the given ones are checked. */
    given = e->as.call.arg_count;
    filled = form.variadic ? 0 : filled_by_defaults(sym, given);
    /* DESIGN: a function that can fail returns `*Error` and writes its
       result through the last parameter. A call that gives one argument
       fewer than the function takes leaves that place to the compiler.
       The compiler passes the address of what the `let` declares. */
    if (is_failing(fn) && fn->has_out && !form.variadic &&
        given + filled + 1 == fn->param_count) {
        e->as.call.out = e;
    }
    /* The out parameter is not written at the call, so the count of
       arguments the program gave is one less. */
    if (e->as.call.out == NULL &&
        (form.variadic ? given < fn->param_count
                       : given + filled != fn->param_count)) {
        refuse_count(c, e, sym, fn, &form);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A generic function, or a function of a generic class, takes the
       arguments of its copy here, written or inferred. */
    fn = sema_generic_call(c, e, fn, sym, form.fixed, g);
    if (sema_is_error(fn)) {
        return fn;
    }
    callee->type = fn;
    for (i = form.fixed; i < given; i++) {
        struct expr *arg = e->as.call.args[i];
        if (i < fn->param_count) {
            struct type *t = g->prechecked[i] != NULL
                                 ? g->prechecked[i]
                                 : sema_check_fn_place(c, arg,
                                                       fn->params[i]);
            ok = !sema_refuse_c_function(c, sym, arg, t, fn->params[i]) &&
                 !refuse_bare_value(c, &written, given == form.fixed + 1, arg,
                                    t, fn->params[i]) &&
                 sema_require(c, arg, t, fn->params[i]) && ok;
        } else {
            struct type *t = sema_check_expr(c, arg, NULL);
            if (!sema_is_error(t) && t->kind == TYPE_F32) {
                sema_error_at(c, arg->pos, "a variadic argument is never an "
                              "`f32`, which C promotes to `f64`");
                ok = false;
            } else if (!sema_is_error(t) && !variadic_ok(t)) {
                sema_error_at(c, arg->pos,
                              "a variadic argument has type i32, u32, "
                              "int, u64, c.long, c.ulong, f64 or a "
                              "pointer, found `%s`",
                              sema_tn(t));
                ok = false;
            }
        }
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!sema_thread_call(c, e, sym)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    refuse_owned_elements(c, e, sym);
    if (filled > 0) {
        append_defaults(c, e, sym, fn, given, filled);
    }
    if (is_failing(fn)) {
        return check_handled(c, e, fn, expected);
    }
    return unfailing_result(c, e, fn);
}

/* DESIGN: the function or constant that the body of t declares under
   name, or the one a class above it declares. A class inherits the
   namespace of its base, so a call on a derived pointer finds the
   inherited function and dispatches from the derived class. */
struct item *sema_find_member(const struct type *t, const struct name *name)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; i < t->member_count; i++) {
            if (types_same_name(&t->members[i]->name, name)) {
                return t->members[i];
            }
        }
    }
    return NULL;
}

static struct type *check_type_member(struct checker *c, struct expr *e,
                                      struct type *t)
{
    struct name *name = &e->as.field.name;
    struct item *m = sema_find_member(t, name);
    const struct struct_field *f;
    struct expr *base = e->as.field.base;

    /* DESIGN: the base of a member reached through a type names that
       type and has it as its type, `E` of `E.A` and `m.T` of `m.T.x`
       alike, so every reader of a field's base finds one. A name of a
       type is no place. An untyped base was read through NULL by `&E.A`
       and `E.A = 1` (S09 of the audit). */
    base->type = t;
    if (t->kind == TYPE_ENUM && !sema_enum_values_ready(c, t, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->kind == TYPE_ENUM && (f = types_find_field(t, name)) != NULL) {
        e->as.field.enum_value = (uint32_t)(f - t->fields) + 1;
        return t;
    }
    /* A name read through an enum names one of its values, by T027 of
       docs/audit/tests-findings.md. */
    if (m == NULL && t->kind == TYPE_ENUM) {
        if (!private_of_library(c, e->pos, t, name)) {
            sema_error_at(c, e->pos, "`%s` has no value `%.*s`",
                          sema_tn(t), (int)name->length, name->text);
        }
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m == NULL) {
        if (!private_of_library(c, e->pos, t, name)) {
            sema_error_at(c, e->pos, "`%s` has no function `%.*s`",
                          sema_tn(t), (int)name->length, name->text);
        }
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m->symbol == NULL) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A function without `self` and a constant keep the level of
       visibility they are declared with, as every member does, by T075
       of docs/audit/tests-findings.md. The body of the class reaches its
       own outside a function too: in the type and the value of a
       constant and in the default of a field. */
    if (t->kind == TYPE_CLASS && !member_visible(c, t, m) &&
        !(sema_checking_class(c) == NULL && c->ctx.within != NULL &&
          c->ctx.within->symbol != NULL &&
          c->ctx.within->symbol->type == sema_declaring_class(m))) {
        const struct type *owner = sema_declaring_class(m);
        sema_refuse_hidden(c, e->pos, name, owner != NULL ? owner : t);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m->kind == ITEM_CONST && !sema_const_symbol(c, m->symbol, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: `T.f` names the body of T. */
    if (refuse_abstract_call(c, e->pos, t, m)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    e->symbol = m->symbol;
    /* A constant of a copy has the type of the generic's with the arguments
       in place, `?*int` of `Box<int>` for `?*T`. */
    if (m->kind == ITEM_CONST && m->symbol->type != NULL) {
        return sema_member_type_in(c, m->symbol->type, m->owner, t);
    }
    /* So has a function of a copy, `fn(*Wrap<i16>) -> i16` of
       `Wrap<i16>.f`, by T419 of docs/audit/tests-findings.md. */
    if (m->kind == ITEM_FN && m->symbol->type != NULL) {
        return sema_member_type_in(c, m->symbol->type, m->owner, t);
    }
    return m->symbol->type != NULL ? m->symbol->type
                                   : sema_builtin(c, TYPE_ERROR);
}

/* e names a member of a type, `T.name`, `Object.name` or `m.T.name`.
   Sets member to its type and returns true, or returns false when the
   base of e is a value. */
static bool type_namespace(struct checker *c, struct expr *e,
                           struct type **member)
{
    if (e->as.field.base->kind == EXPR_NAME) {
        struct symbol *sym = sema_lookup(c, &e->as.field.base->as.name);
        if (sym != NULL && sym->kind == SYMBOL_STRUCT) {
            /* `Pair<int, str>.make` names a member of a copy. */
            struct type *t = sym->type;
            t = sema_generic_named(c, e->as.field.base, t,
                                   &e->as.field.base->as.name, NULL);
            *member = sema_is_error(t) ? t : check_type_member(c, e, t);
            return true;
        }
        /* The root stands under its name as a type, so a function that it
           lacks is missed by that name. */
        if (sym == NULL &&
            sema_name_is(&e->as.field.base->as.name, LANG_OBJECT)) {
            *member = check_type_member(c, e, types_object(c->types));
            return true;
        }
    }
    /* A type of another module reaches its namespace as well, so
       `m.Kind.Round` and `m.T.f` read like the unqualified forms. */
    if (e->as.field.base->kind == EXPR_FIELD) {
        const struct symbol *outer = module_qualifier(c, e->as.field.base);
        struct symbol *sym =
            outer != NULL
                ? sema_module_item(c, outer->home,
                                   &e->as.field.base->as.field.name)
                : NULL;
        /* `m.Pair<int, str>.make` names a member of a copy, as the
           unqualified form does. */
        if (sym != NULL && sym->kind == SYMBOL_STRUCT) {
            struct type *t =
                sema_generic_named(c, e->as.field.base, sym->type,
                                   &e->as.field.base->as.field.name, NULL);
            *member = sema_is_error(t) ? t : check_type_member(c, e, t);
            return true;
        }
    }
    return false;
}

/* Refuse e, which names the function m of a value and does not call it. The
   message writes the call where that is all the program lacks: m takes no
   argument, cannot fail and gives a value, and the place takes the result of
   a call. */
static void refuse_uncalled(struct checker *c, const struct expr *e,
                            const struct item *m)
{
    const struct name *name = &e->as.field.name;
    const struct type *fn = m->symbol != NULL ? m->symbol->type : NULL;
    struct text call = {0};
    bool alone = fn != NULL && fn->kind == TYPE_FN && !fn->may_fail &&
                 !fn->never && fn->result->kind != TYPE_VOID &&
                 m->type_param_count == 0 && c->no_call != e &&
                 1 + filled_by_defaults(m->symbol, 1) == fn->param_count &&
                 sema_spell(&call, e);

    sema_error_at(c, e->pos, "call `%.*s`, a function of a value is no "
                  "function value%s%s%s", (int)name->length, name->text,
                  alone ? ", write `" : "", alone ? text_cstr(&call) : "",
                  alone ? "()`" : "");
    text_free(&call);
}

/* A name on a value of the struct s that no field of s holds: a name its
   base promotes, or a refusal. */
static struct type *check_member_name(struct checker *c, struct expr *e,
                                      struct type *s)
{
    struct name *name = &e->as.field.name;
    const struct item *m = sema_find_member(s, name);
    const struct struct_field *through;

    /* A function of the chain wins over a name that the base promotes,
       as a call finds it. */
    through = m != NULL && m->kind == ITEM_FN
                  ? NULL
                  : promoting_field(s, name);
    if (through != NULL) {
        promote_base(c, e, through);
        return sema_check_field(c, e);
    }
    /* A function without `self` holds no object, so it is no bound
       function, by T279 of docs/audit/tests-findings.md. */
    if (m != NULL && m->kind == ITEM_FN && !m->has_self) {
        refuse_static_on_value(c, e->pos, s, m);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A function another module hides is hidden here too, as a call
       of it is. */
    if (m != NULL && m->kind == ITEM_FN && !member_visible(c, s, m)) {
        const struct type *owner = sema_declaring_class(m);
        sema_refuse_hidden(c, e->pos, name, owner != NULL ? owner : s);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a function of a value named and not called is refused, by
       `F-12` of docs/v2-spec.md. A bound function would be a closure that
       outlives its statement, by row 32 of docs/v2-feature-ledger.md. */
    if (m != NULL && m->kind == ITEM_FN) {
        refuse_uncalled(c, e, m);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a constant of a body is reached as `T.N`, never
       through a value, so a constant is never mistaken for a
       field. */
    if (m != NULL && m->kind == ITEM_CONST) {
        sema_error_at(c, e->pos,
                      "`%.*s` is a constant of `%s`, reached as "
                      "`%s.%.*s`", (int)name->length, name->text,
                      sema_tn(s),
                      sema_tn(s), (int)name->length, name->text);
        return sema_builtin(c, TYPE_ERROR);
    }
    refuse_field(c, e, s, name);
    return sema_builtin(c, TYPE_ERROR);
}

/* A name on a value of the struct, class or tuple s, or on a pointer to
   one. */
static struct type *check_struct_field(struct checker *c, struct expr *e,
                                       struct type *s)
{
    struct name *name = &e->as.field.name;
    const struct struct_field *f;

    if (!sema_fields_ready(c, s, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if ((f = types_find_field(s, name)) == NULL && e->as.field.element) {
        /* `t.0` names the element `_0`, so the message names the
           number the program wrote. */
        if (s->kind != TYPE_TUPLE) {
            sema_error_at(c, e->pos, "`%s` is not a tuple, so it has no "
                          "element `%.*s`", sema_tn(s),
                          (int)name->length - 1,
                          name->text + 1);
        } else {
            sema_error_at(c, e->pos, "`%s` has %zu elements, and `%.*s` "
                          "is none of them", sema_tn(s), s->field_count,
                          (int)name->length - 1, name->text + 1);
        }
        return sema_builtin(c, TYPE_ERROR);
    }
    if (f == NULL) {
        return check_member_name(c, e, s);
    }
    /* A field the checker wrote to reach a base or a promoted name
       carries no level of its own. */
    if (!e->as.field.promoted && !field_visible(c, s, f)) {
        sema_refuse_hidden(c, e->pos, name, s);
        return sema_builtin(c, TYPE_ERROR);
    }
    return f->type;
}

/* A name on a value of base, which has no fields: the `len` of a str, a
   slice or an array, the `ptr` of a str or a slice, or a refusal. */
static struct type *check_builtin_field(struct checker *c, struct expr *e,
                                        struct type *base)
{
    struct name *name = &e->as.field.name;

    if (sema_name_is(name, "len") && (base->kind == TYPE_STR ||
                                      base->kind == TYPE_SLICE ||
                                      base->kind == TYPE_ARRAY)) {
        return sema_builtin(c, TYPE_I64);
    }
    /* The `ptr` of a str and of a slice is `?*T` for the same reason:
       neither holds an address when it holds no bytes. */
    if (sema_name_is(name, "ptr") && base->kind == TYPE_STR) {
        return types_pointer_nullable(c->types, sema_builtin(c, TYPE_U8));
    }
    if (sema_name_is(name, "ptr") && base->kind == TYPE_SLICE) {
        return types_pointer_nullable(c->types, base->element);
    }
    if (e->as.field.element) {
        sema_error_at(c, e->pos, "`%s` is not a tuple, so it has no element "
                      "`%.*s`", sema_tn(base), (int)name->length - 1,
                      name->text + 1);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A function of an enum body named on a value and not called is no
       function value, by `F-12` of docs/v2-spec.md, as one of a struct
       body is. */
    if (body_of(base) != NULL && (body_of(base)->kind == TYPE_ENUM ||
                                  body_of(base)->kind == TYPE_INTERFACE)) {
        const struct item *m = sema_find_member(body_of(base), name);
        if (m != NULL && m->kind == ITEM_FN) {
            refuse_uncalled(c, e, m);
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    refuse_field(c, e, base, name);
    return sema_builtin(c, TYPE_ERROR);
}

/* The name of e read on its base of type base. */
static struct type *check_field_of(struct checker *c, struct expr *e,
                                   struct type *base)
{
    struct type *s = sema_struct_of(base);

    return s != NULL ? check_struct_field(c, e, s)
                     : check_builtin_field(c, e, base);
}

struct type *sema_check_field(struct checker *c, struct expr *e)
{
    const struct symbol *module = module_qualifier(c, e);
    struct type *base;

    /* A base the caller checked is not read again, which would repeat
       its effects, the move of an `own` argument among them. */
    if (e->as.field.checked) {
        base = e->as.field.base->type;
    } else if (module != NULL) {
        return check_qualified(c, e, module, false);
    } else if (type_namespace(c, e, &base)) {
        return base;
    } else {
        base = sema_check_expr(c, e->as.field.base, NULL);
    }
    if (sema_is_error(base)) {
        return base;
    }
    /* The DESIGN comment before maybe_callee gives the order. The reading
       goes on with the type of the member, as sema_usable_pointer does. */
    if (types_is_nullable(base)) {
        const struct expr *written = e->as.field.base;
        size_t first = c->diags->count;
        struct type *got;
        c->no_call = e;
        e->as.field.base->type = types_without_none(c->types, base);
        got = check_field_of(c, e, e->as.field.base->type);
        if (c->diags->count == first && !sema_is_error(got)) {
            sema_error_may_be_none(c, written, base);
        }
        return got;
    }
    return check_field_of(c, e, base);
}

/* DESIGN: a class literal names the fields of the whole chain directly,
   in any order, and never writes the base as a nested value. The checker
   flattens the chain into one list, base first, and checks the literal
   against it. The base and the table pointer are left out, because no
   literal names them and lowering writes them. */
size_t sema_chain_fields(const struct type *t, struct struct_field *out)
{
    size_t count = 0;
    size_t i;

    if (t == NULL) {
        return 0;
    }
    if (t->kind == TYPE_CLASS) {
        count = sema_chain_fields(t->base, out);
    }
    for (i = 0; i < t->field_count; i++) {
        if (t->fields[i].form == FIELD_BASE ||
            t->fields[i].form == FIELD_TABLE) {
            continue;
        }
        if (out != NULL) {
            out[count] = t->fields[i];
        }
        count++;
    }
    return count;
}

/* The fields of the struct or slice literal e against the fields of its
   type. Every field appears exactly once, and a union literal names one
   field, which skip_missing allows. */
/* DESIGN: a literal outside the class names its public fields alone. A
   private field then takes its default, so the value is
   still complete. A literal inside the class may name any field. */
bool sema_check_field_inits(struct checker *c, struct expr *e,
                            const struct struct_field *fields,
                            size_t field_count, const char *literal_name,
                            bool skip_missing)
{
    /* literal_name may be a buffer of sema_tn, which the literals nested
       in this one take again, so the function keeps a copy of its own. */
    char type_name[160];
    struct type **given = c->field_given;
    struct field_init *inits = e->kind == EXPR_SLICE_LIT
                                   ? e->as.slice_lit.fields
                                   : e->as.struct_lit.fields;
    size_t count = e->kind == EXPR_SLICE_LIT ? e->as.slice_lit.field_count
                                             : e->as.struct_lit.field_count;
    bool ok = true;
    size_t i;
    size_t j;

    c->field_given = NULL;
    text_format(type_name, sizeof type_name, "%s", literal_name);
    for (i = 0; i < count; i++) {
        const struct struct_field *f = NULL;
        for (j = 0; j < field_count; j++) {
            if (types_same_name(&fields[j].name, &inits[i].name) &&
                !types_field_is_unit_break(&fields[j])) {
                f = &fields[j];
            }
        }
        if (f == NULL) {
            sema_error_at(c, inits[i].pos, "`%s` has no field `%.*s`",
                          type_name,
                          (int)inits[i].name.length, inits[i].name.text);
            ok = false;
            continue;
        }
        for (j = 0; j < i; j++) {
            if (types_same_name(&inits[j].name, &inits[i].name)) {
                sema_error_at(c, inits[i].pos, "the field `%.*s` appears twice",
                              (int)inits[i].name.length, inits[i].name.text);
                ok = false;
            }
        }
        if (f->home != NULL && f->home->kind == TYPE_CLASS &&
            !field_visible(c, f->home, f)) {
            sema_refuse_hidden(c, inits[i].pos, &inits[i].name, f->home);
            ok = false;
        }
        sema_place_class(c, inits[i].value);
        if (!sema_require(c, inits[i].value,
                          given != NULL && given[i] != NULL
                              ? given[i]
                              : sema_check_expr(c, inits[i].value, f->type),
                          f->type)) {
            ok = false;
        } else if (sema_bitfield_constant(c, inits[i].value, f)) {
            ok = false;
        } else {
            sema_refuse_escaping_error(c, inits[i].value);
            sema_refuse_class_copy(c, inits[i].value, f->type);
            if (f->owned) {
                sema_refuse_owned_literal(c, inits[i].value);
            }
        }
    }
    if (!ok || skip_missing) {
        return ok;
    }
    for (j = 0; j < field_count; j++) {
        /* A field of the error type has had its message already. */
        if (types_field_is_unit_break(&fields[j]) ||
            sema_is_error(fields[j].type)) {
            continue;
        }
        for (i = 0; i < count; i++) {
            if (types_same_name(&fields[j].name, &inits[i].name)) {
                break;
            }
        }
        /* DESIGN: a field with a default may be left out of a literal.
           The lowering writes the default in its place, so the value is
           complete and the layout is unchanged. */
        if (i == count && fields[j].value == NULL &&
            fields[j].constant == NULL &&
            !sema_field_takes_literal(&fields[j]) &&
            !sema_field_is_open(&fields[j]) &&
            !holds_abstract_argument(&fields[j])) {
            sema_refuse_left_out(c, e->pos, type_name, &fields[j]);
            return false;
        }
    }
    return true;
}
