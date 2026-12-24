/* The compiled copies of generics: clones the checked tree of a generic
   per use, checks again the nodes it left open, and rewrites the calls
   that name the copies. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* DESIGN: the compiled copies of generics. A generic is checked once,
   against its type parameters, and its checked tree keeps them open. A
   use with concrete arguments gets a copy, a clone of the tree of the
   generic. The clone has the arguments in place of the parameters in
   every type. Each local, parameter and anonymous function of the
   generic has one of its own there. The copy is an ordinary item of the
   module, so lowering and every pass after it see code that is not
   generic. A library file stores the same checked tree. A copy of a
   generic of another module is made the same way.

   Most of the tree reads the same for every argument. A few nodes mean
   what the type of the argument makes of them. They are an operator on
   a value of a type parameter, a `for` over one, `e[i]` on one, and a
   call of a function of an interface of its constraints. The copy hands
   each of those to the checker again, with its operands made and marked
   prechecked. The operator of an `int` is then the instruction, and that
   of a struct the call of its `operator fn`, as in code written by hand.
   A call of a generic names its copy. The checker recorded the arguments
   of that copy on the call, and the copy puts its own arguments into
   them.

   A copy of a generic struct or class is a type the checker
   built already. Here it gets an item of its own, whose functions are
   copies of those of the generic. It replaces the members of the type.
   The table, the descriptor and every call lowering writes from the type
   then reach the copy. The names carry the arguments, `max<int>` and
   `List<int>.push`. The symbol of a copy follows from the generic and its
   arguments alone. */

/* A copy of a generic function, by the generic and its arguments. */
struct fn_copy {
    const struct item *generic;
    struct type **args;
    size_t count;
    struct item *copy;
};

/* A function of a copy whose body is still to be made: the function of
   the generic it comes from and the arguments. */
struct work {
    const struct item *from;
    struct item *to;
    struct generic_map map;
    int depth;                      /* the copies made to reach it */
    struct pos asked;               /* see copy_at of struct checker */
};

struct copies {
    struct checker *c;
    struct fn_copy *fns;
    size_t fn_count;
    size_t fn_capacity;
    struct work *work;
    size_t work_count;
    size_t work_capacity;
    struct ptr_map generics;        /* a generic type to its item */
    struct ptr_map items;           /* a copy type to its item */
    struct item **added;
    size_t added_count;
    size_t added_capacity;
    int making;                     /* the depth of the body being made */
    bool failed;
};

/* The making of one copy, or the walk of code that is not generic, which
   rewrites its calls of generics in place. */
struct clone {
    struct copies *k;
    struct generic_map map;
    size_t map_capacity;
    /* A node of the generic and its copy. */
    struct ptr_map nodes;
    /* The walk changes code that is not generic in place. */
    bool fresh;
    /* The name being made is called. */
    bool callee;
    /* The generic the copy comes from. */
    const struct item *generic;
    /* That generic belongs to another module, whose source holds the
       positions of its body. */
    bool foreign;
};

/* Refuse a copy of the generic named name that this step of antic does
   not compile, once, with the form that stops it. */
static void copy_failed(struct clone *cl, struct pos pos,
                        const struct name *name, const char *form)
{
    struct copies *k = cl->k;

    if (k->failed) {
        return;
    }
    k->failed = true;
    if (name == NULL && cl->generic != NULL) {
        name = &cl->generic->name;
    }
    /* DESIGN: a position in the body of a generic of another module
       names a line of a source the message would not name, so the
       message stands where the module asked for the copy, by T095. */
    if (cl->foreign) {
        pos = k->c->copy_at;
    }
    if (name != NULL) {
        sema_error_at(k->c, pos, "antic compiles no copy of `%.*s` yet, %s",
                      (int)name->length, name->text, form);
    } else {
        sema_error_at(k->c, pos, "antic compiles no copy here yet, %s", form);
    }
}

/* DESIGN: a copy of a class past TYPES_NEST_MAX levels or past
   COPY_COUNT_MAX copies is the error type, whose refusal
   sema_copy_named gave, and type_item makes no item of it. The copy of
   the call of name that names it then stops with no message of its own,
   so the program gets the one message of the limit. A copy that is no
   error type gets the message of copy_failed, so antic never stops
   without one. */
static void copy_refused(struct clone *cl, struct pos pos,
                         const struct name *name, const struct type *copy)
{
    if (copy != NULL && copy->kind == TYPE_ERROR) {
        cl->k->failed = true;
        return;
    }
    copy_failed(cl, pos, name, "since its class has no copy");
}

/* Types */

static struct type *ty(struct clone *cl, struct type *t, struct pos pos)
{
    struct type *r;

    if (t == NULL || (cl->map.count == 0 && cl->map.from == NULL)) {
        return t;
    }
    r = sema_subst(cl->k->c, t, &cl->map);
    if (sema_has_params(r)) {
        copy_failed(cl, pos, NULL, "which names a type its arguments do not settle");
    }
    /* The body checked with its parameters takes any type argument of
       `anti.thread`, so each copy is held to the rule here. */
    if (r != t && !cl->k->failed &&
        sema_refuse_thread_copy(cl->k->c, cl->foreign ? cl->k->c->copy_at : pos,
                                r)) {
        cl->k->failed = true;
    }
    if (r != t && !cl->k->failed &&
        sema_refuse_json_copy(cl->k->c, cl->foreign ? cl->k->c->copy_at : pos,
                              r)) {
        cl->k->failed = true;
    }
    return r;
}

/* Refuse the literal e of a class whose copy t has a field without a
   default that e leaves out. */
static void refuse_missing(struct clone *cl, const struct expr *e,
                           const struct type *t)
{
    const struct struct_field *f =
        cl->fresh && !cl->k->failed
            ? sema_missing_field(t, e->as.struct_lit.fields,
                                 e->as.struct_lit.field_count)
            : NULL;

    if (f == NULL) {
        return;
    }
    cl->k->failed = true;
    sema_refuse_left_out(cl->k->c, cl->foreign ? cl->k->c->copy_at : e->pos,
                         sema_tn(t), f);
}

/* Add p, a parameter the checker made for the value a hook gives, with
   the type the copy found for it. */
static void map_add(struct clone *cl, struct type *p, struct type *arg)
{
    struct type **params;

    if (p == NULL || arg == NULL) {
        return;
    }
    if (cl->map.count + 1 >= cl->map_capacity) {
        size_t capacity = (cl->map.count + 1) * 2 + 8;
        struct type **args =
            types_alloc_array(cl->k->c->arena, capacity, sizeof *args);
        params = types_alloc_array(cl->k->c->arena, capacity, sizeof *params);
        if (cl->map.count > 0) {
            memcpy(params, cl->map.params, cl->map.count * sizeof *params);
            memcpy(args, cl->map.args, cl->map.count * sizeof *args);
        }
        cl->map.params = params;
        cl->map.args = args;
        cl->map_capacity = capacity;
    }
    /* The map shows its parameters as const to a substitution, and this
       clone owns the array, which the growth above allocated, so the
       write goes through a view without the const. */
    params = (struct type **)cl->map.params;
    params[cl->map.count] = p;
    cl->map.args[cl->map.count] = arg;
    cl->map.count++;
}

static struct type_expr *xt(struct clone *cl, struct type_expr *t)
{
    struct type_expr *n;
    size_t i;

