/* The rules of a tree the reader of a library file built, with the type
   of an IR constant. */

#include <stdint.h>
#include <string.h>

#include "antl_io.h"
#include "ir.h"
#include "sema.h"
#include "types.h"

/* DESIGN: the verifier of library files. The reader takes each record of
   a file as its encoding allows. The copy pass and lowering then take a
   tree the reader built as they take one the checker built, so every
   rule the checker makes true of a tree has to hold for it as well. The
   verifier holds each tree to those rules once the reader has read it,
   and a tree that breaks one is damaged. The rules of a tree stand here
   and nowhere else. A rule of a record of the tables, such as the width
   of a bitfield, the target of a branch or the type of a load, stands in
   the reader of that record, which refuses it as it reads it.

   The walk starts at the function of the tree and follows what the copy
   pass and lowering follow. It keeps one mark per record, so it takes
   each record once:

   - A tree nests at most ANTL_TREE_DEPTH_MAX records deep along any
     path, and a record that holds itself is refused. The copy pass and
     lowering recurse along the same paths.
   - A statement, a block, a written type and an anonymous function
     stand in one place, as the checker leaves them. An expression may
     stand in several of one function, since the checker shares some, and
     the copy pass keeps it shared through its map.
   - An anonymous function names the function it stands in, and the
     function of the tree names none.
   - A reference stands where the checker always sets one: the symbol of
     a name and of a `let`, the operands of an operator, the body of a
     loop, the type of an expression that lowering evaluates.
   - A number that indexes a type stays inside it: the value of an enum
     and the place of `else` among the arms of a `switch`.
   - A name that lowering looks up names a field of its type: the field
     a field expression reads and the names of a struct literal and of a
     slice literal.
   - A count matches what it counts: the parameters of a function against
     its type, the arguments of the copy of a generic against its type
     parameters, and the names of a pattern against its tuple.
   - `break` and `continue` stand inside a loop of their own function.
   - No path goes on where a value is missing: the handler of a call whose
     value is taken, the `else` of a `let` and the body of a function with
     a result or of type `never` do not reach their end, by the rule of
     sema_ends_path and T1066 of docs/audit/tests-findings.md. What that
     rule reads of the file is held first: the arms of a `switch` on an enum
     hold each of its values, a function type is `never` where the function
     it names is, and a call that may fail has its handler.
   - A name of a local or a parameter of the tree stands after a binding
     of it in the walk: a parameter, `self`, a `let` and its names, a
     loop and its names, the error of a handler, or a hidden local that
     the checker writes on the expression or statement that reads it. A
     name of none is refused, by item 1 of "Answers of 2026-11-19" in
     docs/decisions.md and T350 of docs/audit/tests-findings.md. The
     binding ends with its block, and an anonymous function sees of the
     bindings around it the ones it captures.
   - The types of an expression, of what it holds and of the statement
     agree, by the rules of antl_verify_types.c, which check_expr and
     check_stmt call.

   The symbols of other items that the trees name are held to the rules
   of the tables as well: a function has the type of a function, a
   constant has its value, and a local or a parameter is never one.

   A scalar constant of the IR has a scalar type, so the back end lays it
   out as the value it writes. */

/* A record not reached yet, one the walk is inside and one walked. */
enum { MARK_NEW, MARK_BUSY, MARK_DONE };

/* Where an expression stands. Every expression has a type, and a name
   its symbol, but for three places. The callee of a call may lack a
   type where callee_read says lowering reads it without one. The
   target `c[i]` of an assignment on a value of a type parameter has
   none, since the copy pass builds the call of `set_index` anew. The base
   of a field that is a value of an enum, a function or a constant names a
   type, a name or a field of a module, and needs neither, since lowering
   reads the number or the symbol of the field and never the base. A
   literal of a type parameter is the value that `alloc` makes and stands
   nowhere else, since the copy of `alloc T()` is a call. The object of a
   call through an interface is the one place whose value may be of a type
   parameter under the type of the interface, since constraint_call of
   sema_copies.c gives it the type of the argument there and nowhere else.

   DESIGN: AS_GIVEN is a value that a place of another type takes, and the
   one role in which a `T` may become the `?T` that holds it. Every other
   role reads the value by its own type, where lowering would hand on the
   address of the `?T` in its stead, by T1442 of
   docs/audit/tests-findings.md. So a place that takes such a value says so
   here, and a new kind of expression refuses one until it does. */
enum role {
    AS_VALUE, AS_GIVEN, AS_CALLEE, AS_TARGET, AS_TYPE, AS_MADE, AS_OBJECT
};

/* Whether sym has a value or an address, which a type and a module lack. */
static bool names_value(const struct symbol *sym)
{
    return sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM ||
           sym->kind == SYMBOL_GLOBAL || sym->kind == SYMBOL_CONST ||
           sym->kind == SYMBOL_FN || sym->kind == SYMBOL_EXTERN_FN;
}

/* Whether lowering wraps the value of e into a `?T`. In a copy of a generic
   a pointer may carry the conversion to its `?*T`, which changes nothing. */
static bool wrapped(const struct expr *e)
{
    return e->to_optional != NULL && e->to_optional->kind == TYPE_OPTIONAL;
}

/* Whether e, at role, has the type and the symbol that lowering reads. */
static bool stands_as(const struct expr *e, enum role role)
{
    if (wrapped(e) && role != AS_GIVEN) {
        return false;
    }
    if (role == AS_TYPE) {
        return e->kind == EXPR_NAME || e->kind == EXPR_FIELD;
    }
    if (e->symbol != NULL ? !names_value(e->symbol) : e->kind == EXPR_NAME) {
        return false;
    }
    if (role != AS_MADE && e->kind == EXPR_STRUCT_LIT &&
        (e->as.struct_lit.called ||
         (e->type != NULL && e->type->kind == TYPE_PARAM))) {
        return false;
    }
    return e->type != NULL || role == AS_CALLEE ||
           (role == AS_TARGET && e->kind == EXPR_INDEX &&
            e->as.index.base != NULL && e->as.index.base->type != NULL &&
            e->as.index.base->type->kind == TYPE_PARAM);
}

