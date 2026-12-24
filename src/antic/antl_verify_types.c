/* The rules of the types in a tree the reader of a library file built:
   the type each expression needs of its operands, and the type each
   statement needs of its values. */

#include "antl_io.h"
#include "ir.h"
#include "lower.h"
#include "parser.h"
#include "ptrset.h"
#include "sema.h"
#include "types.h"

#include <string.h>

static const struct name len_name = {"len", 3};
static const struct name ptr_name = {"ptr", 3};

/* DESIGN: lowering picks what it writes for an expression by the type of
   the expression, and then reads the operands as that type says. A tree
   whose type and operands disagree makes it follow a pointer that is not
   there, recurse without an end, or write IR that no back end takes. The
   rules here hold the two to one another by shape: the type of the IR
   that a value takes, or an aggregate. Two types of one shape lower
   alike, so a changed byte that leaves the shape gives a program that
   differs and never a crash.

   A value of a type parameter has the shape its copy gives it. It stands
   where a value of the same parameter does, and the operators on it are
   calls of its hooks, which the copy pass writes. */

/* A type parameter that a value of t has, or NULL. */
static const struct type *param_of(const struct type *t)
{
    return t != NULL && t->kind == TYPE_PARAM ? t : NULL;
}

static enum ir_type shape(const struct type *t)
{
    return lower_is_aggregate(t) ? IR_AGG : lower_ir_type_of(t);
}

/* DESIGN: a file gives the type of a function twice, in the type table for
   the checker and in the IR for the back end, and a caller of another module
   lowers by the first. A type of another shape than the IR has makes it
   write a call that no pass takes, so the two are held to one another by
   T1455 of docs/audit/tests-findings.md. A function that an item declares
   is one word and has no context. */
bool antl_verify_signature(const struct type *t, const struct ir_function *f)
{
    size_t at = 0;
    size_t i;

    if (t->kind != TYPE_FN || t->context || t->never != f->never_returns ||
        shape(t->result) != f->result) {
        return false;
    }
    for (i = 0; i < t->param_count; i++) {
        const struct type *p = t->params[i];
        size_t words = p->kind == TYPE_FN && p->context ? 2 : 1;
        if (at + words > f->param_count ||
            f->params[at].type != (words == 2 ? IR_PTR : shape(p)) ||
            (words == 2 && f->params[at + 1].type != IR_PTR)) {
            return false;
        }
        at += words;
    }
    return at == f->param_count;
}

/* Whether a call through the function type a does what one through b does
   to the path and to the place of the value: one that never returns ends the
   path, and one that may fail leaves the value out. */
static bool same_form(const struct type *a, const struct type *b)
{
    return a->param_count == b->param_count && a->never == b->never &&
           a->may_fail == b->may_fail && a->has_out == b->has_out;
}

/* Whether a value of a lowers as one of b. Two functions are one shape, so
   their forms count as well. An enum is itself alone, since a `switch` that
   has an arm for each of its values ends the path. */
static bool alike(const struct type *a, const struct type *b)
{
    return a != NULL && b != NULL && param_of(a) == param_of(b) &&
           shape(a) == shape(b) &&
           ((a->kind != TYPE_ENUM && b->kind != TYPE_ENUM) || a == b) &&
           (a->kind != TYPE_FN || b->kind != TYPE_FN || same_form(a, b));
}

/* The type of the value e gives to the place it stands in. */
static const struct type *given(const struct expr *e)
{
    return e->to_optional != NULL ? e->to_optional : e->type;
}

/* Whether e is a value a place of type t takes. A function that becomes one
   of two words keeps its form. */
static bool fits(const struct expr *e, const struct type *t)
{
    if (e->to_context) {
        return t != NULL && t->kind == TYPE_FN && t->context &&
               e->type != NULL && e->type->kind == TYPE_FN &&
               same_form(e->type, t);
    }
    return alike(given(e), t);
}

static bool is_kind(const struct type *t, enum type_kind kind)
{
    return t != NULL && t->kind == kind;
}

static bool is_bool(const struct expr *e)
{
    return is_kind(e->type, TYPE_BOOL);
}

static bool is_integer(const struct expr *e)
{
    return e->type != NULL && types_is_integer(e->type);
}

/* A scalar or an enum, which has the number of one. */
static bool is_number(const struct type *t)
{
    return t != NULL &&
           ((t->kind >= TYPE_BOOL && t->kind <= TYPE_F64) ||
            t->kind == TYPE_ENUM);
}

/* A value an operator takes: a number, or a value of a type parameter,
   whose operator the copy pass reads as its hook. */
static bool is_operand(const struct type *t)
{
    return is_number(t) || is_kind(t, TYPE_PARAM);
}

static bool is_text(const struct type *t)
{
    return is_kind(t, TYPE_STR) || is_kind(t, TYPE_SLICE);
}

/* A type that has a `none`. */
static bool may_be_none(const struct type *t)
{
    return is_kind(t, TYPE_POINTER) || is_kind(t, TYPE_FN) ||
           is_kind(t, TYPE_OPTIONAL) || is_kind(t, TYPE_NONE);
}

/* The type of an element of t, or NULL for a type without elements. */
static const struct type *element_of(const struct type *t)
{
    return is_kind(t, TYPE_POINTER) || is_kind(t, TYPE_ARRAY) ||
                   is_kind(t, TYPE_SLICE)
               ? t->element
               : NULL;
}

/* Whether sym is a variable, whose place lowering reads and writes. */
static bool is_variable(const struct symbol *sym)
{
    return sym != NULL &&
           (sym->kind == SYMBOL_LOCAL || sym->kind == SYMBOL_PARAM ||
            sym->kind == SYMBOL_GLOBAL);
}

static bool is_function(const struct symbol *sym)
{
    return sym != NULL &&
           (sym->kind == SYMBOL_FN || sym->kind == SYMBOL_EXTERN_FN);
}

/* Whether e stands for a place, or for a value that lowering writes into
   a slot of its own to have its address: an aggregate, or an enum that a
   call gives. */
static bool has_address(const struct expr *e)
{
    if (e->kind == EXPR_NAME) {
        return is_variable(e->symbol);
    }
    return e->kind == EXPR_FIELD ||
           e->kind == EXPR_INDEX || e->kind == EXPR_CALL ||
           (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_STAR) ||
           (e->type != NULL && shape(e->type) == IR_AGG);
}