    if (t == NULL || !cl->fresh) {
        return t;
    }
    n = arena_alloc(cl->k->c->arena, sizeof *n);
    *n = *t;
    n->type = ty(cl, t->type, t->pos);
    n->element = xt(cl, t->element);
    n->result = xt(cl, t->result);
    if (t->param_count > 0) {
        n->params = types_alloc_array(cl->k->c->arena, t->param_count,
                                      sizeof *n->params);
        for (i = 0; i < t->param_count; i++) {
            n->params[i] = xt(cl, t->params[i]);
        }
    }
    return n;
}

/* Symbols */

static struct symbol *xsym(struct clone *cl, struct symbol *s)
{
    struct symbol *n;

    if (s == NULL || !cl->fresh) {
        return s;
    }
    if (s->kind != SYMBOL_LOCAL && s->kind != SYMBOL_PARAM &&
        !(s->kind == SYMBOL_CONST && s->stmt != NULL)) {
        return s;
    }
    n = ptr_map_get(&cl->nodes, s);
    if (n != NULL) {
        return n;
    }
    n = arena_alloc(cl->k->c->arena, sizeof *n);
    *n = *s;
    n->ir = 0;
    ptr_map_put(&cl->nodes, s, n);
    n->type = ty(cl, s->type, s->pos);
    if (s->frame != NULL && ptr_map_get(&cl->nodes, s->frame) != NULL) {
        n->frame = ptr_map_get(&cl->nodes, s->frame);
    }
    if (s->kind == SYMBOL_CONST && s->value != NULL &&
        s->value->kind == CONST_SYMBOLIC) {
        struct const_value *v = arena_alloc(cl->k->c->arena, sizeof *v);
        *v = *s->value;
        v->type = ty(cl, s->value->type, s->pos);
        v->as.symbolic =
            sema_subst_symbolic(cl->k->c, s->value->as.symbolic, &cl->map);
        n->value = v;
    }
    return n;
}

/* Copies of generic functions and types */

static struct item *type_item(struct copies *k, struct type *copy);
static struct item *fn_copy(struct copies *k, const struct item *generic,
                            struct type **args, bool grows);

/* Where a refusal of the copies of the generic it stands: its first
   type parameter, or its name when it has none of its own. */
static struct pos generic_pos(const struct copies *k, const struct item *it)
{
    return sema_generic_pos(k->c, it->type_param_count > 0
                                      ? it->type_params[0].pos
                                      : it->name_pos);
}

/* Refuse the copies of generic once, for the reason why: "name ever
   deeper copies of it", "a name longer than" the bound, which a generic that
   grows gets the reason for, or the count. */
enum refusal {
    REFUSE_DEPTH, REFUSE_NAME, REFUSE_GROWING, REFUSE_COUNT, REFUSE_NEST
};

static void refuse(struct copies *k, const struct item *generic,
                   enum refusal why)
{
    const struct name *name = &generic->name;

    if (k->failed) {
        return;
    }
    k->failed = true;
    switch (why) {
    case REFUSE_DEPTH:
        sema_error_at(k->c, generic_pos(k, generic), "the copies of `%.*s` name "
                      "ever deeper copies of it", (int)name->length,
                      name->text);
        return;
    case REFUSE_NAME:
        sema_error_at(k->c, generic_pos(k, generic), "a copy of `%.*s` has a "
                      "name longer than %d bytes", (int)name->length,
                      name->text, COPY_NAME_MAX);
        return;
    case REFUSE_GROWING:
        sema_error_at(k->c, generic_pos(k, generic), "a copy of `%.*s` has a "
                      "name longer than %d bytes, since its copies name ever "
                      "deeper copies of it", (int)name->length, name->text,
                      COPY_NAME_MAX);
        return;
    case REFUSE_COUNT:
        sema_error_at(k->c, generic_pos(k, generic), "the module names more "
                      "than %d copies of generic functions", COPY_COUNT_MAX);
        return;
    case REFUSE_NEST:
        sema_refuse_deep(k->c, generic_pos(k, generic), name);
        return;
    }
}

/* Refuse a copy of generic whose arguments make a type of its signature
   or of its body too deep. */
static void refuse_nest(struct copies *k, const struct item *generic)
{
    if (k->c->types->deep) {
        refuse(k, generic, REFUSE_NEST);
    }
}

/* Whether no more copies are made. DESIGN: a copy of a type whose refusal was
   given ends the pass as well. The chain it stands in goes on to the bound of
   its depth, and each step makes every function of the class with a name of up
   to COPY_NAME_MAX bytes. */
static bool has_stopped(struct copies *k)
{
    if (k->c->copy_refused || k->c->copy_name_refused) {
        k->failed = true;
    }
    return k->failed;
}

/* DESIGN: a body of a copy may name a copy of another function, and
   `deep<T>` calling `deep<Tag<T>>` names new copies without end. A body
   made at the end of a chain of COPY_DEPTH_MAX copies is refused, as a
   chain of copies of types is, and so is a module that names more than
   COPY_COUNT_MAX copies of functions. */
static void add_work(struct copies *k, const struct item *from, struct item *to,
                     const struct generic_map *map)
{
    if (k->making >= COPY_DEPTH_MAX) {
        refuse(k, from, REFUSE_DEPTH);
        return;
    }
    k->work = alloc_grow(k->work, &k->work_capacity, k->work_count,
                         sizeof *k->work);
    k->work[k->work_count].from = from;
    k->work[k->work_count].to = to;
    k->work[k->work_count].map = *map;
    k->work[k->work_count].depth = k->making + 1;
    k->work[k->work_count].asked = k->c->copy_at;
    k->work_count++;
}

/* The name of the function name of the copy, `List<geo.Point>.push`,
   whose arguments carry their modules as its symbol does. A copy with a cut name
   is refused already, so that name does. */
static struct name symbol_name(struct copies *k, const struct type *copy,
                               const struct name *name)
{
    struct text out = {0};
    struct name made;
    char *text;

    if (copy->name.length > COPY_NAME_MAX) {
        text_append_bytes(&out, copy->name.text, copy->name.length);
    } else {
        types_symbol_name(&out, copy);
    }
    text_appendf(&out, ".%.*s", (int)name->length, name->text);
    text = arena_alloc(k->c->arena, out.length + 1);
    memcpy(text, text_cstr(&out), out.length + 1);
    text_free(&out);
    made.text = text;
    made.length = strlen(text);
    return made;
}

/* The module of a generic of a library, or NULL for a generic of the
   module. The functions and the data of its copies carry its path. */
static const char *generic_home(const struct item *generic)
{
    const struct symbol *sym = generic->symbol;

    return sym != NULL && sym->home != NULL ? sym->home->module : NULL;
}

/* The copy of the function member of a generic, as a member of the copy
   item owner of the type copy. Its body is made later. */
static struct item *member_copy(struct copies *k, struct item *owner,
                                struct type *copy, struct item *member)
{
    struct item *n = arena_alloc(k->c->arena, sizeof *n);
    struct symbol *sym = arena_alloc(k->c->arena, sizeof *sym);
    struct generic_map map = sema_copy_map(copy);

    *n = *member;
    *sym = *member->symbol;
    sym->ir = 0;
    sym->item = n;
    sym->type = sema_subst(k->c, member->symbol->type, &map);
    sym->home = NULL;
    n->symbol = sym;
    n->owner = owner;
    n->home_module = owner->home_module;
    n->pub = member->pub;
    n->exported = false;
    sym->exported = false;
    sym->name = symbol_name(k, copy, &member->name);
    if (member->body != NULL) {
        n->body = NULL;
        add_work(k, member, n, &map);
    }
    return n;
}

/* DESIGN: a constant of a generic class belongs to the copy, as its functions
   do, by T072 of docs/audit/tests-findings.md. The copy of `Box<u8>` computes
   `size_of(T)` with `u8`. */
