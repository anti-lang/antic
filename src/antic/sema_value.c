/* The value rules of the checker: what a value owns, when a value moves
   and when it is copied, and the copies `=`, `let`, a literal and a call
   refuse. Lowering tears down what sema_needs_teardown names. */

#include <stdlib.h>
#include <string.h>

#include "sema_checker.h"

static bool holds_param(const struct type *t);

/* Whether a class of the chain of t declares a field `own`. */
static bool own_field_in_chain(const struct type *t)
{
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->field_count; i++) {
            if (t->fields[i].owned) {
                return true;
            }
        }
    }
    return false;
}

/* Whether a class of the chain of t below the root has a `destruct` with
   a body. */
static bool destruct_in_chain(const struct type *t)
{
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && sema_name_is(&m->name, "destruct") &&
                m->runtime == NULL && sema_has_body(m)) {
                return true;
            }
        }
    }
    return false;
}

static bool needs_teardown(const struct type *t, struct ptr_set *answered);

/* Whether a plain or `use` field of t, or of a class of its chain, needs
   a teardown. */
static bool field_needs_teardown(const struct type *t,
                                 struct ptr_set *answered)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if ((f->form == FIELD_PLAIN || f->form == FIELD_USE) &&
                needs_teardown(f->type, answered)) {
                return true;
            }
        }
    }
    return false;
}

/* DESIGN: a struct or a tuple is owning when any of its parts owns
   something, transitively. Such a part is a class value that needs a
   teardown, and a collection is one. So is a `?T` or an array of an
   owning type, and an owning struct or tuple. An owning one
   follows the value rules of a class value, and one that owns nothing
   stays plain data. A union owns nothing, since no teardown knows which
   of its fields it holds. answered holds the structs, the tuples and the
   classes met in this walk. None of them
   needs a teardown, since the walk ends at the first that does, and a
   type that holds another twice is walked once. */
static bool needs_teardown(const struct type *t, struct ptr_set *answered)
{
    if (t == NULL) {
        return false;
    }
    switch (t->kind) {
    case TYPE_OPTIONAL:
    case TYPE_ARRAY:
        return needs_teardown(t->element, answered);
    case TYPE_STRUCT:
    case TYPE_TUPLE:
        return !t->is_union && ptr_set_add(answered, t) &&
               field_needs_teardown(t, answered);
    case TYPE_CLASS:
        /* The root's `destruct` is empty and never asks for one, which
           destruct_in_chain keeps out. */
        return ptr_set_add(answered, t) &&
               (destruct_in_chain(t) || own_field_in_chain(t) ||
                field_needs_teardown(t, answered));
    default:
        return false;
    }
}

bool sema_needs_teardown(const struct type *t)
{
    struct ptr_set answered;
    bool needs;

    memset(&answered, 0, sizeof answered);
    needs = needs_teardown(t, &answered);
    ptr_set_free(&answered);
    return needs;
}

static const char own_fields_phrase[] = "has `own` fields";

/* The first field of the class, struct or tuple t whose type owns
   something, through the chain of a class, or NULL. */
static const struct struct_field *owning_field(const struct type *t)
{
    size_t i;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if ((f->form == FIELD_PLAIN || f->form == FIELD_USE) &&
                sema_type_owns(f->type)) {
                return f;
            }
        }
    }
    return NULL;
}

/* DESIGN: the refusal of a copy names what makes the class owning. Its own
   `own` fields and its `destruct` come first. Otherwise the message follows
   the first field that owns something down to its reason, `holds `Counted`
   in `counted`, which has a `destruct``. A field whose class has `own`
   fields keeps the phrase of the class itself. Writes into out. */