/* What the walk learned of one record. */
struct mark {
    uint8_t state;
    /* It holds a `break` or a `continue` that no loop inside it takes. */
    bool loose;
    /* It holds such a `break`. Of a loop, its own body does. */
    bool breaks;
    /* The records along the longest path down from it, itself included. */
    uint32_t height;
    /* Of an expression, the function that holds it, and whether it stands
       as the name of a type or a module, whose types nothing reads. */
    const struct item *in;
    bool names;
    /* The handler and the `defer` it stands in, which its own `yield` and
       `try` leave. */
    const struct expr *handled;
    bool deferred;
    /* It stands as a statement, which drops its value. */
    bool dropped;
};

/* What the walk of one record gives back to the record that holds it. */
struct seen {
    uint32_t height;
    bool loose;
    bool breaks;
};

struct verify {
    const struct antl_tree *t;
    struct mark *fns;
    struct mark *blocks;
    struct mark *stmts;
    struct mark *exprs;
    struct mark *typexes;
    /* One per symbol of the tree: how deep the function nests that sees
       it, or 0 when no binding of it stands before. */
    uint32_t *bound;
    uint32_t level;                 /* how deep the walk is in functions */
    /* The symbols bound so far, the latest last. A block ends the bindings
       made in it. */
    const struct symbol **binding;
    size_t binding_count;
    const struct item *in;          /* the function the walk is in */
    const struct expr *handled;     /* the call whose handler holds it */
    /* The expression of the statement the walk is in, whose value nothing
       takes, and whether handled is that. Its handler may end with
       `yield;`, by `E-5` of docs/v2-spec.md. */
    const struct expr *statement;
    bool drops;
    /* The pointer to an interface that the value of that call becomes, or
       NULL, and the cast that the walk is in. */
    const struct type *place;
    const struct expr *cast;
    /* The object of the call through an interface whose callee the walk
       enters, or NULL. The callee names the same expression. */
    const struct expr *object;
    bool deferred;                  /* inside a `defer` */
    bool failed;
};

static void need(struct verify *v, bool ok)
{
    if (!ok) {
        v->failed = true;
    }
}

/* Bind sym where it is a symbol of the tree. A symbol of another item
   stays as it is. */
static void bind(struct verify *v, const struct symbol *sym)
{
    if (sym != NULL && sym >= v->t->syms && sym < v->t->syms + v->t->sym_count) {
        need(v, sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM ||
                    sym->kind == SYMBOL_CONST);
        if (v->bound[sym - v->t->syms] == 0) {
            v->binding[v->binding_count++] = sym;
            v->bound[sym - v->t->syms] = v->level;
        }
        need(v, v->bound[sym - v->t->syms] == v->level);
    }
}

/* End every binding but the first count. */
static void unbind_to(struct verify *v, size_t count)
{
    while (v->binding_count > count) {
        v->bound[v->binding[--v->binding_count] - v->t->syms] = 0;
    }
}

/* Whether the symbol of a name stands after its binding: a local or a
   parameter of the tree needs one, and any other symbol is not bound in
   the tree. */
static bool bound_before(const struct verify *v, const struct symbol *sym)
{
    return sym == NULL || sym < v->t->syms ||
           sym >= v->t->syms + v->t->sym_count ||
           (sym->kind != SYMBOL_LOCAL && sym->kind != SYMBOL_PARAM) ||
           v->bound[sym - v->t->syms] == v->level;
}

static void bind_list(struct verify *v, const struct binding *list,
                      size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        bind(v, list[i].symbol);
    }
}

/* The mark of p among the count records of size bytes each from base, or
   NULL when p is none of them. */
static struct mark *mark_in(struct mark *marks, const void *base, size_t count,
                            size_t size, const void *p)
{
    uintptr_t start = (uintptr_t)base;
    uintptr_t at = (uintptr_t)p;

    if (base == NULL || at < start || (at - start) % size != 0 ||
        (at - start) / size >= count) {
        return NULL;
    }
    return &marks[(at - start) / size];
}

/* Begin the record whose mark is m at depth, the records above it.
   Returns whether the caller walks what it holds. A record walked before
   gives what it gave then in *s, when shared lets it stand in more than
   one place. */
static bool enter(struct verify *v, struct mark *m, uint32_t depth,
                  bool shared, struct seen *s)
{
    if (v->failed) {
        return false;
    }
    if (m == NULL || m->state == MARK_BUSY ||
        depth >= ANTL_TREE_DEPTH_MAX ||
        (m->state == MARK_DONE &&
         (!shared || m->height > ANTL_TREE_DEPTH_MAX - depth))) {
        v->failed = true;
        return false;
    }
    if (m->state == MARK_DONE) {
        s->height = m->height;
        s->loose = m->loose;
        s->breaks = m->breaks;
        return false;
    }
    m->state = MARK_BUSY;
    return true;
}

/* End the record whose mark is m, given what the records it holds gave. */
static struct seen leave(struct mark *m, struct seen below)
{
    m->state = MARK_DONE;
    m->height = below.height + 1;
    m->loose = below.loose;
    m->breaks = below.breaks;
    below.height = m->height;
    return below;
}

static void join(struct seen *s, struct seen part)
{
    if (part.height > s->height) {
        s->height = part.height;
    }
    s->loose = s->loose || part.loose;
    s->breaks = s->breaks || part.breaks;
}

/* Whether the loop, walked before, has a `break` of its own. */
static bool loop_breaks(const void *data, const struct stmt *loop)
{
    const struct verify *v = data;
    const struct mark *m = mark_in(v->stmts, v->t->stmts, v->t->stmt_count,
                                   sizeof *loop, loop);

    return m == NULL || m->breaks;
}

/* Whether no path reaches the end of the block b, which the walk has left
   and found whole. The rule is that of the checker.
   DESIGN: the marks answer for the loops. The checker walks the body of a
   loop to find its `break`, and a file may share one expression so often
   that such a walk does not end. */
static bool block_ends(const struct verify *v, const struct block *b)
{
    const struct loop_breaks by = {loop_breaks, v};

    return !v->failed && b != NULL && b->count > 0 &&
           sema_ends_path(b->stmts[b->count - 1], &by);
}

/* The type arguments of the copy that a call of callee reaches: those of
   the function and those of the type that holds it. 0 when callee names
   no function directly, as the copy pass reads a callee. */
static size_t copy_params(const struct expr *callee)
{
    const struct item *it;

    if (callee == NULL || callee->symbol == NULL ||
        callee->symbol->kind != SYMBOL_FN ||
        (callee->kind != EXPR_NAME && callee->kind != EXPR_FIELD)) {
        return 0;
    }
    it = callee->symbol->item;
    if (it == NULL) {
        return 0;
    }
    return it->type_param_count +
           (it->owner != NULL ? it->owner->type_param_count : 0);
}