static struct item *member_const_copy(struct copies *k, struct item *owner,
                                      struct type *copy, struct item *member)
{
    struct item *n = arena_alloc(k->c->arena, sizeof *n);
    struct symbol *sym = arena_alloc(k->c->arena, sizeof *sym);
    struct generic_map map = sema_copy_map(copy);

    sema_const_symbol(k->c, member->symbol, member->name_pos);
    *n = *member;
    *sym = *member->symbol;
    sym->ir = 0;
    sym->item = n;
    sym->type = sema_subst(k->c, member->symbol->type, &map);
    sym->value = sema_subst_const(k->c, member->symbol->value, &map);
    sym->home = NULL;
    sym->name = symbol_name(k, copy, &member->name);
    n->symbol = sym;
    n->owner = owner;
    n->home_module = owner->home_module;
    return n;
}

/* The item of the concrete copy of a generic struct or class,
   made on its first use. */
static struct item *type_item(struct copies *k, struct type *copy)
{
    struct item *made = ptr_map_get(&k->items, copy);
    struct item *generic;
    struct item **members;
    struct item **fns;
    struct symbol *sym;
    struct pos at = k->c->copy_at;
    size_t count;
    size_t i;

    if (made != NULL) {
        return made;
    }
    generic = ptr_map_get(&k->generics, copy->generic);
    if (generic == NULL) {
        return NULL;
    }
    if (copy->asked.line > 0) {
        k->c->copy_at = copy->asked;
    }
    made = arena_alloc(k->c->arena, sizeof *made);
    *made = *generic;
    ptr_map_put(&k->items, copy, made);
    sym = arena_alloc(k->c->arena, sizeof *sym);
    *sym = *generic->symbol;
    sym->ir = 0;
    sym->item = made;
    sym->name = copy->name;
    sym->type = copy;
    sym->home = NULL;
    made->symbol = sym;
    made->name = copy->name;
    made->home_module = generic_home(generic);
    made->copied_from = generic;
    made->type_params = NULL;
    made->type_param_count = 0;
    /* A copy stands in no interface: each module that uses the generic
       makes its own, and C sees none. */
    made->pub = false;
    made->vis = VIS_PRIVATE;
    made->exported = false;
    count = copy->member_count;
    members = types_alloc_array(k->c->arena, count + 1, sizeof *members);
    fns = types_alloc_array(k->c->arena, count + 1, sizeof *fns);
    made->members = fns;
    made->member_count = 0;
    for (i = 0; i < count; i++) {
        struct item *m = copy->generic->members[i];
        if (has_stopped(k)) {
            members[i] = m;
            continue;
        }
        if (m->kind == ITEM_CONST && m->symbol != NULL) {
            members[i] = member_const_copy(k, made, copy, m);
            continue;
        }
        if (m->kind != ITEM_FN || m->symbol == NULL ||
            m->type_param_count > 0) {
            members[i] = m;
            continue;
        }
        members[i] = member_copy(k, made, copy, m);
        fns[made->member_count++] = members[i];
    }
    copy->members = members;
    refuse_nest(k, generic);
    k->added = alloc_grow(k->added, &k->added_capacity, k->added_count,
                          sizeof *k->added);
    k->added[k->added_count++] = made;
    k->c->copy_at = at;
    return made;
}

/* The name of a copy of the function generic, `max<int>`, with the
   modules of its arguments as the name of a copied type has them. A long
   name is cut as that of a type is, and copy_function refuses it. */
static struct name copy_name(struct copies *k, const struct name *generic,
                             struct type *const *args, size_t count)
{
    struct text out = {0};
    bool cut;

    text_appendf(&out, "%.*s", (int)generic->length, generic->text);
    types_copy_args(&out, args, count, true, COPY_NAME_MAX);
    return sema_copy_name(k->c, &out, &cut);
}

/* The copy of the function generic with the arguments of map, made once.
   name is the name of its symbol. */
static struct item *copy_function(struct copies *k, const struct item *generic,
                                  const struct generic_map *map,
                                  struct name name, bool grows)
{
    size_t count = map->count;
    struct item *n;
    struct symbol *sym;
    size_t i;
    size_t j;

    for (i = 0; i < k->fn_count; i++) {
        bool same = k->fns[i].generic == generic && k->fns[i].count == count;
        for (j = 0; same && j < count; j++) {
            same = k->fns[i].args[j] == map->args[j];
        }
        if (same) {
            return k->fns[i].copy;
        }
    }
    if (k->fn_count >= COPY_COUNT_MAX) {
        refuse(k, generic, REFUSE_COUNT);
    }
    if (name.length > COPY_NAME_MAX) {
        refuse(k, generic, grows ? REFUSE_GROWING : REFUSE_NAME);
    }
    n = arena_alloc(k->c->arena, sizeof *n);
    *n = *generic;
    sym = arena_alloc(k->c->arena, sizeof *sym);
    *sym = *generic->symbol;
    sym->ir = 0;
    sym->item = n;
    sym->name = name;
    sym->type = sema_subst(k->c, generic->symbol->type, map);
    refuse_nest(k, generic);
    sym->home = NULL;
    n->symbol = sym;
    n->name = name;
    n->type_params = NULL;
    n->type_param_count = 0;
    n->pub = false;
    n->exported = false;
    n->body = NULL;
    n->home_module = generic_home(generic);
    n->vis = VIS_PRIVATE;
    n->copied_from = generic;
    k->fns = alloc_grow(k->fns, &k->fn_capacity, k->fn_count, sizeof *k->fns);
    k->fns[k->fn_count].generic = generic;
    k->fns[k->fn_count].args = map->args;
    k->fns[k->fn_count].count = count;
    k->fns[k->fn_count].copy = n;
    k->fn_count++;
    k->added = alloc_grow(k->added, &k->added_capacity, k->added_count,
                          sizeof *k->added);
    k->added[k->added_count++] = n;
    if (!k->failed) {
        add_work(k, generic, n, map);
    }
    return n;
}

static struct item *fn_copy(struct copies *k, const struct item *generic,
                            struct type **args, bool grows)
{
    size_t count = generic->type_param_count;
    struct generic_map map;
    struct type **params;
    size_t i;

    params = types_alloc_array(k->c->arena, count + 1, sizeof *params);
    for (i = 0; i < count; i++) {
        params[i] = generic->type_params[i].type;
    }
    memset(&map, 0, sizeof map);
    map.types = k->c->types;
    map.params = params;
    map.args = args;
    map.count = count;
    return copy_function(k, generic, &map,
                         copy_name(k, &generic->name, args, count), grows);
}

/* The function of a copy that a call reaches without the arguments of
   its class: the `construct` a literal runs. The object it builds, or
   the receiver it passes, names the copy. */
static struct symbol *member_of_receiver(struct clone *cl, const struct expr *e,
                                         const struct item *it)
{
    struct type *g = it->owner->symbol->type;
    struct type *built = ty(cl, e->as.call.builds, e->pos);
    struct type *copy;
    struct item *made;
    size_t i;

    if (built != NULL && built->kind == TYPE_ERROR) {
        copy_refused(cl, e->pos, &it->name, built);
        return NULL;
    }
    copy = sema_copy_in_chain(built, g);
    if ((copy == NULL || copy == g) && e->as.call.arg_count > 0) {
        struct type *receiver = ty(cl, e->as.call.args[0]->type, e->pos);
        if (receiver != NULL && receiver->kind == TYPE_ERROR) {
            copy_refused(cl, e->pos, &it->name, receiver);
            return NULL;
        }
        copy = sema_copy_in_chain(receiver, g);
    }
    made = copy != NULL && !sema_has_params(copy)
               ? type_item(cl->k, copy)
               : NULL;
    for (i = 0; made != NULL && i < g->member_count; i++) {
        if (g->members[i] == it) {
            return copy->members[i]->symbol;
        }
    }
    copy_failed(cl, e->pos, &it->name, "since the call names no copy of it");
    return NULL;
}