/* Whether the conversions that lowering makes of the value of e start
   from its type: a function gets its context, and a T becomes the `?T`
   that holds it, or in one step the `??T` around that one. */
static bool converts(const struct expr *e)
{
    const struct type *to = e->to_optional;

    if (e->to_context && !is_kind(e->type, TYPE_FN)) {
        return false;
    }
    if (!is_kind(to, TYPE_OPTIONAL)) {
        return to == NULL || alike(to, e->type);
    }
    do {
        to = to->element;
    } while (!alike(to, e->type) && is_kind(to, TYPE_OPTIONAL));
    return alike(to, e->type);
}

static bool unary_types(const struct expr *e)
{
    const struct type *of = e->as.unary.operand->type;

    switch (e->as.unary.op) {
    case TOKEN_MINUS:
    case TOKEN_TILDE:
        return is_operand(e->type) && alike(e->type, of);
    case TOKEN_BANG:
        return is_bool(e) && is_kind(of, TYPE_BOOL);
    case TOKEN_STAR:
        return is_kind(of, TYPE_POINTER) && alike(e->type, of->element);
    case TOKEN_AMP:
        return is_kind(e->type, TYPE_POINTER) &&
               has_address(e->as.unary.operand);
    default:
        return false;
    }
}

/* Whether each of the count calls of a hook of a part, `eq` or `hash`,
   names the function that lowering calls on the addresses of the parts. */
static bool hook_calls(struct expr *const *calls, size_t count,
                       size_t params, bool gives_bool)
{
    size_t i;

    for (i = 0; i < count; i++) {
        const struct expr *callee =
            calls[i]->kind == EXPR_CALL ? calls[i]->as.call.callee : NULL;
        const struct type *fn = callee != NULL ? callee->type : NULL;
        if (!is_kind(fn, TYPE_FN) || !is_function(callee->symbol) ||
            fn->param_count != params || fn->may_fail ||
            is_kind(fn->result, TYPE_BOOL) != gives_bool ||
            !is_number(fn->result)) {
            return false;
        }
    }
    return true;
}

/* The operands of `==` and `!=`. An aggregate compares part by part and
   carries the mark, but for the ones that lowering compares by one word,
   by their bytes or against `none`. A `T` beside a `?T` counts as the `?T`
   it becomes where the mark stands, and binary_types refuses the conversion
   everywhere else. */
static bool equality_types(const struct expr *e)
{
    const struct type *left = e->as.binary.left->type;
    const struct type *right = e->as.binary.right->type;

    if (e->as.binary.equals) {
        const struct type *whole = given(e->as.binary.left);
        return alike(whole, given(e->as.binary.right)) &&
               (param_of(whole) != NULL || shape(whole) == IR_AGG) &&
               hook_calls(e->as.binary.eq_calls, e->as.binary.eq_count, 2,
                          true);
    }
    if (e->as.binary.left->kind == EXPR_NONE) {
        return may_be_none(right);
    }
    if (e->as.binary.right->kind == EXPR_NONE) {
        return may_be_none(left);
    }
    /* A function with its context compares by its code. */
    if (is_kind(left, TYPE_FN) && is_kind(right, TYPE_FN)) {
        return true;
    }
    return alike(left, right) &&
           (param_of(left) != NULL || shape(left) != IR_AGG ||
            left->kind == TYPE_STR || left->kind == TYPE_POINTER);
}

static bool binary_types(const struct expr *e)
{
    const struct expr *left = e->as.binary.left;
    const struct expr *right = e->as.binary.right;

    if (e->as.binary.equals && e->as.binary.op != TOKEN_EQ &&
        e->as.binary.op != TOKEN_NE) {
        return false;
    }
    switch (e->as.binary.op) {
    case TOKEN_AND_AND:
    case TOKEN_OR_OR:
        return is_bool(e) && is_bool(left) && is_bool(right);
    case TOKEN_QUESTION_QUESTION:
        /* A stored function on the left takes a context where the right
           side has one, so fits reads the left side as well. */
        return fits(right, e->type) &&
               may_be_none(left->type) &&
               (fits(left, e->type) ||
                (left->type->kind == TYPE_OPTIONAL &&
                 alike(left->type->element, e->type)));
    case TOKEN_EQ:
    case TOKEN_NE:
        return is_bool(e) && equality_types(e);
    case TOKEN_LT:
    case TOKEN_LE:
    case TOKEN_GT:
    case TOKEN_GE:
        return is_bool(e) && alike(left->type, right->type) &&
               (is_operand(left->type) || is_kind(left->type, TYPE_STR));
    case TOKEN_PLUS:
    case TOKEN_MINUS:
    case TOKEN_STAR:
    case TOKEN_SLASH:
        return is_operand(e->type) && alike(e->type, left->type) &&
               alike(left->type, right->type);
    case TOKEN_PERCENT:
    case TOKEN_PLUS_WRAP:
    case TOKEN_MINUS_WRAP:
    case TOKEN_STAR_WRAP:
    case TOKEN_AMP:
    case TOKEN_PIPE:
    case TOKEN_CARET:
    case TOKEN_SHL:
    case TOKEN_SHR:
        return is_operand(e->type) && !types_is_float(e->type) &&
               alike(e->type, left->type) && alike(left->type, right->type);
    default:
        return false;
    }
}

static bool cast_types(const struct expr *e)
{
    const struct type *from = e->as.cast.operand->type;
    const struct type *to = e->type;

    if (from == NULL || to == NULL) {
        return false;
    }
    if (from == to || param_of(from) != NULL || param_of(to) != NULL) {
        return true;
    }
    /* The table of the interface comes from what the pointer points at. */
    if (shape(to) == IR_AGG) {
        return types_is_interface_pointer(to) && from->kind == TYPE_POINTER &&
               (types_is_interface_pointer(from) ||
                param_of(from->element) != NULL ||
                types_implements(from->element, to->element) != NULL);
    }
    /* check_expr of antl_verify.c holds the types of `as?`. */
    return e->as.cast.checked ||
           (shape(from) != IR_AGG && shape(from) != IR_VOID &&
            shape(to) != IR_VOID);
}

/* Whether t is a pointer to a class of the chain of `Error`, whose
   `fatal` a handler calls. */
static bool is_error(const struct type *t)
{
    t = is_kind(t, TYPE_POINTER) ? t->element : NULL;
    while (is_kind(t, TYPE_CLASS) && !types_is_lang_error(t)) {
        t = t->base;
    }
    return is_kind(t, TYPE_CLASS);
}