/* Whether sym names a function, whose address lowering takes, or a
   constant, whose value it reads. The base of a field that names one
   names a class or a module. */
static bool names_symbol(const struct symbol *sym)
{
    return sym != NULL &&
           (sym->kind == SYMBOL_FN || sym->kind == SYMBOL_EXTERN_FN ||
            sym->kind == SYMBOL_CONST);
}

static bool all_set(struct expr *const *list, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (list[i] == NULL) {
            return false;
        }
    }
    return true;
}

static bool inits_set(const struct field_init *list, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (list[i].value == NULL) {
            return false;
        }
    }
    return true;
}

/* Whether name is a field of the struct, the class or the tuple t, or of
   a class of its chain, as lowering finds the field it names. */
static bool names_field(const struct type *t, const struct name *name)
{
    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        if (types_find_field(t, name) != NULL) {
            return true;
        }
    }
    return false;
}

/* Whether the field e reads is one lowering finds. A field that names an
   enum value, a function or a constant, and a field of a value without
   fields, the `len` of a slice among them, are read by their symbol or
   their name alone. So is the callee of a hook the compiler writes,
   `hash` of a tuple among them, which has no type. */
static bool field_found(const struct expr *e)
{
    const struct type *t = e->as.field.base->type;

    if (e->symbol != NULL || e->as.field.enum_value != 0 || t == NULL ||
        e->type == NULL) {
        return true;
    }
    if (t->kind == TYPE_POINTER) {
        t = t->element;
    }
    return t == NULL || !types_has_fields(t) ||
           names_field(t, &e->as.field.name);
}

/* Whether every name of the struct literal e is a field of its type. */
static bool inits_found(const struct expr *e)
{
    const struct type *t = e->type;
    size_t i;

    if (t == NULL || !types_has_fields(t)) {
        return true;
    }
    for (i = 0; i < e->as.struct_lit.field_count; i++) {
        if (!names_field(t, &e->as.struct_lit.fields[i].name)) {
            return false;
        }
    }
    return true;
}

/* Whether every name of a slice literal is `ptr` or `len`. */
static bool slice_inits_found(const struct expr *e)
{
    size_t i;

    for (i = 0; i < e->as.slice_lit.field_count; i++) {
        const struct name *n = &e->as.slice_lit.fields[i].name;
        if (!(n->length == 3 && (memcmp(n->text, "ptr", 3) == 0 ||
                                 memcmp(n->text, "len", 3) == 0))) {
            return false;
        }
    }
    return true;
}

/* Whether every name of list has its symbol, with its name and its type. */
static bool bindings_set(const struct binding *list, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (list[i].symbol == NULL || list[i].symbol->type == NULL ||
            !types_same_name(&list[i].name, &list[i].symbol->name)) {
            return false;
        }
    }
    return true;
}

/* Whether lowering reads the callee of the call e as it stands. A
   callee without a type is a name, whose symbol lowering reads, or the
   callee of `x.hash()`, which lowering writes as the default hash or the
   copy pass reads again over the argument of a type parameter. Lowering
   evaluates every other callee and reads its type, by T263 of
   docs/audit/tests-findings.md. */
static bool callee_read(const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;

    return callee->type != NULL || callee->kind == EXPR_NAME ||
           (callee->kind == EXPR_FIELD && callee->as.field.base != NULL &&
            sema_is_hash_call(e));
}

/* Whether the call e carries the arguments that lowering reads for its
   function of `anti.thread`: the list, the size and the worker of
   `parallel`, and the lock and the function of `with`. */
static bool thread_args_read(const struct expr *e)
{
    const struct expr *size;

    switch (e->as.call.thread) {
    case THREAD_CALL_NONE:
        return true;
    case THREAD_CALL_PARALLEL:
        size = e->as.call.arg_count == 3 ? e->as.call.args[1] : NULL;
        return size != NULL && size->type != NULL &&
               types_is_integer(size->type);
    case THREAD_CALL_WITH:
        return e->as.call.arg_count == 2;
    }
    return false;
}

/* Whether the two types of an `as?` are what lowering reads: a pointer to
   a class or an interface, and one to a class that may be `none`. */
static bool downcast_types(const struct expr *e)
{
    const struct type *from = e->as.cast.operand->type;

    return from != NULL && from->kind == TYPE_POINTER &&
           (from->element->kind == TYPE_CLASS ||
            from->element->kind == TYPE_INTERFACE) &&
           e->type != NULL && e->type->kind == TYPE_POINTER &&
           e->type->nullable && e->type->element->kind == TYPE_CLASS;
}

/* An `f"..."` in one of the forms the checker leaves: the parts, the
   function that holds them, or a `str` with the function that writes it. */
static bool format_shaped(const struct expr *e)
{
    const struct expr *closure = e->as.format.closure;
    const struct expr *writer = e->as.format.writer;
    size_t i;

    if (closure != NULL) {
        return closure->kind == EXPR_FN && !e->as.format.body &&
               e->as.format.count == 0 && e->as.format.text == NULL &&
               writer == NULL;
    }
    if (!e->as.format.body) {
        return e->as.format.count == 0 && e->as.format.text != NULL &&
               writer != NULL && writer->kind == EXPR_NAME &&
               writer->symbol != NULL && writer->symbol->kind == SYMBOL_FN;
    }
    for (i = 0; i < e->as.format.count; i++) {
        const struct format_part *p = &e->as.format.parts[i];
        if (p->value != NULL && (p->bound == NULL || p->value_call == NULL)) {
            return false;
        }
        /* The name of the sink stands for the call that each copy makes,
           for a value of a type parameter under `Text` alone. */
        if (p->value != NULL && p->value_call->kind != EXPR_CALL &&
            (!sema_format_open(p) || p->value_call->symbol == NULL ||
             (p->bound->type->hooks & TYPE_PARAM_TEXT) == 0)) {
            return false;
        }
    }
    return e->as.format.text == NULL && writer == NULL;
}

