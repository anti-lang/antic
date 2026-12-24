/* The class model: the tables a class fills and the bodies that fill
   them, the interfaces it implements, its contracts, its hooks and
   operators and its `construct` with the fields it sets. sema_declare.c
   declares the classes, their fields and their members first, and
   sema_check_classes checks each class once the whole module is
   declared. sema_table_of gives lowering the primary table of a
   class. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* The function name that the primary table of the chain of t holds, or
   NULL. owner receives the class that declares it. */
static const struct item *chain_entry(const struct type *t,
                                      const struct name *name,
                                      const struct type **owner)
{
    const struct item *found = types_primary_member(t, name);
    const struct type *level =
        found != NULL ? types_member_level(t, found) : NULL;

    if (level == NULL) {
        return NULL;
    }
    *owner = level;
    return found;
}

/* The parameters a signature writes: those of its type without `self`
   and without the out pointer of a `may fail` function. */
static size_t written_params(const struct type *fn, bool has_self)
{
    size_t count = fn->param_count - (has_self ? 1 : 0);
    return fn->may_fail && fn->has_out ? count - 1 : count;
}

/* The result a signature writes, or NULL when it writes none. */
static const struct type *written_result(const struct type *fn)
{
    if (fn->may_fail) {
        return fn->has_out ? fn->params[fn->param_count - 1]->element : NULL;
    }
    return fn->result->kind == TYPE_VOID ? NULL : fn->result;
}

/* A result for a message: the type in backquotes, or `nothing`. */
static void returned_text(char *out, size_t size, const struct type *t)
{
    if (t == NULL) {
        text_format(out, size, "nothing");
    } else {
        text_format(out, size, "`%s`", sema_tn(t));
    }
}

/* Whether the function m, which a message names what, has the `keep` marks
   of the function entry, which it names at. The marks are part of the
   signature, by `M-13` of docs/v2-spec.md. The message stands at the first
   parameter that differs, or at pos for `self` and for a function of
   another module. */
static bool same_keeps(struct checker *c, const struct item *m,
                       const char *what, const struct item *entry,
                       const char *at, struct pos pos)
{
    size_t extra = m->has_self ? 1 : 0;
    size_t i;

    for (i = 0; i < m->param_count + extra; i++) {
        bool mine = sema_keeps(m->symbol, i);
        struct name name = {"self", 4};
        if (mine == sema_keeps(entry->symbol, i)) {
            continue;
        }
        if (i >= extra) {
            name = m->params[i - extra].name;
            if (m->params[i - extra].pos.line > 0) {
                pos = m->params[i - extra].pos;
            }
        }
        sema_error_at(c, pos,
                      mine ? "`%s` keeps `%.*s`, and `%s` does not"
                           : "`%s` does not keep `%.*s`, and `%s` does",
                      what, (int)name.length, name.text, at);
        return false;
    }
    return true;
}

/* DESIGN: a `concrete fn` fills an entry with the signature of the
   function that declared the entry, exactly: `self`, the type of
   each parameter, the result and `may fail`. A call through the
   table passes what that signature says, so a body that took anything
   else would read arguments that are not there. The message names the
   first difference in the order of the text. */
static bool same_signature(struct checker *c, const struct item *m,
                           const struct item *entry, const struct type *owner)
{
    const struct type *mine = m->symbol != NULL ? m->symbol->type : NULL;
    struct type *theirs = entry->symbol != NULL ? entry->symbol->type : NULL;
    size_t extra = m->has_self ? 1 : 0;
    size_t count;
    size_t their_count;
    const struct type *result;
    const struct type *their_result;
    char fn[160];
    char at[160];
    size_t i;

    if (mine == NULL || theirs == NULL || mine->kind != TYPE_FN ||
        theirs->kind != TYPE_FN) {
        return true;
    }
    /* An abstract function without `self` is refused where it is
       declared, by R117, and no signature fills it. */
    if (entry->contract == FN_ABSTRACT && !entry->has_self) {
        return false;
    }
    /* A function of a copy of a generic takes the arguments of the copy
       in place of the parameters. */
    theirs = sema_member_type(c, theirs, owner);
    text_format(fn, sizeof fn, "concrete fn %.*s",
                (int)m->name.length, m->name.text);
    text_format(at, sizeof at, "%s.%.*s", sema_tn(owner),
                (int)entry->name.length,
                entry->name.text);
    if (m->has_self != entry->has_self) {
        sema_error_at(c, m->name_pos, "`%s` %s `self`, and `%s` %s", fn,
                      m->has_self ? "takes" : "does not take", at,
                      m->has_self ? "does not" : "does");
        return false;
    }
    count = written_params(mine, m->has_self);
    their_count = written_params(theirs, entry->has_self);
    for (i = 0; i < count && i < their_count && i < m->param_count; i++) {
        const struct param *p = &m->params[i];
        const struct type *got = mine->params[i + extra];
        const struct type *want = theirs->params[i + extra];
        if (got != want) {
            sema_error_at(c, p->type->pos,
                          "`%.*s` of `%s` has type `%s`, and `%s` "
                          "takes `%s`", (int)p->name.length, p->name.text, fn,
                          sema_tn(got), at, sema_tn(want));
            return false;
        }
    }
    if (count != their_count) {
        char takes[48];
        if (count == 0) {
            text_format(takes, sizeof takes, "no parameter");
        } else {
            text_format(takes, sizeof takes, "%zu parameter%s", count,
                        count == 1 ? "" : "s");
        }
        sema_error_at(c, m->name_pos, "`%s` takes %s%s, and `%s` takes %zu", fn,
                      takes, m->has_self ? " besides `self`" : "", at,
                      their_count);
        return false;
    }
    result = written_result(mine);
    their_result = written_result(theirs);
    if (result != their_result) {
        char given[100];
        char wanted[100];
        returned_text(given, sizeof given, result);
        returned_text(wanted, sizeof wanted, their_result);
        sema_error_at(c, m->result != NULL ? m->result->pos : m->name_pos,
                      "`%s` returns %s, and `%s` returns %s", fn, given, at,
                      wanted);
        return false;
    }
    if (mine->never != theirs->never) {
        sema_error_at(c, m->name_pos,
                      mine->never ? "`%s` returns `never`, and `%s` returns"
                                  : "`%s` returns, and `%s` returns `never`",
                      fn, at);
        return false;
    }
    if (mine->may_fail != theirs->may_fail) {
        sema_error_at(c, m->may_fail ? m->may_fail_pos : m->name_pos,
                      mine->may_fail ? "`%s` may fail, and `%s` cannot"
                                     : "`%s` cannot fail, and `%s` may fail",
                      fn, at);
        return false;
    }
    return same_keeps(c, m, fn, entry, at, m->name_pos);
}

/* Whether a level of the chain of t declares a function named name that
   has an entry in the table and that the module checked may name. One
   private to another module is no entry a class here fills. The `concrete
   fn` that replaces a private function keeps the private level, by C-7. */
