/* The checks of statements and function bodies: narrowing, assignment,
   `switch`, `main` and the `tests` blocks, and the views an `as` gives. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* Whether s is a call of a function that returns `never`, which ends its
   path as `return` does. */
bool sema_calls_never(const struct stmt *s)
{
    const struct expr *e = s->kind == STMT_EXPR ? s->as.expr : NULL;
    const struct type *t = e != NULL && e->kind == EXPR_CALL &&
                                   e->as.call.callee != NULL
                               ? e->as.call.callee->type
                               : NULL;

    return t != NULL && t->kind == TYPE_FN && t->never;
}

/* Whether a statement inside a loop is a `break` of that loop. The walk
   stops at a loop inside, whose `break` is its own, and never enters an
   anonymous function. */
static bool finds_break(void *data, const struct stmt *s)
{
    bool *found = data;

    switch (s->kind) {
    case STMT_BREAK:
        *found = true;
        return false;
    case STMT_WHILE:
    case STMT_FOR:
        return false;
    default:
        return true;
    }
}

/* DESIGN: R003 of "Rules of 2026-10-13". A `while true` without a
   `break` of its own never goes on to the statement after it, so it ends
   the path as `return` does. The rule reads the form alone: the
   condition is the literal `true`. */
static bool loops_forever(const struct stmt *s, const struct loop_breaks *by)
{
    struct ast_visitor v = {NULL, finds_break, NULL, NULL};
    bool found = false;

    if (s->kind != STMT_WHILE || s->as.loop.cond->kind != EXPR_BOOL ||
        !s->as.loop.cond->as.boolean) {
        return false;
    }
    if (by != NULL) {
        return !by->breaks(by->data, s);
    }
    v.data = &found;
    ast_walk_block(&v, s->as.loop.body);
    return !found;
}

/* DESIGN: R003 of "Rules of 2026-10-13". A `switch` ends the path when
   every arm and the `else` end it, by the rule ends. Without an `else`
   it must run an arm for every value, which a `switch` on an enum
   does, since the checker refuses one that misses a value. A
   `switch` on an integer or a `str` without `else` runs no arm for the
   other values and goes on. */
static bool switch_ends(const struct stmt *s,
                        bool (*ends)(const struct stmt *,
                                     const struct loop_breaks *),
                        const struct loop_breaks *by)
{
    const struct type *over = s->as.switch_stmt.value->type;
    const struct stmt *otherwise = s->as.switch_stmt.otherwise;
    size_t i;

    if (otherwise == NULL && (over == NULL || over->kind != TYPE_ENUM)) {
        return false;
    }
    for (i = 0; i < s->as.switch_stmt.count; i++) {
        if (!ends(s->as.switch_stmt.arms[i].body, by)) {
            return false;
        }
    }
    return otherwise == NULL || ends(otherwise, by);
}

bool sema_switch_runs_an_arm(const struct stmt *s)
{
    const struct type *over = s->as.switch_stmt.value->type;

    return over != NULL && over->kind == TYPE_ENUM;
}

static bool stmt_returns(const struct stmt *s, const struct loop_breaks *by);

/* Whether the arm of a `switch`, a statement or a block, ends the path
   of its function. */
static bool arm_returns(const struct stmt *body, const struct loop_breaks *by)
{
    return body->kind == STMT_BLOCK ? sema_block_returns(body->as.block)
                                    : stmt_returns(body, by);
}

/* The missing-return rule decides from the form alone. */
static bool stmt_returns(const struct stmt *s, const struct loop_breaks *by)
{
    size_t i;

    if (s->kind == STMT_RETURN || s->kind == STMT_FAIL || sema_calls_never(s)) {
        return true;
    }
    if (s->kind == STMT_SWITCH && !s->as.switch_stmt.if_let) {
        return switch_ends(s, arm_returns, by);
    }
    if (loops_forever(s, by)) {
        return true;
    }
    /* A block returns when its last statement does, which is also the
       form the checker writes for an `if let` on a `?T`: a `let` and an
       `if` with an `else`. */
    if (s->kind == STMT_BLOCK) {
        return sema_block_returns(s->as.block);
    }
    /* `if let` is an `if` with an `else`, whose two blocks are the arm
       and the `else` of its switch. */
    if (s->kind == STMT_SWITCH && s->as.switch_stmt.if_let) {
        return sema_block_returns(s->as.switch_stmt.arms[0].body->as.block) &&
               sema_block_returns(s->as.switch_stmt.otherwise->as.block);
    }
    if (s->kind == STMT_IF && s->as.if_chain.else_body != NULL) {
        for (i = 0; i < s->as.if_chain.count; i++) {
            if (!sema_block_returns(s->as.if_chain.branches[i].body)) {
                return false;
            }
        }
        return sema_block_returns(s->as.if_chain.else_body);
    }
    return false;
}

bool sema_block_returns(const struct block *b)
{
    return b->count > 0 && stmt_returns(b->stmts[b->count - 1], NULL);
}

static bool block_leaves(const struct block *b, const struct loop_breaks *by);

/* DESIGN: whether s hands control out of the block it stands in, which
   is what `if p == none { return; }` and the `else` of a `let` need. It
   reads the form alone, as the missing-return rule does. `break` and
   `continue` leave the block as surely as `return` does, and `yield`
   ends the handler it stands in. */
static bool stmt_leaves(const struct stmt *s, const struct loop_breaks *by)
{
    size_t i;

    switch (s->kind) {
    case STMT_RETURN:
    case STMT_FAIL:
    case STMT_BREAK:
    case STMT_CONTINUE:
    case STMT_YIELD:
        return true;
    case STMT_EXPR:
        return sema_calls_never(s);
    case STMT_BLOCK:
        return block_leaves(s->as.block, by);
    case STMT_SWITCH:
        if (!s->as.switch_stmt.if_let) {
            return switch_ends(s, stmt_leaves, by);
        }
        return block_leaves(s->as.switch_stmt.arms[0].body->as.block, by) &&
               block_leaves(s->as.switch_stmt.otherwise->as.block, by);
    case STMT_WHILE:
        return loops_forever(s, by);
    case STMT_IF:
        if (s->as.if_chain.else_body == NULL) {
            return false;
        }
        for (i = 0; i < s->as.if_chain.count; i++) {
            if (!block_leaves(s->as.if_chain.branches[i].body, by)) {
                return false;
            }
        }
        return block_leaves(s->as.if_chain.else_body, by);
    default:
        return false;
    }
}

/* Whether control never goes on to the statement after s. Lowering asks
   for a `switch` and a loop, whose blocks after them no path reaches. */
bool sema_ends_path(const struct stmt *s, const struct loop_breaks *by)
{
    return stmt_leaves(s, by);
}

static bool block_leaves(const struct block *b, const struct loop_breaks *by)
{
    return b->count > 0 && stmt_leaves(b->stmts[b->count - 1], by);
}

static void check_condition(struct checker *c, struct expr *cond)
{
    struct type *t = sema_check_expr(c, cond, NULL);

    if (!sema_is_error(t) && t->kind != TYPE_BOOL) {
        sema_error_at(c, cond->pos, "a condition has type `bool`, found `%s`",
                      sema_tn(t));
    }
}

/* DESIGN: a check narrows a name and nothing else. `p != none` proves
   something about the variable p, while `q.next != none` proves it about
   a field that any call in the block may write. The name is what the
   specification narrows, and a field keeps its declared type. */
static struct symbol *checked_against_none(const struct expr *cond,
                                           enum token_kind op)
{
    const struct expr *value;

    if (cond->kind != EXPR_BINARY || cond->as.binary.op != op) {
        return NULL;
    }
    if (cond->as.binary.left->kind == EXPR_NONE) {
        value = cond->as.binary.right;
    } else if (cond->as.binary.right->kind == EXPR_NONE) {
        value = cond->as.binary.left;
    } else {
        return NULL;
    }
    if (value->kind != EXPR_NAME || value->symbol == NULL ||
        !types_is_nullable(value->symbol->type)) {
        return NULL;
    }
    return (value->symbol->kind == SYMBOL_LOCAL ||
            value->symbol->kind == SYMBOL_PARAM)
               ? value->symbol
               : NULL;
}

/* DESIGN: the names cond proves hold a pointer, when it is true and when
   it is false. `a && b` proves both sides when it is true and neither
   when it is false, because either side may have failed. `a || b` is the
   mirror of it. That is why the narrowing of an `&&` chain reaches the
   body of the `if` and the narrowing of an `||` chain does not. */
void sema_proved_names(const struct expr *cond, bool want_true,
                       struct proved *out)
{
    struct symbol *one;
    size_t i;

    if (cond == NULL) {
        return;
    }
    if (cond->kind == EXPR_UNARY && cond->as.unary.op == TOKEN_BANG) {
        sema_proved_names(cond->as.unary.operand, !want_true, out);
        return;
    }
    if (cond->kind == EXPR_BINARY &&
        (cond->as.binary.op == TOKEN_AND_AND ||
         cond->as.binary.op == TOKEN_OR_OR)) {
        if ((cond->as.binary.op == TOKEN_AND_AND) != want_true) {
            return;
        }
        sema_proved_names(cond->as.binary.left, want_true, out);
        sema_proved_names(cond->as.binary.right, want_true, out);
        return;
    }
    one = checked_against_none(cond, want_true ? TOKEN_NE : TOKEN_EQ);
    if (one == NULL) {
        return;
    }
    for (i = 0; i < out->count; i++) {
        if (out->names[i] == one) {
            return;
        }
    }
    out->names = alloc_grow(out->names, &out->capacity, out->count,
                            sizeof *out->names);
    out->names[out->count++] = one;
}

void sema_proved_free(struct proved *p)
{
    free(p->names);
    p->names = NULL;
    p->count = 0;
    p->capacity = 0;
}

/* The `*T` that a check proved of sym. */
struct type *sema_proved_type(struct checker *c, const struct symbol *sym)
{
    return types_without_none(c->types, sym->type);
}