/* The symbol of the copy that the call e of the generic function sym
   reaches, from the arguments the checker recorded on e. NULL when sym
   is no generic. */
static struct symbol *callee_copy(struct clone *cl, const struct expr *e,
                                  struct symbol *sym)
{
    struct copies *k = cl->k;
    const struct item *it = sym != NULL ? sym->item : NULL;
    const struct item *owner = it != NULL ? it->owner : NULL;
    struct type **args;
    struct pos asked;
    size_t count = e->as.call.copy_count;
    bool grows = false;
    size_t i;

    if (it == NULL || sym->kind != SYMBOL_FN ||
        (it->type_param_count == 0 &&
         (owner == NULL || owner->type_param_count == 0))) {
        return NULL;
    }
    /* The walk went into the arguments first, and the call asks. */
    if (!cl->fresh) {
        k->c->copy_at = e->pos;
    }
    if (count == 0 && owner != NULL && owner->type_param_count > 0) {
        return member_of_receiver(cl, e, it);
    }
    if (count == 0) {
        copy_failed(cl, e->pos, &sym->name, "since the call names no copy of it");
        return NULL;
    }
    args = types_alloc_array(k->c->arena, count + 1, sizeof *args);
    for (i = 0; i < count; i++) {
        args[i] = ty(cl, e->as.call.copy_args[i], e->pos);
        grows = grows || (cl->generic == it && i < it->type_param_count &&
                          sema_grows(e->as.call.copy_args[i],
                                     it->type_params[i].type));
        if (args[i] != NULL && sema_has_params(args[i])) {
            copy_failed(cl, e->pos, &sym->name,
                        "since the call names no copy of it");
            return NULL;
        }
    }
    asked = cl->foreign ? k->c->copy_at : e->pos;
    if (!sema_thread_copy(k->c, sym, args, asked, asked)) {
        k->failed = true;
        return NULL;
    }
    if (owner != NULL && owner->type_param_count > 0) {
        struct type *g = owner->symbol->type;
        struct type *copy = sema_copy_named(k->c, g, args);
        if (type_item(k, copy) == NULL) {
            copy_refused(cl, e->pos, &sym->name, copy);
            return NULL;
        }
        for (i = 0; i < g->member_count; i++) {
            if (g->members[i] == it) {
                return copy->members[i]->symbol;
            }
        }
        copy_failed(cl, e->pos, &sym->name,
                    "since the copy of its class lacks it");
        return NULL;
    }
    return fn_copy(k, it, args, grows)->symbol;
}

/* Whether the callee of a call names its function directly: a name, or
   `T.f` for a function of the body of a type, which takes no `self`. */
static bool direct_callee(const struct expr *callee)
{
    return callee->kind == EXPR_NAME ||
           (callee->kind == EXPR_FIELD && callee->symbol != NULL &&
            callee->symbol->kind == SYMBOL_FN);
}

/* Whether sym names a generic function or a function of a generic type,
   which no copy may reach but through a call. */
static bool names_generic(const struct symbol *sym)
{
    const struct item *it = sym != NULL ? sym->item : NULL;

    return it != NULL && (sym->kind == SYMBOL_FN) &&
           (it->type_param_count > 0 ||
            (it->owner != NULL && it->owner->type_param_count > 0));
}

/* The member of the copy that e names, where sym is that member of a generic
   class: a constant, or a function named through `T.f` or a value, called or
   not. type is the class e reaches it through, or NULL for a name in the body
   of the class. sym itself where the class is still generic. */
static struct symbol *member_of_copy(struct clone *cl, struct symbol *sym,
                                     struct type *type, struct pos pos)
{
    const struct item *it = sym != NULL ? sym->item : NULL;
    const struct item *owner = it != NULL ? it->owner : NULL;
    struct type *g;
    struct type *copy;
    size_t i;

    if (it == NULL || owner == NULL || owner->type_param_count == 0 ||
        owner->symbol == NULL) {
        return sym;
    }
    if (it->kind != ITEM_CONST &&
        (it->kind != ITEM_FN || sym->kind != SYMBOL_FN || type == NULL)) {
        return sym;
    }
    g = owner->symbol->type;
    copy = sema_copy_in_chain(ty(cl, type != NULL ? type : g, pos), g);
    if (copy == NULL || copy == g || sema_has_params(copy) ||
        type_item(cl->k, copy) == NULL) {
        return sym;
    }
    for (i = 0; i < g->member_count; i++) {
        if (g->members[i] == it) {
            return copy->members[i]->symbol;
        }
    }
    return sym;
}

/* Trees */

static struct expr *xe(struct clone *cl, struct expr *e);
static struct stmt *xs(struct clone *cl, struct stmt *s);
static struct block *xb(struct clone *cl, struct block *b);
static struct item *xi(struct clone *cl, struct item *it);

static struct expr **xlist(struct clone *cl, struct expr **list, size_t count)
{
    struct expr **n = list;
    size_t i;

    if (list == NULL) {
        return NULL;
    }
    if (cl->fresh) {
        n = types_alloc_array(cl->k->c->arena, count + 1, sizeof *n);
    }
    for (i = 0; i < count; i++) {
        n[i] = xe(cl, list[i]);
    }
    return n;
}

static struct field_init *xinits(struct clone *cl, struct field_init *list,
                                 size_t count)
{
    struct field_init *n = list;
    size_t i;

    if (list == NULL) {
        return NULL;
    }
    if (cl->fresh) {
        n = types_alloc_array(cl->k->c->arena, count + 1, sizeof *n);
        memcpy(n, list, count * sizeof *n);
    }
    for (i = 0; i < count; i++) {
        n[i].value = xe(cl, list[i].value);
    }
    return n;
}

static void xh(struct clone *cl, struct handler *n, const struct handler *h)
{
    n->body = xb(cl, h->body);
    n->symbol = xsym(cl, h->symbol);
}

static void xiter(struct clone *cl, struct iteration *n,
                  const struct iteration *it)
{
    n->cursor = xsym(cl, it->cursor);
    n->start = xe(cl, it->start);
    n->step = xe(cl, it->step);
    n->changed = xe(cl, it->changed);
    n->change_file = xe(cl, it->change_file);
    n->change_file_length = xe(cl, it->change_file_length);
    n->change_line = xe(cl, it->change_line);
}

static struct binding *xbind(struct clone *cl, struct binding *list,
                             size_t count)
{
    struct binding *n = list;
    size_t i;

    if (list == NULL) {
        return NULL;
    }
    if (cl->fresh) {
        n = types_alloc_array(cl->k->c->arena, count + 1, sizeof *n);
        memcpy(n, list, count * sizeof *n);
    }
    for (i = 0; i < count; i++) {
        n[i].symbol = xsym(cl, list[i].symbol);
    }
    return n;
}

/* The copy's calls of generics that the checker wrote into e when it
   read e again. Such a call names an `operator fn` or a hook of a
   copy. */
static void redirect(struct clone *cl, struct expr *e);

static void redirect_list(struct clone *cl, struct expr **list, size_t count)
{
    size_t i;

    for (i = 0; list != NULL && i < count; i++) {
        redirect(cl, list[i]);
    }
}