static bool public_in_chain(const struct checker *c, const struct type *t,
                            const struct name *name)
{
    size_t i;

    for (; t != NULL; t = sema_inherited(t)) {
        const struct type *home = t->generic != NULL ? t->generic : t;
        bool here = sema_checks_as_part_of(c, home->module.text,
                                           home->module.length);
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && m->pub &&
                types_same_name(&m->name, name) &&
                (here || sema_member_visibility(m) == VIS_PUB)) {
                return true;
            }
        }
    }
    return false;
}

/* The entry of the base chain that a `concrete fn` m of t fills,
   compared with m. One that fills none is refused. */
static void check_replacement(struct checker *c, const struct item *it,
                              const struct type *t, const struct item *m)
{
    const struct type *owner = NULL;
    const struct item *entry =
        types_holds_entry(t, m)
            ? chain_entry(sema_inherited(t), &m->name, &owner)
            : NULL;

    /* A private function of another module is not visible here, by `C-4`
       of docs/v2-spec.md, so a `concrete fn` of its name replaces
       nothing. A name that a public function above
       it declares keeps its entry, as `destruct` of `anti.lang.Error`
       keeps the one of `Object`. A static function of the base keeps
       the message of same_signature, which names the `self` it lacks. */
    if (entry != NULL && entry->has_self &&
        !public_in_chain(c, sema_inherited(t), &m->name)) {
        entry = NULL;
    }
    if (entry != NULL) {
        same_signature(c, m, entry, owner);
    } else {
        sema_error_at(c, m->name_pos, "`%.*s.%.*s` is `concrete` and "
                      "replaces nothing", (int)it->name.length, it->name.text,
                      (int)m->name.length, m->name.text);
    }
}

/* A plain field of an abstract class is refused here, after
   every class knows whether a contract reaches it. The base is the one
   place an abstract class is a value, so it is skipped. `own` on a field
   that holds a class value has its own message. */
static void refuse_abstract_fields(struct checker *c, const struct type *t)
{
    size_t j;

    for (j = 0; j < t->field_count; j++) {
        char what[96];
        if (t->fields[j].form == FIELD_BASE ||
            t->fields[j].form == FIELD_TABLE || t->fields[j].owned) {
            continue;
        }
        text_format(what, sizeof what, "the field `%.*s`",
                    (int)t->fields[j].name.length, t->fields[j].name.text);
        sema_refuse_abstract_value(c, t->fields[j].pos, what,
                                   t->fields[j].type);
    }
}

/* The function of the chain above t that the member m of t matches by
   name, or NULL. */
static const struct item *matched_above(const struct type *t,
                                        const struct item *m)
{
    return types_primary_member(sema_inherited(t), &m->name);
}

/* DESIGN: C-7 of docs/v2-spec.md. A `concrete fn` keeps the level of
   the function it replaces, so its level is that of the first function
   of its name above it that is no `concrete fn`: the abstract or the
   plain one that declared the entry. The level is read here at each
   use and not only written once, since a copy of a generic takes the
   members of its generic before its class is checked. */
enum visibility sema_member_visibility(const struct item *m)
{
    const struct item *at = m;
    const struct type *level = sema_declaring_class(m);

    while (at->kind == ITEM_FN && at->contract == FN_CONCRETE &&
           level != NULL) {
        const struct item *up = matched_above(level, at);
        if (up == NULL) {
            break;
        }
        at = up;
        level = sema_declaring_class(up);
    }
    return at->vis;
}

/* Whether the function m of the class level is private to a module that
   is not the one of the class below, which cannot name it. */
static bool private_elsewhere(const struct item *m, const struct type *level,
                              const struct type *below)
{
    const struct type *a = level->generic != NULL ? level->generic : level;
    const struct type *b = below->generic != NULL ? below->generic : below;

    return m->kind == ITEM_FN && sema_member_visibility(m) != VIS_PUB &&
           !types_same_name(&a->module, &b->module);
}

/* Whether m is `abstract fn construct` or `abstract fn destruct`, which
   check_contracts refuses. The class runs its own `construct` and
   `destruct`, so neither is an open function, by item 3 of "Answers of
   2026-11-24" in docs/decisions.md. The refusal is the one message, so no
   class asks for the mark `abstract` or for a body below it. */
static bool abstract_lifecycle(const struct item *m)
{
    return m->kind == ITEM_FN && m->contract == FN_ABSTRACT &&
           (sema_name_is(&m->name, "construct") ||
            sema_name_is(&m->name, "destruct"));
}

/* A `concrete fn` written `pub` over a private function, whose level
   it keeps by C-7. */
static void refuse_written_level(struct checker *c, const struct item *it,
                                 const struct type *t, const struct item *m,
                                 const struct item *above)
{
    const struct type *owner = sema_declaring_class(above);

    if (m->vis != VIS_PUB || sema_member_visibility(m) == VIS_PUB) {
        return;
    }
    /* A function read from a library file names no owner, so the level
       of the chain that declares it names the class. */
    if (owner == NULL && sema_inherited(t) != NULL) {
        owner = types_member_level(sema_inherited(t), above);
    }
    sema_error_at(c, m->pos, "`concrete fn %.*s` of `%.*s` keeps the level "
                  "of `%s%s%.*s`, which is private, and takes no `pub`",
                  (int)m->name.length, m->name.text, (int)it->name.length,
                  it->name.text, owner != NULL ? sema_tn(owner) : "",
                  owner != NULL ? "." : "", (int)above->name.length,
                  above->name.text);
}

/* DESIGN: a contract is declared with `abstract fn` and filled with
   `concrete fn` of the same signature. The checker walks the chain of
   `inherits` fields of every struct and refuses one that leaves a
   contract unfilled, and `check_replacement` compares each `concrete
   fn` with the entries it fills. */
static void check_contracts(struct checker *c, const struct item *it,
                            const struct type *t)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        struct item *m = it->members[j];
        const struct item *above;
        if (m->kind != ITEM_FN) {
            continue;
        }
        above = matched_above(t, m);
        if (abstract_lifecycle(m)) {
            sema_error_at(c, m->name_pos, "`%.*s` cannot be abstract",
                          (int)m->name.length, m->name.text);
            continue;
        }
        /* R117 of "Rules of 2026-10-13": an abstract function is an
           entry of the table, which an object reaches through `self`. */
        if (m->contract == FN_ABSTRACT && !m->has_self) {
            sema_error_at(c, m->name_pos, "`abstract fn %.*s` takes `self` "
                          "as its first parameter", (int)m->name.length,
                          m->name.text);
        }
        if (m->contract == FN_ABSTRACT) {
            continue;
        }
        if (m->contract == FN_CONCRETE && above == NULL) {
            sema_error_at(c, m->name_pos, "`%.*s.%.*s` is `concrete` and "
                          "replaces nothing", (int)it->name.length,
                          it->name.text, (int)m->name.length, m->name.text);
        } else if (m->contract == FN_CONCRETE) {
            check_replacement(c, it, t, m);
            refuse_written_level(c, it, t, m, above);
            m->vis = sema_member_visibility(m);
        }
    }
}

/* DESIGN: a struct may not redeclare a name that its chain already
   has. A `concrete fn` is the exception, because it fills the abstract
   function of that name. */