/* The rules of one expression apart from what it holds. */
static void check_expr(struct verify *v, const struct expr *e)
{
    switch (e->kind) {
    case EXPR_UNARY:
        need(v, e->as.unary.operand != NULL);
        break;
    case EXPR_BINARY:
        need(v, e->as.binary.left != NULL && e->as.binary.right != NULL &&
                    all_set(e->as.binary.eq_calls, e->as.binary.eq_count));
        break;
    case EXPR_CAST:
        need(v, e->as.cast.operand != NULL &&
                    (!e->as.cast.checked || downcast_types(e)));
        break;
    case EXPR_CALL:
        need(v, e->as.call.callee != NULL &&
                    all_set(e->as.call.args, e->as.call.arg_count) &&
                    all_set(e->as.call.hash_calls, e->as.call.hash_count));
        need(v, e->as.call.callee == NULL || callee_read(e));
        need(v, thread_args_read(e));
        need(v, e->as.call.copy_count == 0 ||
                    e->as.call.copy_count == copy_params(e->as.call.callee));
        break;
    case EXPR_INDEX:
        need(v, e->as.index.base != NULL && e->as.index.index != NULL);
        /* No pointer has an index, by `S-6` of docs/v2-spec.md. */
        need(v, e->as.index.base == NULL || e->as.index.base->type == NULL ||
                    e->as.index.base->type->kind != TYPE_POINTER);
        break;
    case EXPR_SLICE:
        need(v, e->as.slice.base != NULL);
        break;
    case EXPR_FIELD:
        need(v, e->as.field.base != NULL && field_found(e));
        need(v, e->as.field.enum_value == 0 ||
                    (e->type != NULL && e->type->kind == TYPE_ENUM &&
                     e->as.field.enum_value <= e->type->field_count));
        break;
    case EXPR_STRUCT_LIT:
        need(v, inits_set(e->as.struct_lit.fields,
                          e->as.struct_lit.field_count));
        need(v, inits_found(e));
        need(v, !e->as.struct_lit.called ||
                    (e->as.struct_lit.field_count == 0 && e->type != NULL &&
                     e->type->kind == TYPE_PARAM));
        break;
    case EXPR_TUPLE:
        need(v, all_set(e->as.tuple.elements, e->as.tuple.count));
        break;
    case EXPR_SLICE_LIT:
        need(v, inits_set(e->as.slice_lit.fields,
                          e->as.slice_lit.field_count) &&
                    slice_inits_found(e));
        break;
    case EXPR_ARRAY_LIT:
        need(v, all_set(e->as.array_lit.elements, e->as.array_lit.count));
        break;
    case EXPR_ARRAY_REPEAT:
        need(v, e->as.array_repeat.value != NULL &&
                    e->as.array_repeat.count != NULL);
        break;
    case EXPR_DELETE:
        need(v, e->as.delete_operand != NULL);
        break;
    case EXPR_SIZE_OF:
        need(v, e->as.size_of != NULL);
        break;
    case EXPR_FORMAT:
        need(v, format_shaped(e));
        break;
    case EXPR_FN:
        need(v, e->as.fn != NULL);
        break;
    /* These hold no part that lowering reads without a look, and
       antl_verify_types.c asks for the parts of the last. */
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_CHAR:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_NAME:
    case EXPR_HERE:
    case EXPR_PATTERN:
    case EXPR_ALLOC:
        break;
    }
}

/* The type parameter a `for` walks, directly or through a pointer that
   cannot be `none`, as the copy pass finds it. */
static bool walks_param(const struct type *t)
{
    if (t != NULL && t->kind == TYPE_POINTER && !t->nullable) {
        t = t->element;
    }
    return t != NULL && t->kind == TYPE_PARAM;
}

/* The rules of `for`: the names lowering binds, the tuple a pattern
   takes apart and the hooks of an iterator. */
static void check_for(struct verify *v, const struct stmt *s)
{
    const struct symbol *element = s->as.for_loop.element;
    const struct iteration *hooks = &s->as.for_loop.hooks;
    size_t names = s->as.for_loop.name_count;
    const struct expr *over = s->as.for_loop.over;

    need(v, s->as.for_loop.body != NULL &&
                bindings_set(s->as.for_loop.names, names));
    need(v, over != NULL || (s->as.for_loop.low != NULL &&
                             s->as.for_loop.high != NULL && names <= 1));
    if (v->failed) {
        return;
    }
    if (s->as.for_loop.pattern) {
        const struct type *tuple = element != NULL ? element->type : NULL;
        if (tuple != NULL && tuple->kind == TYPE_POINTER) {
            tuple = tuple->element;
        }
        need(v, tuple != NULL && tuple->kind == TYPE_TUPLE &&
                    tuple->param_count == names &&
                    tuple->field_count >= names);
    } else {
        need(v, names <= 2 &&
                    (names > 0 || (over == NULL && element == NULL)));
    }
    if (over != NULL && hooks->cursor == NULL) {
        need(v, over->type != NULL &&
                    (over->type->kind == TYPE_SLICE ||
                     over->type->kind == TYPE_ARRAY ||
                     walks_param(over->type)));
    }
    /* `next` of an iterator gives a value that may be `none`, which the
       loop tests. */
    if (!v->failed && hooks->cursor != NULL) {
        need(v, over != NULL && hooks->step != NULL &&
                    types_is_nullable(hooks->step->type));
    }
}

/* The rules of one statement apart from what it holds. */
static void check_stmt(struct verify *v, const struct stmt *s)
{
    size_t count;
    size_t i;
    size_t j;

    switch (s->kind) {
    case STMT_LET:
    case STMT_CONST:
        /* A destructuring has the symbol of the value its names take
           apart, which lowering reads, by T292 of
           docs/audit/tests-findings.md. */
        need(v, s->as.let.symbol != NULL &&
                    bindings_set(s->as.let.names, s->as.let.name_count));
        break;
    case STMT_EXPR:
        need(v, s->as.expr != NULL);
        break;
    case STMT_ASSIGN:
        need(v, s->as.assign.target != NULL && s->as.assign.value != NULL);
        break;
    case STMT_IF:
        need(v, s->as.if_chain.count > 0);
        for (i = 0; i < s->as.if_chain.count; i++) {
            need(v, s->as.if_chain.branches[i].cond != NULL &&
                        s->as.if_chain.branches[i].body != NULL);
        }
        break;
    case STMT_WHILE:
        need(v, s->as.loop.cond != NULL && s->as.loop.body != NULL);
        break;
    case STMT_FOR:
        check_for(v, s);
        break;
    case STMT_DEFER:
        need(v, s->as.deferred != NULL);
        break;
    case STMT_FAIL:
        need(v, s->as.fail.value != NULL);
        break;
    case STMT_SWITCH:
        count = s->as.switch_stmt.count;
        /* The checker writes an `if let` as a `let` and an `if`. */
        need(v, s->as.switch_stmt.value != NULL && !s->as.switch_stmt.if_let);
        for (i = 0; !v->failed && i < count; i++) {
            const struct switch_arm *a = &s->as.switch_stmt.arms[i];
            need(v, a->body != NULL && a->value_count > 0);
            for (j = 0; !v->failed && j < a->value_count; j++) {
                need(v, a->values[j] != NULL);
            }
        }
        break;
    case STMT_ASSERT:
        need(v, s->as.assertion.cond != NULL);
        break;
    case STMT_BLOCK:
        need(v, s->as.block != NULL);
        break;
    case STMT_RETURN:
    case STMT_YIELD:
    case STMT_BREAK:
    case STMT_CONTINUE:
        break;
    }
    need(v, v->failed || antl_verify_stmt_types(s, v->in->symbol->type));
}