/* The type of the value a function of type fn gives. One that may fail
   writes it through its last parameter, and gives none without it. */
static const struct type *value_of(const struct type *fn)
{
    if (!fn->may_fail) {
        return fn->result;
    }
    return fn->has_out && fn->param_count > 0
               ? fn->params[fn->param_count - 1]->element
               : NULL;
}

/* The type of the `construct` that `T(args)` runs, or NULL for a class
   without one. The search is the one of lower_construct. */
static const struct type *construct_type(const struct type *t)
{
    static const struct name construct_name = {"construct", 9};
    const struct item *found = NULL;
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && types_same_name(&m->name, &construct_name)) {
            found = m;
        }
    }
    return found != NULL && found->symbol != NULL ? found->symbol->type
                                                  : NULL;
}

/* Whether the callee of a build has the type callee where its class
   declares the `construct` of type made. The checker gives the callee the
   type with the arguments of the class in place, so a parameter that names
   a type parameter says nothing here. */
static bool construct_called(const struct type *made, const struct type *callee)
{
    size_t i;

    if (!is_kind(made, TYPE_FN) || !is_kind(callee, TYPE_FN) ||
        !same_form(made, callee)) {
        return false;
    }
    for (i = 1; i < made->param_count; i++) {
        if (!sema_has_params(made->params[i]) &&
            !alike(made->params[i], callee->params[i])) {
            return false;
        }
    }
    return true;
}

/* The type of the function that the call e runs, or NULL when it names
   none: the default hash, whose call lowering or the copy pass writes, and
   the build of a class without a `construct`. */
static const struct type *called_type(const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;

    if (e->as.call.builds != NULL) {
        return construct_type(e->as.call.builds) != NULL ? callee->type
                                                         : NULL;
    }
    if (callee->type == NULL && callee->kind == EXPR_NAME &&
        is_function(callee->symbol)) {
        return callee->symbol->type;
    }
    return callee->type;
}

/* Whether the handler of e is one the checker writes: a block for `catch`
   alone, and none on a call that cannot fail. Lowering reads the class of
   the error from the callee, that of a build as well. */
static bool handler_types(const struct expr *e, const struct type *fn)
{
    const struct handler *h = &e->as.call.handler;
    const struct type *callee = e->as.call.callee->type;

    if ((h->kind == HANDLE_BLOCK) != (h->body != NULL)) {
        return false;
    }
    /* An error that no handler takes would leave a value or an object that
       nothing wrote. */
    if (h->kind == HANDLE_NONE) {
        return e->as.call.out == NULL &&
               !(is_kind(fn, TYPE_FN) && fn->may_fail);
    }
    return is_kind(fn, TYPE_FN) && fn->may_fail && is_error(fn->result) &&
           (e->as.call.out != NULL) ==
               (fn->has_out && e->as.call.builds == NULL) &&
           is_kind(callee, TYPE_FN) && callee->may_fail &&
           is_error(callee->result) &&
           (h->symbol == NULL || is_error(h->symbol->type));
}

/* The arguments of the call e against the parameters of fn, from the
   parameter first. Only a function that says so takes more. */
static bool argument_types(const struct expr *e, const struct type *fn,
                           size_t first, size_t count)
{
    const struct symbol *named = e->as.call.callee->symbol;
    size_t i;

    if (count < fn->param_count ||
        (count > fn->param_count && (named == NULL || !named->variadic))) {
        return false;
    }
    for (i = 0; i < e->as.call.arg_count && first + i < fn->param_count; i++) {
        if (!fits(e->as.call.args[i], fn->params[first + i])) {
            return false;
        }
    }
    return true;
}

/* Whether now is the type a signature gives with the arguments of the call e
   in the place of the parameters of its callee. was is that type with the
   parameters. The reader makes each type once, so an argument and its place
   are one pointer. seen maps each was to its now, so a type that stands in
   many places is walked once. */
static bool argued(const struct expr *e, const struct type *was,
                   const struct type *now, struct ptr_map *seen)
{
    struct type *const *given;
    const void *before;
    size_t i;

    if (was == NULL || now == NULL) {
        return was == now;
    }
    if (was->kind == TYPE_PARAM) {
        for (i = 0; i < e->as.call.copy_count; i++) {
            if (was == sema_param_at(e->as.call.callee->symbol, i)) {
                return now == e->as.call.copy_args[i];
            }
        }
        return true;
    }
    before = ptr_map_get(seen, was);
    if (before != NULL) {
        return before == now;
    }
    ptr_map_put(seen, was, (void *)now);
    /* `?T` of a pointer or of a function is that type with `none`. */
    if (was->kind == TYPE_OPTIONAL && now->kind != TYPE_OPTIONAL) {
        return types_is_nullable(now);
    }
    if (was->kind != now->kind) {
        return false;
    }
    switch (was->kind) {
    case TYPE_POINTER:
    case TYPE_SLICE:
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return argued(e, was->element, now->element, seen);
    case TYPE_FN:
    case TYPE_TUPLE:
        if (was->kind == TYPE_FN ? !same_form(was, now)
                                 : was->param_count != now->param_count) {
            return false;
        }
        for (i = 0; i < was->param_count; i++) {
            if (!argued(e, was->params[i], now->params[i], seen)) {
                return false;
            }
        }
        return was->kind == TYPE_TUPLE ||
               argued(e, was->result, now->result, seen);
    case TYPE_STRUCT:
    case TYPE_CLASS:
    case TYPE_INTERFACE:
        /* The generic itself stands for its copy in its own functions. */
        if (was->generic == NULL) {
            return true;
        }
        /* In the functions of a generic type the type with its own
           parameters is the generic, so a call there gives it. */
        given = now == was->generic ? now->type_params : now->args;
        if (now != was->generic && was->generic != now->generic) {
            return false;
        }
        for (i = 0; i < was->generic->type_param_count; i++) {
            if (!argued(e, was->args[i], given[i], seen)) {
                return false;
            }
        }
        return true;
    default:
        return true;
    }
}

/* Whether the arguments of the copy that the call e names give the type its
   callee has. The copy pass makes the copy from the arguments, and the call
   around it from the type. */
static bool copy_called(const struct expr *e)
{
    const struct expr *callee = e->as.call.callee;
    struct ptr_map seen = {0};
    bool ok;

    if (e->as.call.copy_count == 0 || callee->type == NULL) {
        return true;
    }
    ok = argued(e, callee->symbol->type, callee->type, &seen);
    ptr_map_free(&seen);
    return ok;
}