static void refuse_redeclared(struct checker *c, const struct item *it,
                              const struct type *t)
{
    const struct type *base;
    size_t j;

    for (base = sema_inherited(t); base != NULL; base = sema_inherited(base)) {
        for (j = 0; j < t->field_count; j++) {
            if (t->fields[j].form == FIELD_BASE ||
                t->fields[j].form == FIELD_TABLE) {
                continue;
            }
            /* The messages of "Messages" in docs/anti-object-model.md,
               by T070 of docs/audit/tests-findings.md. */
            if (types_find_field(base, &t->fields[j].name) != NULL) {
                sema_error_at(c, t->fields[j].pos,
                              "`%.*s` is already a field of `%.*s`",
                              (int)t->fields[j].name.length,
                              t->fields[j].name.text,
                              (int)base->name.length, base->name.text);
            } else if (sema_find_member(base, &t->fields[j].name) != NULL) {
                sema_error_at(c, t->fields[j].pos, "`%.*s` already has `%.*s`",
                              (int)base->name.length, base->name.text,
                              (int)t->fields[j].name.length,
                              t->fields[j].name.text);
            }
        }
        for (j = 0; j < it->member_count; j++) {
            const struct item *m = it->members[j];
            const struct item *shadowed;
            /* `construct` and `destruct` repeat down a chain by design,
               because the compiler runs one body per level. A `concrete
               fn` replaces an entry, and an `abstract fn` re-opens one,
               which an interface does when it names a function of the
               root. */
            if (m->contract != FN_PLAIN ||
                sema_name_is(&m->name, "construct") ||
                sema_name_is(&m->name, "destruct")) {
                continue;
            }
            /* DESIGN: a static function is namespaced by its class and
               reached as `Class.f`, never through a value and never
               through a table. Two statics of one name in a chain name
               two functions and no call is ambiguous, so the rule leaves
               them. A function that takes `self` is another matter, and
               so is a field. */
            shadowed = sema_find_member(base, &m->name);
            /* A private function of another module is not visible here,
               and its entry stays apart in the table. */
            if (shadowed != NULL && types_find_field(base, &m->name) == NULL &&
                private_elsewhere(shadowed,
                                  types_member_level(base, shadowed), t)) {
                continue;
            }
            if (!m->has_self && types_find_field(base, &m->name) == NULL &&
                shadowed != NULL && shadowed->kind == ITEM_FN &&
                !shadowed->has_self) {
                continue;
            }
            if (m->has_self && types_find_field(base, &m->name) == NULL &&
                shadowed != NULL && shadowed->kind == ITEM_FN &&
                shadowed->has_self) {
                sema_error_at(c, m->name_pos, "`%.*s.%.*s` replaces "
                              "`%.*s.%.*s` and needs `concrete`",
                              (int)it->name.length, it->name.text,
                              (int)m->name.length, m->name.text,
                              (int)base->name.length, base->name.text,
                              (int)m->name.length, m->name.text);
            } else if (types_find_field(base, &m->name) != NULL ||
                       shadowed != NULL) {
                sema_error_at(c, m->name_pos, "`%.*s` already has `%.*s`",
                              (int)base->name.length, base->name.text,
                              (int)m->name.length, m->name.text);
            }
        }
    }
}

/* DESIGN: every abstract function of the chain needs a concrete one at
   or below the class that declares it. An abstract class may leave one
   open. It is never a complete value, and every class below it is
   checked here. */
static void require_filled_chain(struct checker *c, const struct item *it,
                                 const struct type *t)
{
    const struct type *base;
    size_t j;

    for (base = sema_inherited(t); base != NULL && !it->is_abstract;
         base = sema_inherited(base)) {
        for (j = 0; j < base->member_count; j++) {
            const struct item *a = base->members[j];
            const struct item *filled;
            if (a->kind != ITEM_FN || a->contract != FN_ABSTRACT ||
                abstract_lifecycle(a)) {
                continue;
            }
            filled = types_primary_member(t, &a->name);
            /* A function that lacks `concrete` got its message from
               refuse_redeclared. */
            if (filled == NULL || filled->contract == FN_ABSTRACT) {
                sema_error_at(c, it->name_pos, "`%.*s` does not fill "
                              "`%.*s`", (int)it->name.length, it->name.text,
                              (int)a->name.length, a->name.text);
            }
        }
    }
}

/* DESIGN: a class that declares an `abstract fn` has an open function,
   and is `abstract`, by "Class declaration" in docs/anti-object-model.md
   and decision 27 of "Decisions of 2026-10-11". The message names every
   open function the class declares. */
static void require_abstract_mark(struct checker *c, const struct item *it)
{
    struct text names = {0};
    const struct item *last = NULL;
    size_t count = 0;
    size_t j;

    if (it->kind != ITEM_CLASS || it->is_abstract) {
        return;
    }
    for (j = 0; j < it->member_count; j++) {
        const struct item *m = it->members[j];
        if (m->kind != ITEM_FN || m->contract != FN_ABSTRACT ||
            abstract_lifecycle(m)) {
            continue;
        }
        if (last != NULL) {
            text_appendf(&names, "%s`%.*s`", count > 1 ? ", " : "",
                         (int)last->name.length, last->name.text);
        }
        last = m;
        count++;
    }
    if (count == 0) {
        return;
    }
    if (count == 1) {
        sema_error_at(c, it->name_pos, "`%.*s` has the open function `%.*s` "
                      "and must be `abstract`", (int)it->name.length,
                      it->name.text, (int)last->name.length, last->name.text);
    } else {
        sema_error_at(c, it->name_pos, "`%.*s` has open functions %s and "
                      "`%.*s` and must be `abstract`", (int)it->name.length,
                      it->name.text, text_cstr(&names),
                      (int)last->name.length, last->name.text);
    }
    text_free(&names);
}

/* Refuse the hook m of the type owner, whose signature is not that of
   `C-20` of docs/v2-spec.md, with the right one. */
static void refuse_signature(struct checker *c, const struct item *m,
                             const struct type *owner)
{
    struct text own = {0};
    struct text right = {0};
    const char *t;
    size_t i;

    /* The type as its body names it, `Box<T>` for a generic. */
    text_append(&own, sema_tn(owner));
    for (i = 0; i < owner->type_param_count; i++) {
        text_appendf(&own, "%s%.*s", i == 0 ? "<" : ", ",
                     (int)owner->type_params[i]->name.length,
                     owner->type_params[i]->name.text);
    }
    if (owner->type_param_count > 0) {
        text_append(&own, ">");
    }
    t = text_cstr(&own);

    if (sema_name_is(&m->name, LANG_HOOK_EQ) ||
        sema_name_is(&m->name, LANG_HOOK_LT)) {
        text_appendf(&right, "(self, o: %s%s) -> bool",
                     owner->kind == TYPE_CLASS ? "*" : "", t);
    } else if (sema_name_is(&m->name, LANG_HOOK_HASH)) {
        text_append(&right, "(self) -> u64");
    } else if (sema_name_is(&m->name, "neg")) {
        text_appendf(&right, "(self) -> %s", t);
    } else if (sema_name_is(&m->name, LANG_HOOK_INDEX)) {
        text_append(&right, "(self, i: I) -> V");
    } else if (sema_name_is(&m->name, LANG_HOOK_SET_INDEX)) {
        text_append(&right, "(self, i: I, v: V)");
    } else if (sema_name_is(&m->name, LANG_HOOK_NEXT)) {
        text_append(&right, "(self) -> ?T");
    } else if (sema_name_is(&m->name, LANG_HOOK_ITER)) {
        text_append(&right, "(self) -> I");
    } else {
        text_appendf(&right, "(self, o: %s) -> %s", t, t);
    }
    sema_error_at(c, m->name_pos, "`operator fn %.*s` is written `operator "
                  "fn %.*s%s`%s", (int)m->name.length, m->name.text,
                  (int)m->name.length, m->name.text, text_cstr(&right),
                  sema_name_is(&m->name, LANG_HOOK_ITER)
                      ? ", where `I` has `operator fn next`"
                      : "");
    text_free(&right);
    text_free(&own);
}