/* The rules of a function: its type, its parameters and its body.
   Lowering takes the parameters of the function from its type, `self`
   first and the out pointer of `may fail` last, and gives each
   parameter of the item the one that stands in its place. */
static void check_fn(struct verify *v, const struct item *it)
{
    const struct type *type = it->symbol != NULL ? it->symbol->type : NULL;
    size_t first = it->has_self ? 1 : 0;
    size_t i;

    need(v, it->body != NULL && type != NULL && type->kind == TYPE_FN &&
                first + it->param_count + (type->has_out ? 1 : 0) ==
                    type->param_count);
    for (i = 0; !v->failed && i < it->param_count; i++) {
        const struct symbol *sym = it->params[i].symbol;
        need(v, sym != NULL && sym->type == type->params[first + i]);
    }
    /* The copy pass makes the type of a copy from the written result. */
    need(v, v->failed || (it->may_fail == type->may_fail &&
                          antl_verify_result(it->result, type)));
}

/* The walk */

static struct seen walk_at(struct verify *v, const struct expr *e,
                           uint32_t depth, enum role role);
static struct seen walk_stmt(struct verify *v, const struct stmt *s,
                             uint32_t depth);
static struct seen walk_block(struct verify *v, const struct block *b,
                              uint32_t depth);
static struct seen walk_typex(struct verify *v, const struct type_expr *x,
                              uint32_t depth);
static struct seen walk_fn(struct verify *v, const struct item *it,
                           uint32_t depth);

static struct seen walk_expr(struct verify *v, const struct expr *e,
                             uint32_t depth)
{
    return walk_at(v, e, depth, AS_VALUE);
}

static struct seen walk_list(struct verify *v, struct expr *const *list,
                             size_t count, uint32_t depth, enum role role)
{
    struct seen s = {0, false, false};
    size_t i;

    for (i = 0; i < count; i++) {
        join(&s, walk_at(v, list[i], depth, role));
    }
    return s;
}

static struct seen walk_inits(struct verify *v, const struct field_init *list,
                              size_t count, uint32_t depth, enum role role)
{
    struct seen s = {0, false, false};
    size_t i;

    for (i = 0; i < count; i++) {
        join(&s, walk_at(v, list[i].value, depth, role));
    }
    return s;
}

static struct seen walk_iteration(struct verify *v, const struct iteration *it,
                                  uint32_t depth)
{
    struct seen s = {0, false, false};

    join(&s, walk_expr(v, it->start, depth));
    join(&s, walk_expr(v, it->step, depth));
    join(&s, walk_expr(v, it->changed, depth));
    join(&s, walk_expr(v, it->change_file, depth));
    join(&s, walk_expr(v, it->change_file_length, depth));
    join(&s, walk_expr(v, it->change_line, depth));
    return s;
}

static struct seen walk_arms(struct verify *v, const struct switch_arm *arms,
                             size_t count, uint32_t depth)
{
    struct seen s = {0, false, false};
    size_t i;

    for (i = 0; i < count; i++) {
        join(&s, walk_list(v, arms[i].values, arms[i].value_count, depth,
                           AS_VALUE));
        join(&s, walk_stmt(v, arms[i].body, depth));
    }
    return s;
}

/* The pointer to an interface that the value of the call e becomes in the
   place it stands in, or NULL. The value of a failing call goes there from
   the handler as well, see handled_to_interface of lower_interface.c. */
static const struct type *place_of(const struct verify *v, const struct expr *e)
{
    const struct expr *from = v->cast != NULL ? v->cast->as.cast.operand : NULL;

    if (from != NULL && from->kind == EXPR_ALLOC) {
        from = from->as.alloc.value;
    }
    return from == e && types_is_interface_pointer(v->cast->type)
               ? v->cast->type
               : NULL;
}

/* The handler of the call e. `try` leaves the function with the error. */
static struct seen walk_handler(struct verify *v, const struct expr *e,
                                uint32_t depth)
{
    const struct expr *around = v->handled;
    const struct type *place = v->place;
    bool drops = v->drops;
    struct seen s;

    need(v, e->as.call.handler.kind != HANDLE_TRY ||
                (!v->deferred && v->in->symbol->type->may_fail));
    bind(v, e->as.call.handler.symbol);
    v->handled = e;
    v->place = place_of(v, e);
    v->drops = v->statement == e;
    s = walk_block(v, e->as.call.handler.body, depth);
    /* A call without a value has neither a place for one nor a `T(args)`
       that it builds. */
    need(v, e->as.call.handler.kind != HANDLE_BLOCK || v->drops ||
                (e->as.call.out == NULL && e->as.call.builds == NULL) ||
                block_ends(v, e->as.call.handler.body));
    v->handled = around;
    v->place = place;
    v->drops = drops;
    return s;
}

/* A `defer` runs on the way out of its block, so nothing in it leaves
   it: no `return`, `fail` or `try`, no `yield` of a handler around it and
   no `break` of a loop around it. */
static struct seen walk_deferred(struct verify *v, const struct stmt *s,
                                 uint32_t depth)
{
    const struct expr *handled = v->handled;
    bool deferred = v->deferred;
    struct seen r;

    v->handled = NULL;
    v->deferred = true;
    r = walk_stmt(v, s, depth);
    need(v, !r.loose);
    v->handled = handled;
    v->deferred = deferred;
    return r;
}

/* The first argument of the call e when it goes through an interface, or
   NULL. */