static void owns_reason(char *out, size_t size, const struct type *t)
{
    const struct struct_field *f;
    const struct type *inner;
    char sub[160];

    if (t->kind == TYPE_CLASS && own_field_in_chain(t)) {
        text_format(out, size, "%s", own_fields_phrase);
        return;
    }
    if (t->kind == TYPE_CLASS && destruct_in_chain(t)) {
        text_format(out, size, "has a `destruct`");
        return;
    }
    f = owning_field(t);
    inner = f != NULL ? f->type : NULL;
    while (inner != NULL &&
           (inner->kind == TYPE_ARRAY || inner->kind == TYPE_OPTIONAL)) {
        inner = inner->element;
    }
    if (inner == NULL || (inner->kind != TYPE_CLASS &&
                          inner->kind != TYPE_STRUCT &&
                          inner->kind != TYPE_TUPLE)) {
        text_format(out, size, "%s", own_fields_phrase);
        return;
    }
    owns_reason(sub, sizeof sub, inner);
    if (inner->kind == TYPE_CLASS && strcmp(sub, own_fields_phrase) == 0) {
        text_format(out, size, "%s", own_fields_phrase);
        return;
    }
    /* An element of a tuple is named `_0` upwards inside the compiler,
       and the program writes it as its number. */
    if (t->kind == TYPE_TUPLE && f->name.length > 1 && f->name.text[0] == '_') {
        text_format(out, size, "holds `%s` in `%.*s`, which %s",
                    sema_tn(inner), (int)f->name.length - 1, f->name.text + 1,
                    sub);
        return;
    }
    text_format(out, size, "holds `%s` in `%.*s`, which %s", sema_tn(inner),
                (int)f->name.length, f->name.text, sub);
}

const char *sema_owns_phrase(const struct type *t)
{
    /* DESIGN: the phrase stands in one of two buffers that take turns,
       so the phrases of two calls stay apart while one message holds
       both, and the next call but one writes a buffer again. The phrase
       is read before then, since each caller formats its message at
       once. The checker runs on one thread, the work thread of
       platform_run_on_stack, so no two calls race on a buffer. */
    static char buffers[2][160];
    static size_t next;
    char *buffer = buffers[next++ % 2];

    while (t != NULL && (t->kind == TYPE_ARRAY || t->kind == TYPE_OPTIONAL)) {
        t = t->element;
    }
    if (t == NULL || t->kind != TYPE_CLASS) {
        return "owns what its parts own";
    }
    owns_reason(buffer, sizeof buffers[0], t);
    return buffer;
}

/* DESIGN: one rule says what owns something. A type owns something when
   its teardown does anything: an `own` field, a part that owns something,
   or a `destruct` of its own in its chain. `sema_needs_teardown` is that
   rule. A value of an owning type is not copied by `=`, `let` or `if
   let`. `dup` copies a value of a type parameter alone, until step D12b
   of sprint 2 of v2 removes it. */
bool sema_type_owns(const struct type *t)
{
    while (t != NULL && (t->kind == TYPE_ARRAY || t->kind == TYPE_OPTIONAL)) {
        t = t->element;
    }
    return t != NULL && t->kind != TYPE_FN && sema_needs_teardown(t);
}

/* Whether e reads a value that already lives somewhere. A literal, a
   call and `dup(x)` make a fresh one instead. */
static bool reads_existing(const struct expr *e)
{
    switch (e->kind) {
    case EXPR_NAME:
    case EXPR_FIELD:
    case EXPR_INDEX:
        return true;
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR;
    case EXPR_CAST:
        /* `as` to the type a value has already gives that value, by R059
           of "Rules of 2026-10-13", and no fresh one. */
        return !e->as.cast.test && e->type != NULL &&
               e->type == e->as.cast.operand->type &&
               reads_existing(e->as.cast.operand);
    default:
        return false;
    }
}

/* Whether the value of e is one that already lives somewhere, which a
   copy gives a second owner: what reads_existing names, and `a ?? b` where
   either side is such a value. T397 of docs/audit/tests-findings.md. */
static bool copies_existing(const struct expr *e)
{
    if (e->kind == EXPR_BINARY && e->as.binary.op == TOKEN_QUESTION_QUESTION) {
        return copies_existing(e->as.binary.left) ||
               copies_existing(e->as.binary.right);
    }
    if (e->kind == EXPR_CAST && !e->as.cast.test && e->type != NULL &&
        e->type == e->as.cast.operand->type) {
        return copies_existing(e->as.cast.operand);
    }
    return reads_existing(e);
}

/* DESIGN: an `own` parameter owns its value, so `=`, `let`, `if let` and
   `let ... else` move one that owns memory or has a teardown rather than
   copy it, and the function tears it down no more. A copy would run the
   teardown twice, once for the parameter and once for the place. A value
   of a type parameter may own memory in a copy, so it moves as well.
   into names the place. Returns whether value moved.

   DESIGN: in generic code a local of a type parameter, or of a value that
   holds one in place, moves on `let` and `=` too, for every `T`. The
   checker cannot know whether the `T` of a copy owns something, and the
   copy for an owning `T` would otherwise give the value two owners. `dup`
   is the copy. */