static void redirect(struct clone *cl, struct expr *e)
{
    struct symbol *copy;

    if (e == NULL || e->prechecked) {
        return;
    }
    switch (e->kind) {
    case EXPR_CALL:
        redirect(cl, e->as.call.callee);
        redirect_list(cl, e->as.call.args, e->as.call.arg_count);
        redirect_list(cl, e->as.call.hash_calls, e->as.call.hash_count);
        if (direct_callee(e->as.call.callee) &&
            (copy = callee_copy(cl, e, e->as.call.callee->symbol)) != NULL) {
            e->as.call.callee->symbol = copy;
        }
        break;
    case EXPR_UNARY:
        redirect(cl, e->as.unary.operand);
        break;
    case EXPR_BINARY:
        redirect(cl, e->as.binary.left);
        redirect(cl, e->as.binary.right);
        redirect_list(cl, e->as.binary.eq_calls, e->as.binary.eq_count);
        break;
    case EXPR_FIELD:
        redirect(cl, e->as.field.base);
        break;
    case EXPR_INDEX:
        redirect(cl, e->as.index.base);
        redirect(cl, e->as.index.index);
        break;
    default:
        break;
    }
}

/* Read e again, whose operands the copy has made, with the types of the
   arguments. */
static struct type *recheck(struct clone *cl, struct expr *e)
{
    struct type *t;

    e->type = NULL;
    t = sema_check_expr(cl->k->c, e, NULL);
    if (sema_is_error(t)) {
        cl->k->failed = true;
        return t;
    }
    redirect(cl, e);
    return t;
}

static void mark(struct expr *e)
{
    if (e != NULL) {
        e->prechecked = true;
    }
}

/* Read the open node n again over its operands a and b, which the copy
   made and which keep the types it gave them. b may be NULL. */
static struct type *reread(struct clone *cl, struct expr *n, struct expr *a,
                           struct expr *b)
{
    mark(a);
    mark(b);
    return recheck(cl, n);
}

static bool is_param(const struct type *t)
{
    return t != NULL && t->kind == TYPE_PARAM;
}

/* The type parameter a `for` walks, directly or through a pointer that
   cannot be `none`, or NULL. */
static struct type *walked_param(struct type *t)
{
    if (t != NULL && t->kind == TYPE_POINTER && !t->nullable) {
        t = t->element;
    }
    return is_param(t) ? t : NULL;
}

/* DESIGN: a copy calls a function of an interface constraint as a call
   on a value of the argument does, by `G-5` of docs/v2-spec.md. It names
   the function that the argument gives for the interface, and no pointer
   to the interface and no table of one stands between. `x.f()` on `x: T`
   passes `x` when T is a pointer and `&x` otherwise. Behind a pointer to a
   class the object may be of a class below, so that call goes through the
   table of its class, as `p.f()` does outside a generic. n is the call in
   the copy, whose arguments are made, and e the one of the generic. */
static void constraint_call(struct clone *cl, struct expr *n,
                            const struct expr *e)
{
    struct checker *c = cl->k->c;
    struct expr *value = n->as.call.args[0];
    struct type *got = ty(cl, e->as.call.args[0]->param_type, e->pos);
    struct item f = {0};
    struct expr *callee;
    const struct item *m;
    const struct type *level;
    struct type *s;

    value->type = got;
    n->as.call.dispatch = NULL;
    if (got == NULL || sema_is_error(got)) {
        return;
    }
    /* `x: *T` whose `T` is a pointer holds a pointer to one. */
    while (got->kind == TYPE_POINTER && got->element->kind == TYPE_POINTER) {
        struct expr *inner = sema_new_node(c, EXPR_UNARY, value->pos);
        inner->as.unary.op = TOKEN_STAR;
        inner->as.unary.operand = value;
        inner->type = got->element;
        got = inner->type;
        value = inner;
        n->as.call.args[0] = value;
    }
    s = got->kind == TYPE_POINTER ? got->element : got;
    f.name = e->as.call.entry;
    m = sema_implementation(s, &f);
    level = m != NULL ? types_member_level(s, m) : NULL;
    if (level != NULL && level->generic != NULL) {
        type_item(cl->k, (struct type *)level);
        m = sema_implementation(s, &f);
    }
    if (level == NULL || m == NULL) {
        copy_failed(cl, e->pos, &f.name, "since its receiver has none");
        return;
    }
    callee = sema_new_node(c, EXPR_NAME, n->as.call.callee->pos);
    callee->as.name = m->symbol->name;
    callee->symbol = m->symbol;
    callee->type = sema_member_type_in(c, m->symbol->type, m->owner, s);
    n->as.call.callee = callee;
    if (got->kind == TYPE_POINTER) {
        n->as.call.dispatch = s->kind == TYPE_CLASS ? s : NULL;
    } else {
        struct expr *at = sema_new_node(c, EXPR_UNARY, value->pos);
        at->as.unary.op = TOKEN_AMP;
        at->as.unary.operand = value;
        at->type = types_pointer(c->types, got);
        sema_mark_address_taken(value);
        got = at->type;
        n->as.call.args[0] = at;
    }
    if (!sema_require(c, n->as.call.args[0], got, callee->type->params[0])) {
        cl->k->failed = true;
    }
}

/* DESIGN: `alloc T()` of a type parameter is the literal e marked `called`
   in the generic. The copy n is the call of the `construct` that the class
   of the argument declares. sema_run_placing refused every argument whose
   `construct` takes a parameter, and one without any. */
static void call_construct(struct clone *cl, struct expr *n,
                           const struct expr *e)
{
    static const struct name construct_name = {"construct", 9};
    struct checker *c = cl->k->c;
    struct type *t = n->type;
    struct expr *callee;
    struct symbol *made = NULL;
    size_t i;

    if (t == NULL || t->kind == TYPE_PARAM) {
        return;
    }
    if (t->generic != NULL) {
        type_item(cl->k, t);
    }
    for (i = 0; i < t->member_count; i++) {
        if (t->members[i]->kind == ITEM_FN &&
            types_same_name(&t->members[i]->name, &construct_name)) {
            made = t->members[i]->symbol;
        }
    }
    if (made == NULL) {
        copy_failed(cl, e->pos, &construct_name, "since its class has none");
        return;
    }
    callee = sema_new_node(c, EXPR_NAME, e->pos);
    callee->as.name = construct_name;
    callee->symbol = made;
    callee->type = sema_member_type(c, made->type, t);
    n->kind = EXPR_CALL;
    memset(&n->as.call, 0, sizeof n->as.call);
    n->as.call.callee = callee;
    n->as.call.builds = t;
    n->as.call.on_heap = true;
    n->type = types_pointer(c->types, t);
}

/* Whether e means what the argument of a type parameter makes of it. An
   operator and `e[i]` on a value of one do, and so does `x.hash()` on a
   value of a type that names one. */
static bool open_node(const struct expr *e)
{
    switch (e->kind) {
    case EXPR_CALL:
        return sema_is_hash_call(e) &&
               sema_has_params(e->as.call.callee->as.field.base->type);
    case EXPR_UNARY:
        return is_param(e->as.unary.operand->type) &&
               e->as.unary.op == TOKEN_MINUS;
    case EXPR_BINARY:
        return is_param(e->as.binary.left->type) ||
               is_param(e->as.binary.right->type) ||
               (e->as.binary.equals &&
                sema_has_params(e->as.binary.left->type));
    case EXPR_INDEX:
        return is_param(e->as.index.base->type);
    default:
        return false;
    }
}

/* The call e in its copy n: the callee, the arguments, the receiver of
   a function of an interface and the default hash. */
