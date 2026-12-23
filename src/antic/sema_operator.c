/* The checks of the binary operators, `??` among them, of the
   operator table, and of the hooks in the body of a type that the
   operators and the language hooks call. */

#include <string.h>

#include "sema_checker.h"

static const char *operator_name(enum token_kind op);
static void refuse_operands(struct checker *c, const struct expr *e,
                            const char *o, const struct type *left,
                            const struct type *right);

/* The type a literal on the right of op takes beside a left operand of
   type left: the type itself, which the hook takes as its operand `o`, by
   `C-20` of docs/v2-spec.md. */
static struct type *right_literal_type(enum token_kind op, struct type *left)
{
    const char *called = operator_name(op);
    const struct item *hook =
        called != NULL ? sema_operator_item(left, called) : NULL;

    /* An operator whose signature the checker refused gives the literal
       no type, so the refusal of its declaration is the one message,
       T434 of docs/audit/tests-findings.md. */
    return hook != NULL && !sema_hook_well_formed(hook) ? NULL : left;
}

/* DESIGN: `==` and `!=` compare a `?T` with a `T` by the conversion of
   `T-14` of docs/v2-spec.md: the side that is no `?T` becomes the `?T` of
   the other, and the default `==` of a `?T` compares the two. A `none`
   then differs from every `T`, by answer 5 of "Answers of 2026-12-24" in
   docs/v2-decisions.md, and lowering has one comparison of a `?T`. Where
   neither side converts, both keep their types and the comparison is
   refused with them. */
static void whole_operands(struct checker *c, struct expr *e,
                           struct type **left, struct type **right)
{
    struct context quiet;

    if (*left == *right) {
        return;
    }
    sema_enter_quiet(c, &quiet);
    if ((*left)->kind == TYPE_OPTIONAL &&
        sema_require(c, e->as.binary.right, *right, *left)) {
        *right = *left;
    } else if ((*right)->kind == TYPE_OPTIONAL &&
               sema_require(c, e->as.binary.left, *left, *right)) {
        *left = *right;
    }
    sema_leave(c, &quiet);
}

/* Check both operands of a binary operator so that a literal takes the
   type of the other operand. outer is the type the context expects of
   the result, used when both operands are literals. */
static bool binary_operands(struct checker *c, struct expr *e,
                            struct type *outer, struct type **left,
                            struct type **right)
{
    struct expr *l = e->as.binary.left;
    struct expr *r = e->as.binary.right;