static bool moves_own_param(struct checker *c, struct expr *value,
                            struct name into)
{
    struct symbol *sym = value->kind == EXPR_NAME ? value->symbol : NULL;
    bool generic_local = sym != NULL && sym->kind == SYMBOL_LOCAL &&
                         !sym->caught && value->type != NULL &&
                         holds_param(value->type);

    if (sym == NULL || !(sym->own_param || generic_local) ||
        value->type == NULL || sema_is_error(value->type) ||
        value->type->kind == TYPE_FN ||
        !(sema_type_owns(value->type) || sema_needs_teardown(value->type) ||
          sema_has_params(value->type))) {
        return false;
    }
    sema_move_local(c, value, &into);
    return true;
}

void sema_bind_value(struct checker *c, struct expr *value, struct name into,
                     const struct type *t)
{
    if (!moves_own_param(c, value, into)) {
        sema_refuse_owned_copy(c, value, t);
    }
}

/* DESIGN: `=` refuses to copy an existing value that owns memory, since
   the bytes would give it two owners. A fresh value on the right has no
   other owner, so `=` moves it. The bytes it replaces are not destroyed:
   the element of an `alloc(T, n)` it fills has no value yet. */
void sema_refuse_owned_copy(struct checker *c, const struct expr *value,
                            const struct type *t)
{
    if (sema_refuse_caller_value(c, value)) {
        return;
    }
    if (!sema_is_error(t) && sema_type_owns(t) && copies_existing(value)) {
        sema_error_at(c, value->pos, "`%s` %s, and `=` does not copy it",
                      sema_tn(t), sema_owns_phrase(t));
    }
}

/* Whether parameter index of callee is `own`. */
bool sema_owned_param(const struct symbol *callee, size_t index)
{
    return callee != NULL && callee->owned != NULL &&
           index < callee->owned_count && callee->owned[index];
}

/* The largest `align(N)` of t and of the parts it holds in place, or 0.
   A packed type puts its fields at any offset, so it has its own N
   alone. answered holds the types with fields met in this walk. */
static uint64_t declared_align(const struct type *t, struct ptr_set *answered)
{
    uint64_t align;
    size_t i;

    if (t == NULL) {
        return 0;
    }
    if (t->kind == TYPE_ARRAY || t->kind == TYPE_OPTIONAL) {
        return declared_align(t->element, answered);
    }
    if ((t->kind != TYPE_STRUCT && t->kind != TYPE_CLASS &&
         t->kind != TYPE_TUPLE) ||
        !ptr_set_add(answered, t)) {
        return 0;
    }
    align = t->align;
    for (i = 0; !t->packed && i < t->field_count; i++) {
        uint64_t part = declared_align(t->fields[i].type, answered);
        align = part > align ? part : align;
    }
    return align;
}

/* DESIGN: every type the language builds in aligns to 16 at most on every
   target. An alignment above that comes from `align(N)` alone, which is a
   number of the source. The checker therefore knows the alignment of a
   type that malloc does not cover, without a layout. */
uint64_t sema_declared_align(const struct type *t)
{
    struct ptr_set answered;
    uint64_t align;

    memset(&answered, 0, sizeof answered);
    align = declared_align(t, &answered);
    ptr_set_free(&answered);
    return align;
}

/* Whether a value of t may own something in a copy of a generic: a type
   parameter, or a value that holds one in place. A pointer or a slice
   to one owns nothing. */
static bool holds_param(const struct type *t)
{
    size_t i;

    switch (t->kind) {
    case TYPE_PARAM:
        return true;
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return holds_param(t->element);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (holds_param(t->params[i])) {
                return true;
            }
        }
        return false;
    case TYPE_STRUCT:
    case TYPE_CLASS:
        return sema_has_params(t);
    default:
        return false;
    }
}

/* DESIGN: a parameter that is not `own` belongs to the caller, so a copy
   of its bytes would give what it owns two owners, the caller and the
   place. It leaves the function in no way that gives it one: not by `let`
   or `=`, not in a tuple, struct or class literal, not as an
   `own` argument and not by `return`. That holds for a parameter whose
   value owns something and, in generic code, for one whose type holds a
   type parameter, since the `T` of a copy may own something, whatever `T`
   is. The message names the fixes: `own` takes the value over, and `dup`
   copies a value of a type parameter. Returns whether value was refused. */