static void xcall(struct clone *cl, struct expr *n, const struct expr *e)
{
    struct symbol *copy;
    bool constraint = cl->fresh && e->as.call.arg_count > 0 &&
                      e->as.call.args[0]->param_type != NULL;

    cl->callee = e->as.call.callee->kind == EXPR_NAME;
    n->as.call.callee = xe(cl, e->as.call.callee);
    cl->callee = false;
    n->as.call.args = xlist(cl, e->as.call.args, e->as.call.arg_count);
    n->as.call.dispatch =
        ty(cl, e->as.call.dispatch, e->pos);
    xh(cl, &n->as.call.handler, &e->as.call.handler);
    n->as.call.out = e->as.call.out == e ? n : xe(cl, e->as.call.out);
    n->as.call.builds = ty(cl, e->as.call.builds, e->pos);
    if (constraint) {
        constraint_call(cl, n, e);
    } else if (direct_callee(n->as.call.callee) &&
               (copy = callee_copy(cl, e, n->as.call.callee->symbol)) !=
                   NULL) {
        n->as.call.callee->symbol = copy;
    }
    if (cl->fresh) {
        n->as.call.copy_args = NULL;
        n->as.call.copy_count = 0;
    }
    /* The default hash of a type that names a parameter is read
       again, and finds the functions of the types of the argument. */
    if (cl->fresh && open_node(e)) {
        n->as.call.hashes = false;
        n->as.call.hash_calls = NULL;
        n->as.call.hash_count = 0;
        /* DESIGN: a pointer in the place of `T` hashes by its address, by
           `T-17` of docs/v2-spec.md, as `==` on it compares. The call
           read again would reach the `hash` of what it points at. */
        if (is_param(e->as.call.callee->as.field.base->type) &&
            n->as.call.callee->as.field.base->type->kind == TYPE_POINTER) {
            n->as.call.hashes = true;
            n->type = sema_builtin(cl->k->c, TYPE_U64);
            return;
        }
        /* The hash of a `T` stays the hash, whatever function of the name
           the type of the argument declares. */
        n->as.call.hashes = is_param(e->as.call.callee->as.field.base->type);
        reread(cl, n, n->as.call.callee->as.field.base, NULL);
    } else {
        n->as.call.hash_calls =
            xlist(cl, e->as.call.hash_calls, e->as.call.hash_count);
    }
}

/* The parts of the text f"..." e in its copy n. */
static void xformat(struct clone *cl, struct expr *n, const struct expr *e)
{
    size_t i;

    if (cl->fresh) {
        n->as.format.parts = types_alloc_array(
            cl->k->c->arena, e->as.format.count + 1,
            sizeof *n->as.format.parts);
        memcpy(n->as.format.parts, e->as.format.parts,
               e->as.format.count * sizeof *n->as.format.parts);
    }
    for (i = 0; i < e->as.format.count; i++) {
        const struct format_part *p = &e->as.format.parts[i];
        n->as.format.parts[i].value = xe(cl, p->value);
        n->as.format.parts[i].bound = xsym(cl, p->bound);
        n->as.format.parts[i].text_call = xe(cl, p->text_call);
        n->as.format.parts[i].value_call = xe(cl, p->value_call);
        if (cl->fresh && sema_format_open(p)) {
            if (sema_format_close(cl->k->c, &n->as.format.parts[i])) {
                redirect(cl, n->as.format.parts[i].value_call);
            } else {
                cl->k->failed = true;
            }
        }
    }
    n->as.format.closure = xe(cl, e->as.format.closure);
    n->as.format.text = xe(cl, e->as.format.text);
    n->as.format.writer = xe(cl, e->as.format.writer);
}

static struct expr *xe(struct clone *cl, struct expr *e)
{
    struct expr *n;

    if (e == NULL) {
        return NULL;
    }
    if (!cl->fresh) {
        cl->k->c->copy_at = e->pos;
    }
    if (cl->fresh) {
        n = ptr_map_get(&cl->nodes, e);
        if (n != NULL) {
            return n;
        }
        n = arena_alloc(cl->k->c->arena, sizeof *n);
        *n = *e;
        ptr_map_put(&cl->nodes, e, n);
    } else {
        n = e;
    }
    /* A node the copy reads again takes its type from that reading. */
    n->type = cl->fresh && open_node(e) ? NULL : ty(cl, e->type, e->pos);
    n->symbol = xsym(cl, e->symbol);
    n->to_optional = ty(cl, e->to_optional, e->pos);
    switch (e->kind) {
    case EXPR_NAME:
        n->symbol = member_of_copy(cl, n->symbol, NULL, e->pos);
        if (names_generic(n->symbol) && !cl->callee) {
            copy_failed(cl, e->pos, &n->symbol->name,
                        "since it is named as a value and not called");
        }
        break;
    case EXPR_UNARY:
        n->as.unary.operand = xe(cl, e->as.unary.operand);
        if (cl->fresh && open_node(e)) {
            reread(cl, n, n->as.unary.operand, NULL);
        }
        break;
    case EXPR_BINARY:
        n->as.binary.left = xe(cl, e->as.binary.left);
        n->as.binary.right = xe(cl, e->as.binary.right);
        /* The default `==` of a type that names a parameter is read
           again, and finds the functions of the types of the argument. */
        if (cl->fresh && open_node(e)) {
            n->as.binary.equals = false;
            n->as.binary.eq_calls = NULL;
            n->as.binary.eq_count = 0;
            reread(cl, n, n->as.binary.left, n->as.binary.right);
        } else {
            n->as.binary.eq_calls =
                xlist(cl, e->as.binary.eq_calls, e->as.binary.eq_count);
        }
        break;
    case EXPR_CAST:
        n->as.cast.operand = xe(cl, e->as.cast.operand);
        n->as.cast.type = xt(cl, e->as.cast.type);
        break;
    case EXPR_CALL:
        xcall(cl, n, e);
        break;
    case EXPR_INDEX:
        n->as.index.base = xe(cl, e->as.index.base);
        n->as.index.index = xe(cl, e->as.index.index);
        if (cl->fresh && open_node(e)) {
            map_add(cl, e->as.index.base->type->indexed,
                    reread(cl, n, n->as.index.base, n->as.index.index));
        }
        break;
    case EXPR_SLICE:
        n->as.slice.base = xe(cl, e->as.slice.base);
        n->as.slice.low = xe(cl, e->as.slice.low);
        n->as.slice.high = xe(cl, e->as.slice.high);
        break;
    case EXPR_FIELD:
        n->as.field.base = xe(cl, e->as.field.base);
        n->symbol = member_of_copy(cl, n->symbol, e->as.field.base->type,
                                   e->pos);
        break;
    case EXPR_STRUCT_LIT:
        n->as.struct_lit.fields = xinits(cl, e->as.struct_lit.fields,
                                         e->as.struct_lit.field_count);
        if (e->as.struct_lit.called) {
            call_construct(cl, n, e);
        } else {
            refuse_missing(cl, e, ty(cl, e->type, e->pos));
        }
        break;
    case EXPR_TUPLE:
        n->as.tuple.elements =
            xlist(cl, e->as.tuple.elements, e->as.tuple.count);
        break;
    case EXPR_SLICE_LIT:
        n->as.slice_lit.element = xt(cl, e->as.slice_lit.element);
        n->as.slice_lit.fields = xinits(cl, e->as.slice_lit.fields,
                                        e->as.slice_lit.field_count);
        break;
    case EXPR_ARRAY_LIT:
        n->as.array_lit.elements =
            xlist(cl, e->as.array_lit.elements, e->as.array_lit.count);
        break;
    case EXPR_ARRAY_REPEAT:
        n->as.array_repeat.value = xe(cl, e->as.array_repeat.value);
        n->as.array_repeat.count = xe(cl, e->as.array_repeat.count);
        break;
    case EXPR_ALLOC:
        n->as.alloc.type = xt(cl, e->as.alloc.type);
        n->as.alloc.count = xe(cl, e->as.alloc.count);
        n->as.alloc.value = xe(cl, e->as.alloc.value);
        break;
    case EXPR_DELETE:
        n->as.delete_operand = xe(cl, e->as.delete_operand);
        break;
    case EXPR_SIZE_OF:
        n->as.size_of = xt(cl, e->as.size_of);
        break;
    case EXPR_FORMAT:
        xformat(cl, n, e);
        break;
    case EXPR_FN:
        n->as.fn = xi(cl, e->as.fn);
        break;
    default:
        break;
    }
    return n;
}