    /* `p == none` and `p != none` are the two comparisons the narrowing
       rule reads, and they are written against a `*T` as readily as
       against a `?*T`. The `none` side takes the nullable form of the
       other, so the comparison names no type the program did not. */
    if (l->kind == EXPR_NONE || r->kind == EXPR_NONE) {
        struct expr *value = l->kind == EXPR_NONE ? r : l;
        struct expr *none = l->kind == EXPR_NONE ? l : r;
        struct type **value_type = l->kind == EXPR_NONE ? right : left;
        struct type **none_type = l->kind == EXPR_NONE ? left : right;
        if (value->kind != EXPR_NONE) {
            *value_type = sema_whole_optional(
                sema_check_fn_operand(c, value, outer), value);
            if (sema_is_error(*value_type)) {
                return false;
            }
            /* A value that is no pointer holds `none` only as a `?T`. */
            if (!types_is_nullable(*value_type) &&
                (*value_type)->kind != TYPE_POINTER &&
                (*value_type)->kind != TYPE_FN) {
                sema_error_at(c, none->pos, "`%s` cannot hold `none`",
                              sema_tn(*value_type));
                return false;
            }
            *none_type = sema_check_expr(
                c, none,
                types_is_nullable(*value_type)
                    ? *value_type
                    : types_with_none(c->types, *value_type));
            return !sema_is_error(*left) && !sema_is_error(*right);
        }
        /* `none == none` gives neither side a type. That is one mistake,
           so the left side gets the message and the right side is checked
           quietly, T437 of docs/audit/tests-findings.md. */
        {
            struct context quiet;
            *left = sema_check_fn_operand(c, l, outer);
            sema_enter_quiet(c, &quiet);
            *right = sema_check_fn_operand(c, r, outer);
            sema_leave(c, &quiet);
            return !sema_is_error(*left) && !sema_is_error(*right);
        }
    }
    if (sema_is_untyped(l) && !sema_is_untyped(r)) {
        *right = sema_check_fn_operand(c, r, outer);
        *left = sema_check_fn_operand(c, l,
                                      sema_is_error(*right) ? outer : *right);
    } else {
        *left = sema_check_fn_operand(c, l, outer);
        *right = sema_check_fn_operand(
            c, r,
            sema_is_error(*left) ? outer
            : sema_is_untyped(r)
                ? right_literal_type(e->as.binary.op, *left)
                : *left);
    }
    /* `==` of two calls without a value would compare two equal types, by
       T1360 of docs/audit/tests-findings.md. */
    if ((e->as.binary.op == TOKEN_EQ || e->as.binary.op == TOKEN_NE) &&
        !sema_is_error(*left) && !sema_is_error(*right) &&
        (sema_refuse_void(c, l, *left) || sema_refuse_void(c, r, *right))) {
        return false;
    }
    /* A `?T` takes part in an operator after a test alone, and compares
       with `none` above. `==` and `!=` compare two values of a `?T` whole,
       flag and value, as the default `==` of a `?T` does. */
    if (e->as.binary.op == TOKEN_EQ || e->as.binary.op == TOKEN_NE) {
        if (sema_is_error(*left) || sema_is_error(*right)) {
            return false;
        }
        if ((*left)->kind == TYPE_OPTIONAL || (*right)->kind == TYPE_OPTIONAL) {
            whole_operands(c, e, left, right);
        }
        return true;
    }
    if (!sema_is_error(*left) && (*left)->kind == TYPE_OPTIONAL) {
        sema_error_may_be_none(c, l, *left);
        return false;
    }
    if (!sema_is_error(*right) && (*right)->kind == TYPE_OPTIONAL) {
        sema_error_may_be_none(c, r, *right);
        return false;
    }
    return !sema_is_error(*left) && !sema_is_error(*right);
}

const char *sema_op_text(enum token_kind op, char buffer[OP_TEXT])
{
    const char *quoted = lexer_token_kind_name(op);

    text_format(buffer, OP_TEXT, "%.*s", (int)(strlen(quoted) - 2),
                quoted + 1);
    return buffer;
}

/* DESIGN: the operator table is closed. An operator calls the hook of
   that name on the left operand's type, and nothing else is overloadable.
   `C-20` of docs/v2-spec.md holds the table. */
static const char *operator_name(enum token_kind op)
{
    switch (op) {
    case TOKEN_PLUS: return "add";
    case TOKEN_MINUS: return "sub";
    case TOKEN_STAR: return "mul";
    case TOKEN_SLASH: return "div";
    case TOKEN_EQ:
    case TOKEN_NE: return "eq";
    case TOKEN_LT:
    case TOKEN_LE:
    case TOKEN_GT:
    case TOKEN_GE: return "lt";
    default: return NULL;
    }
}

bool sema_is_operator(const struct expr *e)
{
    return (e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_MINUS) ||
           (e->kind == EXPR_BINARY && operator_name(e->as.binary.op) != NULL);
}

bool sema_is_hook(const struct type *t, const struct item *m)
{
    for (; m != NULL && m->kind == ITEM_FN; t = t->base) {
        if (m->is_operator) {
            return true;
        }
        if (m->contract != FN_CONCRETE || t == NULL ||
            t->kind != TYPE_CLASS || t->base == NULL) {
            return false;
        }
        m = sema_find_member(t->base, &m->name);
    }
    return false;
}

/* DESIGN: a hook stands in the body of its type, by `C-20` of
   docs/v2-spec.md, so the body of t and of the bases of a class is the one
   place that gives it. A plain function of the same name is no hook. A
   hook whose signature the checker refused is found as well. Its uses then
   give no second message, T434 of docs/audit/tests-findings.md.

   DESIGN: a `concrete fn` that replaces an inherited hook, by `C-7`, is
   the hook of its class, so `a == b` runs what `a.eq(&b)` runs. It keeps
   the signature of the hook it replaces, whose `o` points to the class
   that declares the hook. */