bool sema_refuse_caller_value(struct checker *c, const struct expr *value)
{
    const struct symbol *sym =
        value->kind == EXPR_NAME ? value->symbol : NULL;
    const struct type *t = value->type;

    if (sym == NULL || sym->kind != SYMBOL_PARAM || sym->own_param ||
        sym->caught || t == NULL || sema_is_error(t) || t->kind == TYPE_FN ||
        !(sema_type_owns(t) || holds_param(t))) {
        return false;
    }
    if (t->kind == TYPE_PARAM) {
        sema_error_at(c, value->pos, "`%.*s` belongs to the caller and does "
                      "not move. Mark it `own` to take it over, or copy it "
                      "with `dup(%.*s)`", (int)sym->name.length,
                      sym->name.text, (int)sym->name.length, sym->name.text);
        return true;
    }
    sema_error_at(c, value->pos, "`%.*s` belongs to the caller and does not "
                  "move. Mark it `own` to take it over",
                  (int)sym->name.length, sym->name.text);
    return true;
}

/* DESIGN: an owning local named in a tuple literal, an array literal, a
   struct literal or a class literal moves
   into it, as into an `own` parameter. A copy would give what it owns two owners, the
   local and the literal, and both would tear it down. So does an `own`
   parameter, and a local of a type parameter, which may own something in
   a copy. A parameter that is not `own` belongs to the caller, and
   `sema_refuse_owned_copy` refuses it. Anything else that reads an
   existing value is refused as `=` refuses it. */
bool sema_literal_moves(const struct expr *value)
{
    const struct symbol *sym =
        value->kind == EXPR_NAME ? value->symbol : NULL;
    const struct type *t = value->type;

    if (sym == NULL || t == NULL || sema_is_error(t) || t->kind == TYPE_FN ||
        (sym->kind != SYMBOL_LOCAL && sym->kind != SYMBOL_PARAM) ||
        (sym->kind == SYMBOL_PARAM && !sym->own_param) || sym->caught) {
        return false;
    }
    if (sema_type_owns(t) || sema_needs_teardown(t)) {
        return true;
    }
    return holds_param(t) && (sym->kind == SYMBOL_LOCAL || sym->own_param);
}

/* DESIGN: the parts move once the literal has read every part, so a part
   after the local may still read it, and lowering clears the local's
   tables after the last part is stored. literal names the type of the
   literal. */
void sema_move_into_literal(struct checker *c, struct expr *value,
                            const char *literal)
{
    struct name into;
    char *text;
    size_t length;

    /* The error a handler binds is stored into no literal. */
    sema_refuse_escaping_error(c, value);
    if (!sema_literal_moves(value)) {
        return;
    }
    length = strlen(literal);
    text = types_alloc_array(c->arena, length + 1, 1);
    memcpy(text, literal, length + 1);
    into.text = text;
    into.length = length;
    sema_move_local(c, value, &into);
}

/* The name a message gives the place e: a variable, the last field of
   a path or the base of an element. Empty for any other expression. */
struct name sema_place_name(const struct expr *e)
{
    static const struct name none_name = {"", 0};

    while (e != NULL) {
        switch (e->kind) {
        case EXPR_NAME:
            return e->as.name;
        case EXPR_FIELD:
            return e->as.field.name;
        case EXPR_INDEX:
            e = e->as.index.base;
            break;
        case EXPR_UNARY:
            e = e->as.unary.operand;
            break;
        default:
            return none_name;
        }
    }
    return none_name;
}

/* The name of the function sym without the class before it. */
static struct name bare_name(const struct symbol *sym)
{
    struct name n = sym->name;
    size_t i;

    for (i = n.length; i > 0; i--) {
        if (n.text[i - 1] == '.') {
            n.text += i;
            n.length -= i;
            break;
        }
    }
    return n;
}

/* DESIGN: a local passed to an `own` parameter moves, and so does an `own`
   parameter that `=` or `let` stores. The checker marks the move, and no
   check refuses a use of the local after it. A `defer` that names the local
   runs at an exit after the move, and a closure that captures it may run
   later, so both are refused, and so is a move inside a closure, which may
   run more than once. A parameter that is not `own` belongs to the caller,
   so one whose value may own memory does not move, as
   `sema_refuse_caller_value` says. Returns whether e moved. */