/* Whether t is the type of the function of type of where the type arguments
   of a call may stand in it. A result that names a type parameter says
   nothing here. */
static bool is_form_of(const struct type *t, const struct type *of)
{
    return is_kind(t, TYPE_FN) && same_form(t, of) &&
           (!t->worker || of->worker) &&
           (value_of(of) == NULL || sema_has_params(value_of(of)) ||
            alike(value_of(t), value_of(of)));
}

/* Whether the class or interface t has the function name in the form of type fn. */
static bool has_entry(const struct type *t, const struct name *name,
                      const struct type *fn)
{
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (types_same_name(&m->name, name)) {
            return m->symbol != NULL && is_kind(m->symbol->type, TYPE_FN) &&
                   is_form_of(fn, m->symbol->type);
        }
    }
    return false;
}

/* Whether the class t, a class above it or the root has the function name in
   the form of type fn. */
static bool class_entry(const struct type *t, const struct name *name,
                        const struct type *fn)
{
    size_t i;

    for (; t != NULL; t = t->base) {
        if (has_entry(t, name, fn)) {
            return true;
        }
    }
    for (i = 0; i < SEMA_ROOT_COUNT; i++) {
        const struct root_fn *root = &sema_root_fns[i];
        if (strlen(root->name) == name->length &&
            memcmp(root->name, name->text, name->length) == 0) {
            return fn->param_count == root->params + 1 && !fn->never &&
                   !fn->may_fail && is_kind(fn->result, root->result);
        }
    }
    return false;
}

/* Whether the entry that the call e of a function of type fn goes through
   stands in the table of its class or interface, in the form of fn. The
   object is the first argument, and the copy pass reads the type of a value
   of a type parameter there. */
static bool dispatch_types(const struct expr *e, const struct type *fn)
{
    const struct type *t = e->as.call.dispatch;
    const struct expr *object =
        e->as.call.arg_count > 0 ? e->as.call.args[0] : NULL;

    if (t == NULL) {
        return true;
    }
    if (object == NULL || !is_kind(object->type, TYPE_POINTER) ||
        !is_kind(fn, TYPE_FN)) {
        return false;
    }
    if (t->kind == TYPE_CLASS) {
        return class_entry(t, &e->as.call.entry, fn) &&
               is_kind(object->type->element, TYPE_CLASS);
    }
    return t->kind == TYPE_INTERFACE &&
           is_kind(object->type->element, TYPE_INTERFACE) &&
           has_entry(t, &e->as.call.entry, fn);
}

static bool call_types(const struct expr *e)
{
    const struct type *fn = called_type(e);
    size_t args = e->as.call.arg_count;

    if (!copy_called(e) || !handler_types(e, fn) || !dispatch_types(e, fn) ||
        !hook_calls(e->as.call.hash_calls, e->as.call.hash_count, 1, false)) {
        return false;
    }
    if (e->as.call.hashes) {
        return sema_is_hash_call(e) &&
               e->as.call.callee->as.field.base->type != NULL && is_integer(e);
    }
    if (e->as.call.builds != NULL) {
        const struct type *made = construct_type(e->as.call.builds);
        return e->as.call.builds->kind == TYPE_CLASS &&
               (made == NULL ? args == 0
                             : construct_called(made, fn) &&
                                   argument_types(e, fn, 1, args + 1));
    }
    if (fn == NULL) {
        return sema_is_hash_call(e);
    }
    return fn->kind == TYPE_FN &&
           argument_types(e, fn, 0, args + (e->as.call.out != NULL ? 1 : 0)) &&
           (value_of(fn) != NULL ? alike(e->type, value_of(fn))
                                 : is_kind(e->type, TYPE_VOID));
}

/* Whether a constraint of the type parameter t has the function name in the
   form of type fn. A hook has no entry, always returns and never fails. */
static bool has_constraint(const struct type *t, const struct name *name,
                           const struct type *fn)
{
    size_t i;

    for (i = 0; i < t->iface_count; i++) {
        if (has_entry(t->ifaces[i], name, fn)) {
            return true;
        }
    }
    return !fn->never && !fn->may_fail;
}

/* Whether e has the type of the symbol it names. A name that a check
   narrowed reads the T of a variable of type `?T`. stands_as of
   antl_verify.c says where a name of a type or a module stands, which
   lowering never reads. */
static bool symbol_types(const struct expr *e)
{
    const struct type *t = e->type;
    const struct type *of = e->symbol->type;

    if (is_function(e->symbol)) {
        /* A callee may lack its type, by stands_as of antl_verify.c. */
        return is_kind(of, TYPE_FN) &&
               (t == NULL || is_form_of(t, of));
    }
    if (!is_variable(e->symbol) && e->symbol->kind != SYMBOL_CONST) {
        return true;
    }
    while (!alike(t, of) && is_kind(of, TYPE_OPTIONAL)) {
        of = of->element;
    }
    return alike(t, of);
}

/* A field that names a symbol or the value of an enum reads no base. It
   names one of the two, since lowering reads the constant of a symbol before
   the value. */
static bool field_types(const struct expr *e)
{
    const struct type *t = e->as.field.base->type;
    const struct name *name = &e->as.field.name;

    if (e->symbol != NULL) {
        return e->as.field.enum_value == 0 && symbol_types(e);
    }
    if (e->as.field.enum_value != 0) {
        return is_kind(e->type, TYPE_ENUM);
    }
    /* A field without a type is the callee of `x.hash()`, by stands_as of
       antl_verify.c and by call_types. */
    if (t == NULL || e->type == NULL) {
        return t != NULL;
    }
    if (t->kind == TYPE_POINTER) {
        t = t->element;
    }
    /* The checker writes the field of a base as a field of `super`, so the
       type itself holds each field, as lowering reads it. */
    if (types_has_fields(t)) {
        const struct struct_field *f = types_find_field(t, name);
        if (f != NULL) {
            return alike(e->type, f->type);
        }
    }
    if (is_text(t) || is_kind(t, TYPE_ARRAY)) {
        return types_same_name(name, &len_name)
                   ? is_integer(e)
                   : t->kind != TYPE_ARRAY &&
                         types_same_name(name, &ptr_name) &&
                         is_kind(e->type, TYPE_POINTER);
    }
    /* A function of an interface or of a constraint. */
    return is_kind(e->type, TYPE_FN) &&
           (is_kind(t, TYPE_INTERFACE)
                ? has_entry(t, name, e->type)
                : is_kind(t, TYPE_PARAM) && has_constraint(t, name, e->type));
}