const struct item *sema_operator_item(const struct type *t, const char *text)
{
    struct name name;
    const struct item *m;

    if (t == NULL || !types_has_fields(t)) {
        return NULL;
    }
    name.text = text;
    name.length = strlen(text);
    m = sema_find_member(t, &name);
    return sema_is_hook(t, m) ? m : NULL;
}

/* DESIGN: a language hook belongs to the type t, or to the type that a
   `*T` points to. A collection is mostly reached through a pointer, and
   a pointer walks nothing of its own. */
const struct item *sema_hook(const struct type *t, const char *text)
{
    if (t != NULL && t->kind == TYPE_POINTER && !t->nullable) {
        t = t->element;
    }
    return sema_operator_item(t, text);
}

/* Whether t is the type self of a hook. Inside the body of a generic,
   `Vec<T>` names the copy of `Vec` by its own parameters, which is that
   type too. */
static bool is_self(const struct type *t, const struct type *self)
{
    size_t i;

    if (t == self) {
        return true;
    }
    if (t->generic != self || self->type_param_count == 0) {
        return false;
    }
    for (i = 0; i < self->type_param_count; i++) {
        if (t->args[i] != self->type_params[i]) {
            return false;
        }
    }
    return true;
}

/* The two hooks of a comparison, which a class takes as well. */
static bool compares(const struct item *hook)
{
    return sema_name_is(&hook->name, LANG_HOOK_EQ) ||
           sema_name_is(&hook->name, LANG_HOOK_LT);
}

/* Whether sig, the signature of a hook that takes `self` first, is that
   of an operator between two values of the type self. */
static bool operand_signature(const struct item *hook, const struct type *sig,
                              const struct type *self)
{
    const struct type *o;

    if (sig->param_count != 2) {
        return false;
    }
    o = sig->params[1];
    if (self->kind == TYPE_CLASS) {
        /* A replacement keeps the `o` of the base that declares the hook. */
        return o->kind == TYPE_POINTER && !o->nullable &&
               (is_self(o->element, self) ||
                (hook->contract == FN_CONCRETE &&
                 sema_descends_from(self, o->element))) &&
               sig->result->kind == TYPE_BOOL;
    }
    return is_self(o, self) && (compares(hook)
                                    ? sig->result->kind == TYPE_BOOL
                                    : is_self(sig->result, self));
}

/* DESIGN: one predicate says whether a hook has the signature of `C-20`
   of docs/v2-spec.md. check_hook of sema_class.c refuses one that has not
   at its declaration, and every construct that would call it asks the
   same question and gives no second message. A class value is never
   returned, so a class takes no hook that gives one. */
bool sema_hook_well_formed(const struct item *hook)
{
    const struct type *sig = hook->symbol != NULL ? hook->symbol->type : NULL;
    const struct type *self;
    const struct name *name = &hook->name;

    if (sig == NULL || sig->kind != TYPE_FN || sig->may_fail ||
        !hook->has_self) {
        return false;
    }
    self = sig->params[0]->element;
    if (sema_name_is(name, LANG_HOOK_HASH)) {
        return sig->param_count == 1 && sig->result->kind == TYPE_U64;
    }
    if (sema_name_is(name, LANG_HOOK_INDEX)) {
        return sig->param_count == 2 && sig->result->kind != TYPE_VOID;
    }
    if (sema_name_is(name, LANG_HOOK_SET_INDEX)) {
        return sig->param_count == 3 && sig->result->kind == TYPE_VOID;
    }
    if (sema_name_is(name, LANG_HOOK_NEXT)) {
        return sig->param_count == 1 && types_is_nullable(sig->result);
    }
    if (sema_name_is(name, LANG_HOOK_ITER)) {
        return sig->param_count == 1 && sema_is_iterator(sig->result);
    }
    if (self->kind == TYPE_CLASS && !compares(hook)) {
        return false;
    }
    if (sema_name_is(name, "neg")) {
        return sig->param_count == 1 && is_self(sig->result, self);
    }
    return operand_signature(hook, sig, self);
}

/* Whether the type t, or the type a `*T` points to, has the hook of an
   iterator. */
bool sema_is_iterator(const struct type *t)
{
    return sema_hook(t, LANG_HOOK_NEXT) != NULL;
}