/* The assignment s in its copy n. */
static void xassign(struct clone *cl, struct stmt *n, const struct stmt *s)
{
    struct expr *target = s->as.assign.target;

    if (target->kind == EXPR_INDEX && cl->fresh && open_node(target)) {
        /* `e[i] = v` writes through `set_index`, so the target is
           not read as `e[i]` is. */
        struct expr *t = arena_alloc(cl->k->c->arena, sizeof *t);
        *t = *target;
        t->type = NULL;
        t->as.index.base = xe(cl, target->as.index.base);
        t->as.index.index = xe(cl, target->as.index.index);
        n->as.assign.target = t;
    } else {
        n->as.assign.target = xe(cl, target);
    }
    n->as.assign.value = xe(cl, s->as.assign.value);
    if (target->kind == EXPR_INDEX && cl->fresh && open_node(target)) {
        struct expr *t = n->as.assign.target;
        mark(t->as.index.base);
        mark(t->as.index.index);
        mark(n->as.assign.value);
        if (sema_set_index(cl->k->c, n)) {
            if (n->kind == STMT_EXPR) {
                redirect(cl, n->as.expr);
            }
        } else {
            t->prechecked = false;
            recheck(cl, t);
        }
    }
}

/* The calls of the hooks of the walk it that the checker wrote when it
   read the loop again. */
static void redirect_iter(struct clone *cl, const struct iteration *it)
{
    redirect(cl, it->start);
    redirect(cl, it->step);
    redirect(cl, it->changed);
    redirect(cl, it->change_file);
    redirect(cl, it->change_file_length);
    redirect(cl, it->change_line);
}

/* The loop s in its copy n. A `for` over a value of a type parameter
   takes the element and the hooks of the argument. */
static void xfor(struct clone *cl, struct stmt *n, const struct stmt *s)
{
    struct expr *over = s->as.for_loop.over;

    n->as.for_loop.low = xe(cl, s->as.for_loop.low);
    n->as.for_loop.high = xe(cl, s->as.for_loop.high);
    n->as.for_loop.over = xe(cl, over);
    n->as.for_loop.step = xe(cl, s->as.for_loop.step);
    if (over != NULL && walked_param(over->type) != NULL && cl->fresh) {
        struct scope scope;
        struct type *element = NULL;
        struct type *t = n->as.for_loop.over->type;
        mark(n->as.for_loop.over);
        memset(&n->as.for_loop.hooks, 0, sizeof n->as.for_loop.hooks);
        sema_enter_scope(cl->k->c, &scope);
        if (t->kind == TYPE_SLICE || t->kind == TYPE_ARRAY) {
            element = t->element;
        } else if (!sema_iterate(cl->k->c, n->as.for_loop.over, t,
                                 &n->as.for_loop.hooks, &element)) {
            cl->k->failed = true;
        }
        sema_leave_scope(cl->k->c, &scope);
        redirect_iter(cl, &n->as.for_loop.hooks);
        map_add(cl, walked_param(over->type)->walked, element);
    } else {
        xiter(cl, &n->as.for_loop.hooks, &s->as.for_loop.hooks);
    }
    n->as.for_loop.names =
        xbind(cl, s->as.for_loop.names, s->as.for_loop.name_count);
    n->as.for_loop.element = xsym(cl, s->as.for_loop.element);
    n->as.for_loop.body = xb(cl, s->as.for_loop.body);
}

/* The arms of a `switch`. */
static struct switch_arm *xarms(struct clone *cl, struct switch_arm *list,
                                size_t count)
{
    struct switch_arm *n = list;
    size_t i;

    if (cl->fresh) {
        n = types_alloc_array(cl->k->c->arena, count + 1, sizeof *n);
        memcpy(n, list, count * sizeof *n);
    }
    for (i = 0; i < count; i++) {
        const struct switch_arm *a = &list[i];
        n[i].values = xlist(cl, a->values, a->value_count);
        n[i].body = xs(cl, a->body);
    }
    return n;
}

static struct stmt *xs(struct clone *cl, struct stmt *s)
{
    struct stmt *n;
    size_t i;

    if (s == NULL) {
        return NULL;
    }
    if (cl->fresh) {
        n = arena_alloc(cl->k->c->arena, sizeof *n);
        *n = *s;
    } else {
        n = s;
    }
    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        n->as.let.value = xe(cl, s->as.let.value);
        n->as.let.type = xt(cl, s->as.let.type);
        n->as.let.symbol = xsym(cl, s->as.let.symbol);
        n->as.let.otherwise = xb(cl, s->as.let.otherwise);
        n->as.let.names = xbind(cl, s->as.let.names, s->as.let.name_count);
        break;
    case STMT_EXPR:
        n->as.expr = xe(cl, s->as.expr);
        break;
    case STMT_ASSIGN:
        xassign(cl, n, s);
        break;
    case STMT_IF:
        if (cl->fresh) {
            n->as.if_chain.branches = types_alloc_array(
                cl->k->c->arena, s->as.if_chain.count + 1,
                sizeof *n->as.if_chain.branches);
        }
        for (i = 0; i < s->as.if_chain.count; i++) {
            n->as.if_chain.branches[i].cond =
                xe(cl, s->as.if_chain.branches[i].cond);
            n->as.if_chain.branches[i].body =
                xb(cl, s->as.if_chain.branches[i].body);
        }
        n->as.if_chain.else_body = xb(cl, s->as.if_chain.else_body);
        break;
    case STMT_WHILE:
        n->as.loop.cond = xe(cl, s->as.loop.cond);
        n->as.loop.body = xb(cl, s->as.loop.body);
        break;
    case STMT_FOR:
        xfor(cl, n, s);
        break;
    case STMT_DEFER:
        n->as.deferred = xs(cl, s->as.deferred);
        break;
    case STMT_FAIL:
        n->as.fail.value = xe(cl, s->as.fail.value);
        break;
    case STMT_SWITCH:
        n->as.switch_stmt.value = xe(cl, s->as.switch_stmt.value);
        n->as.switch_stmt.arms =
            xarms(cl, s->as.switch_stmt.arms, s->as.switch_stmt.count);
        n->as.switch_stmt.otherwise = xs(cl, s->as.switch_stmt.otherwise);
        break;
    case STMT_ASSERT:
        n->as.assertion.cond = xe(cl, s->as.assertion.cond);
        break;
    case STMT_RETURN:
        n->as.return_value = xe(cl, s->as.return_value);
        break;
    case STMT_YIELD:
        n->as.yielded = xe(cl, s->as.yielded);
        break;
    case STMT_BLOCK:
        n->as.block = xb(cl, s->as.block);
        break;
    case STMT_BREAK:
    case STMT_CONTINUE:
        break;
    }
    return n;
}

static struct block *xb(struct clone *cl, struct block *b)
{
    struct block *n;
    size_t i;