/* DESIGN: `set_index` takes the index and the element that `index` of the
   same type reads, so `e[i] = e[i]` holds for every type that has both.
   A type whose `index` is refused says nothing about its `set_index`. */
static void check_index_pair(struct checker *c, const struct item *m,
                             const struct type *owner)
{
    const struct item *index = sema_operator_item(owner, LANG_HOOK_INDEX);
    const struct type *read;
    const struct type *sig = m->symbol->type;

    if (index == NULL || !sema_hook_well_formed(index)) {
        return;
    }
    read = index->symbol->type;
    if (sig->params[1] != read->params[1] || sig->params[2] != read->result) {
        sema_error_at(c, m->name_pos, "`operator fn set_index` is written "
                      "`operator fn set_index(self, i: %s, v: %s)`, as "
                      "`index` reads", sema_tn(read->params[1]),
                      sema_tn(read->result));
    }
}

/* An `operator fn` carries one of the twelve names of `C-20` of
   docs/v2-spec.md and the signature its operator or its construct calls.
   owner is the type whose body holds it. */
static void check_operator_item(struct checker *c, const struct item *m,
                                const struct type *owner)
{
    static const char *const values[] = {"add", "sub", "mul", "div", "neg"};
    const struct type *sig = m->symbol != NULL ? m->symbol->type : NULL;
    size_t i;

    if (m->kind != ITEM_FN || !m->is_operator) {
        return;
    }
    if (!sema_operator_named(&m->name)) {
        sema_error_at(c, m->name_pos, "`operator fn` takes one of `eq lt hash "
                      "add sub mul div neg index set_index iter next`");
        return;
    }
    for (i = 0; owner->kind == TYPE_CLASS &&
                i < sizeof values / sizeof values[0]; i++) {
        if (sema_name_is(&m->name, values[i])) {
            sema_error_at(c, m->name_pos, "a class takes no `operator fn "
                          "%.*s`, since a class value is never returned",
                          (int)m->name.length, m->name.text);
            return;
        }
    }
    /* A type of the signature that has its message leaves nothing to
       compare. */
    if (sig == NULL || sig->kind != TYPE_FN || sema_is_error(sig->result)) {
        return;
    }
    for (i = 0; i < sig->param_count; i++) {
        if (sema_is_error(sig->params[i])) {
            return;
        }
    }
    if (!sema_hook_well_formed(m)) {
        refuse_signature(c, m, owner);
    } else if (sema_name_is(&m->name, LANG_HOOK_SET_INDEX)) {
        check_index_pair(c, m, owner);
    }
}

static void check_operator_names(struct checker *c, const struct item *it,
                                 struct type *t)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        check_operator_item(c, it->members[j], t);
    }
}

/* DESIGN: a class that is never made leaves a function for a class below
   to fill, so an abstract class has an open function, by `C-6` of
   docs/v2-spec.md. It declares one or leaves one of a base open. */
static void require_open_function(struct checker *c, const struct item *it,
                                  const struct type *t)
{
    const struct type *up;
    size_t j;

    if (it->kind != ITEM_CLASS || !it->is_abstract) {
        return;
    }
    for (up = t; up != NULL; up = sema_inherited(up)) {
        for (j = 0; j < up->member_count; j++) {
            const struct item *m = up->members[j];
            const struct item *filled;
            if (m->kind != ITEM_FN || m->contract != FN_ABSTRACT) {
                continue;
            }
            filled = types_primary_member(t, &m->name);
            if (filled == NULL || filled->contract == FN_ABSTRACT) {
                return;
            }
        }
    }
    sema_error_at(c, it->name_pos, "an `abstract class` holds at least one "
                  "`abstract fn`, and `%.*s` has none",
                  (int)it->name.length, it->name.text);
}

/* The form of `destruct`, by `C-12` of docs/v2-spec.md. One that may
   fail has its message where its type is made. */
static void check_destruct(struct checker *c, const struct item *it)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        const struct item *m = it->members[j];
        if (m->kind == ITEM_FN && sema_name_is(&m->name, "destruct") &&
            (!m->has_self || m->param_count > 0 || m->result != NULL ||
             m->never)) {
            sema_error_at(c, m->name_pos,
                          "`destruct` takes `self` alone and gives no result");
        }
    }
}

/* DESIGN: one `construct` per class, and every alternative is a static
   function with a name of its own. */
static void check_one_construct(struct checker *c, const struct item *it)
{
    const struct item *first = NULL;
    size_t j;

    /* DESIGN: a struct is made by its literal alone and holds no object
       that a teardown frees, so `construct` and `destruct` are functions
       of a class, by `C-9` and `C-12` of docs/v2-spec.md. */
    for (j = 0; it->kind == ITEM_STRUCT && j < it->member_count; j++) {
        const struct item *m = it->members[j];
        if (m->kind == ITEM_FN && (sema_name_is(&m->name, "construct") ||
                                   sema_name_is(&m->name, "destruct"))) {
            sema_error_at(c, m->name_pos, "a struct has no `%.*s`, which "
                          "belongs to a class", (int)m->name.length,
                          m->name.text);
        }
    }
    if (it->kind == ITEM_STRUCT) {
        return;
    }
    for (j = 0; j < it->member_count; j++) {
        struct item *m = it->members[j];
        if (m->kind != ITEM_FN || !sema_name_is(&m->name, "construct")) {
            continue;
        }
        if (first != NULL) {
            sema_error_at(c, m->name_pos, "`%.*s` has one `construct`, "
                          "and every other maker is a static function",
                          (int)it->name.length, it->name.text);
        }
        first = m;
        if (!m->has_self) {
            sema_error_at(c, m->name_pos,
                          "`construct` takes `self` as its first parameter");
        }
    }
}

/* Whether the statement s of a `construct` of the class t calls the
   `construct` of a class above base, as `self.super.super` can name. */
static bool passes_base(const struct type *t, const struct stmt *s,
                        const struct type *base)
{
    const struct expr *e;

    if (s->kind != STMT_EXPR || s->as.expr->kind != EXPR_CALL) {
        return false;
    }
    e = s->as.expr->as.call.callee;
    if (e->kind != EXPR_FIELD ||
        !sema_name_is(&e->as.field.name, "construct")) {
        return false;
    }
    /* Each `super` goes up one class. */
    for (e = e->as.field.base; t != base && e->kind == EXPR_FIELD &&
                               sema_name_is(&e->as.field.name, "super");
         e = e->as.field.base) {
        t = t->base;
    }
    return t == base && e->kind == EXPR_FIELD &&
           sema_name_is(&e->as.field.name, "super");
}