/* Check b with each of count names narrowed inside it, and nowhere
   else. */
static void check_block_narrowing(struct checker *c, struct block *b,
                                  struct symbol **proved, size_t count);

/* DESIGN: `e[i] = v` on a type with the `index` or the `set_index` hook
   is the call `e.set_index(i, v)`, and the statement becomes that call.
   A type with `index` alone is read-only through `e[i]`. A compound
   assignment would compute e and i once for the read and once for the
   write, so it is refused, and `e[i] = e[i] + v` says what runs. */
/* The refusal of a compound assignment, the statement s, to `e[i]`
   through the hooks. Every compound spelling is its binary operator and
   `=`. */
static void refuse_compound_index(struct checker *c, const struct stmt *s)
{
    char spelling[OP_TEXT];
    const char *o = sema_op_text(s->as.assign.op, spelling);

    sema_error_at(c, s->pos, "`%s` takes no `operator fn set_index`, and "
                  "`e[i] = e[i] %.*s v` writes it", o, (int)strlen(o) - 1, o);
}

bool sema_set_index(struct checker *c, struct stmt *s)
{
    struct expr *target = s->as.assign.target;
    struct expr *base = target->as.index.base;
    struct expr *index = target->as.index.index;
    struct expr **args;
    struct type *t = sema_check_expr(c, base, NULL);

    if (!sema_is_error(t) && t->kind == TYPE_PARAM) {
        if (!sema_is_error(sema_param_index(c, target, t, true)) &&
            s->as.assign.op != TOKEN_ASSIGN) {
            refuse_compound_index(c, s);
        }
        sema_check_expr(c, s->as.assign.value, NULL);
        return true;
    }
    if (sema_is_error(t) || (sema_hook(t, LANG_HOOK_INDEX) == NULL &&
                             sema_hook(t, LANG_HOOK_SET_INDEX) == NULL)) {
        return false;
    }
    if (sema_hook(t, LANG_HOOK_SET_INDEX) == NULL) {
        sema_error_at(c, target->pos, "`%s` has no `operator fn set_index`, "
                      "which `e[i] = v` calls", sema_tn(t));
        sema_check_expr(c, s->as.assign.value, NULL);
        return true;
    }
    if (s->as.assign.op != TOKEN_ASSIGN) {
        refuse_compound_index(c, s);
        sema_check_expr(c, s->as.assign.value, NULL);
        return true;
    }
    args = types_alloc_array(c->arena, 2, sizeof *args);
    args[0] = index;
    args[1] = s->as.assign.value;
    s->kind = STMT_EXPR;
    s->as.expr = sema_hook_call(c, base, LANG_HOOK_SET_INDEX, args, 2);
    sema_check_expr(c, s->as.expr, NULL);
    return true;
}

/* The target `e[i]` of an assignment that sema_set_index gave back,
   which checked e. The reading of the target takes the type of e as it
   stands, so an error in e is reported once and an `own` argument of a
   call in e moves once. The mark lasts for this reading alone and the
   tree keeps none. */
static struct type *check_index_target(struct checker *c,
                                       struct expr *target)
{
    struct expr *base = target->as.index.base;
    bool marked = base->prechecked;
    struct type *t;

    base->prechecked = true;
    t = sema_check_expr(c, target, NULL);
    base->prechecked = marked;
    return t;
}

/* Mark sym, the element variable of the `for` s over a sequence. It is
   a copy of each element in the form `for x in e`, and a pointer to it in
   the form `for x in &e`. */
static void mark_walked(const struct stmt *s, struct symbol *sym)
{
    if (sym == NULL || s->as.for_loop.over == NULL) {
        return;
    }
    if (s->as.for_loop.by_pointer) {
        sym->walks = s->as.for_loop.over;
        return;
    }
    sym->copy_of.text = s->as.for_loop.over_text.bytes;
    sym->copy_of.length = s->as.for_loop.over_text.length;
    sym->walked_part = s->as.for_loop.hooks.cursor != NULL;
}

/* DESIGN: `for (k, v) in e` takes apart the tuple each element is, and
   its parts are what the type of the element says. In the form
   `for (k, v) in e` every name is a read-only copy of its part, as the
   variable of `for x in e` is. In the form `for (k, v) in &e` over a slice
   or an array the element is `*(A, B)`, which gives a pointer to every
   part. The whole element has a symbol of no scope, whose type lowering
   reads. */
static void bind_pattern(struct checker *c, struct stmt *s,
                         struct type *element)
{
    struct binding *names = s->as.for_loop.names;
    size_t count = s->as.for_loop.name_count;
    struct type *tuple = element;
    bool in_place = false;
    struct symbol *whole;
    size_t i;

    if (s->as.for_loop.over == NULL) {
        sema_error_at(c, names[0].pos, "a pattern of `for` takes apart the "
                      "tuple of each element, and a range gives integers");
        tuple = sema_builtin(c, TYPE_ERROR);
    } else if (!sema_is_error(tuple)) {
        if (s->as.for_loop.by_pointer) {
            tuple = tuple->element;
            in_place = true;
        }
        if (tuple->kind != TYPE_TUPLE) {
            sema_error_at(c, names[0].pos, "a pattern of `for` takes apart the "
                          "tuple of each element, and each element of `%.*s` "
                          "is `%s`", (int)s->as.for_loop.over_text.length,
                          s->as.for_loop.over_text.bytes, sema_tn(tuple));
            tuple = sema_builtin(c, TYPE_ERROR);
        } else if (tuple->param_count != count) {
            sema_error_at(c, names[0].pos, "`%s` has %zu elements, and the "
                          "pattern names %zu", sema_tn(tuple),
                          tuple->param_count, count);
            tuple = sema_builtin(c, TYPE_ERROR);
        }
    }
    whole = arena_alloc(c->arena, sizeof *whole);
    whole->kind = SYMBOL_LOCAL;
    whole->pos = names[0].pos;
    whole->type = element;
    s->as.for_loop.element = whole;
    if (sema_is_error(tuple)) {
        whole->type = tuple;
    }
    for (i = 0; i < count; i++) {
        struct type *part = sema_is_error(tuple) ? tuple : tuple->fields[i].type;
        struct symbol *sym =
            sema_declare(c, SYMBOL_LOCAL, &names[i].name, names[i].pos,
                         "`%.*s` is already declared in this block");
        if (in_place && !sema_is_error(part)) {
            part = types_pointer(c->types, part);
        }
        if (sym == NULL) {
            continue;
        }
        sym->type = part;
        sym->read_only = true;
        names[i].symbol = sym;
        if (!in_place) {
            sym->copy_of.text = s->as.for_loop.over_text.bytes;
            sym->copy_of.length = s->as.for_loop.over_text.length;
            sym->in_pattern = true;
            sym->walked_part = s->as.for_loop.hooks.cursor != NULL;
        }
    }
}

/* DESIGN: the variable of `for x in e` is a copy of each element, so a
   change reaches the element only through a pointer the copy holds. This
   gives the variable whose copy alone the place target would change. The
   place is the variable itself, or a field, an element of an array or an
   element of a tuple held inline in it. NULL where the path passes a
   pointer or a slice, whose change reaches what they point at. `&` of such a
   place and a part of an array in it would lead a write past `S-19` of
   docs/v2-spec.md, so they are refused as an assignment is. A call of
   a function on the copy is not refused, since no signature says whether
   it changes `self`. */
static struct symbol *walked_copy(const struct expr *target)
{
    for (;;) {
        const struct expr *base;
        if (target->kind == EXPR_NAME) {
            return target->symbol != NULL &&
                           target->symbol->copy_of.length > 0
                       ? target->symbol
                       : NULL;
        }
        if (target->kind == EXPR_FIELD) {
            base = target->as.field.base;
        } else if (target->kind == EXPR_INDEX) {
            base = target->as.index.base;
            if (base->type == NULL || base->type->kind != TYPE_ARRAY) {
                return NULL;
            }
        } else {
            return NULL;
        }
        if (base->type == NULL || base->type->kind == TYPE_POINTER) {
            return NULL;
        }
        target = base;
    }
}

/* Refuse a change of the variable sym of a `for` at pos. */
static void refuse_read_only(struct checker *c, struct pos pos,
                             const struct symbol *sym)
{
    if (sym->walked_part) {
        sema_error_at(c, pos, "`%.*s` is a copy that the iterator of `%.*s` "
                      "gives, so a change reaches no element",
                      (int)sym->name.length, sym->name.text,
                      (int)sym->copy_of.length, sym->copy_of.text);
        return;
    }
    if (sym->in_pattern) {
        sema_error_at(c, pos, "`%.*s` is a copy, write the pattern over "
                      "`&%.*s`", (int)sym->name.length, sym->name.text,
                      (int)sym->copy_of.length, sym->copy_of.text);
        return;
    }
    if (sym->caught) {
        sema_error_at(c, pos, "`%.*s` is the error of a `catch` and is "
                      "read-only", (int)sym->name.length, sym->name.text);
        return;
    }
    if (sym->copy_of.length > 0) {
        sema_error_at(c, pos, "`%.*s` is a copy, write `for %.*s in &%.*s`",
                      (int)sym->name.length, sym->name.text,
                      (int)sym->name.length, sym->name.text,
                      (int)sym->copy_of.length, sym->copy_of.text);
        return;
    }
    sema_error_at(c, pos, "`%.*s` is the variable of a `for` and is read-only",
                  (int)sym->name.length, sym->name.text);
}

bool sema_refuse_read_only(struct checker *c, struct pos pos,
                           const struct expr *place)
{
    const struct symbol *sym = walked_copy(place);

    if (sym == NULL && place->kind == EXPR_NAME && place->symbol != NULL &&
        place->symbol->read_only) {
        sym = place->symbol;
    }
    if (sym == NULL) {
        return false;
    }
    refuse_read_only(c, pos, sym);
    return true;
}

