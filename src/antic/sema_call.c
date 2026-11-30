/* The checks of calls and members: fields, functions of a class,
   visibility, `construct`, errors and their handlers, `mul_high`, the
   calls of a plugin library, and the cases and the field inits of a
   literal. */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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

/* DESIGN: a name used on a value or a type reaches the member that
   find_member gives, less the bodies qualified by an interface. Each of
   those fills the table of its interface alone. At one level a plain
   body comes before one qualified by a base. A call therefore reaches the
   unqualified function when there is one. Without one, bodies qualified
   by one interface give the nearest of them. A use of it goes through
   the table of that interface. Two interfaces make the name ambiguous,
   which ambiguous_member reports. */
static struct item *reached_member(const struct type *t,
                                   const struct name *name)
{
    const struct type *level;
    struct item *lone = NULL;
    bool two = false;
    size_t i;

    for (level = t; level != NULL;
         level = level->kind == TYPE_CLASS ? level->base : NULL) {
        struct item *base_body = NULL;
        for (i = 0; i < level->member_count; i++) {
            struct item *m = level->members[i];
            if (!types_same_name(&m->name, name)) {
                continue;
            }
            if (m->kind != ITEM_FN) {
                return m;
            }
            switch (types_body_table(level, m)) {
            case BODY_PLAIN:
                return m;
            case BODY_BASE:
                base_body = base_body != NULL ? base_body : m;
                break;
            case BODY_INTERFACE:
                if (lone == NULL) {
                    lone = m;
                } else if (!types_same_name(&lone->qualifier, &m->qualifier)) {
                    two = true;
                }
                break;
            }
        }
        if (base_body != NULL) {
            return base_body;
        }
    }
    return two ? NULL : lone;
}

/* DESIGN: take a name that only bodies qualified by two or more
   interfaces fill on the chain of t. It is ambiguous on a value of t,
   and the message names the interfaces. The program reaches one through
   a sub-object or an interface pointer. Returns whether it reported. */
static bool ambiguous_member(struct checker *c, struct pos pos,
                             const struct type *t, const struct name *name,
                             const char *what)
{
    const struct name *seen[16];
    size_t count = 0;
    struct text list = {0};
    const struct type *up;
    size_t i;
    size_t k;

    if (t == NULL || t->kind != TYPE_CLASS ||
        reached_member(t, name) != NULL) {
        return false;
    }
    for (up = t; up != NULL; up = up->base) {
        for (i = 0; i < up->member_count; i++) {
            const struct item *m = up->members[i];
            if (m->kind != ITEM_FN || !types_same_name(&m->name, name) ||
                types_body_table(up, m) != BODY_INTERFACE) {
                continue;
            }
            for (k = 0; k < count; k++) {
                if (types_same_name(seen[k], &m->qualifier)) {
                    break;
                }
            }
            if (k == count && count < sizeof seen / sizeof seen[0]) {
                seen[count++] = &m->qualifier;
            }
        }
    }
    if (count == 0) {
        return false;
    }
    for (k = 0; k < count; k++) {
        text_appendf(&list, "%s`%.*s`",
                     k == 0 ? "" : k + 1 == count ? " and " : ", ",
                     (int)seen[k]->length, seen[k]->text);
    }
    sema_error_at(c, pos, "`%s` fills `%.*s` only for %s, so %s is ambiguous, "
                  "reach it through an interface", sema_tn(t),
                  (int)name->length,
                  name->text, text_cstr(&list), what);
    text_free(&list);
    return true;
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

/* A function m of the type t named as a value, `T.f` or the bound
   function `v.f`, that takes an `own` parameter which needs a teardown,
   by "Answers of 2026-11-13". The type of a copy of a generic has its
   arguments in place. Returns whether it reported. */
static bool refuse_own_member(struct checker *c, const struct expr *e,
                              const struct type *t, const struct item *m)
{
    char shown[128];

    if (m->symbol == NULL || m->symbol->type == NULL) {
        return false;
    }
    text_format(shown, sizeof shown, "%s.%.*s", sema_tn(t),
                (int)m->name.length, m->name.text);
    return sema_refuse_own_value(c, e->pos, shown, m->symbol,
                                 sema_member_type(c, m->symbol->type, t));
}

/* A function of a class with type parameters of its own names a copy
   where it is called alone, as a generic function does, by T420 of
   docs/audit/tests-findings.md. Named through its class or on a value
   and not called, it is refused. Returns whether it reported. */
static bool refuse_generic_member(struct checker *c, const struct expr *e,
                                  const struct item *m)
{
    if (m->kind != ITEM_FN || m->type_param_count == 0) {
        return false;
    }
    sema_error_at(c, e->pos, "`%.*s` is generic, and names a function "
                  "where it is called", (int)m->name.length, m->name.text);
    return true;
}

/* DESIGN: a use of a function on a class reaches it through a table.
   Two kinds hold no entry of the primary table: a body qualified by an
   interface, and a plain body beside one qualified by a base. Each fills
   the table of an interface sub-object instead. The use goes through the
   first sub-object of the chain whose table it fills. A class below that
   replaces it is therefore honoured. A `final` function and a `final` class
   have no class below them, and a use of either stays direct. NULL when
   the use goes through the primary table or needs no table. */
static const struct struct_field *table_sub_object(const struct type *s,
                                                   const struct item *m)
{
    const struct type *up;
    size_t i;

    if (s == NULL || s->kind != TYPE_CLASS || m == NULL ||
        m->kind != ITEM_FN || !m->pub || m->is_final || s->is_final ||
        types_holds_entry(s, m)) {
        return NULL;
    }
    for (up = s; up != NULL; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if (f->form == FIELD_IMPL &&
                types_interface_member(s, f->type, &m->name) == m) {
                return f;
            }
        }
    }
    return NULL;
}

/* DESIGN: a class with an open function is never a complete value. It
   appears as a base and behind a pointer, and nowhere else. A local, a
   plain field, an `alloc` and a literal of it are all refused. */
bool sema_refuse_abstract_value(struct checker *c, struct pos pos,
                                const char *what, const struct type *t)
{
    if (!types_has_fields(t) || !t->has_abstract) {
        return false;
    }
    sema_error_at(c, pos, "`%s` is abstract and has no complete value, and %s "
                  "needs one", sema_tn(t), what);
    return true;
}

/* The name the declaration of the function sym gives its parameter at
   index of its type, `self` included, or NULL. An item lists the
   parameters after `self`, and a function at module level of a library
   file lists every one in its symbol. */
static const struct name *param_name(const struct symbol *sym, size_t index)
{
    const struct item *it = sym->item;

    if (it != NULL && it->params != NULL) {
        size_t self = it->has_self ? 1 : 0;
        return index >= self && index - self < it->param_count
                   ? &it->params[index - self].name
                   : NULL;
    }
    return sym->params != NULL ? &sym->params[index] : NULL;
}

/* DESIGN: a function with an `own` parameter of a type that needs a
   teardown is no function value, by "Answers of 2026-11-13" in
   docs/decisions.md. The marks belong to the function and not to its
   type, so a call through a function value moves nothing, and the caller
   tears a fresh argument down once the call returns. Such a function
   stands as the callee of a call alone. A parameter of a type without a
   teardown, a plain pointer among them, leaves the function a value. So
   does a `keep own` parameter, whose type `own fn(...)` the type of the
   function carries, so a call through the value hands it over too.
   sym is the function, fn its type with the arguments of a copy in place
   and shown its name as the use writes it. Returns whether it reported. */
bool sema_refuse_own_value(struct checker *c, struct pos pos,
                           const char *shown, const struct symbol *sym,
                           const struct type *fn)
{
    size_t i;

    if (sym == NULL || sym->kind != SYMBOL_FN || sym->owned == NULL ||
        fn == NULL || fn->kind != TYPE_FN) {
        return false;
    }
    for (i = 0; i < sym->owned_count && i < fn->param_count; i++) {
        const struct name *p = param_name(sym, i);
        const struct type *t = fn->params[i];
        if (sym->owned[i] && p != NULL && t->kind != TYPE_FN &&
            sema_needs_teardown(t)) {
            sema_error_at(c, pos, "`%s` takes `%.*s` as `own`, and a "
                          "function value moves nothing", shown,
                          (int)p->length, p->text);
            return true;
        }
    }
    return false;
}

/* The class that t inherits, or NULL. */
const struct type *sema_inherited(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS ? t->base : NULL;
}

/* DESIGN: a `use` or `inherits` field promotes the names of its type onto
   the struct that holds it. The checker rewrites `v.x` into `v.name.x`
   and `v.f(args)` into `T.f(&v.name, args)`, so nothing below the checker
   knows about promotion. The containing struct's own names win, and a
   name that two fields both provide is an error at the use. */
/* The answers of one search for a promoted name: the types met that
   provide it and those that do not, apart for a search of the public
   members alone. A type that two fields hold is searched once, and an
   ambiguity inside it is reported once. */
struct promotion {
    struct ptr_set yes[2];
    struct ptr_set no[2];
};

static const struct struct_field *promotes(struct checker *c,
                                           const struct type *s,
                                           const struct name *name,
                                           bool *ambiguous,
                                           struct promotion *p);

/* Whether the type t provides name as a field or as a public function,
   directly or through its own promoting fields. */
/* DESIGN: a `use` field and an interface sub-object promote the public
   members of their type and nothing else. A base promotes what the class
   itself may see, because the chain is one namespace. */
static bool provides(struct checker *c, const struct type *t,
                     const struct name *name, bool pub_only,
                     struct promotion *p)
{
    const struct struct_field *f;
    const struct item *m;
    bool ambiguous = false;
    bool found;

    if (!types_has_fields(t)) {
        return false;
    }
    if (ptr_set_has(&p->yes[pub_only], t)) {
        return true;
    }
    if (ptr_set_has(&p->no[pub_only], t)) {
        return false;
    }
    f = types_find_field(t, name);
    m = f == NULL ? sema_find_member(t, name) : NULL;
    if (f != NULL) {
        found = !pub_only || t->kind != TYPE_CLASS || f->vis == VIS_PUB ||
                f->form != FIELD_PLAIN;
    } else if (m != NULL && m->pub) {
        found = true;
    } else {
        found = promotes(c, t, name, &ambiguous, p) != NULL;
    }
    ptr_set_add(found ? &p->yes[pub_only] : &p->no[pub_only], t);
    return found;
}