/* The nearest class above t with a `construct`, or NULL. */
static const struct type *constructed_base(const struct type *t)
{
    const struct type *base = t->base;

    while (base != NULL && base->kind == TYPE_CLASS &&
           sema_construct_of(base) == NULL) {
        base = base->base;
    }
    return base != NULL && base->kind == TYPE_CLASS ? base : NULL;
}

bool sema_construct_needs_call(const struct type *t)
{
    const struct item *m = sema_construct_of(t);

    return m != NULL && (m->param_count > 0 || m->may_fail);
}

/* The class t runs or calls the `construct` of base. One that base keeps
   private to another module is refused as such, since no call of t could
   reach it. */
static void report_uncalled(struct checker *c, struct pos pos,
                            const struct type *t, const struct type *base)
{
    if (sema_refuse_hidden_construct(c, pos, base)) {
        return;
    }
    sema_error_at(c, pos, "`%s` must call the `construct` of `%s`",
                  sema_tn(t), sema_tn(base));
}

/* Whether the `construct` of base or of a class above it takes
   parameters. Base calls the one above it, so a class below that leaves
   out the call of base would leave that one half made. */
static bool chain_takes_parameters(const struct type *base)
{
    for (; base != NULL; base = constructed_base(base)) {
        if (sema_construct_of(base)->param_count > 0) {
            return true;
        }
    }
    return false;
}

/* DESIGN: a base whose `construct` takes parameters is never left half
   made, by `C-10` of docs/v2-spec.md, so the class below has a
   `construct` that calls it first. A class without a `construct` runs
   the one of its base, so that one takes no parameters and cannot fail,
   since no handler would take its error. A call that passes the nearest
   `construct` leaves that one out and runs the one above it, so it is
   refused as a missing one. sema_check_construct_sets judges a
   `construct` that makes no call. */
static void require_base_construct(struct checker *c, const struct item *it,
                                   const struct type *t)
{
    const struct type *base = constructed_base(t);
    const struct item *own = sema_construct_of(t);

    /* This module chose the arguments of the base, so it answers for the
       defaults that the fields of the base take from them. */
    if ((t->base != NULL && t->base->kind == TYPE_CLASS &&
         sema_refuse_hidden_fields(c, it->name_pos, t->base, NULL, 0)) ||
        base == NULL) {
        return;
    }
    if (own == NULL) {
        if (sema_construct_needs_call(base)) {
            report_uncalled(c, it->name_pos, t, base);
        } else {
            (void)sema_refuse_hidden_construct(c, it->name_pos, base);
        }
    } else if (own->body != NULL && own->body->count > 0 &&
               passes_base(t, own->body->stmts[0], base)) {
        report_uncalled(c, own->name_pos, t, base);
    }
}

/* DESIGN: an abstract class has no complete value. It stands as a base
   and behind a pointer, and no value of it is held in place, by
   "Inheritance" in docs/anti-object-model.md and T078 of
   docs/audit/tests-findings.md. No class value is a parameter, a result,
   a part of a tuple or of a `?T` or a type argument, by `M-2` of
   docs/v2-spec.md, whose message stands for those, so the elements of a
   slice and of an array are left here. A plain field, a local, a literal
   and `alloc` have a refusal of their own, which names what needs the
   value. `Object` has no complete value either. */
bool sema_has_no_value(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS &&
           (t->has_abstract || types_is_declared(t));
}

static void refuse_abstract_part(struct checker *c, const struct type_expr *x)
{
    const struct type *element;
    size_t i;

    if (x == NULL) {
        return;
    }
    element = x->element != NULL ? x->element->type : NULL;
    switch (x->kind) {
    case TYPEX_NAMED:
        for (i = 0; i < x->arg_count; i++) {
            refuse_abstract_part(c, x->args[i]);
        }
        return;
    case TYPEX_SLICE:
        if (sema_has_no_value(element)) {
            sema_error_at(c, x->pos, "`%s` holds no complete values, use "
                          "`[]*%s`", sema_tn(x->type), sema_tn(element));
            return;
        }
        refuse_abstract_part(c, x->element);
        return;
    case TYPEX_ARRAY:
        if (sema_refuse_root(c, x->pos, element)) {
            return;
        }
        if (sema_has_no_value(element)) {
            sema_error_at(c, x->pos, "`%s` is abstract and has no complete "
                          "value", sema_tn(element));
            return;
        }
        refuse_abstract_part(c, x->element);
        return;
    case TYPEX_POINTER:
    case TYPEX_OPTIONAL:
        refuse_abstract_part(c, x->element);
        return;
    case TYPEX_TUPLE:
    case TYPEX_FN:
        for (i = 0; i < x->param_count; i++) {
            refuse_abstract_part(c, x->params[i]);
        }
        refuse_abstract_part(c, x->result);
        return;
    default:
        return;
    }
}

/* The parameters and the result of the function it. */
static void refuse_abstract_signature(struct checker *c, const struct item *it)
{
    size_t j;

    for (j = 0; j < it->param_count; j++) {
        refuse_abstract_part(c, it->params[j].type);
    }
    refuse_abstract_part(c, it->result);
}

/* Every signature and every field of the module. */
static void refuse_abstract_values(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;
    size_t j;

    for (i = 0; i < module->item_count; i++) {
        const struct item *it = module->items[i];
        if (it->kind == ITEM_FN || it->kind == ITEM_EXTERN_FN) {
            refuse_abstract_signature(c, it);
            continue;
        }
        if (it->kind != ITEM_STRUCT && it->kind != ITEM_CLASS &&
            it->kind != ITEM_UNION) {
            continue;
        }
        for (j = 0; j < it->param_count; j++) {
            refuse_abstract_part(c, it->params[j].type);
        }
        for (j = 0; j < it->member_count; j++) {
            if (it->members[j]->kind == ITEM_FN) {
                refuse_abstract_signature(c, it->members[j]);
            }
        }
    }
}

/* The function that t, or a class above it, gives for the function f of
   an interface: the one of its name that the table of t holds, or that a
   struct declares. */
const struct item *sema_implementation(const struct type *t,
                                       const struct item *f)
{
    return types_primary_member(t, &f->name);
}

/* Whether the functions a and b of two interfaces, whose types agree, keep
   the same parameters and the same `self`. The marks are part of the
   signature, by `M-13` of docs/v2-spec.md. */
static bool same_marks(const struct item *a, const struct item *b)
{
    size_t count = a->param_count + (a->has_self ? 1 : 0);
    size_t i;

    for (i = 0; i < count; i++) {
        if (sema_keeps(a->symbol, i) != sema_keeps(b->symbol, i)) {
            return false;
        }
    }
    return true;
}

/* The interface before the one at index last of t that declares a
   function of the name of f with another signature, or NULL. */