/* Whether the compound assignment op, by `S-5` of docs/v2-spec.md, does
   not apply to a target of type t. The bitwise forms, `%=` among them,
   take an integer, and the four others a number. */
static bool refuse_compound(struct checker *c, struct pos pos,
                            enum token_kind op, const struct type *t)
{
    char spelling[OP_TEXT];

    if (op == TOKEN_ASSIGN ||
        ((op == TOKEN_PLUS_ASSIGN || op == TOKEN_MINUS_ASSIGN ||
          op == TOKEN_STAR_ASSIGN || op == TOKEN_SLASH_ASSIGN)
             ? types_is_numeric(t)
             : types_is_integer(t))) {
        return false;
    }
    sema_error_at(c, pos, "`%s` does not apply to `%s`",
                  sema_op_text(op, spelling), sema_tn(t));
    return true;
}

/* Refuse the write to target where it is a byte of a `b"..."`, a `br"..."` or
   an `x"..."`, which stand in constant memory by `L-9` of docs/v2-spec.md. A
   slice written in the target and the pointer of a `for p in &b` lead to the
   same bytes. An element of a `str` is no place at all. */
static bool refuse_literal_byte(struct checker *c, const struct expr *target)
{
    const struct expr *from =
        target->kind == EXPR_INDEX ? target->as.index.base
        : target->kind == EXPR_UNARY && target->as.unary.op == TOKEN_STAR &&
                target->as.unary.operand->kind == EXPR_NAME &&
                target->as.unary.operand->symbol != NULL
            ? target->as.unary.operand->symbol->walks
            : NULL;

    while (from != NULL && from->kind == EXPR_SLICE) {
        from = from->as.slice.base;
    }
    if (from == NULL || !sema_is_constant_bytes(from)) {
        return false;
    }
    sema_error_at(c, target->pos, "the bytes of a literal are read-only, take "
                  "memory with `alloc`");
    return true;
}

static void check_assign(struct checker *c, struct stmt *s)
{
    struct expr *target = s->as.assign.target;
    struct type *t;
    struct type *v;
    enum token_kind op = s->as.assign.op;

    if (target->kind == EXPR_INDEX && sema_set_index(c, s)) {
        return;
    }
    c->no_call = target;
    t = target->kind == EXPR_INDEX ? check_index_target(c, target)
                                   : sema_check_expr(c, target, NULL);
    if (sema_is_error(t)) {
        sema_check_expr(c, s->as.assign.value, NULL);
        return;
    }
    /* A narrowed name is still a `?*T` variable, so an assignment to it
       takes the declared type and any pointer the program has. A `?T`
       narrowed to its value is the same, and `+=` and the other compound
       forms change the value it holds, which stays there. */
    if (target->kind == EXPR_NAME && target->symbol != NULL &&
        types_is_nullable(target->symbol->type) &&
        (op == TOKEN_ASSIGN || target->symbol->type->kind != TYPE_OPTIONAL)) {
        t = target->symbol->type;
        target->type = t;
    }
    /* The variable of a `for` is read-only, so the loop keeps its step
       and the sequence it walks. A change that reaches the copy of an
       element alone is refused with it. */
    if (sema_refuse_read_only(c, target->pos, target)) {
        sema_check_expr(c, s->as.assign.value, NULL);
        return;
    }
    if (!sema_is_place(target) ||
        (target->kind == EXPR_INDEX &&
         target->as.index.base->type->kind == TYPE_STR)) {
        sema_error_at(c, target->pos, "cannot assign to this expression");
        return;
    }
    if (refuse_literal_byte(c, target)) {
        sema_check_expr(c, s->as.assign.value, t);
        return;
    }
    /* A value beside a compound that does not apply is checked on its
       own, so `m += 2.0` on a struct `m` has the one message. */
    if (refuse_compound(c, s->pos, op, t)) {
        sema_check_expr(c, s->as.assign.value, NULL);
        return;
    }
    v = sema_check_expr(c, s->as.assign.value, t);
    /* The value is checked first, so that `p = p.next` still reads the
       `p` the check proved. Then the narrowing ends: what it proved is
       about the value the assignment replaced. */
    if (target->kind == EXPR_NAME && target->symbol != NULL &&
        target->type == target->symbol->type) {
        sema_end_narrowing(c, target->symbol);
    }
    if (!sema_require(c, s->as.assign.value, v, t)) {
        return;
    }
    if (op == TOKEN_ASSIGN) {
        const struct struct_field *bits = sema_bitfield_of(target);
        if (bits != NULL) {
            sema_bitfield_constant(c, s->as.assign.value, bits);
        }
        sema_refuse_class_copy(c, s->as.assign.value, t);
        /* The teardown deletes the elements of an `own` slice as well. */
        if (sema_is_own_place(target) ||
            (target->kind == EXPR_INDEX &&
             sema_is_own_place(target->as.index.base))) {
            sema_refuse_owned_literal(c, s->as.assign.value);
        }
    }
}

/* DESIGN: R010 of "Rules of 2026-10-13" refuses two arms of equal
   constants, also where one is written as `size_of(i64)` and the other
   as `8`. The checker knows no layout, so it reads a size that no target
   decides: `size_of` of a type of fixed width, alone or converted with
   `as`. A value computed from a size with an operator, and the size of a
   type the target lays out, keep their arm, as the entry under "Rules of
   2026-10-13" in docs/decisions.md records. True when s has the one
   value out on every target. */
static bool size_on_every_target(const struct symbolic *s, uint64_t *out)
{
    switch (s->kind) {
    case SYMBOLIC_INT:
        *out = s->value;
        return true;
    case SYMBOLIC_SIZE_OF:
        if (s->of->kind == TYPE_BOOL) {
            *out = 1;
            return true;
        }
        if (s->of->kind == TYPE_CHAR) {
            *out = 4;
            return true;
        }
        if (types_is_target_sized(s->of) || types_bits(s->of) == 0) {
            return false;
        }
        *out = (uint64_t)types_bits(s->of) / 8;
        return true;
    case SYMBOLIC_CAST:
        /* A size of a fixed width is at most 8, which every integer type
           holds, so the conversion keeps it. */
        return s->a->kind == SYMBOLIC_SIZE_OF &&
               size_on_every_target(s->a, out);
    default:
        return false;
    }
}

/* The integer an arm of a `switch` names on every target. False for a
   value that the target decides. */
static bool arm_integer(const struct const_value *v, uint64_t *out)
{
    if (v->kind == CONST_SYMBOLIC) {
        return size_on_every_target(v->as.symbolic, out);
    }
    if (v->kind == CONST_CHAR) {
        *out = v->as.character;
        return true;
    }
    *out = v->as.integer;
    return true;
}

/* Whether two arms of a `switch` name one value. */
static bool same_arm_value(const struct const_value *a,
                           const struct const_value *b)
{
    uint64_t x;
    uint64_t y;

    if (a->kind == CONST_TEXT || b->kind == CONST_TEXT) {
        return a->kind == b->kind &&
               a->as.text.length == b->as.text.length &&
               (a->as.text.length == 0 ||
                memcmp(a->as.text.bytes, b->as.text.bytes,
                       a->as.text.length) == 0);
    }
    /* Two values that the target decides are one value where they are
       one interned node. */
    if (a->kind == CONST_SYMBOLIC && b->kind == CONST_SYMBOLIC &&
        a->as.symbolic == b->as.symbolic) {
        return true;
    }
    return arm_integer(a, &x) && arm_integer(b, &y) && x == y;
}

/* A visit that marks a call anywhere inside an expression. */
static bool visit_call(void *data, const struct expr *e)
{
    bool *found = data;

    switch (e->kind) {
    case EXPR_CALL:
    case EXPR_ALLOC:
    case EXPR_DELETE:
    case EXPR_FORMAT:
        *found = true;
        break;
    default:
        break;
    }
    return !*found;
}

/* Whether e holds a call anywhere inside it. */
static bool expr_calls(const struct expr *e)
{
    bool found = false;
    struct ast_visitor v = {visit_call, NULL, NULL, NULL};

    v.data = &found;
    ast_walk_expr(&v, e);
    return found;
}

/* Refuse a step of zero, which would never leave the range.
   https://foundingfuture.com/programming/writing-a-compiler/02-the-anti-language/#fn:heederik
   names the loop this check remembers. */
static bool heederik_guardrail(struct checker *c, const struct expr *step,
                               uint64_t size)
{
    if (size == 0) {
        sema_error_at(c, step->pos, "the step of `by` is not 0");
    }
    return size != 0;
}

/* DESIGN: the step of a `for` range is a constant. The back end then
   knows which way the loop walks, and the checker can refuse a step of
   zero. A variable would hide both until the program hangs.

   DESIGN: the tree keeps the size of the step apart from its direction. A
   negative step over an unsigned range visits the values of the positive
   one in reverse, as S-18 of docs/v2-spec.md has it, and no value of the
   type of the range holds its sign. So the step is an expression of its own,
   an `int` where nothing in it says otherwise, and `by -1 - 2` stands over a
   `u64`. A literal alone takes the type of the range, since one of a `u64`
   may pass every `int`. The size alone fits the type of the range, where
   the loop counts with it, and `by -128` stands over an `i8`. */
static void check_step(struct checker *c, struct stmt *s, struct type *element)
{
    struct expr *step = s->as.for_loop.step;
    struct const_value v;
    struct type *type =
        sema_check_expr(c, step, step->kind == EXPR_INT ? element : NULL);
    uint64_t size;
    bool down;

    if (sema_is_error(type)) {
        return;
    }
    if (!types_is_integer(type)) {
        sema_error_at(c, step->pos, "a `for` step is an integer, found `%s`",
                      sema_tn(type));
        return;
    }
    if (!sema_eval_const(c, step, &v)) {
        return;
    }
    if (v.kind == CONST_SYMBOLIC) {
        sema_error_at(c, step->pos,
                      "the step of `by` has one value on every target");
        return;
    }
    down = types_is_signed(type) && sema_signed_bits(v.as.integer) < 0;
    size = down ? 0 - v.as.integer : v.as.integer;
    if (!heederik_guardrail(c, step, size)) {
        return;
    }
    if (!sema_is_error(element) && !types_step_fits(element, size, down)) {
        sema_error_at(c, step->pos, "the step `%s%llu` does not fit `%s`",
                      down ? "-" : "", (unsigned long long)size,
                      sema_tn(element));
        return;
    }
    s->as.for_loop.step_value = size;
    s->as.for_loop.step_down = down;
}