/* The address of the operand a, typed as the pointer to a parameter
   takes. */
static struct expr *operand_address(struct checker *c, struct expr *a,
                                    struct type *to)
{
    struct expr *address;

    if (sema_is_place(a)) {
        sema_mark_address_taken(a);
    }
    address = sema_new_node(c, EXPR_UNARY, a->pos);
    address->as.unary.op = TOKEN_AMP;
    address->as.unary.operand = a;
    address->type = to;
    return address;
}

/* Rewrite `a op b` into the call the operator names. `!=`, `>`, `<=` and
   `>=` derive from `eq` and `lt`, so a type declares two functions and
   gets six operators. hook is the one of the type of the left operand. In
   a struct both operands are values of that type. A class takes a right
   operand of the class that `o` points to or of one below it. `a > b` runs
   the hook of b, so b has one that takes a.

   DESIGN: the operands run from left to right, by `S-2` of
   docs/v2-spec.md. `a > b` and `a <= b` call `lt` with b as `self`, and
   `reversed` makes lowering run the last argument first. The hook takes
   its operands by address, and `of_operator` makes lowering copy a struct
   that a later operand may write, by T803. An operand of a class keeps its
   address: no class value is copied, by `M-2`, so `a == f(&a)` compares
   the object as `f` left it.

   DESIGN: an object reached through a pointer may be of a class below the
   static type, so the hook goes through the table, as `p.eq(&b)` does. */