static const struct type *other_signature(struct checker *c,
                                          const struct type *t, size_t last,
                                          const struct item *f,
                                          const struct type *type)
{
    size_t i;
    size_t j;

    for (i = 0; i < last; i++) {
        struct type *iface = t->implements[i];
        for (j = 0; j < iface->member_count; j++) {
            const struct item *g = iface->members[j];
            if (types_same_name(&g->name, &f->name) &&
                (!types_same_besides_self(
                     sema_member_type_in(c, g->symbol->type, g->owner, iface),
                     type) ||
                 !same_marks(g, f))) {
                return iface;
            }
        }
    }
    return NULL;
}

/* DESIGN: a type gives each function of the interfaces its header names
   as a `pub fn` with the same name and signature, by `C-14` of
   docs/v2-spec.md. One of a base counts, and so does a `pub abstract fn`,
   which a class below fills. A table entry is that function itself, so
   any other signature would read arguments that are not there. */
static void check_implementation(struct checker *c, const struct item *it,
                                 const struct type *t, size_t index,
                                 const struct item *f)
{
    struct type *iface = t->implements[index];
    const struct item *m = sema_implementation(t, f);
    struct pos pos = it->name_pos;
    const struct type *other;
    struct type *want;
    struct type *got;
    struct text wanted = {0};
    struct text given = {0};

    if (f->symbol == NULL || sema_is_error(f->symbol->type)) {
        return;
    }
    want = sema_member_type_in(c, f->symbol->type, f->owner, iface);
    other = other_signature(c, t, index, f, want);
    if (other != NULL) {
        sema_error_at(c, pos, "`%s` and `%s` declare `%.*s` with two "
                      "signatures, and `%s` implements both", sema_tn(other),
                      sema_tn(iface), (int)f->name.length, f->name.text,
                      sema_tn(t));
        return;
    }
    types_signature(&wanted, want, true);
    if (m == NULL || !m->has_self ||
        (m->vis != VIS_PUB && !types_hides_interface(t, iface)) ||
        m->type_param_count > 0) {
        sema_error_at(c, m != NULL && m->owner == it ? m->name_pos : pos,
                      "`%s` implements `%s` and gives no `pub fn %.*s` of the "
                      "signature `%s`", sema_tn(t), sema_tn(iface),
                      (int)f->name.length, f->name.text, text_cstr(&wanted));
        text_free(&wanted);
        return;
    }
    if (m->symbol == NULL || sema_is_error(m->symbol->type)) {
        text_free(&wanted);
        return;
    }
    got = sema_member_type_in(c, m->symbol->type, m->owner,
                              (struct type *)t);
    if (!types_same_besides_self(got, want)) {
        types_signature(&given, got, true);
        sema_error_at(c, m->owner == it ? m->name_pos : pos,
                      "`%s.%.*s` has the signature `%s`, and `%s` declares "
                      "`%s`", sema_tn(t), (int)f->name.length, f->name.text,
                      text_cstr(&given), sema_tn(iface), text_cstr(&wanted));
        text_free(&given);
    } else {
        char what[160];
        char at[160];
        text_format(what, sizeof what, "%s.%.*s", sema_tn(t),
                    (int)f->name.length, f->name.text);
        text_format(at, sizeof at, "%s.%.*s", sema_tn(iface),
                    (int)f->name.length, f->name.text);
        same_keeps(c, m, what, f, at, m->owner == it ? m->name_pos : pos);
    }
    text_free(&wanted);
}

static void check_interfaces(struct checker *c, const struct item *it,
                             const struct type *t)
{
    size_t i;
    size_t j;

    for (i = 0; i < t->implement_count; i++) {
        const struct type *iface = t->implements[i];
        for (j = 0; j < iface->member_count; j++) {
            const struct item *f = iface->members[j];
            /* A name declared twice has its message at the interface. */
            if (sema_find_member(iface, &f->name) == f) {
                check_implementation(c, it, t, i, f);
            }
        }
    }
}

void sema_check_classes(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct type *t = it->symbol != NULL ? it->symbol->type : NULL;
        if (types_has_fields(t)) {
            refuse_abstract_fields(c, t);
        }
    }
    refuse_abstract_values(c);
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct type *t = it->symbol != NULL ? it->symbol->type : NULL;
        if (!types_has_fields(t)) {
            continue;
        }
        /* A class whose base is refused has no chain to check its
           functions against, and the refusal of the base is the one
           message, by T096 of docs/audit/tests-findings.md. */
        if (it->kind == ITEM_CLASS && it->base_name.length > 0 &&
            t->base == NULL) {
            continue;
        }
        check_contracts(c, it, t);
        refuse_redeclared(c, it, t);
        require_abstract_mark(c, it);
        require_filled_chain(c, it, t);
        check_operator_names(c, it, t);
        check_one_construct(c, it);
        if (it->kind == ITEM_CLASS) {
            require_open_function(c, it, t);
            check_destruct(c, it);
            require_base_construct(c, it, t);
        }
        check_interfaces(c, it, t);
    }
}

/* DESIGN: anti.lang.Object declares three public functions whose bodies
   live in the runtime. Every class inherits all three, so they take the
   first entries of every table. A class replaces one with a concrete
   function of the same name. The order is `enum anti_entry` of
   src/rt/object.h. */
const struct root_fn sema_root_fns[SEMA_ROOT_COUNT] = {
    {ROOT_TYPE_NAME, 0, TYPE_STR},
    {ROOT_TO_TEXT, 1, TYPE_VOID},
    {ROOT_DESTRUCT, 0, TYPE_VOID}
};

/* The parameters of the member m, `self` among them. The out pointer of
   a `may fail` function is no parameter of the declaration. */
static size_t member_params(const struct item *m)
{
    return m->symbol != NULL && m->symbol->type != NULL
               ? m->symbol->type->param_count
               : (size_t)m->param_count + (m->has_self ? 1 : 0);
}

/* Fill the entry of name and params with the function of the class t, or
   add one after the count entries of out. Returns the new count. */
static size_t table_add(struct table_entry *out, size_t count,
                        const struct type *t, struct name name, size_t params,
                        const struct item *m, const char *runtime)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (types_same_name(&out[i].name, &name) && out[i].params == params &&
            (out[i].fn == NULL ||
             !private_elsewhere(out[i].fn, out[i].level, t))) {
            out[i].fn = m;
            return count;
        }
    }
    out[count].name = name;
    out[count].params = params;
    out[count].fn = m;
    out[count].level = t;
    out[count].runtime = runtime;
    out[count].iface = NULL;
    return count + 1;
}

size_t sema_table_bound(const struct type *t)
{
    size_t bound = SEMA_ROOT_COUNT;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        bound += t->member_count + t->implement_count;
    }
    return bound;
}

/* DESIGN: a private `write_json` or `read_json` of a library type has no
   entry, though `C-5` of docs/v2-spec.md gives each function with `self` one.
   The interface that asks for it has none either, by types_hides_interface.
   With an entry, every program with a `List` would link the writer and the
   reader of JSON. The table of `json.Custom` in the shape names the two, so
   only a program that saves or loads holds them. */
static bool serves_hidden_interface(const struct type *t, const struct item *m)
{
    size_t i;
    size_t k;

    for (i = 0; m->vis != VIS_PUB && i < t->implement_count; i++) {
        const struct type *iface = t->implements[i];
        for (k = 0; types_hides_interface(t, iface) && k < iface->member_count;
             k++) {
            if (types_same_name(&iface->members[k]->name, &m->name)) {
                return true;
            }
        }
    }
    return false;
}