/* The name of the function it in a message, into text: `f` in
   backquotes, or the anonymous function. */
static void name_function(char *text, size_t size, const struct item *it)
{
    if (it->enclosing != NULL || it->name.length == 0) {
        text_format(text, size, "the anonymous function");
        return;
    }
    text_format(text, size, "`%.*s`", (int)it->name.length, it->name.text);
}

/* DESIGN: a `may fail` function writes what it computes through its out
   pointer and keeps `?*Error` for the error channel. `return` therefore
   names the declared result and not the result of the ABI. */
struct type *sema_declared_result(struct checker *c)
{
    const struct item *it = c->ctx.function;
    const struct type *t = it->symbol->type;

    if (!it->may_fail) {
        return t->result;
    }
    /* An anonymous function may take its result from the target, so the
       result is read from the out pointer of its type. */
    return t->has_out ? t->params[t->param_count - 1]->element
                      : sema_builtin(c, TYPE_VOID);
}

/* DESIGN: `let (a, b) = e;` and `for i, x in items` are one rule. The
   names take the elements of a tuple in order and each becomes a local
   of the type of its element. Nothing else destructures: not a parameter
   list, and not a name inside another pair of parentheses. read_only
   marks the names of a `for`, which its body may not write. */
static void bind_elements(struct checker *c, struct binding *names,
                          size_t count, struct type *t, struct pos pos,
                          bool read_only)
{
    size_t i;

    if (!sema_is_error(t) && t->kind != TYPE_TUPLE) {
        sema_error_at(c, pos, "a destructuring takes a tuple, found `%s`",
                      sema_tn(t));
        t = sema_builtin(c, TYPE_ERROR);
    } else if (!sema_is_error(t) && t->param_count != count) {
        sema_error_at(c, pos,
                      "`%s` has %zu elements, and the destructuring names "
                      "%zu", sema_tn(t), t->param_count, count);
        t = sema_builtin(c, TYPE_ERROR);
    }
    for (i = 0; i < count; i++) {
        struct type *element = sema_is_error(t) ? t : t->fields[i].type;
        struct symbol *sym =
            sema_declare(c, SYMBOL_LOCAL, &names[i].name, names[i].pos,
                         "`%.*s` is already declared in this block");
        if (sym != NULL) {
            sym->type = element;
            sym->read_only = read_only;
            names[i].symbol = sym;
        }
    }
}

/* `let (a, b) = e;`. The value goes into a place of its own, which the
   statement's own symbol names and no scope holds. The names take the
   elements from there. */
static void check_destructuring_let(struct checker *c, struct stmt *s)
{
    const struct expr *let_value;
    struct symbol *value;
    struct context sized;
    struct type *t;

    sema_enter_sized(c, &sized);
    let_value = c->let_value;
    c->let_value = s->as.let.value;
    t = sema_check_expr(c, s->as.let.value, NULL);
    c->let_value = let_value;
    sema_leave(c, &sized);
    sema_refuse_escaping_error(c, s->as.let.value);
    if (!sema_is_error(t) && t->kind == TYPE_VOID) {
        sema_error_at(c, s->as.let.value->pos,
                      "a destructuring takes a tuple, found `%s`", sema_tn(t));
        t = sema_builtin(c, TYPE_ERROR);
    } else {
        sema_refuse_class_copy(c, s->as.let.value, t);
    }
    value = arena_alloc(c->arena, sizeof *value);
    value->kind = SYMBOL_LOCAL;
    value->pos = s->as.let.name_pos;
    value->type = t;
    value->address_taken = true;
    s->as.let.symbol = value;
    bind_elements(c, s->as.let.names, s->as.let.name_count, t,
                  s->as.let.name_pos, false);
}

static void check_stmt(struct checker *c, struct stmt *s);

/* The constant of one value of an arm. */
struct arm_constant {
    struct const_value value;
    size_t arm;                 /* the index of its arm */
};

/* The constants the arms before this place name, in the order of the
   text. */
struct arm_constants {
    struct arm_constant *items;
    size_t count;
};

/* Refuse the constant v at pos, a value of the arm at index arm, when an
   earlier value of the `switch` equals it, and add it to the list. */
static void add_arm_constant(struct checker *c, struct arm_constants *named,
                             const struct const_value *v, size_t arm,
                             struct pos pos)
{
    size_t i;

    for (i = 0; i < named->count; i++) {
        if (same_arm_value(&named->items[i].value, v)) {
            sema_error_at(c, pos, named->items[i].arm == arm
                                      ? "this arm names the value twice"
                                      : "this value already has an arm");
            return;
        }
    }
    named->items[named->count].value = *v;
    named->items[named->count].arm = arm;
    named->count++;
}

/* The value of an arm on an enum, whose constant is v: a value of the enum
   and the name of a constant as they stand, and a name of v in the place of
   any other. The reader of a library file asks whether the arms hold every
   value of the enum, and it folds nothing. */
static struct expr *plain_arm(struct checker *c, struct expr *value,
                              const struct const_value *v)
{
    struct const_value *kept;
    struct symbol *sym;
    struct expr *name;

    if ((value->kind == EXPR_FIELD && value->as.field.enum_value != 0) ||
        ((value->kind == EXPR_NAME || value->kind == EXPR_FIELD) &&
         value->symbol != NULL && value->symbol->kind == SYMBOL_CONST)) {
        return value;
    }
    name = sema_new_node(c, EXPR_NAME, value->pos);
    sym = arena_alloc(c->arena, sizeof *sym);
    kept = arena_alloc(c->arena, sizeof *kept);
    *kept = *v;
    memset(sym, 0, sizeof *sym);
    sym->kind = SYMBOL_CONST;
    sym->type = value->type;
    sym->value = kept;
    sym->state = EVAL_DONE;
    name->type = value->type;
    name->symbol = sym;
    return name;
}

/* Check the values of the arm at index `at` of a `switch` on a value of
   type over. Each is evaluated once. One that is no constant of the type
   is reported and compared with no other. */
static void check_arm_values(struct checker *c, const struct stmt *s,
                             size_t at, struct type *over,
                             struct arm_constants *named)
{
    const struct switch_arm *arm = &s->as.switch_stmt.arms[at];
    size_t i;

    for (i = 0; i < arm->value_count; i++) {
        struct expr *value = arm->values[i];
        struct const_value v;
        if (sema_require(c, value, sema_check_expr(c, value, over), over) &&
            sema_eval_const(c, value, &v)) {
            if (over->kind == TYPE_ENUM) {
                arm->values[i] = plain_arm(c, value, &v);
            }
            add_arm_constant(c, named, &v, at,
                             i == 0 ? arm->pos : value->pos);
        }
    }
}

/* DESIGN: a value that the switch refused, or that has an error of its
   own, has no type an arm compares with. The arm is checked for its body
   alone, and the name an `if let` binds is a local of the error type, so
   one mistake gets one message, by T024 of docs/audit/tests-findings.md.
   The bare name of an `if let` is the name it binds, by T391. */
static void check_arm_of_error(struct checker *c, const struct stmt *s,
                               const struct switch_arm *arm,
                               struct type *error)
{
    struct scope scope;
    struct symbol *bound;

    if (!s->as.switch_stmt.if_let) {
        check_stmt(c, arm->body);
        return;
    }
    sema_enter_scope(c, &scope);
    bound = sema_declare(c, SYMBOL_LOCAL, &arm->values[0]->as.name, arm->pos,
                         "`%.*s` is already declared in this block");
    if (bound != NULL) {
        bound->type = error;
    }
    check_stmt(c, arm->body);
    sema_leave_scope(c, &scope);
}

/* The type of the value of the `switch` s, or the error type after the
   message where a `switch` does not take it. */
static struct type *switched_type(struct checker *c, const struct stmt *s)
{
    struct expr *value = s->as.switch_stmt.value;
    struct type *over = sema_check_expr(c, value, NULL);