static const struct expr *interface_object(const struct expr *e)
{
    const struct type *through = e->as.call.dispatch;

    return through != NULL && through->kind == TYPE_INTERFACE &&
                   e->as.call.arg_count > 0
               ? e->as.call.args[0]
               : NULL;
}

/* The role of argument i of the call e. C takes an argument past the
   parameters by its own type. */
static enum role argument_role(const struct expr *e, size_t i)
{
    const struct symbol *named = e->as.call.callee->symbol;

    if (i == 0 && interface_object(e) != NULL) {
        return AS_OBJECT;
    }
    return named != NULL && named->variadic && i >= named->type->param_count
               ? AS_VALUE
               : AS_GIVEN;
}

/* An expression may stand in more than one place. The copy pass keeps it
   shared through its map. */
static struct seen walk_at(struct verify *v, const struct expr *e,
                           uint32_t depth, enum role role)
{
    struct seen s = {0, false, false};
    const struct expr *cast;
    const struct expr *object;
    struct mark *m;
    uint32_t d = depth + 1;
    size_t i;

    if (e == NULL) {
        return s;
    }
    need(v, stands_as(e, role) &&
                (e->param_type == NULL || role == AS_OBJECT));
    object = v->object;
    v->object = NULL;
    m = mark_in(v->exprs, v->t->exprs, v->t->expr_count, sizeof *e, e);
    if (!enter(v, m, depth, true, &s)) {
        /* One function reads no name of another, and what the first place
           allows the second allows as well. */
        need(v, v->failed ||
                    (m->in == v->in && (role == AS_TYPE || !m->names) &&
                     m->handled == v->handled &&
                     m->deferred == v->deferred &&
                     (!m->dropped || v->statement == e)));
        return s;
    }
    m->in = v->in;
    m->names = role == AS_TYPE;
    m->handled = v->handled;
    m->deferred = v->deferred;
    m->dropped = v->statement == e;
    check_expr(v, e);
    need(v, v->failed || m->names || antl_verify_expr_types(e));
    switch (e->kind) {
    case EXPR_NAME:
        need(v, bound_before(v, e->symbol));
        break;
    case EXPR_UNARY:
        join(&s, walk_expr(v, e->as.unary.operand, d));
        break;
    case EXPR_BINARY:
        /* The default `==` compares two values of one `?T`, and the right side
           of a `??` stands for the whole. */
        join(&s, walk_at(v, e->as.binary.left, d,
                         e->as.binary.equals ? AS_GIVEN : AS_VALUE));
        join(&s, walk_at(v, e->as.binary.right, d,
                         e->as.binary.equals ||
                                 e->as.binary.op == TOKEN_QUESTION_QUESTION
                             ? AS_GIVEN
                             : AS_VALUE));
        join(&s, walk_list(v, e->as.binary.eq_calls, e->as.binary.eq_count,
                           d, AS_VALUE));
        break;
    case EXPR_CAST:
        cast = v->cast;
        v->cast = e;
        join(&s, walk_expr(v, e->as.cast.operand, d));
        v->cast = cast;
        join(&s, walk_typex(v, e->as.cast.type, d));
        break;
    case EXPR_CALL:
        object = interface_object(e);
        v->object = object;
        join(&s, walk_at(v, e->as.call.callee, d, AS_CALLEE));
        v->object = NULL;
        for (i = 0; i < e->as.call.arg_count; i++) {
            join(&s, walk_at(v, e->as.call.args[i], d,
                             v->failed ? AS_VALUE : argument_role(e, i)));
        }
        join(&s, walk_handler(v, e, d));
        /* The call that writes its result through itself names itself
           as out, which the copy pass keeps. */
        if (e->as.call.out != e) {
            join(&s, walk_expr(v, e->as.call.out, d));
        }
        join(&s, walk_list(v, e->as.call.hash_calls, e->as.call.hash_count,
                           d, AS_VALUE));
        break;
    case EXPR_INDEX:
        join(&s, walk_expr(v, e->as.index.base, d));
        join(&s, walk_expr(v, e->as.index.index, d));
        break;
    case EXPR_SLICE:
        join(&s, walk_expr(v, e->as.slice.base, d));
        join(&s, walk_expr(v, e->as.slice.low, d));
        join(&s, walk_expr(v, e->as.slice.high, d));
        break;
    case EXPR_FIELD:
        join(&s, walk_at(v, e->as.field.base, d,
                         role == AS_TYPE || e->as.field.enum_value != 0 ||
                                 names_symbol(e->symbol)
                             ? AS_TYPE
                         : object != NULL && e->as.field.base == object
                             ? AS_OBJECT
                             : AS_VALUE));
        break;
    case EXPR_STRUCT_LIT:
        join(&s, walk_inits(v, e->as.struct_lit.fields,
                            e->as.struct_lit.field_count, d, AS_GIVEN));
        break;
    case EXPR_TUPLE:
        join(&s, walk_list(v, e->as.tuple.elements, e->as.tuple.count, d,
                           AS_GIVEN));
        break;
    case EXPR_SLICE_LIT:
        join(&s, walk_typex(v, e->as.slice_lit.element, d));
        join(&s, walk_inits(v, e->as.slice_lit.fields,
                            e->as.slice_lit.field_count, d, AS_VALUE));
        break;
    case EXPR_ARRAY_LIT:
        join(&s, walk_list(v, e->as.array_lit.elements, e->as.array_lit.count,
                           d, AS_GIVEN));
        break;
    case EXPR_ARRAY_REPEAT:
        join(&s, walk_at(v, e->as.array_repeat.value, d, AS_GIVEN));
        join(&s, walk_expr(v, e->as.array_repeat.count, d));
        break;
    case EXPR_ALLOC:
        join(&s, walk_typex(v, e->as.alloc.type, d));
        join(&s, walk_expr(v, e->as.alloc.count, d));
        join(&s, walk_at(v, e->as.alloc.value, d, AS_MADE));
        break;
    case EXPR_DELETE:
        join(&s, walk_expr(v, e->as.delete_operand, d));
        break;
    case EXPR_SIZE_OF:
        join(&s, walk_typex(v, e->as.size_of, d));
        break;
    case EXPR_FORMAT:
        /* Lowering writes the text of a part, computes its value, binds it
           and calls the writer, one part after the other. */
        for (i = 0; i < e->as.format.count; i++) {
            const struct format_part *p = &e->as.format.parts[i];
            join(&s, walk_expr(v, p->text_call, d));
            join(&s, walk_expr(v, p->value, d));
            bind(v, p->bound);
            join(&s, walk_expr(v, p->value_call, d));
        }
        join(&s, walk_expr(v, e->as.format.closure, d));
        join(&s, walk_expr(v, e->as.format.text, d));
        join(&s, walk_expr(v, e->as.format.writer, d));
        break;
    case EXPR_FN:
        join(&s, walk_fn(v, e->as.fn, d));
        break;
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_CHAR:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HERE:
    case EXPR_PATTERN:
        break;
    }
    return leave(m, s);
}