static bool inits_types(const struct expr *e)
{
    const struct type *level;
    size_t i;

    for (i = 0; i < e->as.struct_lit.field_count; i++) {
        const struct field_init *init = &e->as.struct_lit.fields[i];
        const struct struct_field *f = NULL;
        for (level = e->type; f == NULL && types_has_fields(level);
             level = level->base) {
            f = types_find_field(level, &init->name);
        }
        if (f == NULL || !fits(init->value, f->type)) {
            return false;
        }
    }
    /* `T { }` and `T()` of a type parameter name no field, by `G-7` of
       docs/v2-spec.md. check_expr of antl_verify.c holds them to `alloc`. */
    return types_has_fields(e->type) ||
           (param_of(e->type) != NULL && e->as.struct_lit.field_count == 0);
}

static bool slice_inits_types(const struct expr *e)
{
    size_t i;

    for (i = 0; i < e->as.slice_lit.field_count; i++) {
        const struct field_init *init = &e->as.slice_lit.fields[i];
        bool length = types_same_name(&init->name, &len_name);
        if (length ? !is_integer(init->value)
                   : !is_kind(init->value->type, TYPE_POINTER)) {
            return false;
        }
    }
    return is_text(e->type);
}

/* Whether each of the count values fits an element of the array t. */
static bool elements_types(struct expr *const *list, size_t count,
                           const struct type *t)
{
    size_t i;

    if (!is_kind(t, TYPE_ARRAY) ||
        t->length_of != NULL || t->length != count) {
        return false;
    }
    for (i = 0; i < count; i++) {
        if (!fits(list[i], t->element)) {
            return false;
        }
    }
    return true;
}

static bool tuple_types(const struct expr *e)
{
    size_t i;

    if (!is_kind(e->type, TYPE_TUPLE) ||
        e->type->field_count != e->as.tuple.count) {
        return false;
    }
    for (i = 0; i < e->as.tuple.count; i++) {
        if (!fits(e->as.tuple.elements[i], e->type->fields[i].type)) {
            return false;
        }
    }
    return true;
}

static bool index_types(const struct expr *e)
{
    const struct type *base = e->as.index.base->type;

    /* The target of an assignment to a value of a type parameter has no
       type, and the copy pass writes the call of `set_index`. */
    if (is_kind(base, TYPE_PARAM)) {
        return true;
    }
    return is_integer(e->as.index.index) &&
           (is_kind(base, TYPE_STR) ? is_number(e->type)
                                    : alike(e->type, element_of(base)));
}

static bool slice_types(const struct expr *e)
{
    const struct type *base = e->as.slice.base->type;

    return is_text(e->type) && e->as.slice.low != NULL &&
           e->as.slice.high != NULL && is_integer(e->as.slice.low) &&
           is_integer(e->as.slice.high) &&
           (is_kind(base, TYPE_STR) || element_of(base) != NULL);
}

/* An element of a collection has the type of a parameter, and lowering of
   the copy asks whether `delete` takes it. */
static bool delete_types(const struct expr *e)
{
    const struct type *of = e->as.delete_operand->type;

    return is_kind(e->type, TYPE_VOID) &&
           (is_kind(of, TYPE_POINTER) || is_text(of) ||
            param_of(of) != NULL);
}

/* `alloc [n]T` gives a slice, and every other form a pointer.
   `alloc T(args)` builds the T, and the call has no type of a value. */
static bool alloc_types(const struct expr *e)
{
    const struct type *t = e->type;
    const struct expr *value = e->as.alloc.value;

    if (value == NULL) {
        return is_kind(t, TYPE_SLICE) && e->as.alloc.count != NULL &&
               is_integer(e->as.alloc.count);
    }
    if (!is_kind(t, TYPE_POINTER)) {
        return false;
    }
    return value->kind == EXPR_CALL && value->as.call.builds != NULL
               ? value->as.call.builds == t->element
               : alike(value->type, t->element);
}

/* The three forms of an `f"..."`, as format_shaped of antl_verify.c tells
   them apart. The parts write and give no value, and the other two give a
   `Format`. */
static bool format_types(const struct expr *e)
{
    size_t i;

    if (!e->as.format.body) {
        return types_is_format(e->type) &&
               (e->as.format.closure != NULL
                    ? is_kind(e->as.format.closure->type, TYPE_FN)
                    : is_kind(e->as.format.text->type, TYPE_STR) &&
                          is_kind(e->as.format.writer->type, TYPE_FN));
    }
    for (i = 0; i < e->as.format.count; i++) {
        const struct format_part *part = &e->as.format.parts[i];
        if (part->value != NULL && !fits(part->value, part->bound->type)) {
            return false;
        }
    }
    return is_kind(e->type, TYPE_VOID);
}

/* The cursor of an iterator, the value it starts from and the call of
   `next`, whose value may be `none`. */
static bool iteration_types(const struct iteration *it)
{
    return it->cursor != NULL && it->cursor->type != NULL &&
           it->start != NULL && fits(it->start, it->cursor->type) &&
           it->step != NULL && types_is_nullable(it->step->type);
}

/* `here` writes its texts and its numbers into the fields of a struct. */
static bool location_types(const struct type *t)
{
    size_t i;

    if (!is_kind(t, TYPE_STRUCT)) {
        return false;
    }
    for (i = 0; i < t->field_count; i++) {
        if (!is_kind(t->fields[i].type, TYPE_STR) &&
            !is_number(t->fields[i].type)) {
            return false;
        }
    }
    return true;
}

/* An anonymous function that captures takes the form of two words, and one
   that captures nothing is its address. */
static bool closure_types(const struct expr *e)
{
    const struct type *t = e->type;
    const struct type *made =
        e->as.fn->symbol != NULL ? e->as.fn->symbol->type : NULL;

    return is_kind(t, TYPE_FN) && is_kind(made, TYPE_FN) &&
           same_form(t, made) &&
           t->context == (e->as.fn->capture_count > 0);
}