size_t sema_table_of(const struct type *t, struct table_entry *out)
{
    size_t count = 0;
    size_t i;

    if (t == NULL) {
        return 0;
    }
    if (t->kind == TYPE_CLASS) {
        count = sema_table_of(t->base, out);
    }
    /* The table of an interface starts with the teardown. The type id is
       the entry after it, and the functions follow. */
    if (t->kind == TYPE_INTERFACE) {
        struct name name = {"type id", 7};
        count = table_add(out, count, t, name, TABLE_INTERFACE_PARAMS, NULL,
                          NULL);
    }
    if (t->kind == TYPE_CLASS && t->base == NULL) {
        for (i = 0; i < SEMA_ROOT_COUNT; i++) {
            struct name name;
            name.text = sema_root_fns[i].name;
            name.length = strlen(sema_root_fns[i].name);
            count = table_add(out, count, t, name, sema_root_fns[i].params + 1,
                              NULL, sema_root_fns[i].name);
        }
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->pub && !serves_hidden_interface(t, m)) {
            count = table_add(out, count, t, m->name, member_params(m), m,
                              NULL);
        }
    }
    for (i = 0; t->kind == TYPE_CLASS && i < t->implement_count; i++) {
        if (types_hides_interface(t, t->implements[i])) {
            continue;
        }
        out[count].name = t->implements[i]->name;
        out[count].params = TABLE_INTERFACE_PARAMS;
        out[count].fn = NULL;
        out[count].level = t;
        out[count].runtime = NULL;
        out[count].iface = t->implements[i];
        count++;
    }
    return count;
}

void sema_entry_signature(const struct table_entry *e, struct text *out)
{
    if (e->fn != NULL && e->fn->symbol != NULL &&
        e->fn->symbol->type != NULL) {
        types_signature(out, e->fn->symbol->type, e->fn->has_self);
    }
}

void sema_entry_name(const struct table_entry *e, struct text *out)
{
    if (e->iface != NULL) {
        types_name_qualified(out, e->iface);
    } else {
        text_appendf(out, "%.*s", (int)e->name.length, e->name.text);
    }
}

void sema_chain_name(const struct type *t, struct text *out)
{
    const struct type *up = t->kind == TYPE_CLASS ? t->base : NULL;

    for (; up != NULL && up->base != NULL; up = up->base) {
        text_append(out, out->length > 0 ? ", " : "");
        types_name_qualified(out, up);
    }
}

/* Whether a is b or a class below b, so a pointer to a converts to a
   pointer to b without a check. */
bool sema_descends_from(const struct type *a, const struct type *b)
{
    for (; a != NULL; a = a->kind == TYPE_CLASS ? a->base : NULL) {
        if (a == b) {
            return true;
        }
    }
    return false;
}

/* DESIGN: `T(args)` makes the object without a literal, so it sets
   every field that has no default. A path that succeeds ends at a
   `return;` or at the closing brace. Each such path assigns each such
   field of the class and of each base. A call of the `construct` of a
   base sets the fields from there up, by `C-10` of docs/v2-spec.md, and a
   body that leaves the call out sets them itself. The checker refuses
   the construct and names the field otherwise. A path that fails leaves
   no object behind and needs nothing. It is definite assignment, as a
   local has it, applied to the fields of self. A loop body may not run,
   so what it assigns counts only inside it. */
struct required {
    const struct item *fn;
    const struct type *owner;
    const struct struct_field **fields;
    size_t count;
    /* The fields from own_count on are set by the `construct` of the base
       uncalled, which the body leaves out. */
    size_t own_count;
    const struct type *uncalled;
    /* The walk is in the handler of the call of the base's `construct`,
       where the base has failed. */
    bool base_failed;
    /* A `yield` of that handler goes on after the call. */
    bool yield_goes_on;
};

static bool sets_block(struct checker *c, const struct required *r,
                       const struct block *b, bool *set);

static bool sets_stmt(struct checker *c, const struct required *r,
                      const struct stmt *s, bool *set);

/* Report a path which succeeds at pos after the base failed, or else the
   first field that it leaves unset. A field of the part whose `construct`
   is not called asks for that call, which sets it. */
static void require_set(struct checker *c, const struct required *r,
                        const bool *set, struct pos pos)
{
    size_t i;

    if (r->base_failed) {
        sema_error_at(c, pos, "`construct` of `%s` succeeds after the "
                      "`construct` of its base failed", sema_tn(r->owner));
        return;
    }
    for (i = 0; i < r->count && set[i]; i++) {
    }
    if (i >= r->own_count && i < r->count) {
        report_uncalled(c, r->fn->name_pos, r->owner, r->uncalled);
    } else if (i < r->count) {
        sema_error_at(c, pos,
                      "`construct` of `%s` returns `none` before it sets "
                      "`%.*s`", sema_tn(r->owner),
                      (int)r->fields[i]->name.length, r->fields[i]->name.text);
    }
}

/* Mark the field that the target of `=` names on self. */
static void set_target(const struct required *r, const struct expr *target,
                       bool *set)
{
    const struct expr *base;
    size_t i;

    if (target->kind != EXPR_FIELD) {
        return;
    }
    for (base = target->as.field.base;
         base->kind == EXPR_FIELD &&
         sema_name_is(&base->as.field.name, "super");
         base = base->as.field.base) {
    }
    if (base->kind != EXPR_NAME || base->symbol == NULL ||
        base->symbol != r->fn->self) {
        return;
    }
    for (i = 0; i < r->count; i++) {
        if (types_same_name(&r->fields[i]->name, &target->as.field.name)) {
            set[i] = true;
        }
    }
}

/* Whether s calls the `construct` of a base. The checker made the call
   of `self.super.construct` a call of that function by name.
   DESIGN: a base is never left half made, by `C-10` of docs/v2-spec.md.
   A `construct` that fails tore its part down, so no path of the handler
   goes on in the class below or returns as if it succeeded. */
static bool is_base_construct_call(const struct required *r,
                                   const struct stmt *s)
{
    const struct expr *callee;
    const struct item *made;

    if (s->kind != STMT_EXPR || s->as.expr->kind != EXPR_CALL) {
        return false;
    }
    callee = s->as.expr->as.call.callee;
    made = callee->kind == EXPR_NAME && callee->symbol != NULL
               ? callee->symbol->item : NULL;
    return made != NULL && made != r->fn && made->has_self &&
           sema_name_is(&made->name, "construct");
}

/* The blocks of the statement s that its path may leave through, with the
   fields set before s. */
struct asides {
    struct checker *c;
    const struct required *r;
    const struct stmt *s;
    const bool *set;
};

/* Whether b is a block of s that sets_stmt follows as a path itself. */
static bool is_followed(const struct stmt *s, const struct block *b)
{
    size_t i;

    switch (s->kind) {
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            if (s->as.if_chain.branches[i].body == b) {
                return true;
            }
        }
        return s->as.if_chain.else_body == b;
    case STMT_WHILE:
        return s->as.loop.body == b;
    case STMT_FOR:
        return s->as.for_loop.body == b;
    case STMT_BLOCK:
        return s->as.block == b;
    default:
        return false;
    }
}