static const struct struct_field *promotes(struct checker *c,
                                           const struct type *s,
                                           const struct name *name,
                                           bool *ambiguous,
                                           struct promotion *p)
{
    const struct struct_field *found = NULL;
    size_t i;

    for (i = 0; s != NULL && i < s->field_count; i++) {
        const struct struct_field *f = &s->fields[i];
        if (f->form == FIELD_PLAIN ||
            !provides(c, f->type, name, f->form != FIELD_BASE, p)) {
            continue;
        }
        if (found != NULL) {
            *ambiguous = true;
            sema_error_at(c, f->pos,
                          "`%.*s` is provided by both `%.*s` and `%.*s`",
                          (int)name->length, name->text,
                          (int)found->name.length, found->name.text,
                          (int)f->name.length, f->name.text);
            return NULL;
        }
        found = f;
    }
    return found;
}

/* The field of s that promotes name, or NULL. */
static const struct struct_field *promoting_field(struct checker *c,
                                                  const struct type *s,
                                                  const struct name *name,
                                                  bool *ambiguous)
{
    struct promotion p;
    const struct struct_field *found;
    size_t i;

    memset(&p, 0, sizeof p);
    found = promotes(c, s, name, ambiguous, &p);
    for (i = 0; i < 2; i++) {
        ptr_set_free(&p.yes[i]);
        ptr_set_free(&p.no[i]);
    }
    return found;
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

/* DESIGN: a `tests` or `fixtures` block is part of the module it stands
   in. It sees every private item of that module, the insides of its
   classes included. The rule stands under "Tests and fixtures" of
   docs/anti-language-additions.md. It reaches a class of the module
   being compiled alone. A level of another module is checked as ever,
   and no block reaches into a library. */
static bool from_test_block(const struct checker *c, const struct type *t)
{
    const struct item *named = sema_named_function(c);

    return named != NULL && named->block != BLOCK_NONE && t != NULL &&
           types_same_name(&t->module, &c->module_name);
}

static bool descends_or_copies(const struct type *a, const struct type *b);

/* DESIGN: an `operator fn` at module level belongs with the classes of
   its module, whose `==`, hash and order it gives. It reaches their
   private and protected fields and functions, so a class keeps no public
   function for its operators alone. An ordinary function of the module
   and an operator of another module reach none. A copy of a generic
   operator of a library keeps the module of the generic, which its
   home names. A closure inside the operator reaches what it reaches. */
static bool from_module_operator(const struct checker *c,
                                 const struct type *t)
{
    const struct item *named = sema_named_function(c);

    if (named == NULL || !named->is_operator || named->owner != NULL ||
        t == NULL) {
        return false;
    }
    if (named->home_module != NULL) {
        return strlen(named->home_module) == t->module.length &&
               memcmp(named->home_module, t->module.text,
                      t->module.length) == 0;
    }
    return types_same_name(&t->module, &c->module_name);
}

/* The item of the module that declares the class t, a copy of a
   generic read as the generic, or NULL for a class of another module. */
static const struct item *class_item(const struct checker *c,
                                     const struct type *t)
{
    const struct module *module = c->module;
    size_t i;

    if (t->generic != NULL) {
        t = t->generic;
    }
    for (i = 0; module != NULL && i < module->item_count; i++) {
        const struct item *it = module->items[i];
        if (it->symbol != NULL && it->symbol->type == t) {
            return it;
        }
    }
    return NULL;
}

/* Whether the classes a and b stand inside one class of the module, each
   being that class or nested in it at any depth. */
static bool one_family(const struct checker *c, const struct type *a,
                       const struct type *b)
{
    const struct item *x = class_item(c, a);
    const struct item *y = class_item(c, b);

    if (x == NULL || y == NULL) {
        return false;
    }
    while (x->outer != NULL) {
        x = x->outer;
    }
    while (y->outer != NULL) {
        y = y->outer;
    }
    return x == y;
}

/* DESIGN: the four levels of the object model document. A public member
   is visible everywhere. A protected one reaches the class that declares
   it and every class below it. A private one reaches its own class
   alone. Every level is decided here and costs nothing at run time.
   R100 of "Answers of 2026-10-18": a class and the classes nested in it
   reach the private and the protected members of each other, in both
   directions, as Java gives the classes inside one class. */
static bool level_allows(const struct checker *c, enum visibility vis,
                         const struct type *declared_in, const struct type *t)
{
    const struct type *from = sema_checking_class(c);

    if (vis == VIS_PUB) {
        return true;
    }
    if (from_test_block(c, declared_in != NULL ? declared_in : t) ||
        from_module_operator(c, declared_in != NULL ? declared_in : t)) {
        return true;
    }
    if (from == NULL) {
        return false;
    }
    if (declared_in == NULL) {
        declared_in = t;
    }
    /* A generic class below a generic base inherits a copy of it, whose
       members are those of the generic. */
    if (vis == VIS_PROTECTED && (sema_descends_from(from, declared_in) ||
                                 descends_or_copies(from, declared_in))) {
        return true;
    }
    return from == declared_in || one_family(c, from, declared_in);
}

void sema_refuse_hidden(struct checker *c, struct pos pos,
                        const struct name *name, enum visibility vis,
                        const struct type *owner)
{
    sema_error_at(c, pos, "`%.*s` is %s `%s`", (int)name->length, name->text,
                  vis == VIS_PROTECTED ? "protected in" : "private to",
                  sema_tn(owner));
}

void sema_refuse_atomic(struct checker *c, struct pos pos,
                        const struct name *name)
{
    sema_error_at(c, pos, "`%.*s` is atomic, so it is read with `load()` and "
                  "written with `store(v)`", (int)name->length, name->text);
}

/* DESIGN: the class below calls a `construct` with arguments as
   `self.super.construct(x)`, whatever level it was declared at. The
   object model document declares `construct` without a level, which
   alone would keep it to its own class. A call of `construct` needs
   `self.super`, so nothing else reaches it. */
static bool member_visible(const struct checker *c, const struct type *t,
                           const struct item *m)
{
    enum visibility vis = m->vis;

    if (m->kind == ITEM_FN && sema_name_is(&m->name, "construct") &&
        vis != VIS_PUB) {
        vis = VIS_PROTECTED;
    }
    return level_allows(c, vis, sema_declaring_class(m), t);
}

/* Whether t is a class declared `singleton`. The library file carries
   the mark, so a singleton of another module answers the same. */
bool sema_singleton_type(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS && t->is_singleton;
}

/* Whether the class declares a `construct` that takes arguments. */
static bool constructs_with_arguments(const struct type *t)
{
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && sema_name_is(&m->name, "construct") &&
            m->symbol != NULL && m->symbol->type->kind == TYPE_FN &&
            m->symbol->type->param_count > 1) {
            return true;
        }
    }
    return false;
}

/* DESIGN: an inline class field without a default takes `T { }` when a
   literal of T may leave every field out. Each field of its chain then
   has a default, written or taken this way, or T has none. `construct`
   runs on it as on any literal, so a `construct` with arguments rules it
   out. Any other such field is required in a literal, like any field
   without a default. answered holds the classes met in this walk. Each
   of them may leave every field out, since the walk ends at the first
   that may not, and classes that hold another twice are walked once. */
static bool takes_literal(const struct struct_field *f,
                          struct ptr_set *answered);