/* A loop takes the `break` and `continue` of its body. Those of the
   condition of `while` count as its own too, as the checker counts
   them. */
static struct seen walk_stmt(struct verify *v, const struct stmt *s,
                             uint32_t depth)
{
    struct seen r = {0, false, false};
    struct seen loop = {0, false, false};
    struct mark *m;
    uint32_t d = depth + 1;
    size_t i;

    if (s == NULL) {
        return r;
    }
    m = mark_in(v->stmts, v->t->stmts, v->t->stmt_count, sizeof *s, s);
    if (!enter(v, m, depth, false, &r)) {
        return r;
    }
    check_stmt(v, s);
    if (v->failed) {
        return r;
    }
    switch (s->kind) {
    /* The value of a `let` may write into the slot of the `let`, which a
       call names as its out, so the binding stands before the value. */
    case STMT_LET:
    case STMT_CONST:
        bind(v, s->as.let.symbol);
        bind_list(v, s->as.let.names, s->as.let.name_count);
        join(&r, walk_typex(v, s->as.let.type, d));
        /* An `else` tests the value itself and a list of names takes it
           apart. */
        join(&r, walk_at(v, s->as.let.value, d,
                         s->as.let.otherwise == NULL &&
                                 s->as.let.name_count == 0
                             ? AS_GIVEN
                             : AS_VALUE));
        join(&r, walk_block(v, s->as.let.otherwise, d));
        need(v, s->as.let.otherwise == NULL ||
                    block_ends(v, s->as.let.otherwise));
        break;
    case STMT_EXPR: {
        const struct expr *outer = v->statement;
        v->statement = s->as.expr;
        join(&r, walk_expr(v, s->as.expr, d));
        v->statement = outer;
        break;
    }
    case STMT_ASSIGN:
        join(&r, walk_at(v, s->as.assign.target, d, AS_TARGET));
        join(&r, walk_at(v, s->as.assign.value, d,
                         s->as.assign.op == TOKEN_ASSIGN ? AS_GIVEN
                                                         : AS_VALUE));
        break;
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            join(&r, walk_expr(v, s->as.if_chain.branches[i].cond, d));
            join(&r, walk_block(v, s->as.if_chain.branches[i].body, d));
        }
        join(&r, walk_block(v, s->as.if_chain.else_body, d));
        break;
    case STMT_WHILE:
        join(&loop, walk_expr(v, s->as.loop.cond, d));
        join(&loop, walk_block(v, s->as.loop.body, d));
        r.height = loop.height;
        r = leave(m, r);
        /* block_ends asks the mark. Nothing above the loop sees it. */
        m->breaks = loop.breaks;
        return r;
    case STMT_FOR:
        bind(v, s->as.for_loop.element);
        bind_list(v, s->as.for_loop.names, s->as.for_loop.name_count);
        bind(v, s->as.for_loop.hooks.cursor);
        join(&r, walk_expr(v, s->as.for_loop.low, d));
        join(&r, walk_expr(v, s->as.for_loop.high, d));
        join(&r, walk_expr(v, s->as.for_loop.over, d));
        join(&r, walk_expr(v, s->as.for_loop.step, d));
        join(&r, walk_iteration(v, &s->as.for_loop.hooks, d));
        loop = walk_block(v, s->as.for_loop.body, d);
        loop.loose = false;
        loop.breaks = false;
        join(&r, loop);
        break;
    case STMT_DEFER:
        join(&r, walk_deferred(v, s->as.deferred, d));
        break;
    case STMT_FAIL:
        need(v, !v->deferred);
        join(&r, walk_expr(v, s->as.fail.value, d));
        break;
    case STMT_SWITCH:
        join(&r, walk_expr(v, s->as.switch_stmt.value, d));
        join(&r, walk_arms(v, s->as.switch_stmt.arms, s->as.switch_stmt.count,
                           d));
        join(&r, walk_stmt(v, s->as.switch_stmt.otherwise, d));
        need(v, v->failed || antl_verify_covers(s));
        break;
    case STMT_ASSERT:
        join(&r, walk_expr(v, s->as.assertion.cond, d));
        break;
    case STMT_RETURN:
        need(v, !v->deferred);
        join(&r, walk_at(v, s->as.return_value, d, AS_GIVEN));
        break;
    case STMT_YIELD:
        need(v, v->handled != NULL &&
                    ((s->as.yielded == NULL && v->drops) ||
                     antl_verify_yield_types(s->as.yielded, v->handled,
                                             v->place)));
        /* A `yield` in the place of a `T(args)` gives the object itself. */
        join(&r, walk_at(v, s->as.yielded, d,
                         v->handled != NULL &&
                                 v->handled->as.call.builds == NULL
                             ? AS_GIVEN
                             : AS_VALUE));
        break;
    case STMT_BLOCK:
        join(&r, walk_block(v, s->as.block, d));
        break;
    case STMT_BREAK:
        r.breaks = true;
        r.loose = true;
        break;
    case STMT_CONTINUE:
        r.loose = true;
        break;
    }
    return leave(m, r);
}

static struct seen walk_block(struct verify *v, const struct block *b,
                              uint32_t depth)
{
    struct seen s = {0, false, false};
    size_t bindings = v->binding_count;
    struct mark *m;
    size_t i;

    if (b == NULL) {
        return s;
    }
    m = mark_in(v->blocks, v->t->blocks, v->t->block_count, sizeof *b, b);
    if (!enter(v, m, depth, false, &s)) {
        return s;
    }
    for (i = 0; i < b->count; i++) {
        need(v, b->stmts[i] != NULL);
        join(&s, walk_stmt(v, b->stmts[i], depth + 1));
    }
    unbind_to(v, bindings);
    return leave(m, s);
}