/* The rule of the kind of e, whose type is the one its form gives. */
static bool form_types(const struct expr *e)
{
    const struct type *t = e->type;

    switch (e->kind) {
    case EXPR_INT:
    case EXPR_CHAR:
        return is_number(t);
    case EXPR_FLOAT:
        return t != NULL && types_is_float(t);
    case EXPR_BOOL:
        return is_bool(e);
    case EXPR_STRING:
    case EXPR_BYTES:
        return is_text(t);
    case EXPR_FORMAT:
        return format_types(e);
    case EXPR_NONE:
        return may_be_none(t);
    case EXPR_HERE:
        return location_types(t);
    case EXPR_PATTERN:
        return is_kind(t, TYPE_POINTER) && !t->nullable &&
               types_is_regex(t->element);
    case EXPR_FN:
        return closure_types(e);
    case EXPR_SIZE_OF:
        return is_integer(e) && e->as.size_of->type != NULL;
    case EXPR_UNARY:
        return unary_types(e);
    case EXPR_BINARY:
        return binary_types(e);
    case EXPR_CAST:
        return cast_types(e);
    case EXPR_CALL:
        return call_types(e);
    case EXPR_FIELD:
        return field_types(e);
    case EXPR_STRUCT_LIT:
        return inits_types(e);
    case EXPR_SLICE_LIT:
        return slice_inits_types(e);
    case EXPR_ARRAY_LIT:
        return elements_types(e->as.array_lit.elements, e->as.array_lit.count,
                              t);
    case EXPR_ARRAY_REPEAT:
        return is_kind(t, TYPE_ARRAY) &&
               fits(e->as.array_repeat.value, t->element) &&
               is_integer(e->as.array_repeat.count);
    case EXPR_TUPLE:
        return tuple_types(e);
    case EXPR_INDEX:
        return index_types(e);
    case EXPR_SLICE:
        return slice_types(e);
    case EXPR_ALLOC:
        return alloc_types(e);
    case EXPR_DELETE:
        return delete_types(e);
    /* A local has the name that the tree reads it by. */
    case EXPR_NAME:
        return e->symbol == NULL ||
               ((e->symbol->kind == SYMBOL_GLOBAL || !is_variable(e->symbol) ||
                 types_same_name(&e->as.name, &e->symbol->name)) &&
                symbol_types(e));
    }
    /* A new kind of expression is refused until it has a rule here. */
    return false;
}

/* DESIGN: a value of a type parameter, or a pointer to one, on which a
   function of a constraint is called has the type of a pointer to that
   interface, and param_type keeps the type its form gives. The copy pass
   converts it. The rule of the form reads param_type, so that a field, an
   element and a call stand there as a name does. */
bool antl_verify_expr_types(const struct expr *e)
{
    const struct type *given = e->param_type;
    struct expr own;

    if (!converts(e)) {
        return false;
    }
    if (given == NULL) {
        return form_types(e);
    }
    if ((param_of(given) == NULL &&
         (given->kind != TYPE_POINTER || param_of(given->element) == NULL)) ||
        !is_kind(e->type, TYPE_POINTER) ||
        !is_kind(e->type->element, TYPE_INTERFACE)) {
        return false;
    }
    own = *e;
    own.type = e->param_type;
    own.param_type = NULL;
    return form_types(&own);
}

static bool is_constant(const struct expr *e);

static bool all_constant(struct expr *const *list, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (!is_constant(list[i])) {
            return false;
        }
    }
    return true;
}

/* Whether e is the `.len` of a fixed array, which is a constant whatever
   the array is, by `T-5`: that of a parameter or a local as well. */
static bool is_array_length(const struct expr *e)
{
    const struct type *base = e->as.field.base->type;

    return is_kind(base, TYPE_ARRAY) && base->length_of == NULL &&
           types_same_name(&e->as.field.name, &len_name);
}

/* Whether the constant e of type `bool` may be value. A constant of a form
   that the reader does not evaluate, such as a comparison, may be both. */
static bool may_be(const struct expr *e, bool value)
{
    const struct const_value *named =
        e->symbol != NULL && e->symbol->kind == SYMBOL_CONST ? e->symbol->value
                                                             : NULL;

    if (e->kind == EXPR_BOOL) {
        return e->as.boolean == value;
    }
    if (e->kind == EXPR_NAME && named != NULL && named->kind == CONST_BOOL) {
        return named->as.boolean == value;
    }
    if (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_BANG) {
        return may_be(e->as.unary.operand, !value);
    }
    if (e->kind == EXPR_BINARY && (e->as.binary.op == TOKEN_AND_AND ||
                                   e->as.binary.op == TOKEN_OR_OR)) {
        /* One side alone gives `true` for `||` and `false` for `&&`. */
        bool one = value == (e->as.binary.op == TOKEN_OR_OR);
        bool left = may_be(e->as.binary.left, value);
        return one ? left || may_be(e->as.binary.right, value)
                   : left && may_be(e->as.binary.right, value);
    }
    return true;
}

/* Whether e has the form of a constant, as sema_eval_const takes it. The
   left side of `&&` and of `||` may decide the value, and the right side is
   then any expression, which const_binary of the checker does not read. The
   base of an enum value names the enum. */
static bool is_constant(const struct expr *e)
{
    size_t i;

    switch (e->kind) {
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_CHAR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_STRING:
    case EXPR_BYTES:
    case EXPR_SIZE_OF:
        return true;
    case EXPR_NAME:
        return e->symbol != NULL && e->symbol->kind == SYMBOL_CONST;
    case EXPR_FIELD:
        return e->as.field.enum_value != 0 || is_array_length(e) ||
               (e->symbol != NULL ? e->symbol->kind == SYMBOL_CONST
                                  : is_constant(e->as.field.base));
    case EXPR_CAST:
        return is_constant(e->as.cast.operand);
    case EXPR_UNARY:
        return e->as.unary.op != TOKEN_STAR && e->as.unary.op != TOKEN_AMP &&
               is_constant(e->as.unary.operand);
    case EXPR_BINARY:
        return is_constant(e->as.binary.left) &&
               (is_constant(e->as.binary.right) ||
                (e->as.binary.op == TOKEN_AND_AND &&
                 may_be(e->as.binary.left, false)) ||
                (e->as.binary.op == TOKEN_OR_OR &&
                 may_be(e->as.binary.left, true)));
    case EXPR_INDEX:
        return is_constant(e->as.index.base) &&
               is_constant(e->as.index.index);
    case EXPR_ARRAY_LIT:
        return all_constant(e->as.array_lit.elements, e->as.array_lit.count);
    case EXPR_ARRAY_REPEAT:
        return is_constant(e->as.array_repeat.value);
    case EXPR_TUPLE:
        return all_constant(e->as.tuple.elements, e->as.tuple.count);
    case EXPR_STRUCT_LIT:
        for (i = 0; i < e->as.struct_lit.field_count; i++) {
            if (!is_constant(e->as.struct_lit.fields[i].value)) {
                return false;
            }
        }
        return true;
    default:
        return false;
    }
}