    if (sema_is_error(over)) {
        return over;
    }
    if (s->as.switch_stmt.if_let) {
        if (types_is_nullable(over)) {
            return over;
        }
        sema_error_at(c, value->pos, "`if let` takes a value that may be "
                      "`none`, found `%s`", sema_tn(over));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* R009 of "Answers of 2026-10-18": a `char` is switched as the
       integer of its scalar value. A `bool` and a value of a type
       parameter stay refused. */
    if (!types_is_integer(over) && over->kind != TYPE_CHAR &&
        over->kind != TYPE_ENUM && over->kind != TYPE_STR) {
        sema_error_at(c, value->pos,
                      "`switch` takes an enum, an integer, a `char` or a "
                      "`str`, found `%s`", sema_tn(over));
        return sema_builtin(c, TYPE_ERROR);
    }
    return over;
}

/* Every value of an enum needs an arm when a switch has no else. The
   message names the ones that have none. */
static void check_switch_covers(struct checker *c, const struct stmt *s,
                                const struct type *over,
                                const struct arm_constants *named)
{
    struct text missing = {0};
    size_t i;
    size_t j;

    for (i = 0; i < over->field_count; i++) {
        bool covered = false;
        for (j = 0; j < named->count && !covered; j++) {
            covered = named->items[j].value.as.integer ==
                      over->fields[i].number;
        }
        if (!covered) {
            text_appendf(&missing, "%s`%s.%.*s`",
                         missing.length > 0 ? ", " : "", sema_tn(over),
                         (int)over->fields[i].name.length,
                         over->fields[i].name.text);
        }
    }
    if (missing.length > 0) {
        sema_error_at(c, s->pos, "the `switch` misses %s",
                      text_cstr(&missing));
    }
    text_free(&missing);
}

/* The test of the checked value e as `value != none`, written over e. */
static void test_of(struct checker *c, struct expr *e, struct type *t)
{
    struct expr *value = sema_new_node(c, e->kind, e->pos);
    struct expr *none = sema_new_node(c, EXPR_NONE, e->pos);
    struct pos pos = e->pos;

    *value = *e;
    /* A failing call writes its result into its own node, which is value
       from here on. Left on e, the place named the comparison, which
       holds the call, and the copy of a tree walked the two without end.
       T429 of docs/audit/tests-findings.md. */
    if (value->kind == EXPR_CALL && value->as.call.out == e) {
        value->as.call.out = value;
    }
    none->type = types_is_nullable(t) ? t : types_with_none(c->types, t);
    memset(e, 0, sizeof *e);
    e->kind = EXPR_BINARY;
    e->pos = pos;
    e->as.binary.op = TOKEN_NE;
    e->as.binary.left = value;
    e->as.binary.right = none;
    e->type = sema_builtin(c, TYPE_BOOL);
}

/* A new statement of kind at pos. */
static struct stmt *new_stmt(struct checker *c, enum stmt_kind kind,
                             struct pos pos)
{
    struct stmt *s = arena_alloc(c->arena, sizeof *s);

    s->kind = kind;
    s->pos = pos;
    return s;
}

/* DESIGN: `if let m = e { } else { }` on a value that may be `none`
   binds m in the first block, where it holds one, and
   runs the `else` where it does not. The checker writes it as the block
   `{ let m = e; if m != none { } else { } }` with m narrowed in the first
   block, so lowering reads a `let` and an `if`. The `else` is checked
   before m is declared, so it does not see m. A closure in the block
   reads m narrowed when nothing in the block can assign it, which the
   `if let` form promises: m holds the value. */
static void if_let_none(struct checker *c, struct stmt *s, struct type *t)
{
    struct switch_arm *arm = &s->as.switch_stmt.arms[0];
    struct expr *value = s->as.switch_stmt.value;
    struct block *otherwise = s->as.switch_stmt.otherwise->as.block;
    struct block *body = arm->body->as.block;
    struct stmt *let = new_stmt(c, STMT_LET, s->pos);
    struct stmt *test = new_stmt(c, STMT_IF, s->pos);
    struct if_branch *branch = arena_alloc(c->arena, sizeof *branch);
    struct block *both = arena_alloc(c->arena, sizeof *both);
    struct expr *cond = sema_new_node(c, EXPR_NAME, arm->pos);
    struct name_changes changes = {0};
    struct scope scope;
    struct scope inner;
    struct symbol *sym;

    sema_check_block(c, otherwise);
    let->as.let.name = arm->values[0]->as.name;
    let->as.let.name_pos = arm->pos;
    let->as.let.value = value;
    sema_enter_scope(c, &scope);
    sym = sema_declare(c, SYMBOL_LOCAL, &let->as.let.name, arm->pos,
                       "`%.*s` is already declared in this block");
    if (sym != NULL) {
        sym->type = t;
        sym->stmt = let;
        let->as.let.symbol = sym;
        /* A failing call writes its result through a pointer into the
           local, as it does for any `let`. */
        if (value->kind == EXPR_CALL && value->as.call.out != NULL) {
            sym->address_taken = true;
        }
        cond->as.name = let->as.let.name;
        cond->symbol = sym;
        cond->type = t;
        test_of(c, cond, t);
        sema_name_changes(c, sym, body, &changes);
        sym->steady = !changes.assigned && !changes.by_closure &&
                      !changes.address_taken;
        /* DESIGN: the block starts with m narrowed, so `&m` gives a
           pointer that takes no `none`, as long as no assignment ends the
           narrowing. An address alone therefore leaves it. A closure sees
           m as declared, so an address taken there counts as an
           assignment by the closure. */
        sym->changes_known = true;
        sym->changes_unseen = changes.by_closure ||
                              (changes.address_taken && changes.assigned);
        sema_enter_scope(c, &inner);
        sema_narrow(c, sym, types_without_none(c->types, t));
        sema_check_block(c, body);
        sema_leave_scope(c, &inner);
    }
    sema_leave_scope(c, &scope);
    branch->cond = cond;
    branch->body = body;
    test->as.if_chain.branches = branch;
    test->as.if_chain.count = 1;
    test->as.if_chain.else_body = otherwise;
    both->pos = s->pos;
    both->end = s->pos;
    both->stmts = types_alloc_array(c->arena, 2, sizeof *both->stmts);
    both->stmts[0] = let;
    both->stmts[1] = test;
    both->count = 2;
    both->if_let = true;
    s->kind = STMT_BLOCK;
    memset(&s->as, 0, sizeof s->as);
    s->as.block = both;
}

/* DESIGN: `switch` runs one arm. The arms are checked in the order of
   the text, `else` in its place, so the messages stand in that order and
   an assignment that ends a narrowing reaches the arms after its own
   alone. A switch on an enum without `else` covers every value, and the
   message names the ones it misses. */
static void check_switch(struct checker *c, struct stmt *s)
{
    struct type *over;
    struct stmt *otherwise = s->as.switch_stmt.otherwise;
    struct arm_constants named = {NULL, 0};
    size_t values = 0;
    size_t i;

    /* `if let v = e { }` is a `let` and an `if`, as if_let_none
       writes it, so e is the value of a `let` by E-3. */
    if (s->as.switch_stmt.if_let) {
        sema_place_failing(s->as.switch_stmt.value);
    }
    over = switched_type(c, s);
    if (s->as.switch_stmt.if_let && !sema_is_error(over)) {
        if_let_none(c, s, over);
        return;
    }
    for (i = 0; i < s->as.switch_stmt.count; i++) {
        values += s->as.switch_stmt.arms[i].value_count;
    }
    named.items = types_alloc_array(c->arena, values + 1,
                                    sizeof *named.items);
    for (i = 0; i <= s->as.switch_stmt.count; i++) {
        if (otherwise != NULL && i == s->as.switch_stmt.otherwise_at) {
            check_stmt(c, otherwise);
        }
        if (i == s->as.switch_stmt.count) {
            break;
        }
        if (sema_is_error(over)) {
            check_arm_of_error(c, s, &s->as.switch_stmt.arms[i], over);
        } else {
            check_arm_values(c, s, i, over, &named);
            check_stmt(c, s->as.switch_stmt.arms[i].body);
        }
    }
    if (otherwise == NULL && !sema_is_error(over) &&
        over->kind == TYPE_ENUM) {
        check_switch_covers(c, s, over, &named);
    }
}

/* The marks on the local `sym` that the `let` s declares with the
   type t: what it holds, where it points, and whether it needs a place
   of its own. */
static void mark_let_symbol(struct stmt *s, struct symbol *sym,
                            struct type *t)
{
    sym->type = t;
    s->as.let.symbol = sym;
    /* A failing call writes its result through a pointer, so
       the local it writes to needs a place of its own. So does
       the pointer of `alloc T(args)`, which a handler may
       replace. */
    if (s->as.let.value->kind == EXPR_CALL &&
        s->as.let.value->as.call.out != NULL) {
        sym->address_taken = true;
    }
    if (s->as.let.value->kind == EXPR_ALLOC &&
        s->as.let.value->as.alloc.value != NULL &&
        s->as.let.value->as.alloc.value->kind == EXPR_CALL &&
        s->as.let.value->as.alloc.value->as.call.builds != NULL) {
        sym->address_taken = true;
    }
    /* `alloc T()` of a type parameter becomes that call in the copy. */
    if (s->as.let.value->kind == EXPR_ALLOC &&
        s->as.let.value->as.alloc.value != NULL &&
        s->as.let.value->as.alloc.value->kind == EXPR_STRUCT_LIT &&
        s->as.let.value->as.alloc.value->as.struct_lit.called) {
        sym->address_taken = true;
    }
    /* The value `let ... else` takes out of a `?T` needs a place of its
       own, which the path where it is there writes. */
    if (s->as.let.otherwise != NULL && s->as.let.value->type != NULL &&
        s->as.let.value->type->kind == TYPE_OPTIONAL) {
        sym->address_taken = true;
    }
}

/* `let name = value;` and `let name: T = value;`. */
static void check_let(struct checker *c, struct stmt *s)
{
    const struct expr *let_value;
    struct type *declared;
    struct context sized;
    struct type *t;
    struct symbol *sym;

    if (s->as.let.name_count > 0) {
        check_destructuring_let(c, s);
        return;
    }
    sema_enter_sized(c, &sized);
    declared = s->as.let.type != NULL ? sema_resolve_type(c, s->as.let.type)
                                      : NULL;
    /* `let m: *T = p else { }` names the type the binding has, and
       the value beside it is the `?*T` of the same element. */
    let_value = c->let_value;
    c->let_value = s->as.let.value;
    if (s->as.let.otherwise != NULL && declared != NULL &&
        (declared->kind == TYPE_POINTER || declared->kind == TYPE_FN) &&
        !declared->nullable) {
        t = sema_check_expr(c, s->as.let.value,
                            types_with_none(c->types, declared));
    } else {
        sema_place_class(c, s->as.let.value);
        t = sema_check_expr(c, s->as.let.value, declared);
    }
    c->let_value = let_value;
    sema_leave(c, &sized);
    /* `let m = p else { }` binds m as the `*T` of p's `?*T`. The
       block runs when p is `none` and leaves, so below the `let` the
       name holds a pointer on every path. */
    if (s->as.let.otherwise != NULL) {
        if (!sema_is_error(t) && !types_is_nullable(t)) {
            sema_error_at(c, s->as.let.value->pos,
                          "the `else` of a `let` follows a value of type "
                          "`?*T` or `?T`, found `%s`", sema_tn(t));
            t = sema_builtin(c, TYPE_ERROR);
        } else if (!sema_is_error(t)) {
            t = types_without_none(c->types, t);
        }
        sema_check_block(c, s->as.let.otherwise);
        if (!block_leaves(s->as.let.otherwise, NULL)) {
            sema_error_at(c, s->as.let.otherwise->pos,
                          "the `else` of `let` must leave the block");
        }
        declared = NULL;
    }
    if (declared != NULL) {
        if (sema_require(c, s->as.let.value, t, declared)) {
            sema_refuse_class_copy(c, s->as.let.value, declared);
        }
        t = declared;
    } else if (!sema_is_error(t) && t->kind == TYPE_VOID) {
        sema_require(c, s->as.let.value, t, sema_builtin(c, TYPE_I64));
        t = sema_builtin(c, TYPE_ERROR);
    } else {
        sema_refuse_class_copy(c, s->as.let.value, t);
    }
    sym = sema_declare(c, SYMBOL_LOCAL, &s->as.let.name, s->as.let.name_pos,
                       "`%.*s` is already declared in this block");
    sema_refuse_escaping_error(c, s->as.let.value);
    if (sym != NULL) {
        mark_let_symbol(s, sym, t);
    }
}

/* The element type of the `for` s over a sequence, a collection or
   an iterator. */
static struct type *for_over_element(struct checker *c, struct stmt *s)
{
    struct type *element = NULL;
    struct type *over = sema_check_expr(c, s->as.for_loop.over, NULL);
    /* A range without a name repeats its block. A slice has an
       element to read, so it names one. */
    if (s->as.for_loop.name_count == 0) {
        sema_error_at(c, s->pos,
                      "a `for` over a slice names its element");
    }
    if (!sema_is_error(over) && over->kind != TYPE_SLICE &&
        over->kind != TYPE_ARRAY) {
        if (!sema_iterate(c, s->as.for_loop.over, over,
                          &s->as.for_loop.hooks, &element)) {
            sema_error_at(c, s->as.for_loop.over->pos,
                          "`for` walks a range, a slice, an array, a "
                          "collection or an iterator, found `%s`",
                          sema_tn(over));
            element = sema_builtin(c, TYPE_ERROR);
        } else if (s->as.for_loop.by_pointer) {
            /* DESIGN: `&e` gives a pointer to each element of an array or
               a slice, by `S-19` of docs/v2-spec.md. What an iterator
               gives is its own to choose, so a collection has a function
               that gives pointers, as `refs` of a `List` does. */
            if (!sema_is_error(element)) {
                sema_error_at(c, s->as.for_loop.over->pos,
                              "`for x in &e` walks an array or a slice, and "
                              "`%s` gives its elements through `operator fn "
                              "next`", sema_tn(over));
            }
            element = sema_builtin(c, TYPE_ERROR);
        }
    } else if (!sema_is_error(over)) {
        element = over->element;
        if (s->as.for_loop.by_pointer) {
            /* The pointers reach the array while the body assigns to it, so
               the lowering must see them as it sees an `&`, by T1405 of
               docs/audit/tests-findings.md. */
            sema_mark_address_taken(s->as.for_loop.over);
            /* `&` of an array that is a constant, that is no place or that
               stands in a read-only variable leads to a copy, so it is
               refused as `&` in an expression is. A slice leads to elements
               that the walk does not copy. */
            element = over->kind == TYPE_ARRAY &&
                      (sema_refuse_no_place(c, s->as.for_loop.over) ||
                       sema_refuse_read_only(c, s->as.for_loop.over->pos,
                                             s->as.for_loop.over))
                          ? sema_builtin(c, TYPE_ERROR)
                          : types_pointer(c->types, element);
        } else if (sema_refuse_class_value(c, s->as.for_loop.over->pos,
                                           element)) {
            element = sema_builtin(c, TYPE_ERROR);
        }
    } else {
        element = over;
    }
    return element;
}

/* The types of the two bounds of a range.
   DESIGN: a literal bound takes the type of the other one, in either place,
   as a literal operand of a comparison does. A bound of another kind than an
   integer gives the literal nothing, so the message names that bound. */
static void range_bounds(struct checker *c, struct stmt *s, struct type **low,
                         struct type **high)
{
    struct expr *from = s->as.for_loop.low;
    struct expr *to = s->as.for_loop.high;