/* A block beside the path, a handler or the `else` of a `let`, runs on a
   path of its own. What it assigns does not count after s. */
static bool sets_aside(void *data, const struct block *b)
{
    const struct asides *a = data;
    struct required inner = *a->r;
    bool of_base = is_base_construct_call(a->r, a->s);
    bool *copy;

    if (is_followed(a->s, b)) {
        return false;
    }
    copy = arena_alloc(a->c->arena, a->r->count + 1);
    memcpy(copy, a->set, a->r->count);
    inner.yield_goes_on = of_base;
    inner.base_failed = a->r->base_failed || of_base;
    if (sets_block(a->c, &inner, b, copy) && of_base) {
        require_set(a->c, &inner, copy, b->end);
    }
    return false;
}

/* A statement inside s is no part of the visit, since sets_stmt follows
   it. */
static bool is_visited(void *data, const struct stmt *s)
{
    const struct asides *a = data;

    return s == a->s;
}

/* DESIGN: every block that s holds and sets_stmt does not follow is found
   here, by the one walk of ast_walk.c. A new form with a block in it, in an
   expression or in a statement, is therefore checked without a line of
   its own, and no `return` in one leaves a field unset. */
static void sets_asides(struct checker *c, const struct required *r,
                        const struct stmt *s, const bool *set)
{
    struct asides a = {c, r, s, set};
    struct ast_visitor v = {NULL, is_visited, NULL, sets_aside};

    v.data = &a;
    ast_walk_stmt(&v, s);
}

/* Fold a path that goes on into the meet of the paths so far. */
static void meet(const struct required *r, bool *into, const bool *path,
                 bool *any)
{
    size_t i;

    for (i = 0; i < r->count; i++) {
        into[i] = (*any ? into[i] : true) && path[i];
    }
    *any = true;
}

static bool sets_stmt(struct checker *c, const struct required *r,
                      const struct stmt *s, bool *set)
{
    bool *copy = arena_alloc(c->arena, r->count + 1);
    bool *out = arena_alloc(c->arena, r->count + 1);
    bool any = false;
    size_t i;

    sets_asides(c, r, s, set);
    switch (s->kind) {
    case STMT_ASSIGN:
        if (s->as.assign.op == TOKEN_ASSIGN) {
            set_target(r, s->as.assign.target, set);
        }
        return true;
    case STMT_EXPR:
        /* A call of a function that returns `never` ends the path. */
        return !sema_calls_never(s);
    case STMT_IF:
        for (i = 0; i < s->as.if_chain.count; i++) {
            memcpy(copy, set, r->count);
            if (sets_block(c, r, s->as.if_chain.branches[i].body, copy)) {
                meet(r, out, copy, &any);
            }
        }
        memcpy(copy, set, r->count);
        if (s->as.if_chain.else_body == NULL ||
            sets_block(c, r, s->as.if_chain.else_body, copy)) {
            meet(r, out, copy, &any);
        }
        break;
    /* Each arm starts from what the switch started from. */
    case STMT_SWITCH:
        for (i = 0; i < s->as.switch_stmt.count; i++) {
            memcpy(copy, set, r->count);
            if (sets_stmt(c, r, s->as.switch_stmt.arms[i].body, copy)) {
                meet(r, out, copy, &any);
            }
        }
        memcpy(copy, set, r->count);
        if (s->as.switch_stmt.otherwise == NULL) {
            if (!sema_switch_runs_an_arm(s)) {
                meet(r, out, copy, &any);
            }
        } else if (sets_stmt(c, r, s->as.switch_stmt.otherwise, copy)) {
            meet(r, out, copy, &any);
        }
        break;
    /* A loop that ends the path, a `while true` without a `break` of its
       own, goes on to no statement after it, by R003 of "Rules of
       2026-10-13". T287 of docs/audit/tests-findings.md. */
    case STMT_WHILE:
        memcpy(copy, set, r->count);
        sets_block(c, r, s->as.loop.body, copy);
        return !sema_ends_path(s, NULL);
    case STMT_FOR:
        memcpy(copy, set, r->count);
        sets_block(c, r, s->as.for_loop.body, copy);
        return true;
    case STMT_BLOCK:
        return sets_block(c, r, s->as.block, set);
    case STMT_RETURN:
        if (s->as.return_value == NULL) {
            require_set(c, r, set, s->pos);
        }
        return false;
    case STMT_BREAK:
    case STMT_CONTINUE:
    case STMT_FAIL:
    case STMT_YIELD:
        if (s->kind == STMT_YIELD && r->yield_goes_on) {
            require_set(c, r, set, s->pos);
        }
        return false;
    default:
        return true;
    }
    if (!any) {
        return false;
    }
    memcpy(set, out, r->count);
    return true;
}

/* A statement after one that leaves the block is never reached. */
static bool sets_block(struct checker *c, const struct required *r,
                       const struct block *b, bool *set)
{
    size_t i;

    for (i = 0; i < b->count; i++) {
        if (!sets_stmt(c, r, b->stmts[i], set)) {
            return false;
        }
    }
    return true;
}

void sema_check_construct_sets(struct checker *c, struct item *it)
{
    const struct type *owner = sema_declaring_class(it);
    const struct type *base;
    const struct type *up;
    struct required r;
    bool *set;
    size_t n = 0;
    size_t i;

    if (owner == NULL || owner->kind != TYPE_CLASS || !it->has_self ||
        !sema_name_is(&it->name, "construct") ||
        it->body == NULL) {
        return;
    }
    r.fn = it;
    it->calls_base = it->body->count > 0 &&
                     is_base_construct_call(&r, it->body->stmts[0]);
    /* A call in another place has the refusal of refuse_lifecycle_call. */
    base = constructed_base(owner);
    r.uncalled = c->saw_construct ? NULL : base;
    if (r.uncalled != NULL && chain_takes_parameters(base)) {
        report_uncalled(c, it->name_pos, owner, base);
        r.uncalled = NULL;
    }
    for (up = owner; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        n += up->field_count;
    }
    r.owner = owner;
    r.fields = types_alloc_array(c->arena, n + 1, sizeof *r.fields);
    r.count = 0;
    r.own_count = 0;
    for (up = owner; up != NULL && up->kind == TYPE_CLASS &&
                     (up != base || r.uncalled != NULL);
         up = up->base) {
        if (up == base) {
            r.own_count = r.count;
        }
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if (f->form != FIELD_PLAIN ||
                types_field_is_unit_break(f) || f->value != NULL ||
                f->constant != NULL || sema_field_takes_literal(f) ||
                (sema_field_is_open(f) && sema_type_has_default(f->type))) {
                continue;
            }
            r.fields[r.count++] = f;
        }
    }
    if (r.uncalled == NULL) {
        r.own_count = r.count;
    }
    r.base_failed = false;
    r.yield_goes_on = false;
    if (r.count == 0 && !it->calls_base) {
        return;
    }
    set = arena_alloc(c->arena, r.count + 1);
    if (sets_block(c, &r, it->body, set)) {
        require_set(c, &r, set, it->body->end);
    }
}