bool sema_move_local(struct checker *c, struct expr *e,
                     const struct name *into)
{
    struct symbol *sym = e->symbol;

    if (c->ctx.quiet > 0) {
        return true;
    }
    if (sym->frame != c->ctx.function) {
        sema_error_at(c, e->pos, "`%.*s` is captured, and a closure does not "
                      "move what it captures", (int)sym->name.length,
                      sym->name.text);
        return false;
    }
    if (sym->captured) {
        sema_error_at(c, e->pos, "`%.*s` is captured by a closure, which may "
                      "read it after it moves into `%.*s`",
                      (int)sym->name.length, sym->name.text,
                      (int)into->length, into->text);
        return false;
    }
    if (sym->deferred) {
        sema_error_at(c, e->pos, "`%.*s` moves into `%.*s` while a `defer` "
                      "names it", (int)sym->name.length, sym->name.text,
                      (int)into->length, into->text);
        return false;
    }
    if (sema_refuse_caller_value(c, e)) {
        return false;
    }
    e->moves = true;
    sym->moved = true;
    return true;
}

/* DESIGN: a value that owns nothing and holds no pointer is copied into
   an `own` parameter and does not move, so a caller that passes `int`
   locals to `max<T>(own a: T, own b: T)` keeps them. The type is concrete
   at the call site. A value that owns something, one of a type parameter
   and one that holds a pointer move, since the callee takes over what a
   pointer reaches. */
static bool moves_at_call(const struct type *t)
{
    return sema_type_owns(t) || sema_needs_teardown(t) ||
           holds_param(t) || !types_pointer_free(t);
}

/* DESIGN: the error a handler binds moves into an `own` parameter, and
   the handler then holds it no longer, as after `return e`. Lowering
   writes `none` into the handler's copy at the move, so the delete on
   every exit after it passes over the error. The error is not named
   after the move, so the checker refuses a mention after it in the order
   of the text. That order is the order of execution unless a loop inside
   the handler repeats the move, or a `defer` that the handler
   registered names the error at an exit after it. Both are
   refused.

   DESIGN: any other local moves by `sema_move_local`. A literal or a
   call result passed there has no other owner and needs nothing. Any
   other place holds a value that stays where it is, so one that owns
   memory is refused, as `=` refuses it. */
bool sema_move_caught(struct checker *c, const struct symbol *callee,
                       struct expr *arg)
{
    struct symbol *moved = arg->symbol;

    if (c->loop_depth > moved->caught_loops) {
        sema_error_at(c, arg->pos,
                      "`%.*s` moves into `%.*s` inside a loop of its "
                      "handler, which would move it again",
                      (int)arg->as.name.length, arg->as.name.text,
                      (int)callee->name.length, callee->name.text);
        return false;
    }
    if (moved->deferred) {
        sema_error_at(c, arg->pos,
                      "`%.*s` moves into `%.*s` while a `defer` of its "
                      "handler names it",
                      (int)arg->as.name.length, arg->as.name.text,
                      (int)callee->name.length, callee->name.text);
        return false;
    }
    arg->moves = true;
    moved->moved_into = callee;
    return true;
}

void sema_note_move(struct checker *c, const struct symbol *callee,
                    size_t index, struct expr *arg)
{
    struct symbol *moved = arg->kind == EXPR_NAME ? arg->symbol : NULL;
    struct name by;

    if (callee == NULL || callee->owned == NULL ||
        index >= callee->owned_count || !callee->owned[index] ||
        c->ctx.quiet > 0 || arg->type == NULL || sema_is_error(arg->type)) {
        return;
    }
    if (moved != NULL && moved->caught) {
        sema_move_caught(c, callee, arg);
        return;
    }
    by = bare_name(callee);
    if (!moves_at_call(arg->type)) {
        return;
    }
    if (moved != NULL &&
        (moved->kind == SYMBOL_LOCAL || moved->kind == SYMBOL_PARAM)) {
        sema_move_local(c, arg, &by);
        return;
    }
    if (sema_type_owns(arg->type) && copies_existing(arg)) {
        sema_error_at(c, arg->pos, "`%s` %s, and a value that stays where it "
                      "is does not move into `%.*s`",
                      sema_tn(arg->type), sema_owns_phrase(arg->type),
                      (int)by.length, by.text);
    }
}