static struct seen walk_typex(struct verify *v, const struct type_expr *x,
                              uint32_t depth)
{
    struct seen s = {0, false, false};
    struct mark *m;
    uint32_t d = depth + 1;
    size_t i;

    if (x == NULL) {
        return s;
    }
    m = mark_in(v->typexes, v->t->typexes, v->t->typex_count, sizeof *x, x);
    if (!enter(v, m, depth, false, &s)) {
        return s;
    }
    join(&s, walk_typex(v, x->element, d));
    join(&s, walk_expr(v, x->length, d));
    for (i = 0; i < x->param_count; i++) {
        join(&s, walk_typex(v, x->params[i], d));
    }
    join(&s, walk_typex(v, x->result, d));
    return leave(m, s);
}

/* Whether a function of type fn has a result or never returns, so no path
   may reach the end of its body. */
static bool gives_or_stays(const struct type *fn)
{
    return fn->never ||
           (fn->may_fail ? fn->has_out : fn->result->kind != TYPE_VOID);
}

/* The parameters, the result and the body of a function. A `break` of
   the body that no loop of the body takes has no loop to leave. */
static struct seen walk_body(struct verify *v, const struct item *it,
                             uint32_t depth)
{
    struct seen s = {0, false, false};
    const struct item *around = v->in;
    const struct expr *handled = v->handled;
    bool deferred = v->deferred;
    size_t bindings = v->binding_count;
    size_t i;

    check_fn(v, it);
    /* Lowering goes up from an anonymous function to the item. */
    need(v, it->enclosing == around);
    if (v->failed) {
        return s;
    }
    v->in = it;
    v->handled = NULL;
    v->deferred = false;
    bind(v, it->self);
    for (i = 0; i < it->param_count; i++) {
        bind(v, it->params[i].symbol);
        join(&s, walk_typex(v, it->params[i].type, depth));
    }
    join(&s, walk_typex(v, it->result, depth));
    join(&s, walk_block(v, it->body, depth));
    need(v, !s.loose);
    need(v, v->failed || !gives_or_stays(it->symbol->type) ||
                block_ends(v, it->body));
    unbind_to(v, bindings);
    v->in = around;
    v->handled = handled;
    v->deferred = deferred;
    return s;
}

/* Give each variable that the function it captures from the level from to
   the level to. Returns false for one the level from does not see. */
static bool move_captures(struct verify *v, const struct item *it,
                          uint32_t from, uint32_t to)
{
    size_t i;

    for (i = 0; i < it->capture_count; i++) {
        const struct symbol *sym = it->captures[i];
        if (sym < v->t->syms || sym >= v->t->syms + v->t->sym_count ||
            v->bound[sym - v->t->syms] != from) {
            v->failed = true;
            return false;
        }
        v->bound[sym - v->t->syms] = to;
    }
    return true;
}

static struct seen walk_fn(struct verify *v, const struct item *it,
                           uint32_t depth)
{
    struct seen s = {0, false, false};
    struct mark *m;

    if (it == NULL) {
        return s;
    }
    m = mark_in(v->fns, v->t->fns, v->t->fn_count, sizeof *it, it);
    if (!enter(v, m, depth, false, &s)) {
        return s;
    }
    /* The function sees its own bindings and what it captures, which the
       function around it sees. */
    if (!move_captures(v, it, v->level, v->level + 1)) {
        return s;
    }
    v->level++;
    s = walk_body(v, it, depth + 1);
    v->level--;
    move_captures(v, it, v->level + 1, v->level);
    return leave(m, s);
}

bool antl_align_fits(uint64_t align)
{
    return (align & (align - 1)) == 0 && align <= TYPES_ALIGN_MAX;
}

bool antl_verify_variable_type(const struct type *t)
{
    return t->kind != TYPE_VOID && t->kind != TYPE_NONE &&
           t->kind != TYPE_ERROR && t->kind != TYPE_PARAM &&
           !types_holds_class(t) &&
           !(t->kind == TYPE_POINTER && !t->nullable);
}

bool antl_verify_extern(const struct symbol *sym)
{
    switch (sym->kind) {
    case SYMBOL_LOCAL:
    case SYMBOL_PARAM:
        /* The table of the tree holds these. */
        return false;
    case SYMBOL_FN:
    case SYMBOL_EXTERN_FN:
        /* Lowering calls it by its type, as the member reader of the
           tables requires. */
        return sym->type != NULL && sym->type->kind == TYPE_FN;
    case SYMBOL_CONST:
        /* Lowering reads the value of a constant where it is named. */
        return sym->value != NULL;
    case SYMBOL_GLOBAL:
        /* A module variable has a type of `P-5`. */
        return antl_verify_variable_type(sym->type);
    default:
        return true;
    }
}

bool antl_verify_const(const struct ir_const *c)
{
    switch (c->kind) {
    case IR_CONST_AGG:
        return true;
    case IR_CONST_NONE:
        /* No value, whose type still lays out when it is a global's. */
        return c->scalar != IR_AGG;
    default:
        return c->scalar != IR_AGG && c->scalar != IR_VOID;
    }
}

bool antl_verify_tree(struct reader *r, const struct antl_tree *t)
{
    struct verify v;
    size_t i;

    v.t = t;
    v.fns = antl_allocate(r, t->fn_count, sizeof *v.fns);
    v.blocks = antl_allocate(r, t->block_count, sizeof *v.blocks);
    v.stmts = antl_allocate(r, t->stmt_count, sizeof *v.stmts);
    v.exprs = antl_allocate(r, t->expr_count, sizeof *v.exprs);
    v.typexes = antl_allocate(r, t->typex_count, sizeof *v.typexes);
    v.bound = antl_allocate(r, t->sym_count, sizeof *v.bound);
    v.binding = antl_allocate(r, t->sym_count, sizeof *v.binding);
    v.binding_count = 0;
    v.level = 1;
    v.in = NULL;
    v.handled = NULL;
    v.statement = NULL;
    v.drops = false;
    v.place = NULL;
    v.cast = NULL;
    v.deferred = false;
    v.failed = false;
    /* A local and a parameter have a type, which lowering lays out. */
    for (i = 0; i < t->sym_count; i++) {
        const struct symbol *sym = &t->syms[i];
        need(&v, (sym->kind != SYMBOL_LOCAL && sym->kind != SYMBOL_PARAM) ||
                     sym->type != NULL);
        /* Lowering reads the value of a constant where it is named. */
        need(&v, sym->kind != SYMBOL_CONST || sym->value != NULL);
    }
    if (!v.failed) {
        walk_body(&v, t->fn, 0);
    }
    return !v.failed;
}