/* What a `switch` compares as a number: an integer, a `char` or an enum. */
static bool is_switched(const struct type *t)
{
    return t != NULL && (types_is_integer(t) || is_kind(t, TYPE_CHAR) ||
                         is_kind(t, TYPE_ENUM));
}

/* The value that a `switch` compares and each constant of its arms have one
   type, by check_switch of the checker. */
static bool switch_types(const struct stmt *s)
{
    const struct type *over = s->as.switch_stmt.value->type;
    size_t i;
    size_t j;

    if (!is_switched(over) && !is_kind(over, TYPE_STR)) {
        return false;
    }
    for (i = 0; i < s->as.switch_stmt.count; i++) {
        const struct switch_arm *a = &s->as.switch_stmt.arms[i];
        for (j = 0; j < a->value_count; j++) {
            if (!alike(a->values[j]->type, over) ||
                !is_constant(a->values[j])) {
                return false;
            }
        }
    }
    return true;
}

/* The number of the value v of an arm on an enum: a value of the enum, or a
   constant, as which the checker writes any other. Returns false for the
   rest. */
static bool arm_number(const struct expr *v, uint64_t *number)
{
    if (v->kind == EXPR_FIELD && v->as.field.enum_value != 0) {
        *number = v->type->fields[v->as.field.enum_value - 1].number;
        return true;
    }
    if ((v->kind == EXPR_NAME || v->kind == EXPR_FIELD) &&
        v->symbol != NULL && v->symbol->kind == SYMBOL_CONST &&
        v->symbol->value != NULL && v->symbol->value->kind == CONST_INT) {
        *number = v->symbol->value->as.integer;
        return true;
    }
    return false;
}

static bool arms_hold(const struct stmt *s, uint64_t number)
{
    size_t i;
    size_t j;

    for (i = 0; i < s->as.switch_stmt.count; i++) {
        const struct switch_arm *a = &s->as.switch_stmt.arms[i];
        for (j = 0; j < a->value_count; j++) {
            uint64_t held;
            if (arm_number(a->values[j], &held) && held == number) {
                return true;
            }
        }
    }
    return false;
}

bool antl_verify_covers(const struct stmt *s)
{
    const struct type *over = s->as.switch_stmt.value->type;
    size_t i;

    if (s->as.switch_stmt.otherwise != NULL || over->kind != TYPE_ENUM) {
        return true;
    }
    for (i = 0; i < over->field_count; i++) {
        if (!arms_hold(s, over->fields[i].number)) {
            return false;
        }
    }
    return true;
}

/* The names that take the parts of the tuple t apart. at says that the
   loop holds the address of the tuple, and each name then the address of
   its part. */
static bool part_types(const struct binding *names, size_t count,
                       const struct type *t, bool at)
{
    size_t i;

    if (!is_kind(t, TYPE_TUPLE) || t->field_count != count ||
        t->param_count != count) {
        return false;
    }
    for (i = 0; i < count; i++) {
        const struct type *name = names[i].symbol->type;
        const struct type *part = t->fields[i].type;
        if (at ? !is_kind(name, TYPE_POINTER)
               : !alike(name, part)) {
            return false;
        }
    }
    return true;
}

/* A loop over an iterator: the value of a turn, and the check of the
   changes of a collection, of which all four calls stand or none. */
static bool hooks_types(const struct stmt *s)
{
    const struct iteration *it = &s->as.for_loop.hooks;
    const struct symbol *each = s->as.for_loop.element != NULL
                                    ? s->as.for_loop.element
                                    : s->as.for_loop.names[0].symbol;
    bool watched = it->changed != NULL;
    const struct type *given;

    if (!iteration_types(it)) {
        return false;
    }
    /* The value stands first in a `?T`. That of a pointer or a function is
       the word itself. */
    given = it->step->type;
    return alike(each->type, given->kind == TYPE_OPTIONAL ? given->element
                                                          : given) &&
           (it->change_file != NULL) == watched &&
           (it->change_file_length != NULL) == watched &&
           (it->change_line != NULL) == watched &&
           (!watched ||
            (is_bool(it->changed) &&
             is_kind(it->change_file->type, TYPE_POINTER) &&
             is_integer(it->change_file_length) &&
             is_integer(it->change_line)));
}

/* A loop over the elements of a slice or an array. The copy pass walks a
   type parameter, or what a pointer to one points at, anew. */
static bool sequence_types(const struct stmt *s)
{
    const struct type *over = s->as.for_loop.over->type;
    const struct type *element = element_of(over);
    size_t names = s->as.for_loop.name_count;
    const struct symbol *each = s->as.for_loop.element != NULL
                                    ? s->as.for_loop.element
                                    : s->as.for_loop.names[names - 1].symbol;

    if (names == 2 && !s->as.for_loop.pattern &&
        !types_is_integer(s->as.for_loop.names[0].symbol->type)) {
        return false;
    }
    /* The index moves by the step, and a walk without a range has none. */
    if (s->as.for_loop.step_value != 1) {
        return false;
    }
    return is_kind(over, TYPE_PARAM) || is_kind(over, TYPE_POINTER) ||
           (s->as.for_loop.by_pointer
                ? is_kind(each->type, TYPE_POINTER) &&
                      alike(each->type->element, element)
                : alike(each->type, element));
}

static bool for_types(const struct stmt *s)
{
    const struct symbol *element = s->as.for_loop.element;
    const struct expr *low = s->as.for_loop.low;
    const struct expr *high = s->as.for_loop.high;

    if (s->as.for_loop.over != NULL) {
        if (s->as.for_loop.pattern) {
            bool at = s->as.for_loop.by_pointer;
            if (at && !is_kind(element->type, TYPE_POINTER)) {
                return false;
            }
            if (!part_types(s->as.for_loop.names, s->as.for_loop.name_count,
                            at ? element->type->element : element->type, at)) {
                return false;
            }
        }
        return s->as.for_loop.hooks.cursor != NULL ? hooks_types(s)
                                                   : sequence_types(s);
    }
    return is_integer(low) && is_integer(high) &&
           alike(low->type, high->type) &&
           types_step_fits(low->type, s->as.for_loop.step_value,
                           s->as.for_loop.step_down) &&
           (s->as.for_loop.name_count == 0 ||
            alike(s->as.for_loop.names[0].symbol->type, low->type));
}