static bool literal_complete(const struct type *t, struct ptr_set *answered)
{
    const struct type *up;
    size_t i;

    if (t == NULL || t->kind != TYPE_CLASS || t->has_abstract ||
        sema_singleton_type(t) || constructs_with_arguments(t)) {
        return false;
    }
    if (!ptr_set_add(answered, t)) {
        return true;
    }
    for (up = t; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if (f->form == FIELD_BASE || f->form == FIELD_TABLE ||
                f->form == FIELD_IMPL || types_field_is_unit_break(f)) {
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

/* DESIGN: a Mutex field without a default starts free, as `Mutex.new()`
   gives it, so a literal and `construct` may leave it out. So does the
   hidden lock of a synchronized class. */
static bool takes_literal(const struct struct_field *f,
                          struct ptr_set *answered)
{
    return f->value == NULL && f->constant == NULL &&
           (f->form == FIELD_PLAIN || f->form == FIELD_USE) &&
           (literal_complete(f->type, answered) ||
            types_is_mutex(f->type) || types_is_object_lock(f->type));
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
    /* DESIGN: the base, the table pointer, a `use` field and an
       interface sub-object carry no level of their own. They are the
       shape of the class rather than data it hides. The example of the
       object model document names a `use` field in a literal from
       outside the class. What they promote keeps its own level. */
    if (s->kind != TYPE_CLASS || f->form != FIELD_PLAIN) {
        return true;
    }
    /* DESIGN: a singleton is the program's one place for a value, so
       every field of it is readable wherever the class is. What a
       marker decides there is writing, not reading. */
    if (s->members != NULL && sema_singleton_type(s)) {
        return true;
    }
    return level_allows(c, f->vis, f->home != NULL ? f->home : s, s);
}

/* The module-level `operator fn` of the module of s that shares the name
   name with another and takes s first, declared as `name:S`, or NULL. */
static struct symbol *shared_operator(const struct checker *c,
                                      const struct type *s,
                                      const struct name *name)
{
    const struct type *g = s->generic != NULL ? s->generic : s;
    const struct interface *lib;
    struct name shared;

    if (s->kind != TYPE_STRUCT && s->kind != TYPE_CLASS &&
        s->kind != TYPE_VARIANT) {
        return NULL;
    }
    shared = sema_shared_name(c->arena, name, &g->name);
    if (types_same_name(&s->module, &c->module_name)) {
        return sema_scope_find_local(&c->module_scope, &shared);
    }
    lib = sema_find_library(c, &s->module);
    return lib != NULL ? sema_library_item(c, lib, &shared) : NULL;
}

/* DESIGN: `v.f(args)` resolves in the namespace of v's type first, and
   then in the module that declares the type. A function of the body wins
   over a free function of the same name. */
struct symbol *sema_method_symbol(const struct checker *c,
                                  const struct type *s,
                                  const struct name *name)
{
    struct item *m = reached_member(s, name);

    if (m != NULL && m->kind == ITEM_FN && m->symbol != NULL &&
        member_visible(c, s, m)) {
        return m->symbol;
    }
    return sema_module_function(c, s, name);
}

struct symbol *sema_module_function(const struct checker *c,
                                    const struct type *s,
                                    const struct name *name)
{
    const struct interface *lib;
    struct symbol *shared;

    shared = shared_operator(c, s, name);
    if (shared != NULL) {
        return shared;
    }
    /* An item of another library that a direct import names is no
       function of the module that declares the type. */
    if (types_same_name(&s->module, &c->module_name)) {
        struct symbol *sym = sema_scope_find_local(&c->module_scope, name);
        return sema_direct_item(sym) ? NULL : sym;
    }
    lib = sema_find_library(c, &s->module);
    return lib != NULL ? sema_library_item(c, lib, name) : NULL;
}

/* The import that the base of module.name refers to, or NULL when the
   base is not the name of a module. */
const struct symbol *sema_qualifier(const struct checker *c,
                                    const struct expr *field)
{
    const struct expr *base = field->as.field.base;
    const struct symbol *sym;

    if (base->kind != EXPR_NAME) {
        return NULL;
    }
    sym = sema_lookup(c, &base->as.name);
    return sym != NULL && sym->kind == SYMBOL_MODULE ? sym : NULL;
}

/* Rewrite module.name into a plain name of the imported item. A callee
   may name a variadic extern fn, which has no function pointer type. */
static struct type *check_qualified(struct checker *c, struct expr *e,
                                    const struct symbol *module, bool callee)
{
    struct name base = e->as.field.base->as.name;
    struct name name = e->as.field.name;
    struct symbol *item = sema_library_item(c, module->home, &name);

    if (item == NULL) {
        sema_error_at(c, e->pos, "`%.*s` has no public item `%.*s`",
                      (int)base.length, base.text, (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (item->kind == SYMBOL_STRUCT) {
        sema_error_at(c, e->pos, "`%.*s.%.*s` is a type, not a value",
                      (int)base.length, base.text, (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!callee && item->kind == SYMBOL_EXTERN_FN && item->variadic) {
        sema_error_at(c, e->pos, "a variadic function has no function pointer "
                      "type");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!callee) {
        char shown[128];
        text_format(shown, sizeof shown, "%.*s.%.*s", (int)base.length,
                    base.text, (int)name.length, name.text);
        if (sema_refuse_own_value(c, e->pos, shown, item, item->type)) {
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    e->kind = EXPR_NAME;
    e->as.name = name;
    e->symbol = item;
    e->qualified = true;
    return item->type;
}

/* Whether any class of the program places a sub-object of t inside
   itself. A pointer to such a class points into the middle of an
   object. The receiver of a call through it needs the offset that only
   the thunk of the concrete class knows. */
bool sema_implemented_in(const struct type *t, const struct type *iface)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if (f->form == FIELD_IMPL && sema_descends_from(f->type, iface)) {
                return true;
            }
        }
    }
    return false;
}

/* DESIGN: an interface sub-object, as `c.ser`, is a value inside an
   object of a class that fills its table. A call on it goes through that
   table, as a call through a pointer to the interface does. The table
   holds the thunk into the body of the class. */
static bool names_sub_object(const struct expr *e)
{
    const struct type *s;
    const struct struct_field *f;

    if (e->kind != EXPR_FIELD) {
        return false;
    }
    s = sema_struct_of(e->as.field.base->type);
    f = s != NULL ? types_find_field(s, &e->as.field.name) : NULL;
    return f != NULL && f->form == FIELD_IMPL;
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

/* Whether s has a field named name that is no function and a function
   of the same name, which the declaration of s refuses. */
static bool field_shadows_function(const struct type *s,
                                   const struct name *name)
{
    const struct struct_field *f = types_find_field(s, name);
    const struct item *m = reached_member(s, name);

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
            m = reached_member(s, name);
            return m == NULL || m->kind != ITEM_FN;
        }
    }
    return false;
}

/* The class of the chain of t whose library file names name among its
   private functions, NULL for none. */
static const struct type *private_owner(const struct type *t,
                                        const struct name *name)
{
    const struct type *level;
    size_t i;

    for (level = t; level != NULL;
         level = level->kind == TYPE_CLASS ? level->base : NULL) {
        for (i = 0; i < level->private_fn_count; i++) {
            if (types_same_name(&level->private_fns[i], name)) {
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
    sema_error_at(c, pos, "`%.*s` is private to `%s`", (int)name->length,
                  name->text, sema_tn(owner));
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
   and otherwise it is refused. Returns false after reporting an error. */
static bool no_method_call(struct checker *c, struct expr *call,
                           struct type *s)
{
    struct expr *field = call->as.call.callee;
    const struct item *hidden = reached_member(s, &field->as.field.name);
    bool ambiguous = false;
    const struct struct_field *through =
        promoting_field(c, s, &field->as.field.name, &ambiguous);

    if (ambiguous) {
        return false;
    }
    if (through != NULL) {
        promote_base(c, field, through);
        sema_check_expr(c, field->as.field.base, NULL);
        return !sema_is_error(field->as.field.base->type) &&
               method_call(c, call);
    }
    if (hidden != NULL && !member_visible(c, s, hidden)) {
        const struct type *owner = sema_declaring_class(hidden);
        sema_refuse_hidden(c, field->pos, &field->as.field.name, hidden->vis,
                           owner != NULL ? owner : s);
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
    /* DESIGN: a call result or a literal may be the receiver. It lives
       to the end of its statement, as a temporary of C++ does, so a
       pointer the function gives out into it stays good there. */
    if (first->kind == TYPE_POINTER && types_has_fields(t)) {
        struct expr *address = sema_new_node(c, EXPR_UNARY, receiver->pos);
        bool fresh = receiver->kind == EXPR_CALL ||
                     receiver->kind == EXPR_STRUCT_LIT ||
                     receiver->kind == EXPR_TUPLE;
        if (!sema_is_place(receiver) && !fresh) {
            sema_error_at(c, receiver->pos, "calling `%.*s` needs a place",
                          (int)f->name.length, f->name.text);
            return NULL;
        }
        if (!fresh) {
            sema_mark_address_taken(c, receiver);
        }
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

/* Refuse a call of `destruct` or `construct` that the program may not
   write, member being the function the call names. Returns true after
   reporting an error. */
static bool refuse_lifecycle_call(struct checker *c, const struct expr *call,
                                  const struct item *member)
{
    const struct expr *field = call->as.call.callee;

    /* `destruct` is the one function a program never calls itself. The
       compiler chains it, so `delete` and `destroy` are the spellings.
       That holds for the `destruct` of the root and for one the program
       cannot see, which `self.super.destruct()` of a private one reached
       through the root before, by T068 of docs/audit/tests-findings.md. */
    if (member != NULL && sema_name_is(&field->as.field.name, "destruct")) {
        sema_error_at(c, field->pos, "`destruct` is never called directly, use "
                      "`delete` or `destroy`");
        return true;
    }
    /* `construct` runs after a literal and after `alloc`. A base with
       arguments is reached through `self.super`, and nowhere else. The
       receiver as written is checked, since the call takes its address
       above. */
    if (member != NULL && sema_name_is(&field->as.field.name, "construct") &&
        (field->as.field.base->kind != EXPR_FIELD ||
         !sema_name_is(&field->as.field.base->as.field.name, "super"))) {
        sema_error_at(c, field->pos,
                      "`construct` runs after a literal and after "
                      "`alloc`, and is not called directly");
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

/* Rewrite v.f(args) into f(receiver, args). The struct T of v has no
   field f, and the module declares a function f whose first parameter is
   T or *T. Returns false after reporting an error. */
static bool method_call(struct checker *c, struct expr *call)
{
    struct expr *field = call->as.call.callee;
    struct expr *receiver = field->as.field.base;
    struct type *t = receiver->type;
    struct type *s = sema_struct_of(t);
    struct symbol *f;
    const struct item *member = s != NULL
                                    ? reached_member(s, &field->as.field.name)
                                    : NULL;
    struct type *first;

    if (ambiguous_member(c, field->pos, s, &field->as.field.name,
                         "the call")) {
        return false;
    }
    if (member != NULL && sema_name_is(&field->as.field.name, "destruct") &&
        refuse_lifecycle_call(c, call, member)) {
        return false;
    }
    f = sema_method_symbol(c, s, &field->as.field.name);
    if (f == NULL || (f->kind != SYMBOL_FN && f->kind != SYMBOL_EXTERN_FN) ||
        sema_is_error(f->type) || f->type->param_count == 0 ||
        !descends_or_copies(s, sema_struct_of(f->type->params[0]))) {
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
    if (t->kind == TYPE_POINTER || names_sub_object(field->as.field.base)) {
        const struct struct_field *sub = table_sub_object(s, member);
        if (sub != NULL) {
            promote_base(c, field, sub);
            sema_check_expr(c, field->as.field.base, NULL);
            return !sema_is_error(field->as.field.base->type) &&
                   method_call(c, call);
        }
    }
    /* DESIGN: a call on a class reached through a pointer goes through
       the table. The object may be of a class below the static type. A
       `final` function and a `final` class have no class below them, so
       both call directly. A value has its concrete type, and a private
       function has no entry, so both call directly as well.

       DESIGN: a call is never made direct because no class replaces the
       function. The checker reads one module, and a class of a module
       that imports this one replaces what this one cannot see. Such a
       direct call is a miscompile, so `final` is the only way to one. */
    if ((t->kind == TYPE_POINTER || names_sub_object(field->as.field.base)) &&
        s->kind == TYPE_CLASS && member != NULL && member->pub &&
        !member->is_final && !s->is_final && types_holds_entry(s, member)) {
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
   of 32 or 64 bits, `c_long` and `c_ulong` among them, an `f64` or a
   pointer. C promotes a smaller integer and a `float`, so those take
   `as`, by R128 of "Rules of 2026-10-13". */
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
    case TYPE_POINTER:
        return true;
    default:
        return false;
    }
}

static struct type *check_type_member(struct checker *c, struct expr *e,
                                      struct type *t);

/* DESIGN: `p catch fatal` and `p catch e { }` on a `?*T` follow the
   error forms, and the error is `anti.lang.NoneDereference`. The class is
   an ordinary imported one, so the module that writes the form imports
   `anti.lang` as it does for every other error it names. The guard of a
   `?T` of a value takes the maker `of_value`, whose message is `the value
   is none`, by R020 of "Rules of 2026-10-13". */
struct symbol *sema_null_pointer_maker(struct checker *c, struct pos pos,
                                       const struct type *guarded)
{
    static const struct name module = {LANG_MODULE, sizeof LANG_MODULE - 1};
    static const struct name class_name = {
        LANG_NONE_DEREFERENCE, sizeof LANG_NONE_DEREFERENCE - 1};
    static const struct name of_pointer = {"new", 3};
    static const struct name of_value = {"of_value", 8};
    const struct name *maker =
        guarded->kind == TYPE_OPTIONAL ? &of_value : &of_pointer;
    struct symbol *sym = sema_std_item(c, &module, &class_name, false);
    const struct item *m = sym != NULL ? sema_find_member(sym->type,
                                                          maker) : NULL;

    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL) {
        sema_error_at(c, pos, "`catch` on a `?*T` gives an `" LANG_MODULE "."
                      LANG_NONE_DEREFERENCE "`, so the module imports `"
                      LANG_MODULE "`");
        return NULL;
    }
    return m->symbol;
}

/* DESIGN: `fail "text";` is `fail Error.new(0, "text");`. Code zero means
   "no code", and `fatal` turns it into exit status 1. The statement keeps
   the maker rather than a rewritten call, as the pointer guard does.
   Lowering then emits one direct call and the checker resolves one name. */
struct symbol *sema_error_maker(struct checker *c, struct pos pos)
{
    static const struct name maker = {"new", 3};
    struct type *t = sema_error_class(c, pos);
    const struct item *m = t != NULL ? sema_find_member(t, &maker) : NULL;

    if (m == NULL || m->symbol == NULL || m->symbol->type == NULL ||
        m->symbol->type->param_count != 2) {
        sema_error_at(c, pos,
                      "`fail \"text\"` calls `" LANG_MODULE "." LANG_ERROR
                      ".new`, which takes a code and a message");
        return NULL;
    }
    return m->symbol;
}

/* DESIGN: R017 of "Answers of 2026-10-18". `fail` with a `str` that is
   no literal builds an error that owns its text. `of_text` takes over the
   memory of an `f"..."`, which was made for the error, and `of_copy`
   copies any other text, whose bytes the program may free or change. Both
   give code 0, as `fail "text"` does. */
struct symbol *sema_error_text_maker(struct checker *c, struct pos pos,
                                     bool takes)
{
    static const struct name of_text = {"of_text", 7};
    static const struct name of_copy = {"of_copy", 7};
    const struct name *maker = takes ? &of_text : &of_copy;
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
        where->type != sema_location_type(c, s->pos)) {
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
void sema_declare_caught(struct checker *c, struct handler *h,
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
        h->symbol->caught_loops = c->loop_depth;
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
   it. A handler that wants to keep it copies it with `dup`, so no error
   outlives the block that owns it. */
void sema_refuse_escaping_error(struct checker *c, const struct expr *e)
{
    if (e != NULL && e->kind == EXPR_NAME && e->symbol != NULL &&
        e->symbol->caught) {
        sema_error_at(c, e->pos, "`%.*s` outlives its `catch`, use `dup`",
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
        (b->count > 0 && sema_ends_path(b->stmts[b->count - 1])) ||
        errors_since(c->diags, first)) {
        return;
    }
    sema_error_at(c, h->at, "the handler of a value can reach its end "
                  "without `yield`");
}

/* Check the block of the handler h, whose `yield` gives a value of type
   yields. The handler of a `try` block gives none. The state of the
   handler around it comes back afterwards, so each `yield` belongs to
   the innermost handler that holds it. With value set the handler gives
   the value that something takes, and must not reach its end. */
void sema_check_handler(struct checker *c, struct handler *h,
                        struct type *yields, bool of_try, bool value)
{
    struct handler_state outer = c->handler;
    size_t first = c->diags->count;

    c->handler.yields = yields;
    c->handler.depth = outer.depth + 1;
    c->handler.deferring = c->deferring;
    c->handler.of_try = of_try;
    sema_check_block(c, h->body);
    c->handler = outer;
    if (value) {
        refuse_handler_end(c, h, first);
    }
}

/* Check the handler of a call that can fail. Every such call carries
   one, because an error that nothing reads is a bug the checker can
   see. */
static struct type *check_handled(struct checker *c, struct expr *e,
                                  struct type *fn, struct type *expected,
                                  struct type *provided)
{
    struct handler *h = &e->as.call.handler;
    /* R134 of "Answers of 2026-10-18": `lib.instance(I)` may fail, and
       the object it gives is the `*I` the call names. */
    struct type *result = provided != NULL
                              ? types_pointer(c->types, provided)
                              : handled_result(c, e, fn);
    const struct symbol *callee = function_symbol(e->as.call.callee);
    struct type *yields = NULL;
    struct scope scope;

    /* DESIGN: `yield` gives the value that takes the place of the
       result, so it is checked against the type the binding holds. A
       `let n: ?*T = alloc T(args) catch e { yield none; }` names that
       type, and the handler yields `none` against it. A `let` of a `?*B`
       of a base or an interface of the class takes the `?*T` of the
       result, which converts to it as the `*T` does, so the handler
       yields `none` there too, by T278 of docs/audit/tests-findings.md. */
    if (expected != NULL && types_is_nullable(expected) &&
        result->kind == TYPE_POINTER && result->element == expected->element) {
        result = expected;
    } else if (expected != NULL && types_is_nullable(expected) &&
               expected->kind == TYPE_POINTER && result->kind == TYPE_POINTER &&
               !result->nullable &&
               (sema_descends_from(result->element, expected->element) ||
                sema_implemented_in(result->element, expected->element))) {
        result = types_pointer_nullable(c->types, result->element);
        /* The handler yields any value of the binding, by D of "Answers
           of 2026-11-19" in docs/decisions.md. */
        yields = expected;
    } else if (expected != NULL && expected->kind == TYPE_POINTER &&
               !expected->nullable && result->kind == TYPE_POINTER &&
               !result->nullable && result->element != expected->element &&
               (sema_descends_from(result->element, expected->element) ||
                sema_implemented_in(result->element, expected->element))) {
        /* At a parameter or a `let` of a `*Base` that may not be `none`,
           the handler yields any `*Base`, by item 8 of "Answers of
           2026-11-29", as D gives a `?*Base` any `?*Base`. */
        yields = expected;
    }
    if (yields == NULL) {
        yields = result;
    }

    if (h->kind == HANDLE_TRY && sema_refuse_in_deferred(c, h->pos, "try")) {
        c->saw_fail = true;
        return sema_builtin(c, TYPE_ERROR);
    }
    /* Inside a `try` block every failing call reaches the one handler,
       so it needs none of its own. */
    if (h->kind == HANDLE_NONE && c->ctx.in_try != NULL) {
        h->kind = HANDLE_ENCLOSING;
    }
    /* DESIGN: R016 of "Rules of 2026-10-13". A `try` before a call inside
       a `try` block forwards to the handler of that block and never to
       the caller, so it is the call without it. The function need not be
       one that may fail, and the `try` is no answer to the warning
       `never-fails`. Lowering sends both to the handler of the block. */
    if ((h->kind == HANDLE_ENCLOSING || h->kind == HANDLE_TRY) &&
        c->ctx.in_try != NULL) {
        if (c->ctx.in_try->error_type == NULL) {
            c->ctx.in_try->error_type = fn->result;
        }
        return result;
    }
    switch (h->kind) {
    case HANDLE_ENCLOSING:
        return result;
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
        /* `catch none` counts the failure as `none`, which the result
           must be able to hold. */
        if (h->none && result->kind == TYPE_VOID) {
            sema_error_at(c, h->pos, "`catch none` needs a result that can "
                          "be `none`, and this call gives no result");
            return sema_builtin(c, TYPE_ERROR);
        }
        if (h->none && !types_is_nullable(result) && !sema_is_error(result)) {
            sema_error_at(c, h->pos, "`catch none` needs a result that can "
                          "be `none`, and this call gives `%s`",
                          sema_tn(result));
            return sema_builtin(c, TYPE_ERROR);
        }
        sema_enter_scope(c, &scope);
        /* DESIGN: a failing function returns `?*Error`, `none` on
           success. The handler runs on the failure alone, so the error it
           binds is the `*Error` of that result and needs no check of its
           own. */
        sema_declare_caught(c, h, sema_caught_error(c, fn->result));
        /* The value of an expression statement is taken by nothing,
           and its handler may reach its end. */
        sema_check_handler(c, h, yields, false,
                           result->kind != TYPE_VOID &&
                               !sema_is_error(result) && c->discarded != e);
        sema_leave_scope(c, &scope);
        return result;
    }
    return result;
}

/* The fewest parameters of the type that a call of sym gives, which is
   every parameter before the first with a default. */
size_t sema_required_params(const struct symbol *sym, size_t count)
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
size_t sema_filled_by_defaults(const struct symbol *sym, size_t given)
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
void sema_append_defaults(struct checker *c, struct expr *e,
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
        args[have + i] = default_argument(c, e, &sym->defaults[given + i],
                                          fn->params[given + i]);
    }
    e->as.call.args = args;
    e->as.call.arg_count = have + filled;
}

/* DESIGN: `Circle(2.0)` builds a value and runs the `construct` of the
   class with those arguments. The defaults are written first, so the
   body sees a complete object. A `construct` that can fail makes the
   whole expression a failing call, which needs a handler like any
   other. The `construct` is the one the class declares. It runs one
   body per level, so a class that declares none has no `construct`
   with arguments, whatever its base declares, and a literal builds
   it. */
static struct type *check_construct(struct checker *c, struct expr *e,
                                    struct type *t, struct type *expected)
{
    static const struct name construct_name = {"construct", 9};
    struct item *m = NULL;
    struct type *fn;
    size_t given;
    size_t filled;
    size_t i;
    bool ok = true;

    for (i = 0; i < t->member_count; i++) {
        if (types_same_name(&t->members[i]->name, &construct_name)) {
            m = t->members[i];
        }
    }

    if (m == NULL || m->kind != ITEM_FN || m->symbol == NULL ||
        m->param_count == 0) {
        sema_error_at(c, e->pos, "`%s` has no `construct` with arguments, so a "
                      "literal builds it", sema_tn(t));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (sema_refuse_abstract_value(c, e->pos, "a value", t)) {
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
    filled = sema_filled_by_defaults(m->symbol, given + 1);
    if (given + filled + 1 != fn->param_count) {
        size_t least =
            sema_required_params(m->symbol, fn->param_count) - 1;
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
        struct type *got = sema_check_kept(c, arg, fn->params[i + 1],
                                           sema_owned_param(m->symbol, i + 1));
        c->lent_use = LENT_PASSED;
        ok = sema_require(c, arg, got, fn->params[i + 1]) && ok;
        c->lent_use = LENT_STORED;
        if (!sema_moves_local(m->symbol, i + 1, arg)) {
            sema_refuse_lock_copy(c, arg, fn->params[i + 1]);
        }
        sema_note_move(c, m->symbol, i + 1, NULL, arg);
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (filled > 0) {
        sema_append_defaults(c, e, m->symbol, fn, given + 1, filled);
    }
    if (m->may_fail) {
        return check_handled(c, e, fn, expected, NULL);
    }
    return handled_result(c, e, fn);
}

/* DESIGN: `mul_high(a, b)` is a built-in, and a function or a local of
   that name wins over it, as a class named `Object` does. The call
   becomes a binary expression, so the rules of an operator hold for it:
   two operands of one integer type, constants, and the lowering. */
static struct type *check_mul_high(struct checker *c, struct expr *e,
                                   struct type *expected)
{
    struct expr *a;
    struct expr *b;

    if (e->as.call.arg_count != 2) {
        sema_error_at(c, e->pos, "`" MUL_HIGH "` takes 2 arguments, found %zu",
                      e->as.call.arg_count);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.call.handler.kind != HANDLE_NONE) {
        sema_error_at(c, e->as.call.handler.pos,
                      "this call cannot fail, so it has no error to handle");
        return sema_builtin(c, TYPE_ERROR);
    }
    a = e->as.call.args[0];
    b = e->as.call.args[1];
    e->kind = EXPR_BINARY;
    memset(&e->as, 0, sizeof e->as);
    e->as.binary.op = TOKEN_MUL_HIGH;
    e->as.binary.left = a;
    e->as.binary.right = b;
    return sema_check_binary(c, e, expected);
}

/* The class a dotted path names. It is a class of the module being
   checked when the qualifier is empty, and a pub class of another
   module otherwise. The qualifier names that module by its alias or by
   its whole path. NULL when neither answers. */
struct type *sema_interface_named(struct checker *c,
                                  const struct name *qualifier,
                                  const struct name *name, struct pos pos)
{
    const struct interface *lib;
    struct symbol *sym;

    if (qualifier->length == 0) {
        sym = sema_module_find(c, name);
        if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
            sema_error_at(c, pos, "cannot find class `%.*s`", (int)name->length,
                          name->text);
            return NULL;
        }
        return sym->type;
    }
    sym = sema_scope_find_local(&c->module_scope, qualifier);
    lib = sym != NULL && sym->kind == SYMBOL_MODULE
              ? sym->home
              : sema_find_library(c, qualifier);
    if (lib == NULL) {
        sema_error_at(c, pos, "cannot find module `%.*s`",
                      (int)qualifier->length,
                      qualifier->text);
        return NULL;
    }
    sym = sema_library_item(c, lib, name);
    if (sym == NULL || sym->kind != SYMBOL_STRUCT) {
        sema_error_at(c, pos, "`%.*s` has no public class `%.*s`",
                      (int)qualifier->length, qualifier->text,
                      (int)name->length,
                      name->text);
        return NULL;
    }
    return sym->type;
}

/* The module and the class of `anti.plugin.Library`, whose two calls
   the compiler carries because each names an interface. */
#define PLUGIN_MODULE "anti.plugin"

#define PLUGIN_LIBRARY "Library"

static bool plugin_library(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS &&
           sema_name_is(&t->name, PLUGIN_LIBRARY) &&
           sema_name_is(&t->module, PLUGIN_MODULE);
}

/* The dotted path an expression of names spells, as `anti.log.Logger`
   writes one. The last name goes to `last` and the ones before it to
   `qualifier`. Returns false for any other expression. */
enum { PATH_PARTS = 8 };

static bool name_path(struct checker *c, const struct expr *e,
                      struct name *qualifier, struct name *last)
{
    const struct name *parts[PATH_PARTS];
    struct text path = {0};
    size_t count = 0;
    size_t length;
    size_t dot;
    char *copy;
    size_t i;

    for (; e->kind == EXPR_FIELD && !e->as.field.optional;
         e = e->as.field.base) {
        if (count == PATH_PARTS) {
            return false;
        }
        parts[count++] = &e->as.field.name;
    }
    if (e->kind != EXPR_NAME) {
        return false;
    }
    text_appendf(&path, "%.*s", (int)e->as.name.length, e->as.name.text);
    for (i = count; i > 0; i--) {
        text_appendf(&path, ".%.*s", (int)parts[i - 1]->length,
                     parts[i - 1]->text);
    }
    length = path.length;
    copy = arena_alloc(c->arena, length + 1);
    memcpy(copy, text_cstr(&path), length + 1);
    text_free(&path);
    dot = length;
    while (dot > 0 && copy[dot - 1] != '.') {
        dot--;
    }
    qualifier->text = copy;
    qualifier->length = dot > 0 ? dot - 1 : 0;
    last->text = copy + dot;
    last->length = length - dot;
    return true;
}

/* DESIGN: `lib.instance(I)` and `lib.supports(I, "f")` name an
   interface where a value stands, so the compiler carries them. Each
   becomes the call of an ordinary function of `anti.plugin.Library`
   with the descriptor of the interface in the place of the name.
   `instance` may fail, by R134 of "Answers of 2026-10-18", and gives the
   `*I` the call names. */
static struct type *plugin_call(struct checker *c, struct expr *e, bool *ok)
{
    struct expr *callee = e->as.call.callee;
    bool instance = sema_name_is(&callee->as.field.name, "instance");
    size_t wanted = instance ? 1 : 2;
    struct expr *argument;
    struct type *iface;
    struct name qualifier;
    struct name last;
    struct expr *given;

    *ok = false;
    if (e->as.call.arg_count != wanted) {
        sema_error_at(c, e->pos,
                      "`%s` of a library takes %zu argument%s, found "
                      "%zu", instance ? "instance" : "supports", wanted,
                      wanted == 1 ? "" : "s", e->as.call.arg_count);
        return NULL;
    }
    given = e->as.call.args[0];
    if (!name_path(c, given, &qualifier, &last)) {
        sema_error_at(c, given->pos, "the first argument names an interface");
        return NULL;
    }
    iface = sema_interface_named(c, &qualifier, &last, given->pos);
    if (iface == NULL) {
        return NULL;
    }
    if (iface->kind != TYPE_CLASS || !iface->has_abstract) {
        sema_error_at(c, given->pos, "`%s` is not abstract, and a library "
                      "provides an interface", sema_tn(iface));
        return NULL;
    }
    argument = sema_new_node(c, EXPR_DESCRIPTOR, given->pos);
    argument->as.descriptor_of = iface;
    e->as.call.args[0] = argument;
    callee->as.field.name.text = instance ? "instance_at" : "supports_at";
    /* Both names are 11 bytes long. */
    callee->as.field.name.length = sizeof "instance_at" - 1;
    *ok = true;
    return instance ? iface : NULL;
}

static struct type *check_call(struct checker *c, struct expr *e,
                              struct type *expected, struct generic_call *g);

/* Refuse the field name of a value of type t that e reads. The callee of
   a bare call of a shared `operator fn` names the type none of them
   takes. */
static void refuse_field(struct checker *c, const struct expr *e,
                         const struct type *t, const struct name *name)
{
    /* A copy that a refused chain of copies left unfilled has no
       fields, and the refusal is the one message. */
    if (t->generic != NULL && t->unfilled && c->copy_refused) {
        return;
    }
    if (e->as.field.bare) {
        sema_error_at(c, e->pos, "no `operator fn %.*s` of the module takes "
                      "`%s` first", (int)name->length, name->text,
                      sema_tn(t));
        return;
    }
    sema_error_at(c, e->pos, "`%s` has no field `%.*s`", sema_tn(t),
                  (int)name->length, name->text);
}

/* DESIGN: `--no-reflect` drops the field lists, the function lists and
   the registry. The default `serialize`, `Object.deserialize` and every
   function of `anti.reflect` read them. A call of one is therefore refused
   where it stands rather than giving an empty answer at run time. `==` and
   `hash` read none, since the compiler writes both as code, and a class
   that writes its own `serialize` keeps it. */
static void refuse_without_reflect(struct checker *c, const struct expr *e)
{
    const struct expr *callee;
    const struct symbol *sym;

    if (e->kind != EXPR_CALL) {
        return;
    }
    callee = e->as.call.callee;
    sym = callee->symbol;
    if (sym == NULL) {
        return;
    }
    if (sym->item != NULL && sym->item->runtime != NULL &&
        (sema_name_is(&sym->item->name, "serialize") ||
         sema_name_is(&sym->item->name, ROOT_DESERIALIZE))) {
        sema_error_at(c, e->pos, "`%.*s` reads the field lists, which "
                      "`--no-reflect` drops", (int)sym->item->name.length,
                      sym->item->name.text);
        return;
    }
    if (sym->home != NULL && sym->home->module != NULL &&
        strcmp(sym->home->module, REFLECT_MODULE) == 0) {
        sema_error_at(c, e->pos, "`" REFLECT_MODULE "` reads the field "
                      "lists, the function lists and the registry, which "
                      "`--no-reflect` drops");
    }
}

/* Whether the module declares a shared `operator fn` of the name name,
   one it holds as `name:Type`. */
static bool shared_in_module(const struct checker *c, const struct name *name)
{
    size_t i;

    for (i = 0; i < c->module_scope.count; i++) {
        const struct name *n = &c->module_scope.entries[i].name;
        if (n->length > name->length && n->text[name->length] == ':' &&
            memcmp(n->text, name->text, name->length) == 0) {
            return true;
        }
    }
    return false;
}

/* DESIGN: a bare call `eq(a, b)` of a shared `operator fn` picks the
   function by the type of its first argument, as `a == b` does. The call
   becomes `a.eq(b)`, whose receiver the lookup of a function of a type
   reads, and each argument is still checked once. */
static void call_on_first(struct checker *c, struct expr *e)
{
    struct expr *callee = e->as.call.callee;
    struct expr *field;

    if (callee->kind != EXPR_NAME || e->as.call.arg_count == 0 ||
        callee->type_arg_count > 0 ||
        sema_lookup(c, &callee->as.name) != NULL ||
        !shared_in_module(c, &callee->as.name)) {
        return;
    }
    field = sema_new_node(c, EXPR_FIELD, callee->pos);
    field->as.field.base = e->as.call.args[0];
    field->as.field.name = callee->as.name;
    field->as.field.bare = true;
    e->as.call.callee = field;
    e->as.call.args++;
    e->as.call.arg_count--;
}

struct type *sema_check_call(struct checker *c, struct expr *e,
                             struct type *expected)
{
    struct expr *callee;
    const struct expr *saved = c->callee;
    struct generic_call g;
    struct type *t;

    call_on_first(c, e);
    callee = e->as.call.callee;
    memset(&g, 0, sizeof g);
    g.written = callee->type_args;
    g.count = callee->type_arg_count;
    g.written_at = callee;
    g.name = callee->kind == EXPR_FIELD ? &callee->as.field.name
                                        : &callee->as.name;
    g.prechecked = types_alloc_array(c->arena, e->as.call.arg_count + 2,
                                     sizeof *g.prechecked);
    c->callee = callee;
    t = check_call(c, e, expected, &g);
    c->callee = saved;
    if (c->module->no_reflect && !sema_is_error(t)) {
        refuse_without_reflect(c, e);
    }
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
    /* `lib.instance(I)` gives `?*I`, which the function it becomes does
       not say. NULL for every other call. */
    struct type *provided;
    struct type *result;        /* the type of a call that ends early */
};

/* The calls the compiler gives a meaning of its own before any lookup:
   an operation on an atomic field, `mul_high`, `close`, `take`, `Mutex.new()`,
   `Regex.compile` and the functions of `anti.simd`. */
static bool builtin_call(struct checker *c, struct expr *e,
                         struct type *expected, struct callee_form *form)
{
    struct expr *callee = form->callee;

    /* An operation on an atomic field becomes one node of its own. */
    if (sema_atomic_call(c, e, &form->result)) {
        return true;
    }
    if (callee->kind == EXPR_NAME && sema_name_is(&callee->as.name, MUL_HIGH) &&
        sema_lookup(c, &callee->as.name) == NULL) {
        form->result = check_mul_high(c, e, expected);
        return true;
    }
    if (callee->kind == EXPR_NAME &&
        sema_name_is(&callee->as.name, CHAN_CLOSE) &&
        sema_lookup(c, &callee->as.name) == NULL) {
        form->result = sema_check_close(c, e);
        return true;
    }
    if (callee->kind == EXPR_NAME && sema_name_is(&callee->as.name, TAKE_NAME) &&
        sema_lookup(c, &callee->as.name) == NULL) {
        form->result = sema_check_take(c, e);
        return true;
    }
    if (callee->kind == EXPR_FIELD &&
        callee->as.field.base->kind == EXPR_NAME &&
        sema_name_is(&callee->as.field.base->as.name, LANG_MUTEX) &&
        sema_lookup(c, &callee->as.field.base->as.name) == NULL) {
        form->result = sema_check_mutex_new(c, e);
        return true;
    }
    if (callee->kind == EXPR_FIELD &&
        callee->as.field.base->kind == EXPR_NAME &&
        (sema_name_is(&callee->as.field.base->as.name, LANG_REGEX) ||
         sema_name_is(&callee->as.field.base->as.name, LANG_BYTE_REGEX)) &&
        sema_lookup(c, &callee->as.field.base->as.name) == NULL) {
        form->result = sema_check_regex_compile(c, e, expected);
        return true;
    }
    if (sema_simd_module_call(c, e)) {
        form->result = sema_check_simd_module(c, e);
        return true;
    }
    return false;
}

/* `T.f(args)` and `m.T.f(args)` on the struct or class owner. */
static bool type_callee(struct checker *c, struct expr *e,
                        struct type *owner, struct generic_call *g,
                        struct callee_form *form)
{
    struct expr *callee = form->callee;

    if (types_is_simd(owner) &&
        sema_simd_static_name(&callee->as.field.name)) {
        form->result = sema_check_simd_static(c, e, owner);
        return true;
    }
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

/* `v.f(args)` on a value: a function of its type, a built-in of a Mutex,
   a simd struct or a plugin library, a hook, or a function pointer in
   field f. */
static bool method_callee(struct checker *c, struct expr *e,
                          struct generic_call *g, struct callee_form *form)
{
    struct expr *callee = form->callee;
    struct type *base =
        callee->as.field.checked
            ? callee->as.field.base->type
            : sema_check_expr(c, callee->as.field.base, NULL);
    struct type *s;

    if (sema_is_error(base)) {
        form->result = base;
        return true;
    }
    /* `x.hash()` on a type without a function of that name is its
       default hash, and on a type parameter the hook. */
    if (e->as.call.arg_count == 0 &&
        sema_name_is(&callee->as.field.name, LANG_HOOK_HASH) &&
        (base->kind == TYPE_PARAM || sema_struct_of(base) == NULL ||
         types_find_field(sema_struct_of(base),
                          &callee->as.field.name) == NULL)) {
        if (sema_hash_call(c, e, base, &form->result)) {
            return true;
        }
    }
    /* A value of a type parameter reaches the functions of the
       interfaces its constraints name, as a pointer to the one that
       declares the function. */
    if (base->kind == TYPE_PARAM ||
        (base->kind == TYPE_POINTER &&
         base->element->kind == TYPE_PARAM)) {
        const struct type *p =
            base->kind == TYPE_PARAM ? base : base->element;
        struct type *iface = sema_param_iface(p, &callee->as.field.name);
        if (iface == NULL) {
            sema_error_at(c, callee->pos, "`%s` has no function `%.*s`, "
                          "since no interface of its constraints "
                          "declares one", sema_tn(p),
                          (int)callee->as.field.name.length,
                          callee->as.field.name.text);
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
        base = types_pointer(c->types, iface);
        callee->as.field.base->param_type = callee->as.field.base->type;
        callee->as.field.base->type = base;
        callee->as.field.checked = true;
    }
    g->owner = base;
    s = sema_struct_of(base);
    if (types_is_mutex(s) &&
        sema_name_is(&callee->as.field.name, MUTEX_DESTROY)) {
        form->result = sema_check_mutex_destroy(c, e, base);
        return true;
    }
    if (types_is_simd(s) &&
        types_find_field(s, &callee->as.field.name) == NULL &&
        sema_simd_value_name(&callee->as.field.name) &&
        !sema_simd_method_declared(c, s, &callee->as.field.name)) {
        form->result = sema_check_simd_value(c, e, base, s);
        return true;
    }
    if (plugin_library(s) &&
        (sema_name_is(&callee->as.field.name, "instance") ||
         sema_name_is(&callee->as.field.name, "supports"))) {
        bool rewritten;
        form->provided = plugin_call(c, e, &rewritten);
        if (!rewritten) {
            form->result = sema_builtin(c, TYPE_ERROR);
            return true;
        }
    }
    /* DESIGN: a union has no methods, so v.f(args) on a union is
       always a call of the function pointer in field f. A field and a
       function of one name are refused where the function is declared,
       by T185 of docs/audit/tests-findings.md, and the call then reaches
       the function rather than give a second message. */
    if (s != NULL && !s->is_union &&
        !calls_field(s, &callee->as.field.name)) {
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
        (module = sema_qualifier(c, callee)) != NULL) {
        /* `m.C(args)` builds a class of another module, as `C(args)`
           does, by T030. */
        struct symbol *item =
            sema_library_item(c, module->home, &callee->as.field.name);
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
        struct type *owner = sym->item != NULL && sym->item->kind == ITEM_TYPE
                                 ? sema_alias_type(c, sym)
                                 : sym->type;
        if (sema_is_error(owner)) {
            form->result = owner;
            return true;
        }
        return type_callee(c, e, owner, g, form);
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
        (module = sema_qualifier(c, callee->as.field.base)) != NULL &&
        (sym = sema_library_item(c, module->home,
                 &callee->as.field.base->as.field.name)) != NULL &&
        sym->kind == SYMBOL_STRUCT) {
        return type_callee(c, e, sym->type, g, form);
    }
    if (callee->kind == EXPR_FIELD && sema_pattern_call(c, e, &form->fn)) {
        /* A method of `str` with a pattern, or a function of a match,
           is now a call of `anti.regex` whose arguments are checked. */
        form->callee = e->as.call.callee;
        form->fixed = e->as.call.arg_count;
        return false;
    }
    if (callee->kind == EXPR_FIELD) {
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
    size_t least = sema_required_params(sym, fn->param_count);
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

/* The type of a call of fn that cannot fail, whose handler, if it has
   one, guards a `?*T` result. */
static struct type *unfailing_result(struct checker *c, struct expr *e,
                                     const struct type *fn,
                                     struct type *provided)
{
    /* A call that cannot fail may still give a `?*T`, and a `catch` on
       it guards the pointer rather than an error. The `let` that holds
       it takes the handler over, so the two forms read alike. */
    if (e->as.call.handler.none) {
        sema_error_at(c, e->as.call.handler.pos,
                      "`catch none` counts a failure as `none`, and this "
                      "call cannot fail");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.call.handler.kind == HANDLE_TRY &&
        (types_is_nullable(fn->result) || provided != NULL)) {
        sema_refuse_try_on_optional(c, e->as.call.handler.pos);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.call.handler.kind != HANDLE_NONE &&
        types_is_maybe_match(fn->result)) {
        sema_error_at(c, e->as.call.handler.pos,
                      "this call cannot fail, and a match is tested with `if` "
                      "or `let ... else`");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (e->as.call.handler.kind != HANDLE_NONE) {
        bool after_optional =
            e->as.call.optional &&
            (e->as.call.handler.kind == HANDLE_BLOCK ||
             e->as.call.handler.kind == HANDLE_FATAL);
        if (!types_is_nullable(fn->result) && !after_optional) {
            sema_error_at(c, e->as.call.handler.pos,
                          "this call cannot fail, so it has no error to "
                          "handle");
            return sema_builtin(c, TYPE_ERROR);
        }
        /* A guard binds the pointer it proved, and only a `let` has a
           name for it. Anywhere else the handler had no taker, and the
           lowering read a handler of a call that cannot fail. */
        if (e != c->guard_taker) {
            sema_error_at(c, e->as.call.handler.pos,
                          "this call cannot fail, and a `catch` that guards "
                          "the pointer it gives stands in a `let`");
            return sema_builtin(c, TYPE_ERROR);
        }
        e->as.call.guards_pointer = true;
    }
    if (provided != NULL) {
        return types_with_none(c->types, types_pointer(c->types, provided));
    }
    /* The match of a pattern literal knows its groups. */
    if (e->as.call.pattern != NULL && types_is_maybe_match(fn->result)) {
        return types_with_none(c->types,
                               types_match(c->types, e->as.call.pattern));
    }
    return fn->result;
}

/* DESIGN: a call carries what a generic needs from it past the rewrites
   of the checker. That is the type arguments written after the callee's
   name, and the class or the receiver the callee is reached through. The
   callee is the name checked now, so a generic function named there is
   a call and not a value. */
static struct type *check_call(struct checker *c, struct expr *e,
                               struct type *expected, struct generic_call *g)
{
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
    if (builtin_call(c, e, expected, &form) ||
        resolve_callee(c, e, expected, g, &form)) {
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
    sema_note_call(c, callee);
    sym = function_symbol(callee);
    /* The parameters at the end that the call leaves out take their
       defaults, which are appended once the given ones are checked. */
    given = e->as.call.arg_count;
    filled = form.variadic ? 0 : sema_filled_by_defaults(sym, given);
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
                                 : sema_check_kept(c, arg, fn->params[i],
                                                   sema_owned_param(sym, i));
            c->lent_use = sym != NULL && sym->kind == SYMBOL_EXTERN_FN
                              ? LENT_TO_C
                              : LENT_PASSED;
            ok = sema_require(c, arg, t, fn->params[i]) && ok;
            c->lent_use = LENT_STORED;
            if (!sema_moves_local(sym, i, arg)) {
                sema_refuse_lock_copy(c, arg, fn->params[i]);
            }
            sema_check_leak_arg(c, e->as.call.callee, arg, fn->params[i]);
            if (sym != NULL && sym->worker) {
                sema_refuse_worker_closure(c, arg, fn->params[i]);
            }
            sema_note_move(c, sym, i,
                           form.fixed == 1 ? e->as.call.args[0] : NULL, arg);
        } else {
            struct type *t = sema_check_expr(c, arg, NULL);
            if (!sema_is_error(t) && t->kind == TYPE_F32) {
                sema_error_at(c, arg->pos, "a variadic argument is never an "
                              "`f32`, which C promotes to `f64`");
                ok = false;
            } else if (!sema_is_error(t) && !variadic_ok(t)) {
                sema_error_at(c, arg->pos,
                              "a variadic argument has type i32, u32, "
                              "int, u64, c_long, c_ulong, float or a "
                              "pointer, found `%s`",
                              sema_tn(t));
                ok = false;
            }
        }
    }
    if (!ok) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (filled > 0) {
        sema_append_defaults(c, e, sym, fn, given, filled);
    }
    if (is_failing(fn)) {
        return check_handled(c, e, fn, expected, form.provided);
    }
    return unfailing_result(c, e, fn, form.provided);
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

/* The text `a.b`, for the names the checker gives the parts of a
   variant. */
struct name sema_dotted(struct checker *c, const struct name *a,
                        const struct name *b)
{
    char *text = arena_alloc(c->arena, a->length + b->length + 2);
    struct name out;

    memcpy(text, a->text, a->length);
    text[a->length] = '.';
    memcpy(text + a->length + 1, b->text, b->length);
    out.text = text;
    out.length = a->length + b->length + 1;
    return out;
}

/* The name of case index of the variant v. */
const struct name *sema_case_name(const struct type *v, size_t index)
{
    return &v->base->fields[index].name;
}

/* DESIGN: `Shape.Empty` is the literal of a case without fields, and the
   checker writes it as the literal `Shape.Empty { }`, so lowering reads
   one form. A case with fields names them in braces. */
static struct type *variant_case_value(struct checker *c, struct expr *e,
                                       struct type *t)
{
    struct name name = e->as.field.name;
    size_t index;

    if (!types_case_index(t, &name, &index)) {
        sema_error_at(c, e->pos, "`%s` has no case `%.*s`", sema_tn(t),
                      (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->params[index] != NULL) {
        sema_error_at(c, e->pos,
                      "`%s.%.*s` has fields, which its literal names "
                      "in braces", sema_tn(t), (int)name.length, name.text);
        return sema_builtin(c, TYPE_ERROR);
    }
    e->kind = EXPR_STRUCT_LIT;
    memset(&e->as.struct_lit, 0, sizeof e->as.struct_lit);
    e->as.struct_lit.module = t->name;
    e->as.struct_lit.name = name;
    e->as.struct_lit.variant_case = (uint32_t)(index + 1);
    return t;
}

/* `Shape.Circle { r: 2.0 }`: the fields of the case against its struct,
   which a case without fields does not have. */
struct type *sema_variant_literal(struct checker *c, struct expr *e,
                                  struct type *v, const struct name *name)
{
    size_t index;
    const struct type *payload;
    char written[160];

    if (!types_case_index(v, name, &index)) {
        sema_error_at(c, e->pos, "`%s` has no case `%.*s`", sema_tn(v),
                      (int)name->length, name->text);
        return sema_builtin(c, TYPE_ERROR);
    }
    payload = v->params[index];
    e->as.struct_lit.variant_case = (uint32_t)(index + 1);
    text_format(written, sizeof written, "%s.%.*s", sema_tn(v),
                (int)name->length,
                name->text);
    return sema_check_field_inits(c, e,
                                  payload != NULL ? payload->fields : NULL,
                                  payload != NULL ? payload->field_count : 0,
                                  written, false)
               ? v
               : sema_builtin(c, TYPE_ERROR);
}

static struct type *check_type_member(struct checker *c, struct expr *e,
                                      struct type *t)
{
    struct name *name = &e->as.field.name;
    struct item *m = reached_member(t, name);
    const struct struct_field *f;
    struct expr *base = e->as.field.base;

    /* DESIGN: the base of a member reached through a type names that
       type and has it as its type, `E` of `E.A` and `m.T` of `m.T.x`
       alike, so every reader of a field's base finds one. A name of a
       type is no place. An untyped base was read through NULL by `&E.A`,
       `E.A = 1` and `1 + E.carry` (S09 of the audit). */
    base->type = t;
    if (t->kind == TYPE_VARIANT) {
        return variant_case_value(c, e, t);
    }
    if (t->kind == TYPE_ENUM && !sema_enum_values_ready(c, t, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (t->kind == TYPE_ENUM && (f = types_find_field(t, name)) != NULL) {
        e->as.field.enum_value = (uint32_t)(f - t->fields) + 1;
        return t;
    }
    if (ambiguous_member(c, e->pos, t, name, "the name")) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A name read through an enum names one of its values, by T027 of
       docs/audit/tests-findings.md. */
    if (m == NULL && t->kind == TYPE_ENUM) {
        sema_error_at(c, e->pos, "`%s` has no value `%.*s`", sema_tn(t),
                      (int)name->length, name->text);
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
    /* A static function, a static field and a constant keep the level of
       visibility they are declared with, as every member does, by T075
       of docs/audit/tests-findings.md. The body of the class reaches its
       own outside a function too: in the type and the value of a
       constant and in the default of a field. */
    if (t->kind == TYPE_CLASS && !member_visible(c, t, m) &&
        !(sema_checking_class(c) == NULL && c->ctx.within != NULL &&
          c->ctx.within->symbol != NULL &&
          c->ctx.within->symbol->type == sema_declaring_class(m))) {
        const struct type *owner = sema_declaring_class(m);
        sema_refuse_hidden(c, e->pos, name, m->vis,
                           owner != NULL ? owner : t);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a static field is a global of the class and not a
       constant. Its value is written into the data of the module and
       never folded into a use. The value is still evaluated here,
       because a global holds its bytes before the program runs. */
    if (m->kind == ITEM_CONST && !sema_const_symbol(c, m->symbol, e->pos)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m->is_static && m->atomic && !c->atomic_place) {
        sema_refuse_atomic(c, e->pos, name);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: `T.f` names the body of T. A body qualified by an
       interface is reached through the table of its sub-object instead,
       as a call on the class reaches it. A class of a library file has
       no item that owns its members, so the level is found on the
       chain. */
    if (refuse_abstract_call(c, e->pos, t, m)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (c->callee != e && refuse_generic_member(c, e, m)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m->kind == ITEM_FN && c->callee != e &&
        refuse_own_member(c, e, t, m)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (m->kind == ITEM_FN && types_member_level(t, m) != NULL &&
        types_body_table(types_member_level(t, m), m) == BODY_INTERFACE) {
        e->as.field.through = table_sub_object(t, m);
    }
    e->symbol = m->symbol;
    if (m->runtime != NULL && sema_name_is(&m->name, ROOT_DESERIALIZE) &&
        m->symbol->type != NULL) {
        struct type *fn = sema_deserialize_type(c, e->pos, m->symbol->type);
        return fn != NULL ? fn : sema_builtin(c, TYPE_ERROR);
    }
    /* A constant and a static field of a copy have the type of the
       generic's with the arguments in place, `?*int` of `Box<int>` for
       `?*T`. */
    if (m->kind == ITEM_CONST && m->symbol->type != NULL) {
        return sema_member_type_in(c, m->symbol->type, m->owner, t);
    }
    /* So has a function of a copy without type parameters of its own,
       `fn(*Wrap<i16>) -> i16` of `Wrap<i16>.f`, by T419 of
       docs/audit/tests-findings.md. */
    if (m->kind == ITEM_FN && m->type_param_count == 0 &&
        m->symbol->type != NULL) {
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
            /* `Result<int, str>.Missing` names a case of a copy. */
            struct type *t = sym->item != NULL && sym->item->kind == ITEM_TYPE
                                 ? sema_alias_type(c, sym)
                                 : sym->type;
            t = sema_generic_named(c, e->as.field.base, t,
                                   &e->as.field.base->as.name, NULL);
            *member = sema_is_error(t) ? t : check_type_member(c, e, t);
            return true;
        }
        /* The root reaches its namespace by its name as it does as a
           type, for `Object.deserialize`. */
        if (sym == NULL &&
            sema_name_is(&e->as.field.base->as.name, LANG_OBJECT)) {
            *member = check_type_member(c, e, types_object(c->types));
            return true;
        }
    }
    /* A type of another module reaches its namespace as well, so
       `m.Kind.Round` and `m.T.f` read like the unqualified forms. */
    if (e->as.field.base->kind == EXPR_FIELD) {
        const struct symbol *outer = sema_qualifier(c, e->as.field.base);
        struct symbol *sym =
            outer != NULL
                ? sema_library_item(c, outer->home,
                                    &e->as.field.base->as.field.name)
                : NULL;
        /* `m.Result<int, str>.Missing` names a case of a copy, as the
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

/* A name on a value of the struct s that no field of s holds: a name a
   field of s promotes, a bound function, or a refusal. base is the type
   of the value, s itself or a pointer to it. */
static struct type *check_member_name(struct checker *c, struct expr *e,
                                      struct type *base, struct type *s)
{
    struct name *name = &e->as.field.name;
    const struct item *m = reached_member(s, name);
    bool ambiguous = false;
    const struct struct_field *through;

    if (ambiguous_member(c, e->pos, s, name, "the name")) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A function of the chain wins over a name that a field
       promotes, as a call finds it. One without an entry of
       the primary table is bound through its sub-object. */
    through = m != NULL && m->kind == ITEM_FN
                  ? NULL
                  : promoting_field(c, s, name, &ambiguous);
    if (ambiguous) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (through == NULL &&
        (base->kind == TYPE_POINTER ||
         names_sub_object(e->as.field.base))) {
        through = table_sub_object(s, m);
    }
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
    /* DESIGN: a public function named on a value and not
       called is a bound function. It holds the object and the
       entry of its table. Its type is the signature without
       `self`, and calling it needs no receiver. */
    if (m != NULL && m->kind == ITEM_FN && m->pub &&
        m->symbol != NULL && m->symbol->type != NULL &&
        m->symbol->type->kind == TYPE_FN &&
        m->symbol->type->param_count > 0) {
        if (c->callee != e && refuse_generic_member(c, e, m)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        if (c->callee != e && refuse_own_member(c, e, s, m)) {
            return sema_builtin(c, TYPE_ERROR);
        }
        e->symbol = m->symbol;
        return types_bound_of(
            c->types,
            sema_member_type(c, m->symbol->type, s));
    }
    /* A function that is not public is no bound function. Outside its
       level it is hidden, as a call of it is, and inside the message
       names the rule, by T280 of docs/audit/tests-findings.md. */
    if (m != NULL && m->kind == ITEM_FN && !m->pub) {
        const struct type *owner = sema_declaring_class(m);
        if (!member_visible(c, s, m)) {
            sema_refuse_hidden(c, e->pos, name, m->vis,
                               owner != NULL ? owner : s);
        } else {
            sema_error_at(c, e->pos, "a bound function takes a public "
                          "function, and `%.*s` is %s `%s`",
                          (int)name->length, name->text,
                          m->vis == VIS_PROTECTED ? "protected in"
                                                  : "private to",
                          sema_tn(owner != NULL ? owner : s));
        }
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a constant of a body is reached as `T.N`, never
       through a value, so a constant is never mistaken for a
       field. */
    if (m != NULL && m->kind == ITEM_CONST) {
        sema_error_at(c, e->pos,
                      "`%.*s` is a %s of `%s`, reached as "
                      "`%s.%.*s`", (int)name->length, name->text,
                      m->is_static ? "static field" : "constant",
                      sema_tn(s),
                      sema_tn(s), (int)name->length, name->text);
        return sema_builtin(c, TYPE_ERROR);
    }
    refuse_field(c, e, s, name);
    return sema_builtin(c, TYPE_ERROR);
}

/* A name on a value of the struct, class, tuple or variant s. base is
   the type of the value, s itself or a pointer to it. */
static struct type *check_struct_field(struct checker *c, struct expr *e,
                                       struct type *base, struct type *s)
{
    struct name *name = &e->as.field.name;
    const struct struct_field *f;

    /* DESIGN: a variant gives its tag as a field, and `switch` alone
       reads the fields of its cases. The union `u` is the header's,
       and no program names it. */
    if (s->kind == TYPE_VARIANT && !sema_name_is(name, VARIANT_TAG)) {
        sema_error_at(c, e->pos, "a variant has the field `tag` alone, and "
                      "`switch` reads the fields of its cases");
        return sema_builtin(c, TYPE_ERROR);
    }
    if (types_is_match(s) && types_find_field(s, name) == NULL) {
        return sema_match_field(c, e, s);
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
        return check_member_name(c, e, base, s);
    }
    /* A field the checker wrote to reach a base or a promoted name
       carries no level of its own. */
    if (!e->as.field.promoted && !field_visible(c, s, f)) {
        sema_refuse_hidden(c, e->pos, name, f->vis, s);
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: an atomic field is read and written by its own calls
       alone, so that every access is one operation of the memory
       model. A mention of it anywhere else is refused. */
    if (f->atomic && !c->atomic_place) {
        sema_refuse_atomic(c, e->pos, name);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!sema_check_reach(c, e, f)) {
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
        struct type *ptr = types_pointer_nullable(c->types, base->element);
        return base->lent ? types_lent(c->types, ptr) : ptr;
    }
    if (e->as.field.element) {
        sema_error_at(c, e->pos, "`%s` is not a tuple, so it has no element "
                      "`%.*s`", sema_tn(base), (int)name->length - 1,
                      name->text + 1);
        return sema_builtin(c, TYPE_ERROR);
    }
    refuse_field(c, e, base, name);
    return sema_builtin(c, TYPE_ERROR);
}

struct type *sema_check_field(struct checker *c, struct expr *e)
{
    const struct symbol *module = sema_qualifier(c, e);
    const struct expr *saved_base;
    struct type *base;
    struct name *name = &e->as.field.name;
    struct type *s;
    const struct struct_field *f;

    /* A base the caller checked is not read again, which would repeat
       its effects, the move of an `own` argument among them. */
    if (e->as.field.checked) {
        base = e->as.field.base->type;
    } else if (module != NULL) {
        return check_qualified(c, e, module, false);
    } else if (type_namespace(c, e, &base)) {
        return base;
    } else {
        saved_base = c->field_base;
        c->field_base = e->as.field.base;
        base = sema_check_expr(c, e->as.field.base, NULL);
        c->field_base = saved_base;
    }
    if (sema_is_error(base)) {
        return base;
    }
    base = sema_usable_pointer(c, e->as.field.base, base);
    if (types_is_flags(base) && e->as.field.base->kind == EXPR_NAME &&
        e->as.field.base->symbol != NULL &&
        (f = types_find_field(base, name)) != NULL) {
        e->as.field.base->symbol->flags_read |=
            (uint8_t)(1u << (f - base->fields));
    }
    if ((s = sema_struct_of(base)) != NULL) {
        return check_struct_field(c, e, base, s);
    }
    return check_builtin_field(c, e, base);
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
            t->fields[i].form == FIELD_TABLE || t->fields[i].hidden) {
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
   private or protected field then takes its default, so the value is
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
            sema_refuse_hidden(c, inits[i].pos, &inits[i].name, f->vis,
                               f->home);
            ok = false;
        }
        /* DESIGN: the provider of an interface fills an `inject` field,
           so a literal that names it would be overwritten. */
        if (f->injected) {
            sema_error_at(c, inits[i].pos,
                          "`%.*s` is `inject`, and its provider "
                          "fills it", (int)inits[i].name.length,
                          inits[i].name.text);
            ok = false;
        }
        if (!sema_require(c, inits[i].value,
                          given != NULL && given[i] != NULL
                              ? given[i]
                              : sema_check_kept(c, inits[i].value, f->type,
                                                true),
                          f->type)) {
            ok = false;
        } else if (sema_bitfield_constant(c, inits[i].value, f)) {
            ok = false;
        } else if (sema_literal_moves(inits[i].value)) {
            sema_refuse_lock_copy(c, inits[i].value, f->type);
        } else {
            sema_refuse_owned_copy(c, inits[i].value, f->type);
            sema_refuse_own_field_copy(c, f, inits[i].value, NULL);
        }
    }
    for (i = 0; i < count; i++) {
        sema_move_into_literal(c, inits[i].value, type_name);
    }
    if (!ok || skip_missing) {
        return ok;
    }
    for (j = 0; j < field_count; j++) {
        /* An interface sub-object is the compiler's field. It carries a
           table pointer that the literal never writes, so a literal that
           leaves it out is complete. A field of the error type has had
           its message already. */
        if (types_field_is_unit_break(&fields[j]) ||
            fields[j].form == FIELD_IMPL || fields[j].injected ||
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
            !sema_field_takes_literal(&fields[j])) {
            sema_error_at(c, e->pos,
                          "the literal of `%s` misses the field `%.*s`",
                          type_name, (int)fields[j].name.length,
                          fields[j].name.text);
            return false;
        }
    }
    return true;
}