    if (sema_is_untyped(from) && !sema_is_untyped(to)) {
        *high = sema_check_expr(c, to, NULL);
        *low = sema_check_expr(c, from,
                               types_is_integer(*high) ? *high : NULL);
    } else {
        *low = sema_check_expr(c, from, NULL);
        *high = sema_check_expr(c, to, sema_is_error(*low) ? NULL : *low);
    }
}

/* Refuse the names of a `for` over a range or an iterator, which gives no
   index. The message writes the loop over `items()` where the value has it, as
   a `List` does. element is an error where the loop has its message. */
static void refuse_index(struct checker *c, const struct stmt *s,
                         const struct type *element)
{
    static const struct name items = {"items", 5};
    const struct expr *over = s->as.for_loop.over;
    const struct type *t = over != NULL ? over->type : NULL;
    const struct item *m;
    struct text advice = {0};

    if (sema_is_error(element)) {
        return;
    }
    if (t != NULL && t->kind == TYPE_POINTER) {
        t = t->element;
    }
    m = t != NULL ? sema_find_member(t, &items) : NULL;
    if (s->as.for_loop.name_count == 2 && m != NULL && m->kind == ITEM_FN &&
        m->has_self && m->vis == VIS_PUB && m->symbol != NULL &&
        m->symbol->type != NULL && !m->symbol->type->may_fail &&
        m->symbol->type->param_count == 1 &&
        m->symbol->type->result->kind == TYPE_SLICE) {
        const struct name *at = &s->as.for_loop.names[0].name;
        const struct name *x = &s->as.for_loop.names[1].name;
        text_appendf(&advice, ", write `for %.*s, %.*s in ", (int)at->length,
                     at->text, (int)x->length, x->text);
        if (sema_spell(&advice, over)) {
            text_append(&advice, ".items()`");
        } else {
            text_free(&advice);
        }
    }
    sema_error_at(c, s->as.for_loop.names[0].pos,
                  "`for i, x` binds the index and the element of a slice or an "
                  "array%s", advice.data != NULL ? text_cstr(&advice) : "");
    text_free(&advice);
}

/* `for` over a range, a sequence or an iterator. */
static void check_for(struct checker *c, struct stmt *s)
{
    struct scope for_scope;
    struct type *element = NULL;
    struct symbol *loop_var;
    size_t names = s->as.for_loop.name_count;

    sema_enter_scope(c, &for_scope);
    if (s->as.for_loop.over != NULL) {
        element = for_over_element(c, s);
    } else {
        struct type *low;
        struct type *high;

        range_bounds(c, s, &low, &high);
        if (!sema_is_error(low) && !types_is_integer(low)) {
            sema_error_at(c, s->as.for_loop.low->pos,
                          "a `for` range counts over an integer, found "
                          "`%s`",
                          sema_tn(low));
            low = sema_builtin(c, TYPE_ERROR);
        } else if (!sema_is_error(low)) {
            sema_require(c, s->as.for_loop.high, high, low);
        }
        element = low;
    }
    s->as.for_loop.step_value = 1;
    s->as.for_loop.step_down = false;
    if (s->as.for_loop.step != NULL) {
        check_step(c, s, element);
    }
    /* DESIGN: `for i, x in items` is the destructuring of the
       `(int, T)` of each element, and `for i, x in &items` of an
       `(int, *T)`, so the two names follow the rule that
       `let (a, b) = e;` follows and bind_elements gives both. One
       name binds the element itself, and a range without a name
       repeats its block and counts in a temporary that no body can
       read. */
    if (s->as.for_loop.pattern) {
        bind_pattern(c, s, element);
    } else if (names > 1) {
        struct type *pair[2];
        if (names > 2 || s->as.for_loop.over == NULL ||
            s->as.for_loop.hooks.cursor != NULL) {
            refuse_index(c, s, element);
            element = sema_builtin(c, TYPE_ERROR);
        }
        pair[0] = sema_builtin(c, TYPE_I64);
        pair[1] = element;
        bind_elements(c, s->as.for_loop.names, names,
                      sema_is_error(element)
                          ? element
                          : types_tuple(c->types, pair, 2),
                      s->pos, true);
        mark_walked(s, s->as.for_loop.names[names - 1].symbol);
    } else if (names == 1) {
        loop_var = sema_declare(c, SYMBOL_LOCAL,
                                &s->as.for_loop.names[0].name,
                                s->as.for_loop.names[0].pos,
                                "`%.*s` is already declared in this block");
        if (loop_var != NULL) {
            loop_var->type = element;
            loop_var->read_only = true;
            s->as.for_loop.names[0].symbol = loop_var;
            mark_walked(s, loop_var);
        }
    }
    /* What the loop runs over is read once, before the first turn. */
    sema_end_narrowing_in_loop(c, s->as.for_loop.body);
    c->loop_depth++;
    sema_check_block(c, s->as.for_loop.body);
    c->loop_depth--;
    sema_leave_scope(c, &for_scope);
}

bool sema_value_view(const struct expr *e)
{
    size_t i;

    if (e == NULL) {
        return false;
    }
    switch (e->kind) {
    case EXPR_CAST:
        return e->type != NULL &&
               (e->type->kind == TYPE_POINTER || e->type->kind == TYPE_SLICE ||
                e->type->kind == TYPE_OPTIONAL);
    case EXPR_NAME:
        return e->symbol != NULL && e->symbol->holds_view;
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_AMP &&
               sema_place_view(e->as.unary.operand);
    case EXPR_SLICE:
        return sema_value_view(e->as.slice.base) ||
               sema_place_view(e->as.slice.base);
    case EXPR_TUPLE:
        for (i = 0; i < e->as.tuple.count; i++) {
            if (sema_value_view(e->as.tuple.elements[i])) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

bool sema_place_view(const struct expr *e)
{
    const struct expr *base;

    if (e == NULL) {
        return false;
    }
    switch (e->kind) {
    case EXPR_FIELD:
    case EXPR_INDEX:
        /* A pointer or a slice base gives the address, and a value base
           is a place of its own. */
        base = e->kind == EXPR_FIELD ? e->as.field.base : e->as.index.base;
        return sema_value_view(base) || sema_place_view(base);
    case EXPR_UNARY:
        return e->as.unary.op == TOKEN_STAR &&
               sema_value_view(e->as.unary.operand);
    case EXPR_CAST:
        return true;
    default:
        return false;
    }
}

/* A local that takes a view keeps the mark for every place it reaches. */
static void mark_view(struct symbol *sym, const struct expr *value)
{
    if (sym != NULL && sema_value_view(value)) {
        sym->holds_view = true;
    }
}

/* DESIGN: decision 19 of "Decisions of 2026-10-11". A `defer` runs on the
   way out of its block, so `return`, `break`, `continue`, `fail`, `try`
   and, by R002 of "Rules of 2026-10-13", `yield` cannot leave the
   statement. `S-21` of docs/v2-spec.md refuses a `defer` there with
   them. word names the statement refused at pos. False when the checker
   stands in no such statement. */
bool sema_refuse_in_deferred(struct checker *c, struct pos pos,
                             const char *word)
{
    if (c->deferring == 0) {
        return false;
    }
    sema_error_at(c, pos, "`%s` inside a `defer`", word);
    return true;
}

/* The value e of a `yield` that gives a value of type to. False where e has
   another type, which is reported. */
static bool check_yielded(struct checker *c, struct expr *e, struct type *to)
{
    struct type *t = sema_check_expr(c, e, to);

    /* The error a handler binds is refused as by `let`. */
    sema_refuse_escaping_error(c, e);
    if (!sema_require(c, e, t, to)) {
        return sema_is_error(t);
    }
    sema_refuse_class_copy(c, e, to);
    return true;
}

/* How many messages the value e of a `yield` would get for the type to. fits
   gets what check_yielded gives. */
static size_t yield_mistakes(struct checker *c, struct expr *e,
                             struct type *to, bool *fits)
{
    struct expr written = *e;
    struct context quiet;
    int outer = c->trial_quiet;
    size_t mistakes;

    sema_enter_quiet(c, &quiet);
    c->trial_quiet = c->ctx.quiet;
    c->trial_mistakes = 0;
    *fits = check_yielded(c, e, to);
    mistakes = c->trial_mistakes;
    sema_leave(c, &quiet);
    c->trial_quiet = outer;
    *e = written;
    return mistakes;
}

/* The value e, or NULL, of a `yield` whose call does not fit its place, by
   `E-5` of docs/v2-spec.md. The mistake may be the type of the call or that
   of the place, so a value that fits either is right. One that fits neither
   is checked against the place. A mistake inside a value of the type of the
   call has its own message alone. */
static void check_unfit_yield(struct checker *c, struct expr *e)
{
    struct type *to = c->handler.yields;
    size_t as_call;
    bool fits;
    bool placed;

    if (e == NULL || (e->kind == EXPR_NONE && sema_is_error(to))) {
        return;
    }
    /* A trial inside a trial would double the work at every level. */
    if (!sema_is_error(to) && c->ctx.quiet == 0) {
        as_call = yield_mistakes(c, e, c->handler.gives, &fits);
        if (fits && as_call < yield_mistakes(c, e, to, &placed)) {
            to = c->handler.gives;
        }
    }
    check_yielded(c, e, to);
}

static void check_stmt(struct checker *c, struct stmt *s)
{
    struct type *t;
    struct symbol *sym;
    size_t i;
    struct type *result = sema_declared_result(c);

    switch (s->kind) {
    case STMT_LET:
        sema_place_failing(s->as.let.value);
        check_let(c, s);
        mark_view(s->as.let.symbol, s->as.let.value);
        if (s->as.let.symbol != NULL) {
            s->as.let.symbol->literal = sema_literal_of(s->as.let.value);
        }
        for (i = 0; i < s->as.let.name_count; i++) {
            mark_view(s->as.let.names[i].symbol, s->as.let.value);
        }
        return;
    case STMT_CONST:
        sym = sema_declare(c, SYMBOL_CONST, &s->as.let.name, s->as.let.name_pos,
                           "`%.*s` is already declared in this block");
        if (sym != NULL) {
            sym->stmt = s;
            s->as.let.symbol = sym;
            sema_const_symbol(c, sym, s->as.let.name_pos);
        }
        return;
    case STMT_EXPR: {
        const struct expr *outer = c->discarded;
        sema_place_failing(s->as.expr);
        c->discarded = s->as.expr;
        sema_check_expr(c, s->as.expr, NULL);
        c->discarded = outer;
        return;
    }
    case STMT_ASSIGN:
        if (s->as.assign.op == TOKEN_ASSIGN) {
            sema_place_failing(s->as.assign.value);
        }
        check_assign(c, s);
        sema_refuse_escaping_error(c, s->as.assign.value);
        if (s->as.assign.target->kind == EXPR_NAME) {
            mark_view(s->as.assign.target->symbol, s->as.assign.value);
        }
        return;
    case STMT_IF: {
        struct proved leaves = {0};
        for (i = 0; i < s->as.if_chain.count; i++) {
            struct expr *cond = s->as.if_chain.branches[i].cond;
            struct proved proved = {0};
            check_condition(c, cond);
            sema_proved_names(cond, true, &proved);
            check_block_narrowing(c, s->as.if_chain.branches[i].body,
                                  proved.names, proved.count);
            sema_proved_free(&proved);
            /* `if p == none { return; }` proves the rest of the
               enclosing block runs with p bound, so the narrowing
               outlives the branch. One branch alone can prove it, and
               only when it leaves. */
            if (s->as.if_chain.count == 1 && leaves.count == 0 &&
                block_leaves(s->as.if_chain.branches[i].body, NULL)) {
                sema_proved_names(cond, false, &leaves);
            }
        }
        if (s->as.if_chain.else_body != NULL) {
            /* The `else` of `if p == none` runs with p bound. */
            struct proved bound = {0};
            if (s->as.if_chain.count == 1) {
                sema_proved_names(s->as.if_chain.branches[0].cond, false,
                                  &bound);
            }
            check_block_narrowing(c, s->as.if_chain.else_body, bound.names,
                                  bound.count);
            sema_proved_free(&bound);
        }
        if (s->as.if_chain.else_body == NULL) {
            for (i = 0; i < leaves.count; i++) {
                sema_narrow(c, leaves.names[i],
                            sema_proved_type(c, leaves.names[i]));
            }
        }
        sema_proved_free(&leaves);
        return;
    }
    case STMT_WHILE: {
        struct proved proved = {0};
        sema_end_narrowing_in_loop(c, s->as.loop.body);
        check_condition(c, s->as.loop.cond);
        c->loop_depth++;
        sema_proved_names(s->as.loop.cond, true, &proved);
        check_block_narrowing(c, s->as.loop.body, proved.names, proved.count);
        sema_proved_free(&proved);
        c->loop_depth--;
        return;
    }
    /* `yield v` gives the value that takes the place of the result the
       failing call would have written. */
    case STMT_YIELD:
        if (c->handler.depth == 0) {
            sema_error_at(c, s->pos, "`yield` stands in a `catch` handler");
            return;
        }
        /* A `defer` that began inside the handler holds the
           `yield`, which would leave the statement before its end. R002
           of "Rules of 2026-10-13" refuses it as decision 19 refuses the
           other exits. A handler inside the statement takes its own
           `yield`. */
        if (c->deferring > c->handler.deferring) {
            sema_refuse_in_deferred(c, s->pos, "yield");
            return;
        }
        if (c->handler.unfit) {
            check_unfit_yield(c, s->as.yielded);
            return;
        }
        if (s->as.yielded == NULL) {
            if (c->handler.yields->kind != TYPE_VOID && !c->handler.dropped) {
                sema_error_at(c, s->pos, "`yield` gives a value of type `%s`",
                              sema_tn(c->handler.yields));
            }
            return;
        }
        if (c->handler.yields->kind == TYPE_VOID) {
            sema_error_at(c, s->pos, "the call writes no result, so `yield` "
                          "takes no value");
            sema_check_expr(c, s->as.yielded, NULL);
            return;
        }
        check_yielded(c, s->as.yielded, c->handler.yields);
        return;
    /* DESIGN: `for i in lo..hi` counts over an integer range, and
       `for x in slice` walks a slice or an array. The variable is
       read-only in the body, so the loop cannot lose its step. */
    case STMT_FOR:
        check_for(c, s);
        return;
    case STMT_SWITCH:
        check_switch(c, s);
        return;
    /* DESIGN: a release build removes the whole statement, so a call in
       the condition does not run there. The warning says so, because the
       program would behave differently in the two builds. */
    case STMT_ASSERT:
        sema_require(c, s->as.assertion.cond,
                     sema_check_expr(c, s->as.assertion.cond,
                                     sema_builtin(c, TYPE_BOOL)),
                     sema_builtin(c, TYPE_BOOL));
        if (expr_calls(s->as.assertion.cond)) {
            diagnostics_warn(c->diags, NAME_ASSERT_CALL,
                             s->as.assertion.cond->pos.line,
                             s->as.assertion.cond->pos.column,
                             "this `assert` condition calls a function, "
                             "which a release build does not run");
        }
        return;
    case STMT_DEFER: {
        int outer_loops = c->deferred_loops;
        sema_refuse_in_deferred(c, s->pos, "defer");
        c->deferring++;
        c->deferred_loops = c->loop_depth;
        check_stmt(c, s->as.deferred);
        c->deferred_loops = outer_loops;
        c->deferring--;
        return;
    }
    case STMT_FAIL: {
        struct type *error;
        /* The refused `fail` still answers the `may fail` of its
           function, so the mistake gives one message. */
        if (sema_refuse_in_deferred(c, s->pos, "fail")) {
            c->saw_fail = true;
            sema_check_expr(c, s->as.fail.value, NULL);
            return;
        }
        if (!sema_in_failing_function(c)) {
            sema_error_at(c, s->pos, "`fail` outside a function that may fail");
            sema_check_expr(c, s->as.fail.value, NULL);
            return;
        }
        c->saw_fail = true;
        sema_resolve_origin(c, s);
        /* `fail "text";` builds the error from the text, and so does a
           `str` that is no literal, by `E-1` of docs/v2-spec.md.
           Every other value is an error the program has in hand. */
        if (s->as.fail.value->kind == EXPR_STRING) {
            s->as.fail.make = sema_error_maker(c, s->pos, false);
            t = sema_builtin(c, TYPE_STR);
            sema_require(c, s->as.fail.value,
                         sema_check_expr(c, s->as.fail.value, t), t);
            return;
        }
        if (s->as.fail.value->kind == EXPR_FORMAT) {
            s->as.fail.make = sema_error_maker(c, s->pos, true);
            if (s->as.fail.make != NULL) {
                t = s->as.fail.make->type->params[0];
                sema_require(c, s->as.fail.value,
                             sema_check_expr(c, s->as.fail.value, t), t);
            }
            return;
        }
        error = c->ctx.function->symbol->type->result;
        t = sema_caught_error(c, error);
        {
            struct type *given = sema_check_expr(c, s->as.fail.value, t);
            if (!sema_is_error(given) && given->kind == TYPE_STR) {
                s->as.fail.make = sema_error_maker(c, s->pos, false);
                return;
            }
            sema_require(c, s->as.fail.value, given, t);
        }
        return;
    }
    case STMT_BREAK:
    case STMT_CONTINUE:
        if (c->loop_depth == 0) {
            sema_error_at(c, s->pos, "`%s` outside a loop",
                          s->kind == STMT_BREAK ? "break" : "continue");
            return;
        }
        /* R001 of "Rules of 2026-10-13": the loop may stand inside the
           same `defer`. */
        if (c->loop_depth == c->deferred_loops) {
            sema_refuse_in_deferred(c, s->pos,
                                    s->kind == STMT_BREAK ? "break"
                                                          : "continue");
        }
        return;
    case STMT_RETURN:
        sema_place_failing(s->as.return_value);
        if (sema_refuse_in_deferred(c, s->pos, "return")) {
            if (s->as.return_value != NULL) {
                sema_check_expr(c, s->as.return_value, NULL);
            }
            return;
        }
        if (c->ctx.function->symbol->type->never) {
            char named[128];
            name_function(named, sizeof named, c->ctx.function);
            sema_error_at(c, s->pos, "%s returns `never` and holds no "
                          "`return`", named);
            return;
        }
        if (s->as.return_value == NULL) {
            if (result->kind != TYPE_VOID) {
                sema_error_at(c, s->pos, "`return` needs a value of type `%s`",
                              sema_tn(result));
            }
            return;
        }
        if (result->kind == TYPE_VOID) {
            sema_check_expr(c, s->as.return_value, NULL);
            sema_error_at(c, s->as.return_value->pos, "`%.*s` returns no value",
                          (int)c->ctx.function->name.length,
                          c->ctx.function->name.text);
            return;
        }
        {
            struct type *given =
                sema_check_expr(c, s->as.return_value, result);
            sema_require(c, s->as.return_value, given, result);
            sema_refuse_escaping_error(c, s->as.return_value);
        }
        return;
    case STMT_BLOCK:
        sema_check_block(c, s->as.block);
        return;
    }
}

void sema_check_block(struct checker *c, struct block *b)
{
    check_block_narrowing(c, b, NULL, 0);
}

static void check_block_narrowing(struct checker *c, struct block *b,
                                  struct symbol **proved, size_t count)
{
    struct scope scope;
    size_t i;

    sema_enter_scope(c, &scope);
    for (i = 0; i < count; i++) {
        sema_narrow(c, proved[i], sema_proved_type(c, proved[i]));
    }
    for (i = 0; i < b->count; i++) {
        if (b->stmts[i]->kind == STMT_DEFER) {
            struct scope deferred;
            struct block after = {0};
            after.stmts = b->stmts + i + 1;
            after.count = b->count - i - 1;
            sema_enter_scope(c, &deferred);
            sema_widen_deferred(c, &after);
            check_stmt(c, b->stmts[i]);
            sema_leave_scope(c, &deferred);
        } else {
            check_stmt(c, b->stmts[i]);
        }
        sema_refuse_deep(c, b->stmts[i]->pos, NULL);
    }
    sema_leave_scope(c, &scope);
}

/* Whether a diagnostic from index first on is an error. */
static bool has_error(const struct checker *c, size_t first)
{
    size_t i;

    for (i = first; i < c->diags->count; i++) {
        if (!c->diags->items[i].warning) {
            return true;
        }
    }
    return false;
}

void sema_check_function(struct checker *c, struct item *it)
{
    struct context at = c->ctx;
    struct context saved;
    struct scope params;
    size_t first;
    size_t i;

    if (sema_is_error(it->symbol->type)) {
        return;
    }
    at.function = it;
    at.within = sema_within(it);
    at.signature = NULL;
    sema_enter(c, &at, &saved);
    sema_enter_scope(c, &params);
    if (it->has_self) {
        static const struct name self_name = {"self", 4};
        struct symbol *sym =
            sema_declare(c, SYMBOL_PARAM, &self_name, it->pos,
                         "`%.*s` is already declared in this block");
        if (sym != NULL) {
            sym->type = it->symbol->type->params[0];
            it->self = sym;
        }
    }
    for (i = 0; i < it->param_count; i++) {
        struct symbol *sym =
            sema_declare(c, SYMBOL_PARAM, &it->params[i].name,
                         it->params[i].pos,
                         "`%.*s` is already declared in this block");
        if (sym != NULL) {
            sym->type = it->symbol->type->params[i + (it->has_self ? 1 : 0)];
            it->params[i].symbol = sym;
        }
    }
    c->saw_fail = false;
    c->saw_construct = false;
    c->top_call = NULL;
    first = c->diags->count;
    if (it->body != NULL && it->body->count > 0 &&
        it->body->stmts[0]->kind == STMT_EXPR &&
        it->body->stmts[0]->as.expr->kind == EXPR_CALL) {
        c->top_call = it->body->stmts[0]->as.expr;
    }
    sema_check_block(c, it->body);
    sema_check_construct_sets(c, it);
    if (c->late_done) {
        sema_check_escapes(c, it, NULL, first);
    } else if (it->enclosing == NULL && it->body != NULL &&
               c->ctx.quiet == 0 && !has_error(c, first)) {
        c->late = alloc_grow(c->late, &c->late_capacity, c->late_count,
                             sizeof *c->late);
        c->late[c->late_count++] = it;
    }
    sema_leave_scope(c, &params);
    if (it->symbol->type->never && !sema_block_returns(it->body)) {
        char named[128];
        name_function(named, sizeof named, it);
        sema_error_at(c, it->name_pos, "%s returns `never` and can reach its "
                      "end", named);
    }
    if (sema_declared_result(c)->kind != TYPE_VOID &&
        !sema_block_returns(it->body)) {
        if (it->enclosing != NULL) {
            sema_error_at(c, it->name_pos, "the anonymous function can reach "
                          "its end without `return`");
        } else {
            sema_error_at(c, it->name_pos,
                          "`%.*s` can reach its end without `return`",
                          (int)it->name.length, it->name.text);
        }
    }
    /* DESIGN: a `may fail` function without a `fail` and without a
       `try` is a warning and not an error. An interface function may
       fail in one implementation and not in another. An anonymous
       function that takes `may fail` from its target wrote no position,
       and no warning names it. */
    if (it->may_fail && !c->saw_fail && !sema_is_error(it->symbol->type) &&
        it->may_fail_pos.line != 0) {
        diagnostics_warn(c->diags, NAME_NEVER_FAILS, it->may_fail_pos.line,
                         it->may_fail_pos.column,
                         "`%.*s` may fail and never does",
                         (int)it->name.length, it->name.text);
    }
    c->saw_fail = false;
    sema_leave(c, &saved);
}


/* main takes one of the three forms of the language. */
void sema_check_main(struct checker *c, struct item *it)
{
    struct type *t = it->symbol->type;
    struct type *strs = types_slice(c->types, sema_builtin(c, TYPE_STR));
    size_t i;
    bool ok = t->result->kind == TYPE_I64 && t->param_count <= 2;

    for (i = 0; ok && i < t->param_count; i++) {
        ok = t->params[i] == strs;
    }
    if (!ok) {
        sema_error_at(c, it->name_pos,
                      "`main` must be fn main() -> int, fn main("
                      "args: []str) -> int or fn main(args: []str, "
                      "env: []str) -> int");
    }
}

/* DESIGN: every `fn` in `tests` is a test, so it takes no parameters and
   returns nothing: the runner calls it and reads its asserts. A type
   parameter is refused as a parameter is, since the runner has no type to
   give. A helper is a private function of the module, by TOOL-5 of
   docs/v2-spec.md. */
void sema_check_test_fn(struct checker *c, struct item *it)
{
    const struct type *t = it->symbol->type;

    if (it->type_param_count != 0 || t->param_count != 0 ||
        t->result->kind != TYPE_VOID) {
        sema_error_at(c, it->name_pos, "a `tests` function takes no parameters "
                      "and returns nothing");
    }
}