static struct type *check_operator(struct checker *c, struct expr *e,
                                   struct type *left, struct type *right,
                                   const struct item *hook)
{
    enum token_kind op = e->as.binary.op;
    bool negate = op == TOKEN_NE || op == TOKEN_LE || op == TOKEN_GE;
    bool swap = op == TOKEN_GT || op == TOKEN_LE;
    struct expr *a = swap ? e->as.binary.right : e->as.binary.left;
    struct expr *b = swap ? e->as.binary.left : e->as.binary.right;
    struct type *receiver = swap ? right : left;
    struct type *other = swap ? left : right;
    struct type *sig;
    struct expr *call;
    struct expr *callee;
    struct expr **args;

    /* The refusal of the signature is the one message, T434. */
    if (!sema_hook_well_formed(hook)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (swap && right != left) {
        hook = sema_operator_item(right, LANG_HOOK_LT);
        if (hook != NULL && !sema_hook_well_formed(hook)) {
            return sema_builtin(c, TYPE_ERROR);
        }
    }
    sig = hook != NULL ? sema_member_type_in(c, hook->symbol->type,
                                             hook->owner, receiver)
                       : NULL;
    if (right != left &&
        (sig == NULL || other->kind != TYPE_CLASS ||
         sig->params[1]->kind != TYPE_POINTER ||
         !sema_descends_from(other, sig->params[1]->element))) {
        char spelling[OP_TEXT];
        refuse_operands(c, e, sema_op_text(op, spelling), left, right);
        return sema_builtin(c, TYPE_ERROR);
    }
    call = sema_new_node(c, EXPR_CALL, e->pos);
    callee = sema_new_node(c, EXPR_NAME, e->pos);
    args = arena_alloc(c->arena, 2 * sizeof *args);
    callee->symbol = hook->symbol;
    callee->type = sig;
    callee->as.name = hook->symbol->name;
    args[0] = operand_address(c, a, sig->params[0]);
    args[1] = sig->params[1]->kind == TYPE_POINTER
                  ? operand_address(c, b, sig->params[1])
                  : b;
    call->as.call.callee = callee;
    call->as.call.args = args;
    call->as.call.arg_count = 2;
    call->as.call.reversed = swap;
    call->as.call.of_operator = true;
    call->type = sig->result;
    if (receiver->kind == TYPE_CLASS && sema_reached_by_pointer(a) &&
        hook->pub && types_holds_entry(receiver, hook)) {
        call->as.call.dispatch = receiver;
        call->as.call.entry = hook->name;
    }
    if (!negate) {
        *e = *call;
        return sig->result;
    }
    e->kind = EXPR_UNARY;
    e->as.unary.op = TOKEN_BANG;
    e->as.unary.operand = call;
    e->type = sig->result;
    return sig->result;
}

struct expr *sema_stand_in(struct checker *c, struct pos pos,
                           struct type *t)
{
    struct expr *hole = sema_new_node(c, EXPR_NONE, pos);
    struct expr *at = sema_new_node(c, EXPR_UNARY, pos);

    hole->type = types_pointer(c->types, t);
    hole->prechecked = true;
    at->as.unary.op = TOKEN_STAR;
    at->as.unary.operand = hole;
    at->type = t;
    at->prechecked = true;
    return at;
}

/* DESIGN: `==` on two class pointers compares the identity of the
   objects. A pointer to one interface of an object and a pointer to
   another are therefore equal. Their types differ, and the comparison is
   still the one the program means. Two pointers of one element compare
   whether or not either of them may hold `none`, which is what
   `p != none` is written for. */
/* Whether the function types a and b have one signature, and one form
   as well when form is set. Each type keeps a list of parameters of its
   own, so the lists compare by their elements. */
static bool same_signature(const struct type *a, const struct type *b,
                           bool form)
{
    size_t i;

    if (a->param_count != b->param_count || a->result != b->result ||
        a->may_fail != b->may_fail ||
        a->has_out != b->has_out || (form && a->context != b->context)) {
        return false;
    }
    for (i = 0; i < a->param_count; i++) {
        if (a->params[i] != b->params[i]) {
            return false;
        }
    }
    return true;
}

static bool comparable_pointers(const struct type *a, const struct type *b)
{
    /* A function value follows the pointer rule: two of one signature
       compare whether or not either may hold `none`. The plain form and
       the form of two words compare too, by their code, by C of "Answers
       of 2026-11-19" in docs/decisions.md. */
    if (a->kind == TYPE_FN && b->kind == TYPE_FN) {
        return same_signature(a, b, false);
    }
    if (a->kind != TYPE_POINTER || b->kind != TYPE_POINTER) {
        return false;
    }
    if (types_is_interface_pointer(a) && types_is_interface_pointer(b)) {
        return true;
    }
    return a->element == b->element ||
           (a->element->kind == TYPE_CLASS && b->element->kind == TYPE_CLASS);
}

/* DESIGN: pointers of two unrelated class types are a type error, by
   "Pointers and conversions" in docs/anti-object-model.md and decision 27
   of "Decisions of 2026-10-11". A class has one base, so no object is of
   two complete classes that neither descends from. An abstract class may
   stand for an interface that a class below the other implements, so a
   pointer to one compares with any class pointer. */
static bool unrelated_pointers(const struct type *a, const struct type *b)
{
    if (a->kind != TYPE_POINTER || b->kind != TYPE_POINTER ||
        a->element->kind != TYPE_CLASS || b->element->kind != TYPE_CLASS ||
        a->element == b->element) {
        return false;
    }
    return !a->element->has_abstract && !b->element->has_abstract &&
           !sema_descends_from(a->element, b->element) &&
           !sema_descends_from(b->element, a->element);
}

static struct type *check_coalesce(struct checker *c, struct expr *e,
                                   struct type *expected);

/* DESIGN: an operator on a type parameter calls the hook of the
   operator table, which its constraints must give. Both operands are the
   same parameter, as for any operator, and the result is the parameter,
   or bool for a comparison. */
static struct type *param_binary(struct checker *c, struct expr *e,
                                 const char *called, struct type *left,
                                 struct type *right)
{
    enum token_kind op = e->as.binary.op;
    struct type *param = left->kind == TYPE_PARAM ? left : right;
    char spelling[OP_TEXT];

    if (called == NULL) {
        sema_error_at(c, e->pos, "`%s` is not defined on `%s`",
                      sema_op_text(op, spelling), sema_tn(param));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (!sema_param_operator(c, e, op, called, param)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (left != right) {
        sema_error_at(c, e->pos, "the operands of `%s` have the types `%s` and "
                      "`%s`", sema_op_text(op, spelling), sema_tn(left),
                      sema_tn(right));
        return sema_builtin(c, TYPE_ERROR);
    }
    switch (op) {
    case TOKEN_EQ:
    case TOKEN_NE:
    case TOKEN_LT:
    case TOKEN_LE:
    case TOKEN_GT:
    case TOKEN_GE:
        return sema_builtin(c, TYPE_BOOL);
    default:
        return left;
    }
}

/* The checks a comparison and an arithmetic operator share: an operand
   of a type parameter, or of a type with an operator function. Gives
   false where neither applies, and the checked type in *out
   otherwise. */
static bool shared_binary(struct checker *c, struct expr *e,
                          const char *called, struct type *left,
                          struct type *right, struct type **out)
{
    if (left->kind == TYPE_PARAM || right->kind == TYPE_PARAM) {
        *out = param_binary(c, e, called, left, right);
        return true;
    }
    if (called != NULL) {
        const struct item *hook = sema_operator_item(left, called);
        if (hook != NULL) {
            *out = check_operator(c, e, left, right, hook);
            return true;
        }
    }
    return false;
}

static struct type *check_logical(struct checker *c, struct expr *e)
{
    enum token_kind op = e->as.binary.op;
    char spelling[OP_TEXT];
    /* The right operand runs only where the left one decided it, so it
       sees the names the left proved. `p != none && p.n > 0` and
       `p == none || p.n > 0` both read `p` as checked. */
    struct proved proved = {0};
    struct scope narrowed;
    size_t i;
    struct type *left = sema_check_expr(c, e->as.binary.left, NULL);
    struct type *right;

    sema_proved_names(e->as.binary.left, op == TOKEN_AND_AND, &proved);
    sema_enter_scope(c, &narrowed);
    for (i = 0; i < proved.count; i++) {
        sema_narrow(c, proved.names[i], sema_proved_type(c, proved.names[i]));
    }
    sema_proved_free(&proved);
    right = sema_check_expr(c, e->as.binary.right, NULL);
    sema_leave_scope(c, &narrowed);
    if (sema_is_error(left) || sema_is_error(right)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (left->kind != TYPE_BOOL || right->kind != TYPE_BOOL) {
        sema_error_at(c, e->pos, "`%s` needs `bool` operands, found `%s`",
                      sema_op_text(op, spelling),
                      sema_tn(left->kind != TYPE_BOOL ? left : right));
        return sema_builtin(c, TYPE_ERROR);
    }
    return left;
}

/* `==` and `!=` without an operator function, on a type of parts. Gives
   bool where the default compares the parts, and names what is missing
   otherwise. */
static struct type *default_equality(struct checker *c, struct expr *e,
                                     struct type *left, const char *o)
{
    if (sema_equals(c, e, left)) {
        /* A part with a hook of its own passes by its address, on both
           sides. */
        if (e->as.binary.eq_count > 0) {
            sema_mark_address_given(e->as.binary.left);
            sema_mark_address_given(e->as.binary.right);
        }
        return sema_builtin(c, TYPE_BOOL);
    }
    sema_refuse_default(c, e->pos, o, left, LANG_HOOK_EQ);
    return sema_builtin(c, TYPE_ERROR);
}

/* DESIGN: the plain form of a function type and the form of two words
   are two types of one name, by the entry on parameters of function type
   under "Anonymous functions and closures" in docs/decisions.md. A
   refusal of two operands of one signature in the two forms names the
   forms, since the names of the types alone say nothing, T290 of
   docs/audit/tests-findings.md. */
static void refuse_operands(struct checker *c, const struct expr *e,
                            const char *o, const struct type *left,
                            const struct type *right)
{
    if (left->kind == TYPE_FN && right->kind == TYPE_FN &&
        left->context != right->context &&
        same_signature(left, right, false)) {
        sema_error_at(c, e->pos,
                      "the operands of `%s` have the types `%s` and `%s`, "
                      "the %s on the left and the %s on the right",
                      o, sema_tn(left), sema_tn(right),
                      left->context ? "form of two words" : "plain form",
                      right->context ? "form of two words" : "plain form");
        return;
    }
    sema_error_at(c, e->pos,
                  "the operands of `%s` have the types `%s` and `%s`", o,
                  sema_tn(left), sema_tn(right));
}

static struct type *check_comparison(struct checker *c, struct expr *e)
{
    enum token_kind op = e->as.binary.op;
    bool equality = op == TOKEN_EQ || op == TOKEN_NE;
    struct type *left;
    struct type *right;
    struct type *shared;
    char spelling[OP_TEXT];
    const char *o = sema_op_text(op, spelling);

    if (!binary_operands(c, e, NULL, &left, &right)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    /* A `?T` of a value compares with `none` by its flag alone. */
    if (equality &&
        (e->as.binary.left->kind == EXPR_NONE ||
         e->as.binary.right->kind == EXPR_NONE) &&
        (left->kind == TYPE_OPTIONAL || right->kind == TYPE_OPTIONAL)) {
        return sema_builtin(c, TYPE_BOOL);
    }
    if (shared_binary(c, e, operator_name(op), left, right, &shared)) {
        return shared;
    }
    /* DESIGN: a class without `operator fn eq` compares by identity, by
       `C-21` of docs/v2-spec.md. `a == b` on two values of one chain is
       then the comparison of their addresses, which the checker writes,
       so lowering sees two pointers. */
    if (equality && left->kind == TYPE_CLASS && right->kind == TYPE_CLASS &&
        (sema_descends_from(left, right) || sema_descends_from(right, left))) {
        e->as.binary.left = operand_address(c, e->as.binary.left,
                                            types_pointer(c->types, left));
        e->as.binary.right = operand_address(c, e->as.binary.right,
                                             types_pointer(c->types, right));
        return sema_builtin(c, TYPE_BOOL);
    }
    if (left != right && !(equality && comparable_pointers(left, right))) {
        refuse_operands(c, e, o, left, right);
        return sema_builtin(c, TYPE_ERROR);
    }
    if (equality && unrelated_pointers(left, right)) {
        sema_error_at(c, e->pos,
                      "`%s` compares pointers of one chain, and `%s` and "
                      "`%s` share none", o, sema_tn(left), sema_tn(right));
        return sema_builtin(c, TYPE_ERROR);
    }
    /* DESIGN: a `str` has the hooks `eq` and `lt`. `==` compares the text
       and `<` its bytes as unsigned numbers, which is the order of the
       code points for UTF-8. */
    if (equality) {
        if (types_has_fields(left) || left->kind == TYPE_ARRAY ||
            left->kind == TYPE_SLICE) {
            return default_equality(c, e, left, o);
        }
    } else if (left->kind == TYPE_STRUCT || left->kind == TYPE_CLASS) {
        sema_error_at(c, e->pos, "`%s` is not defined on `%s`%s", o,
                      sema_tn(left), sema_no_order(left, LANG_HOOK_LT));
        return sema_builtin(c, TYPE_ERROR);
    } else if (!types_is_numeric(left) && left->kind != TYPE_CHAR &&
               left->kind != TYPE_STR) {
        sema_error_at(c, e->pos,
                      "`%s` needs numeric, `char` or `str` operands, "
                      "found `%s`", o, sema_tn(left));
        return sema_builtin(c, TYPE_ERROR);
    }
    return sema_builtin(c, TYPE_BOOL);
}

static struct type *check_arithmetic(struct checker *c, struct expr *e,
                                     struct type *expected)
{
    enum token_kind op = e->as.binary.op;
    struct type *left;
    struct type *right;
    struct type *shared;
    char spelling[OP_TEXT];
    const char *o = sema_op_text(op, spelling);

    if (!binary_operands(c, e, expected, &left, &right)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    if (shared_binary(c, e, operator_name(op), left, right, &shared)) {
        return shared;
    }
    if (left != right) {
        sema_error_at(c, e->pos,
                      "the operands of `%s` have the types `%s` and "
                      "`%s`", o, sema_tn(left), sema_tn(right));
        return sema_builtin(c, TYPE_ERROR);
    }
    if (op == TOKEN_PLUS || op == TOKEN_MINUS || op == TOKEN_STAR ||
        op == TOKEN_SLASH) {
        if (!types_is_numeric(left)) {
            sema_error_at(c, e->pos,
                          "`%s` needs numeric operands, found `%s`", o,
                          sema_tn(left));
            return sema_builtin(c, TYPE_ERROR);
        }
    } else if (!types_is_integer(left)) {
        sema_error_at(c, e->pos, "`%s` needs integer operands, found `%s`",
                      o, sema_tn(left));
        return sema_builtin(c, TYPE_ERROR);
    }
    if ((op == TOKEN_SLASH || op == TOKEN_PERCENT || op == TOKEN_SHL ||
         op == TOKEN_SHR || op == TOKEN_PLUS || op == TOKEN_MINUS ||
         op == TOKEN_STAR) &&
        types_is_integer(left) && sema_undefined_on_constants(c, e, left)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    return left;
}

struct type *sema_check_binary(struct checker *c, struct expr *e,
                               struct type *expected)
{
    switch (e->as.binary.op) {
    case TOKEN_QUESTION_QUESTION:
        return check_coalesce(c, e, expected);
    case TOKEN_AND_AND:
    case TOKEN_OR_OR:
        return check_logical(c, e);
    case TOKEN_EQ:
    case TOKEN_NE:
    case TOKEN_LT:
    case TOKEN_LE:
    case TOKEN_GT:
    case TOKEN_GE:
        return check_comparison(c, e);
    default:
        return check_arithmetic(c, e, expected);
    }
}

/* A side of a `??` that stands as an argument, that a call calls, or that
   does neither. */
static struct type *check_side(struct checker *c, struct expr *e,
                               struct type *expected, bool argument,
                               bool called)
{
    return argument ? sema_check_fn_place(c, e, expected)
           : called ? sema_check_fn_operand(c, e, expected)
                    : sema_check_expr(c, e, expected);
}

/* DESIGN: `p ?? q` gives p as `*T` when it is not `none` and q
   otherwise. q converts to the element of p as any pointer does, and
   the result is `?*T` when q may be `none` as well. A function value
   follows the pointer rule. */
static struct type *check_coalesce(struct checker *c, struct expr *e,
                                   struct type *expected)
{
    struct expr *right = e->as.binary.right;
    struct type *hint = NULL;
    struct type *left;
    struct type *got;
    /* What stands on both sides is what the whole hands on or calls. */
    bool argument = c->fn_place == e;
    bool called = c->callee == e;
    bool nested;

    if (expected != NULL && !sema_is_error(expected)) {
        hint = types_is_nullable(expected) ? expected
                                          : types_with_none(c->types, expected);
    }
    left = check_side(c, e->as.binary.left, hint, argument, called);
    if (!sema_is_error(left) && !types_is_nullable(left)) {
        sema_error_at(c, e->pos,
                      "`??` follows a value of type `?*T` or `?T`, found `%s`",
                      sema_tn(left));
        left = sema_builtin(c, TYPE_ERROR);
    }
    if (sema_is_error(left)) {
        check_side(c, right, NULL, argument, called);
        return left;
    }
    /* A right side that may be `none` gives a result that may be, and
       any other gives the value. The value of a `??U` is a `?U`, which
       a right side that may be `none` reaches. */
    got = check_side(c, right, left, argument, called);
    /* DESIGN: a function parameter or a closure on the right has two
       words, and a stored function on the left has one. The whole is an
       argument or a callee then, so it takes the form of two words and the
       left side converts to it, as it would alone. */
    if (left->kind == TYPE_FN && !left->context && got->kind == TYPE_FN &&
        got->context) {
        left = types_fn_form(c->types, types_fn_worker(c->types, left, false),
                             true);
        e->as.binary.left->to_context = true;
    }
    nested = left->kind == TYPE_OPTIONAL && types_is_nullable(left->element);
    if (!sema_is_error(got) &&
        (nested || (!types_is_nullable(got) && got->kind != TYPE_NONE))) {
        struct type *bare = types_without_none(c->types, left);
        struct context quiet;
        bool held;
        sema_enter_quiet(c, &quiet);
        held = sema_require(c, right, got, bare);
        sema_leave(c, &quiet);
        if (held) {
            return bare;
        }
    }
    if (!sema_require(c, right, got, left)) {
        return sema_builtin(c, TYPE_ERROR);
    }
    return left;
}

bool sema_reached_by_pointer(const struct expr *e)
{
    /* A stand-in of sema_stand_in is a value inside another one, so it has
       its static type. */
    return e->kind == EXPR_UNARY && e->as.unary.op == TOKEN_STAR &&
           e->as.unary.operand->kind != EXPR_NONE;
}