bool antl_verify_result(const struct type_expr *result, const struct type *fn)
{
    const struct type *given = value_of(fn);

    return result == NULL || result->type == NULL ||
           alike(result->type, given);
}

/* Whether a `return` of the function type fn takes value, or none where
   it is NULL. A function that may fail writes the value through its last
   parameter. */
static bool return_types(const struct expr *value, const struct type *fn)
{
    const struct type *t = value_of(fn);

    if (value == NULL) {
        return t == NULL || t->kind == TYPE_VOID;
    }
    return t != NULL && fits(value, t);
}

/* Whether sym makes an error of value: `new` of a code and a text, or a
   function of the text or the `Format` alone. */
static bool makes_error(const struct symbol *sym, const struct expr *value)
{
    const struct type *t = sym->type;

    return is_kind(t, TYPE_FN) && is_error(t->result) &&
           (t->param_count == 1 ||
            (t->param_count == 2 && types_is_integer(t->params[0]))) &&
           fits(value, t->params[t->param_count - 1]);
}

/* Whether sym gives the frames of a stack for a count to leave out. */
static bool captures_stack(const struct symbol *sym)
{
    const struct type *t = sym->type;

    return is_kind(t, TYPE_FN) && t->param_count == 1 &&
           types_is_integer(t->params[0]) && is_kind(t->result, TYPE_POINTER);
}

/* The error of a `fail`, the function that makes one from a text, and
   what writes the place of the statement into it. */
static bool fail_types(const struct stmt *s)
{
    const struct symbol *make = s->as.fail.make;
    const struct symbol *capture = s->as.fail.capture;

    return (make != NULL ? makes_error(make, s->as.fail.value)
                         : is_error(s->as.fail.value->type)) &&
           (s->as.fail.error == NULL ||
            types_is_lang_error(s->as.fail.error)) &&
           (capture == NULL || captures_stack(capture));
}

/* `let m = v else { }` takes the value out of a `?T`, and
   `let (a, b) = v;` the parts out of a tuple. */
static bool let_types(const struct stmt *s)
{
    const struct type *t = s->as.let.symbol->type;
    const struct expr *value = s->as.let.value;

    if (s->as.let.symbol->kind != SYMBOL_LOCAL || value == NULL ||
        (s->as.let.name_count > 0 &&
         !part_types(s->as.let.names, s->as.let.name_count, t, false))) {
        return false;
    }
    return fits(value, t) ||
           (s->as.let.otherwise != NULL &&
            is_kind(value->type, TYPE_OPTIONAL) &&
            alike(value->type->element, t));
}

bool antl_verify_yield_types(const struct expr *value, const struct expr *call,
                             const struct type *place)
{
    const struct type *built = call->as.call.builds;

    /* A pointer to a class takes its table where the call ends, so a
       `yield` gives that or the pointer to the interface. */
    if (place != NULL && value != NULL && fits(value, place)) {
        return true;
    }
    if (value != NULL && types_is_interface_pointer(value->type)) {
        return built == NULL && call->as.call.out != NULL &&
               fits(value, call->type);
    }
    if (built != NULL) {
        return value != NULL && (call->as.call.on_heap
                                     ? is_kind(value->type, TYPE_POINTER)
                                     : fits(value, built));
    }
    return call->as.call.out != NULL
               ? value != NULL && fits(value, call->type)
               : value == NULL;
}

bool antl_verify_stmt_types(const struct stmt *s, const struct type *fn)
{
    size_t i;

    switch (s->kind) {
    case STMT_LET:
        return let_types(s);
    case STMT_CONST:
        return s->as.let.symbol->kind == SYMBOL_CONST;
    case STMT_RETURN:
        return return_types(s->as.return_value, fn);
    case STMT_ASSIGN:
        return parser_is_assign_op(s->as.assign.op) &&
               has_address(s->as.assign.target) &&
               (s->as.assign.target->type == NULL ||
                fits(s->as.assign.value, s->as.assign.target->type));
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            if (!is_bool(s->as.if_chain.branches[i].cond)) {
                return false;
            }
        }
        return true;
    case STMT_WHILE:
        return is_bool(s->as.loop.cond);
    case STMT_ASSERT:
        return is_bool(s->as.assertion.cond);
    case STMT_SWITCH:
        return switch_types(s);
    case STMT_FOR:
        return for_types(s);
    case STMT_FAIL:
        return fn->may_fail && fail_types(s);
    /* The walk holds the value of a `yield` to the call it stands in, and
       these take no value of a type of their own. */
    case STMT_YIELD:
    case STMT_EXPR:
    case STMT_DEFER:
    case STMT_BREAK:
    case STMT_CONTINUE:
    case STMT_BLOCK:
        return true;
    }
    /* A new kind of statement is refused until it has a rule here. */
    return false;
}

/* Whether the item c stands in the field f of an aggregate. The back end
   writes as many bytes as the type of the item has, and the address of a
   global or of a function as a pointer. */
static bool item_types(const struct ir_const *c, const struct ir_field *f)
{
    switch (c->kind) {
    case IR_CONST_NONE:
        return true;
    case IR_CONST_AGG:
        return f->type.type == IR_AGG && f->type.agg == c->type.agg;
    case IR_CONST_ADDR:
    case IR_CONST_FUNC:
        return f->type.type == IR_PTR && f->bits == 0;
    case IR_CONST_INT:
        return f->type.type == c->scalar;
    case IR_CONST_FLOAT:
    case IR_CONST_SYM:
        return f->type.type == c->scalar && f->bits == 0;
    }
    return false;
}

/* The items fill an array, whose length is a number: the checker refuses
   the constant of a length that the target decides. */
bool antl_verify_const_type(const struct ir_module *m, const struct ir_const *c)
{
    const struct ir_aggtype *t = m->aggs[c->type.agg];
    bool array = t->kind == IR_AGG_ARRAY;
    size_t i;

    if (array ? m->syms[t->length].kind != IR_SYM_INT ||
                    m->syms[t->length].value != c->item_count
              : c->item_count > t->field_count) {
        return false;
    }
    for (i = 0; i < c->item_count; i++) {
        if (!item_types(&c->items[i], &t->fields[array ? 0 : i])) {
            return false;
        }
    }
    return true;
}