    if (b == NULL) {
        return NULL;
    }
    if (cl->fresh) {
        n = arena_alloc(cl->k->c->arena, sizeof *n);
        *n = *b;
        n->stmts = types_alloc_array(cl->k->c->arena, b->count + 1,
                                     sizeof *n->stmts);
    } else {
        n = b;
    }
    for (i = 0; i < b->count; i++) {
        n->stmts[i] = xs(cl, b->stmts[i]);
    }
    return n;
}

/* The parameters and the symbols of the function it in its copy n. */
static void xparams(struct clone *cl, struct item *n, const struct item *it)
{
    size_t i;

    if (!cl->fresh) {
        return;
    }
    if (it->param_count > 0) {
        n->params = types_alloc_array(cl->k->c->arena, it->param_count + 1,
                                      sizeof *n->params);
        memcpy(n->params, it->params, it->param_count * sizeof *n->params);
        for (i = 0; i < it->param_count; i++) {
            n->params[i].symbol = xsym(cl, it->params[i].symbol);
            n->params[i].type = xt(cl, it->params[i].type);
        }
    }
    n->self = xsym(cl, it->self);
    n->result = xt(cl, it->result);
}

/* An anonymous function of the body. Its copy has a symbol, parameters
   and captures of its own. */
static struct item *xi(struct clone *cl, struct item *it)
{
    struct item *n;
    size_t i;

    if (it == NULL) {
        return NULL;
    }
    if (!cl->fresh) {
        it->body = xb(cl, it->body);
        return it;
    }
    n = ptr_map_get(&cl->nodes, it);
    if (n != NULL) {
        return n;
    }
    n = arena_alloc(cl->k->c->arena, sizeof *n);
    *n = *it;
    ptr_map_put(&cl->nodes, it, n);
    if (it->symbol != NULL) {
        struct symbol *sym = arena_alloc(cl->k->c->arena, sizeof *sym);
        *sym = *it->symbol;
        sym->ir = 0;
        sym->item = n;
        sym->type = ty(cl, it->symbol->type, it->pos);
        n->symbol = sym;
    }
    if (it->enclosing != NULL && ptr_map_get(&cl->nodes, it->enclosing) != NULL) {
        n->enclosing = ptr_map_get(&cl->nodes, it->enclosing);
    }
    if (it->capture_count > 0) {
        n->captures = types_alloc_array(cl->k->c->arena, it->capture_count + 1,
                                        sizeof *n->captures);
        memcpy(n->captures, it->captures,
               it->capture_count * sizeof *n->captures);
        n->capture_capacity = it->capture_count;
        for (i = 0; i < it->capture_count; i++) {
            n->captures[i] = xsym(cl, it->captures[i]);
        }
    }
    xparams(cl, n, it);
    n->body = xb(cl, it->body);
    return n;
}

/* The passes */

static void make_body(struct copies *k, struct work *w)
{
    struct checker *c = k->c;
    struct context at = c->ctx;
    struct context saved;
    struct scope scope;
    struct clone cl;

    memset(&cl, 0, sizeof cl);
    cl.k = k;
    cl.map = w->map;
    cl.map_capacity = 0;
    cl.fresh = true;
    cl.generic = w->from->owner != NULL ? w->from->owner : w->from;
    cl.foreign = w->to->home_module != NULL;
    c->copy_at = w->asked;
    ptr_map_put(&cl.nodes, w->from, w->to);
    xparams(&cl, w->to, w->from);
    at.function = w->to;
    sema_enter(c, &at, &saved);
    sema_enter_scope(c, &scope);
    k->making = w->depth;
    w->to->body = xb(&cl, w->from->body);
    k->making = 0;
    sema_leave_scope(c, &scope);
    sema_leave(c, &saved);
    refuse_nest(k, w->from);
    ptr_map_free(&cl.nodes);
}

/* The calls of generics in code that is not generic name their copies. */
static void walk_plain(struct copies *k, struct item *it)
{
    struct clone cl;
    struct context at = k->c->ctx;
    struct context saved;

    if (it->body == NULL || it->type_param_count > 0) {
        return;
    }
    memset(&cl, 0, sizeof cl);
    cl.k = k;
    cl.fresh = false;
    at.function = it;
    sema_enter(k->c, &at, &saved);
    xb(&cl, it->body);
    sema_leave(k->c, &saved);
}

static bool generic_type_item(const struct item *it)
{
    return it->type_param_count > 0 && it->symbol != NULL &&
           it->symbol->type != NULL &&
           (it->kind == ITEM_STRUCT || it->kind == ITEM_CLASS ||
            it->kind == ITEM_INTERFACE);
}

/* Make the items of the concrete copies of the generic type item that
   have none yet. Returns whether it made one. */
static bool items_of_copies(struct copies *k, const struct item *it)
{
    struct type *copy;
    bool made = false;

    if (!generic_type_item(it)) {
        return false;
    }
    for (copy = it->symbol->type->copies; copy != NULL && !has_stopped(k);
         copy = copy->next_copy) {
        if (!sema_has_params(copy) && ptr_map_get(&k->items, copy) == NULL) {
            type_item(k, copy);
            made = true;
        }
    }
    return made;
}

/* Whether a concrete copy of a generic of the module or of a library had
   no item yet. Makes the items of those that had none. A copy of a
   generic of a library is made here as well. No module but the one that
   uses it need have compiled it. */
static bool copies_without_items(struct copies *k)
{
    struct module *module = k->c->module;
    bool made = false;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        made = items_of_copies(k, module->items[i]) || made;
    }
    for (i = 0; i < k->c->library_count; i++) {
        const struct interface *lib = k->c->libraries[i];
        for (j = 0; j < lib->generic_count; j++) {
            made = items_of_copies(k, lib->generics[j]) || made;
        }
    }
    return made;
}

void sema_compile_copies(struct checker *c)
{
    struct module *module = c->module;
    struct copies k;
    struct item **items;
    size_t done = 0;
    size_t count = module->item_count;
    size_t i;
    size_t j;

    memset(&k, 0, sizeof k);
    k.c = c;
    for (i = 0; i < count; i++) {
        struct item *it = module->items[i];
        if (generic_type_item(it)) {
            ptr_map_put(&k.generics, it->symbol->type, it);
        }
    }
    for (i = 0; i < c->library_count; i++) {
        const struct interface *lib = c->libraries[i];
        for (j = 0; j < lib->generic_count; j++) {
            struct item *it = lib->generics[j];
            if (generic_type_item(it)) {
                ptr_map_put(&k.generics, it->symbol->type, it);
            }
        }
    }
    for (i = 0; i < count; i++) {
        struct item *it = module->items[i];
        if (it->type_param_count > 0) {
            continue;
        }
        if (it->kind == ITEM_FN) {
            walk_plain(&k, it);
        }
        for (j = 0; j < it->member_count; j++) {
            if (it->members[j]->kind == ITEM_FN) {
                walk_plain(&k, it->members[j]);
            }
        }
    }
    do {
        while (done < k.work_count && !has_stopped(&k)) {
            struct work w = k.work[done++];
            make_body(&k, &w);
        }
    } while (!has_stopped(&k) && copies_without_items(&k));
    if (!k.failed && k.added_count > 0) {
        items = types_alloc_array(c->arena, count + k.added_count + 1,
                                  sizeof *items);
        memcpy(items, module->items, count * sizeof *items);
        memcpy(items + count, k.added, k.added_count * sizeof *items);
        module->items = items;
        module->item_count = count + k.added_count;
    }
    if (k.failed) {
        c->ok = false;
    }
    free(k.fns);
    free(k.work);
    free(k.added);
    ptr_map_free(&k.generics);
    ptr_map_free(&k.items);
}
