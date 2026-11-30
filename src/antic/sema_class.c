/* The class model: the tables a class fills and the bodies that fill
   them, the interfaces it implements, its contracts, its hooks and
   operators, its `construct` with the fields it sets, and the nested
   types its signatures may not name. sema_declare.c declares the
   classes, their fields and their members first, and sema_check_classes
   checks each class once the whole module is declared. sema_table_of
   gives lowering and the C header the primary table of a class. */

#include <stdlib.h>
#include <string.h>

#include "alloc.h"
#include "sema_checker.h"

/* The class or interface that the qualifier q of a `concrete fn` of t
   names, or NULL. q may name t or a class of its chain. It may also name
   an interface that a class of the chain implements, or a class of the
   chain of that interface. */
static const struct type *qualified_table(const struct type *t,
                                          const struct name *q)
{
    const struct type *up;
    size_t k;

    for (up = t; up != NULL; up = sema_inherited(up)) {
        if (types_same_name(q, &up->name)) {
            return up;
        }
        for (k = 0; k < up->field_count; k++) {
            const struct type *iface =
                up->fields[k].form == FIELD_IMPL
                    ? types_level_named(up->fields[k].type, q)
                    : NULL;
            if (iface != NULL) {
                return iface;
            }
        }
    }
    return NULL;
}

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

/* Whether the level t itself fills the table of iface with a body
   qualified by a class of the chain of iface. That body wins in the
   table over an unqualified one of its level, as lowering fills it. A
   level above counts for nothing, because the nearest body wins. */
static bool qualified_body(const struct type *t, const struct type *iface,
                           const struct name *name)
{
    const struct type *chain;
    size_t i;

    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind != ITEM_FN || m->qualifier.length == 0 ||
            !types_same_name(&m->name, name)) {
            continue;
        }
        for (chain = iface; chain != NULL; chain = sema_inherited(chain)) {
            if (types_same_name(&m->qualifier, &chain->name)) {
                return true;
            }
        }
    }
    return false;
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

static bool owns_param(const struct symbol *sym, size_t index)
{
    return sym->owned != NULL && index < sym->owned_count && sym->owned[index];
}

/* DESIGN: the root declares `serialize(self, out: *text.Builder)`. The
   checker builds the root before any module and cannot name anti.text.
   The parameter therefore has the type `*Object`, which takes a builder
   as it takes any class. A replacement writes the parameter the
   specification gives, a `*text.Builder`. */
static bool root_builder(const struct item *entry)
{
    return entry->runtime != NULL && sema_name_is(&entry->name, "serialize");
}

static bool builder_pointer(const struct type *t)
{
    return t->kind == TYPE_POINTER && !t->nullable &&
           t->element->kind == TYPE_CLASS &&
           sema_name_is(&t->element->module, "anti.text") &&
           sema_name_is(&t->element->name, "Builder");
}

/* DESIGN: a `concrete fn` fills an entry with the signature of the
   function that declared the entry, exactly: `self`, the type and the
   `own` of each parameter, the result and `may fail`. A call through the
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
    text_format(fn, sizeof fn, "concrete fn %.*s%s%.*s",
                (int)m->qualifier.length, m->qualifier.text,
                m->qualifier.length > 0 ? "::" : "", (int)m->name.length,
                m->name.text);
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
        bool owned = owns_param(m->symbol, i + extra);
        bool builder = root_builder(entry);
        if (owned != owns_param(entry->symbol, i + extra)) {
            sema_error_at(c, p->pos,
                          owned ? "`%.*s` of `%s` is `own`, and `%s` "
                                  "does not take it as `own`"
                                : "`%.*s` of `%s` is not `own`, and "
                                  "`%s` takes it as `own`",
                          (int)p->name.length, p->name.text, fn, at);
            return false;
        }
        if (builder ? !builder_pointer(got) : got != want) {
            sema_error_at(c, p->type->pos,
                          "`%.*s` of `%s` has type `%s`, and `%s` "
                          "takes `%s`", (int)p->name.length, p->name.text, fn,
                          sema_tn(got), at,
                          builder ? "*Builder" : sema_tn(want));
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
    return true;
}

/* Whether two bodies of t with two qualifiers fill one table. Both may
   name a class of the base chain. Both may name a class of the chain of
   one interface that the chain of t implements. */
static bool one_table(const struct type *t, const struct item *a,
                      const struct item *b)
{
    enum body_table a_table = types_body_table(t, a);
    const struct type *up;
    size_t k;

    if (a_table != types_body_table(t, b) || a_table == BODY_PLAIN) {
        return false;
    }
    if (a_table == BODY_BASE) {
        return true;
    }
    for (up = t; up != NULL; up = sema_inherited(up)) {
        for (k = 0; k < up->field_count; k++) {
            const struct type *iface = up->fields[k].type;
            if (up->fields[k].form == FIELD_IMPL &&
                types_level_named(iface, &a->qualifier) != NULL &&
                types_level_named(iface, &b->qualifier) != NULL) {
                return true;
            }
        }
    }
    return false;
}

/* Whether the `concrete fn` m of the class it may fill entry, which
   owner declares. A `final fn` has no replacement, since a call of one
   is direct and would pass over the body of m. Any other entry takes the
   signature of m as `same_signature` compares it. */
static bool may_fill(struct checker *c, const struct item *it,
                     const struct item *m, const struct item *entry,
                     const struct type *owner)
{
    if (entry->is_final) {
        sema_error_at(c, m->name_pos, "`%.*s.%.*s` replaces `final` "
                      "function `%.*s.%.*s`", (int)it->name.length,
                      it->name.text, (int)m->name.length, m->name.text,
                      (int)owner->name.length, owner->name.text,
                      (int)entry->name.length, entry->name.text);
        return false;
    }
    return same_signature(c, m, entry, owner);
}

/* Whether t or a class it inherits implements a type that had its
   message, such as an interface another module does not make public.
   Nothing says what a `concrete fn` of t fills from it, so one that
   fills nothing else gets no second message for the one mistake, by
   T087 of docs/audit/tests-findings.md. */
static bool implements_refused(const struct type *t)
{
    const struct type *up;
    size_t k;

    for (up = t; up != NULL; up = sema_inherited(up)) {
        for (k = 0; k < up->field_count; k++) {
            if (up->fields[k].form == FIELD_IMPL &&
                (up->fields[k].type == NULL ||
                 sema_is_error(up->fields[k].type))) {
                return true;
            }
        }
    }
    return false;
}

/* Whether a level of the chain of t declares a public function named
   name, which then has an entry in the table. */
static bool public_in_chain(const struct type *t, const struct name *name)
{
    size_t i;

    for (; t != NULL; t = sema_inherited(t)) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && m->pub &&
                types_same_name(&m->name, name)) {
                return true;
            }
        }
    }
    return false;
}

/* The entries a `concrete fn` m of t fills, each compared with m. A
   qualified body fills the table its qualifier names. An unqualified one
   fills the entry of the base chain, unless a body qualified by a base
   holds it. It also fills the entry of every interface of the chain that
   no qualified body fills. One that fills none of them is refused. */
static void check_replacement(struct checker *c, const struct item *it,
                              const struct type *t, const struct item *m)
{
    const struct type *owner = NULL;
    const struct item *entry;
    const struct type *up;
    bool filled = false;
    size_t k;

    if (m->qualifier.length > 0 && !types_same_name(&m->qualifier, &t->name)) {
        const struct type *table = qualified_table(t, &m->qualifier);
        if (table == NULL) {
            return;
        }
        entry = chain_entry(table, &m->name, &owner);
        if (entry == NULL) {
            sema_error_at(c, m->name_pos, "`concrete fn %.*s::%.*s` of `%.*s` "
                          "fills no abstract function",
                          (int)m->qualifier.length,
                          m->qualifier.text, (int)m->name.length, m->name.text,
                          (int)it->name.length, it->name.text);
            return;
        }
        may_fill(c, it, m, entry, owner);
        return;
    }
    entry = types_holds_entry(t, m)
                ? chain_entry(sema_inherited(t), &m->name, &owner)
                : NULL;
    /* A protected or a private function has no entry and is called
       directly, by "Visibility" in docs/anti-object-model.md, so a
       `concrete fn` of its name replaces nothing, by T188 of
       docs/audit/tests-findings.md. A name that a public function above
       it declares keeps its entry, as `destruct` of `anti.lang.Error`
       keeps the one of `Object`. A static function of the base keeps
       the message of may_fill, which names the `self` it lacks. */
    if (entry != NULL && entry->has_self &&
        !public_in_chain(sema_inherited(t), &m->name)) {
        entry = NULL;
    }
    if (entry != NULL && !may_fill(c, it, m, entry, owner)) {
        return;
    }
    filled = entry != NULL;
    for (up = t; up != NULL; up = sema_inherited(up)) {
        for (k = 0; k < up->field_count; k++) {
            const struct type *iface = up->fields[k].type;
            if (up->fields[k].form != FIELD_IMPL ||
                qualified_body(t, iface, &m->name)) {
                continue;
            }
            entry = chain_entry(iface, &m->name, &owner);
            if (entry != NULL && !may_fill(c, it, m, entry, owner)) {
                return;
            }
            filled = filled || entry != NULL;
        }
    }
    if (!filled && !implements_refused(t)) {
        sema_error_at(c, m->name_pos, "`%.*s.%.*s` is `concrete` and "
                      "replaces nothing", (int)it->name.length, it->name.text,
                      (int)m->name.length, m->name.text);
    }
}

/* DESIGN: `implements name: I` places a sub-object of the abstract
   class I inside the class. Only an abstract class may be implemented,
   and one class implements an interface once, so that every name it
   provides has one path. */
static void check_implements(struct checker *c, const struct item *it,
                             const struct type *t)
{
    size_t j;

    for (j = 0; j < t->field_count; j++) {
        const struct type *iface = t->fields[j].type;
        const struct type *chain;
        size_t k;
        if (t->fields[j].form != FIELD_IMPL) {
            continue;
        }
        /* A type that had its message is no second mistake. */
        if (iface != NULL && sema_is_error(iface)) {
            continue;
        }
        if (iface == NULL || iface->kind != TYPE_CLASS ||
            !iface->has_abstract) {
            sema_error_at(c, t->fields[j].pos, "`%s` is not abstract and "
                          "cannot be implemented", sema_tn(iface));
            continue;
        }
        for (k = 0; k < j; k++) {
            if (t->fields[k].form == FIELD_IMPL &&
                t->fields[k].type == iface) {
                sema_error_at(c, t->fields[j].pos,
                              "`%.*s` implements `%s` twice",
                              (int)it->name.length, it->name.text,
                              sema_tn(iface));
            }
        }
        for (chain = sema_inherited(t); chain != NULL;
             chain = sema_inherited(chain)) {
            for (k = 0; k < chain->field_count; k++) {
                if (chain->fields[k].form == FIELD_IMPL &&
                    chain->fields[k].type == iface) {
                    sema_error_at(c, t->fields[j].pos, "`%.*s` implements "
                                  "`%s`, which `%.*s` implements already",
                                  (int)it->name.length, it->name.text,
                                  sema_tn(iface), (int)chain->name.length,
                                  chain->name.text);
                }
            }
        }
    }
}

/* A plain or `use` field of an abstract class is refused here, after
   every class knows whether a contract reaches it. The base and an
   interface sub-object are the two places an abstract class is a
   value, so they are skipped. */
static void refuse_abstract_fields(struct checker *c, const struct type *t)
{
    size_t j;

    for (j = 0; j < t->field_count; j++) {
        char what[96];
        if (t->fields[j].form == FIELD_BASE ||
            t->fields[j].form == FIELD_TABLE ||
            t->fields[j].form == FIELD_IMPL) {
            continue;
        }
        text_format(what, sizeof what, "the field `%.*s`",
                    (int)t->fields[j].name.length, t->fields[j].name.text);
        sema_refuse_abstract_value(c, t->fields[j].pos, what,
                                   t->fields[j].type);
    }
}

/* The function of the chain or of an implemented interface that the
   member m of t matches by name, or NULL. */
static const struct item *matched_above(const struct type *t,
                                        const struct item *m)
{
    const struct item *above = NULL;
    const struct type *base;

    if (sema_inherited(t) != NULL) {
        above = types_primary_member(sema_inherited(t), &m->name);
    }
    /* An interface declares functions the class fills, so a
       `concrete fn` matches there as well as in the base chain. An
       interface a base implements counts, because a body below replaces
       the one of the base in its table. */
    for (base = t; above == NULL && base != NULL; base = sema_inherited(base)) {
        size_t k;
        for (k = 0; above == NULL && k < base->field_count; k++) {
            const struct type *iface;
            if (base->fields[k].form != FIELD_IMPL) {
                continue;
            }
            for (iface = base->fields[k].type;
                 iface != NULL &&
                 above == NULL; iface = sema_inherited(iface)) {
                const struct item *found = sema_find_member(iface, &m->name);
                if (found != NULL && found->kind == ITEM_FN) {
                    above = found;
                }
            }
        }
    }
    return above;
}

/* DESIGN: a contract is declared with `abstract fn` and filled with
   `concrete fn` of the same signature. The checker walks the chain of
   `inherits` fields of every struct and refuses one that leaves a
   contract unfilled, and `check_replacement` compares each `concrete
   fn` with the entries it fills. */
/* Whether another function of the body of it has the name of m. */
static bool declared_twice(const struct item *it, const struct item *m)
{
    size_t k;

    for (k = 0; k < it->member_count; k++) {
        if (it->members[k] != m && it->members[k]->kind == ITEM_FN &&
            types_same_name(&it->members[k]->name, &m->name)) {
            return true;
        }
    }
    return false;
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

static void check_contracts(struct checker *c, const struct item *it,
                            const struct type *t)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        struct item *m = it->members[j];
        const struct item *above;
        /* A function with type parameters of its own that is abstract
           or replaced is refused where it is declared. It fills and
           leaves open nothing here. */
        if (m->kind != ITEM_FN ||
            (m->type_param_count > 0 && m->contract != FN_PLAIN)) {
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
        /* A qualifier that names no table, and a body qualified by its
           own class beside a plain one, have a message of their own in
           check_qualifiers and in declare_members. One mistake gives one
           message, by T071 of docs/audit/tests-findings.md. */
        if (m->contract == FN_CONCRETE && m->qualifier.length > 0 &&
            (qualified_table(t, &m->qualifier) == NULL ||
             (types_same_name(&m->qualifier, &t->name) &&
              declared_twice(it, m)))) {
            continue;
        }
        if (m->contract == FN_CONCRETE && above == NULL &&
            implements_refused(t)) {
            continue;
        }
        if (m->contract == FN_CONCRETE && above == NULL) {
            sema_error_at(c, m->name_pos, "`%.*s.%.*s` is `concrete` and "
                          "replaces nothing", (int)it->name.length,
                          it->name.text, (int)m->name.length, m->name.text);
        } else if (m->contract == FN_CONCRETE) {
            check_replacement(c, it, t, m);
        } else if (m->contract == FN_PLAIN && above != NULL &&
                   above->contract != FN_PLAIN) {
            sema_error_at(c, m->name_pos, "`%.*s` of `%.*s` matches an "
                          "abstract function and needs `concrete`",
                          (int)m->name.length, m->name.text,
                          (int)it->name.length, it->name.text);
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
            /* `operator fn hash` has a refusal of its own, which names
               the form that replaces `hash`. */
            if (m->is_operator && sema_name_is(&m->name, LANG_HOOK_HASH) &&
                t->kind == TYPE_CLASS) {
                continue;
            }
            /* DESIGN: a static function is namespaced by its class and
               reached as `Class.f`, never through a value and never
               through a table. Two statics of one name in a chain name
               two functions and no call is ambiguous, so the rule leaves
               them. A function that takes `self` is another matter, and
               so is a field. */
            shadowed = sema_find_member(base, &m->name);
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
                a->type_param_count > 0 || abstract_lifecycle(a)) {
                continue;
            }
            filled = types_primary_member(t, &a->name);
            if (filled == NULL || filled->contract != FN_CONCRETE) {
                sema_error_at(c, it->name_pos, "`%.*s` lacks `concrete fn "
                              "%.*s`", (int)it->name.length, it->name.text,
                              (int)a->name.length, a->name.text);
            }
        }
    }
}

/* Whether a class of the chain of t below the root declares the
   function name, or the class t alone when chain is false. An `operator
   fn hash` of a class body is refused where it stands, so it replaces
   nothing here. Neither does an abstract function, nor a body that fills
   the table of an interface alone. */
static bool replaces_root(const struct type *t, const char *name, bool chain)
{
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS && t->base != NULL;
         t = chain ? t->base : NULL) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && sema_name_is(&m->name, name) &&
                m->contract != FN_ABSTRACT &&
                types_body_table(t, m) != BODY_INTERFACE &&
                (!m->is_operator || strcmp(name, LANG_HOOK_EQ) == 0)) {
                return true;
            }
        }
    }
    return false;
}

/* DESIGN: two objects that `equals` finds equal hash alike, so a class
   that replaces one of `equals` and `hash` replaces the other in its
   chain as well. Decision 27 of "Decisions of 2026-10-11" refuses
   `equals` without `hash`, and "The root class" in
   docs/anti-object-model.md names the reverse beside it. Beside a
   replaced `hash`, an `operator fn eq` of the class or of its module
   stands for `equals`, and beside a replaced `equals` an `operator fn
   hash` of its module stands for `hash`. */
static void require_equals_and_hash(struct checker *c, const struct item *it,
                                    struct type *t)
{
    bool own_eq;
    bool own_hash;
    bool eq;
    bool hash;

    if (it->kind != ITEM_CLASS) {
        return;
    }
    own_eq = replaces_root(t, "equals", false);
    own_hash = replaces_root(t, "hash", false);
    eq = replaces_root(t, "equals", true) ||
         replaces_root(t, LANG_HOOK_EQ, true) ||
         sema_module_operator(c, t, LANG_HOOK_EQ);
    hash = replaces_root(t, "hash", true) ||
           sema_module_operator(c, t, LANG_HOOK_HASH);
    if (own_eq && !hash) {
        sema_error_at(c, it->name_pos, "`%.*s` replaces `equals` without "
                      "`hash`", (int)it->name.length, it->name.text);
    }
    if (own_hash && !eq) {
        sema_error_at(c, it->name_pos, "`%.*s` replaces `hash` without "
                      "`equals`", (int)it->name.length, it->name.text);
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
            m->type_param_count > 0 || abstract_lifecycle(m)) {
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

/* DESIGN: a language hook has the signature its construct calls, and
   the message states that signature. No hook may fail, since the
   construct that calls it has no place for a handler. `set_index` takes
   the index and the element that `index` of the same type reads, so
   `e[i] = e[i]` holds for every type that has both. A class writes the
   receiver `self`, and a free function of a struct its first parameter
   as declared.

   DESIGN: every class has `hash` from `anti.lang.Object`, and replaces
   it with `concrete fn hash(self) -> u64`, as it replaces every function
   of the root. `operator fn hash` in a class body would declare a second
   function of that name, so it is refused with the form that replaces
   it. A free `operator fn hash` of the module of a class, beside its
   free `operator fn eq`, is the class's hash, as a collection declares
   it. */
static void check_hook(struct checker *c, const struct item *m,
                       struct type *owner)
{
    const struct type *sig = m->symbol != NULL ? m->symbol->type : NULL;
    char self[128];
    bool ok;

    if (sig == NULL || sig->kind != TYPE_FN) {
        return;
    }
    if (m->has_self || m->param_count == 0) {
        text_format(self, sizeof self, "self");
    } else {
        text_format(self, sizeof self, "%.*s: %s",
                    (int)m->params[0].name.length, m->params[0].name.text,
                    sema_tn(sig->params[0]));
    }
    if (sema_name_is(&m->name, LANG_HOOK_NEXT)) {
        ok = sema_hook_well_formed(c, m->symbol, LANG_HOOK_NEXT);
        if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn next` is written "
                          "`operator fn next(%s) -> bool`", self);
        }
    } else if (sema_name_is(&m->name, LANG_HOOK_VALUE)) {
        ok = sema_hook_well_formed(c, m->symbol, LANG_HOOK_VALUE);
        if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn value` is written "
                          "`operator fn value(%s) -> T`", self);
        }
    } else if (sema_name_is(&m->name, LANG_HOOK_ITER)) {
        ok = sema_hook_well_formed(c, m->symbol, LANG_HOOK_ITER);
        if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn iter` is written "
                          "`operator fn iter(%s) -> I`, where `I` has "
                          "`operator fn next` and `operator fn value`", self);
        }
    } else if (sema_name_is(&m->name, LANG_HOOK_INDEX)) {
        ok = !sig->may_fail && sig->param_count >= 2 &&
             sig->result->kind != TYPE_VOID;
        if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn index` is written "
                          "`operator fn index(%s, i: I) -> T`", self);
        }
    } else if (sema_name_is(&m->name, LANG_HOOK_HASH)) {
        if (owner != NULL && owner->kind == TYPE_CLASS && m->has_self) {
            sema_error_at(c, m->name_pos, "a class replaces `hash` of "
                          "`Object` with `concrete fn hash(self) -> u64`");
            return;
        }
        ok = !sig->may_fail && sig->param_count == 1 &&
             sig->result->kind == TYPE_U64;
        if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn hash` is written "
                          "`operator fn hash(%s) -> u64`", self);
        }
    } else if (sema_name_is(&m->name, LANG_HOOK_SET_INDEX)) {
        struct symbol *index = sema_hook(c, owner, LANG_HOOK_INDEX);
        const struct type *read = index != NULL ? index->type : NULL;
        bool paired = read != NULL && read->kind == TYPE_FN &&
                      !read->may_fail && read->param_count >= 2 &&
                      read->result->kind != TYPE_VOID;
        size_t i;
        ok = !sig->may_fail && sig->param_count >= 3 &&
             sig->result->kind == TYPE_VOID;
        if (ok && paired) {
            ok = sig->param_count == read->param_count + 1 &&
                 sig->params[read->param_count] == read->result;
            for (i = 1; ok && i < read->param_count; i++) {
                ok = sig->params[i] == read->params[i];
            }
        }
        if (!ok && paired) {
            /* The indices of `index` in order, then the element. */
            struct text indices = {0};
            for (i = 1; i < read->param_count; i++) {
                if (read->param_count == 2) {
                    text_appendf(&indices, "i: %s, ", sema_tn(read->params[i]));
                } else {
                    text_appendf(&indices, "i%zu: %s, ", i,
                                 sema_tn(read->params[i]));
                }
            }
            sema_error_at(c, m->name_pos, "`operator fn set_index` is "
                          "written `operator fn set_index(%s, %sv: %s)`, as "
                          "`index` reads", self, text_cstr(&indices),
                          sema_tn(read->result));
            text_free(&indices);
        } else if (!ok) {
            sema_error_at(c, m->name_pos, "`operator fn set_index` is "
                          "written `operator fn set_index(%s, i: I, v: T)`",
                          self);
        }
    }
}

/* Whether a value of the class t holds a Mutex, in a field of any level
   of its chain. */
static bool class_holds_mutex(const struct type *t)
{
    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        if (sema_holds_mutex(t)) {
            return true;
        }
    }
    return false;
}

/* DESIGN: R105 of "Rules of 2026-10-13". `operator fn eq` gives the
   `bool` of `==`, and one that gives another type is refused where it
   is declared. So is one that takes by value a class with a Mutex, since
   every call would copy the lock. `equals` of the class then meets no
   operator it has to pass over. */
static bool eq_signature_allowed(struct checker *c, const struct item *m)
{
    const struct type *fn = m->symbol != NULL ? m->symbol->type : NULL;
    size_t i;

    if (fn == NULL || fn->kind != TYPE_FN) {
        return true;
    }
    if (fn->result != NULL && !sema_is_error(fn->result) &&
        fn->result->kind != TYPE_BOOL) {
        sema_error_at(c, m->name_pos, "`operator fn eq` gives `%s`, where "
                      "`==` needs a `bool`", sema_tn(fn->result));
        return false;
    }
    for (i = 0; i < m->param_count; i++) {
        const struct type *p = fn->params[i + (m->has_self ? 1 : 0)];
        if (p->kind == TYPE_CLASS && class_holds_mutex(p)) {
            sema_error_at(c, m->params[i].pos, "`operator fn eq` takes `%s` "
                          "by value, and its Mutex is never copied",
                          sema_tn(p));
            return false;
        }
    }
    return true;
}

/* Whether name is an operator of the table that `a op b` calls, which
   takes two operands. */
static bool takes_two_operands(const struct name *name)
{
    static const char *const names[] = {"add", "sub", "mul", "div", "rem",
                                        "eq",  "lt",  "and", "or",  "xor",
                                        "shl", "shr"};
    size_t i;

    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (sema_name_is(name, names[i])) {
            return true;
        }
    }
    return false;
}

/* An `operator fn` carries one of the twenty names the table holds,
   and nothing else, and a hook the signature its construct calls. owner
   is the type the functions belong to. */
static void check_operator_item(struct checker *c, const struct item *m,
                                struct type *owner)
{
    if (m->kind != ITEM_FN || !m->is_operator) {
        return;
    }
    if (!sema_operator_named(&m->name)) {
        sema_error_at(c, m->name_pos, "`operator fn` takes one of `add sub "
                      "mul div rem neg eq lt and or xor shl shr not iter "
                      "next value index set_index hash`");
        return;
    }
    /* DESIGN: `a op b` passes two operands, its own and the one beside
       it, so an operator of that form declared with another count is
       refused where it is declared, by item 7 of "Answers of 2026-11-29".
       Every use of it then stays silent. `neg` and `not` take one
       operand and keep their rule. */
    if (takes_two_operands(&m->name) && m->symbol != NULL &&
        m->symbol->type != NULL && m->symbol->type->kind == TYPE_FN &&
        m->symbol->type->param_count != 2) {
        sema_error_at(c, m->name_pos, "`operator fn %.*s` takes one operand "
                      "beside its own", (int)m->name.length, m->name.text);
        return;
    }
    /* DESIGN: `==` on a slice is refused, and a slice inside a value
       compares as a view, so an `operator fn eq` on one would never be
       called, by R034 of "Rules of 2026-10-13". A union keeps its
       operator: `==` on it and the default `==` of a struct that holds
       it call the function. */
    if (sema_name_is(&m->name, "eq") && owner != NULL) {
        const struct type *first =
            owner->kind == TYPE_POINTER ? owner->element : owner;
        if (first->kind == TYPE_SLICE) {
            sema_error_at(c, m->name_pos, "`==` is not defined on the "
                          "slice `%s`, which takes no `operator fn eq`",
                          sema_tn(first));
            return;
        }
    }
    if (sema_name_is(&m->name, "eq") && !eq_signature_allowed(c, m)) {
        return;
    }
    /* DESIGN: an operator is used as `a == b` and `xs[i]`, which give it
       no type arguments, so every type parameter comes from an operand.
       One that no operand names stays open in every use, and R067 of
       "Rules of 2026-10-13" refuses it here. A constant parameter is
       named by a length, which the walk below does not read. */
    if (m->symbol != NULL && m->symbol->type != NULL &&
        m->symbol->type->kind == TYPE_FN) {
        const struct type *fn = m->symbol->type;
        size_t i;
        size_t j;
        for (i = 0; i < m->type_param_count; i++) {
            bool named = m->type_params[i].constant ||
                         m->type_params[i].type == NULL;
            for (j = 0; !named && j < fn->param_count; j++) {
                named = sema_names_param(fn->params[j],
                                         m->type_params[i].type);
            }
            if (!named) {
                sema_error_at(c, m->type_params[i].pos,
                              "no operand of `operator fn %.*s` names "
                              "`%.*s`, which no use of the operator can "
                              "give", (int)m->name.length, m->name.text,
                              (int)m->type_params[i].name.length,
                              m->type_params[i].name.text);
                return;
            }
        }
    }
    check_hook(c, m, owner);
}

static void check_operator_names(struct checker *c, const struct item *it,
                                 struct type *t)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        check_operator_item(c, it->members[j], t);
    }
}

/* The operators of a struct are free functions of its module, and the
   type they belong to is the one their first parameter names. */
static void check_free_operators(struct checker *c)
{
    const struct module *module = c->module;
    size_t i;

    for (i = 0; i < module->item_count; i++) {
        const struct item *it = module->items[i];
        struct type *owner = NULL;
        if (it->kind != ITEM_FN || !it->is_operator || it->symbol == NULL ||
            it->symbol->type == NULL || it->symbol->type->kind != TYPE_FN) {
            continue;
        }
        if (it->symbol->type->param_count > 0) {
            owner = it->symbol->type->params[0];
        }
        check_operator_item(c, it, owner);
    }
}

/* DESIGN: one `construct` per class, and every alternative is a static
   function with a name of its own. A `construct` without arguments
   cannot fail and returns nothing. */
static void check_one_construct(struct checker *c, const struct item *it)
{
    const struct item *first = NULL;
    size_t j;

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
        } else if (m->param_count == 0 && m->result != NULL) {
            sema_error_at(c, m->name_pos, "a `construct` without "
                          "arguments cannot fail and returns nothing");
        } else if (it->is_singleton && m->param_count > 0) {
            /* R109 of "Rules of 2026-10-13": `get` makes the one
               instance and has no arguments to pass on. */
            sema_error_at(c, m->name_pos, "`%.*s` is a singleton, and its "
                          "`construct` takes no parameters",
                          (int)it->name.length, it->name.text);
        }
    }
}

/* DESIGN: the qualifier of a `concrete fn` names the table it fills:
   the class itself, a class of its chain, or an interface it
   implements. Any other name reaches no table. Two qualifiers that
   reach one table fill it twice, which is refused as a name declared
   twice. */
static void check_qualifiers(struct checker *c, const struct item *it,
                             const struct type *t)
{
    size_t j;

    for (j = 0; j < it->member_count; j++) {
        const struct item *m = it->members[j];
        size_t k;
        if (m->kind != ITEM_FN || m->qualifier.length == 0) {
            continue;
        }
        if (qualified_table(t, &m->qualifier) == NULL) {
            sema_error_at(c, m->qualifier_pos, "`%.*s` is no base and no "
                          "interface of `%.*s`", (int)m->qualifier.length,
                          m->qualifier.text, (int)it->name.length,
                          it->name.text);
            continue;
        }
        for (k = 0; k < j; k++) {
            const struct item *other = it->members[k];
            if (other->kind == ITEM_FN &&
                types_same_name(&other->name, &m->name) &&
                other->qualifier.length > 0 &&
                !types_same_name(&other->qualifier, &m->qualifier) &&
                one_table(t, other, m)) {
                sema_error_at(c, m->name_pos, "`%.*s` declares `%.*s` twice",
                              (int)it->name.length, it->name.text,
                              (int)m->name.length, m->name.text);
            }
        }
    }
}

/* An interface leaves its functions open, and the class that
   implements it fills them. The chain of the interface counts, because
   an interface may inherit another abstract class. */
static void require_filled_interfaces(struct checker *c,
                                      const struct item *it,
                                      const struct type *t)
{
    size_t j;

    for (j = 0; j < t->field_count && !it->is_abstract; j++) {
        const struct type *iface;
        if (t->fields[j].form != FIELD_IMPL) {
            continue;
        }
        for (iface = t->fields[j].type; iface != NULL;
             iface = sema_inherited(iface)) {
            size_t k;
            for (k = 0; k < iface->member_count; k++) {
                const struct item *a = iface->members[k];
                const struct item *filled;
                if (a->kind != ITEM_FN || a->contract != FN_ABSTRACT) {
                    continue;
                }
                filled = types_interface_member(t, t->fields[j].type,
                                                &a->name);
                /* A plain function that matches it has the message of
                   check_contracts, which names the missing `concrete`. */
                if (filled != NULL && filled->contract == FN_PLAIN) {
                    continue;
                }
                if (filled == NULL || filled->contract != FN_CONCRETE) {
                    sema_error_at(c, it->name_pos, "`%.*s` lacks `concrete "
                                  "fn %.*s` of `%s`", (int)it->name.length,
                                  it->name.text, (int)a->name.length,
                                  a->name.text, sema_tn(iface));
                }
            }
        }
    }
}

/* The type nested directly in cls that t names, or NULL. t may reach
   it through a pointer, an array, a slice, a channel, a Job, a tuple or
   a function type. A type nested deeper has no name in the body of
   cls. */
static const struct type *names_nested(const struct type *t,
                                       const struct item *cls)
{
    const struct type *found;
    size_t i;

    if (t == NULL) {
        return NULL;
    }
    for (i = 0; i < cls->nested_count; i++) {
        if (cls->nested[i]->symbol != NULL &&
            cls->nested[i]->symbol->type == t) {
            return t;
        }
    }
    switch (t->kind) {
    case TYPE_POINTER:
    case TYPE_ARRAY:
    case TYPE_SLICE:
        return names_nested(t->element, cls);
    case TYPE_FN:
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if ((found = names_nested(t->params[i], cls)) != NULL) {
                return found;
            }
        }
        return names_nested(t->result, cls);
    case TYPE_STRUCT:
        /* A channel keeps its element and a Job its result. */
        if ((found = names_nested(t->element, cls)) != NULL) {
            return found;
        }
        return names_nested(t->result, cls);
    default:
        return NULL;
    }
}

static const char *level_word(enum visibility vis)
{
    return vis == VIS_PROTECTED ? "protected" : "public";
}

/* DESIGN: a type nested in a class is private to it, so code outside
   can neither create one nor receive one. A signature that code outside
   the class reaches therefore names none of them: a `pub` or `protected`
   function or field, a `pub` constant, and a `construct` that takes
   arguments, which `T(args)` calls from outside and which C reaches as
   `anti_<Class>_construct`. */
static void refuse_nested_in_signatures(struct checker *c,
                                        const struct item *it,
                                        const struct type *t)
{
    const struct type *found;
    size_t i;

    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        if (f->form != FIELD_PLAIN || f->vis == VIS_PRIVATE ||
            (found = names_nested(f->type, it)) == NULL) {
            continue;
        }
        sema_error_at(c, f->pos, "the %s field `%.*s` of `%.*s` names "
                      "`%s`, which is private to `%.*s`",
                      level_word(f->vis), (int)f->name.length, f->name.text,
                      (int)it->name.length, it->name.text, sema_tn(found),
                      (int)it->name.length, it->name.text);
    }
    for (i = 0; i < it->member_count; i++) {
        const struct item *m = it->members[i];
        const struct type *mt = NULL;
        bool made = m->kind == ITEM_FN && m->has_self &&
                    m->param_count > 0 && sema_name_is(&m->name, "construct");
        if (m->symbol == NULL || (m->vis == VIS_PRIVATE && !made)) {
            continue;
        }
        if (m->kind == ITEM_FN) {
            mt = m->symbol->type;
        } else if (m->type != NULL) {
            struct context quiet;
            sema_enter_quiet(c, &quiet);
            mt = sema_resolve_type(c, m->type);
            sema_leave(c, &quiet);
        }
        if ((found = names_nested(mt, it)) == NULL) {
            continue;
        }
        sema_error_at(c, m->name_pos, "the %s %s `%.*s` of `%.*s` names "
                      "`%s`, which is private to `%.*s`",
                      made ? "public" : level_word(m->vis),
                      m->kind == ITEM_FN ? "function" : "constant",
                      (int)m->name.length, m->name.text,
                      (int)it->name.length, it->name.text, sema_tn(found),
                      (int)it->name.length, it->name.text);
    }
}

/* The checks of every type with fields: its interfaces, its abstract
   fields, then its contracts and the functions of its body. */
/* DESIGN: an abstract class has no complete value. It stands as a base,
   as an interface and behind a pointer, and no value of it is held in
   place: a parameter, a result, the element of a slice, an array or a
   `?T`, a part of a tuple and a type argument, by "Inheritance" in
   docs/anti-object-model.md and T078 of docs/audit/tests-findings.md. A
   plain field, a local, a literal and `alloc` have a refusal of their
   own, which names what needs the value. held is false for the type a
   pointer points at and for a field as a whole. */
static bool abstract_value(const struct type *t)
{
    return t != NULL && t->kind == TYPE_CLASS && t->has_abstract;
}

static void refuse_abstract_part(struct checker *c, const struct type_expr *x,
                                 bool held)
{
    const struct type *element;
    size_t i;

    if (x == NULL) {
        return;
    }
    element = x->element != NULL ? x->element->type : NULL;
    switch (x->kind) {
    case TYPEX_NAMED:
        if (held && abstract_value(x->type)) {
            sema_error_at(c, x->pos, "`%s` is abstract and has no complete "
                          "value", sema_tn(x->type));
            return;
        }
        for (i = 0; i < x->arg_count; i++) {
            refuse_abstract_part(c, x->args[i], true);
        }
        return;
    case TYPEX_SLICE:
        if (abstract_value(element)) {
            sema_error_at(c, x->pos, "`%s` holds no complete values, use "
                          "`[]*%s`", sema_tn(x->type), sema_tn(element));
            return;
        }
        refuse_abstract_part(c, x->element, true);
        return;
    case TYPEX_ARRAY:
    case TYPEX_OPTIONAL:
    case TYPEX_CHAN:
        if (abstract_value(element)) {
            sema_error_at(c, x->pos, "`%s` is abstract and has no complete "
                          "value", sema_tn(element));
            return;
        }
        refuse_abstract_part(c, x->element, true);
        return;
    case TYPEX_POINTER:
        refuse_abstract_part(c, x->element, false);
        return;
    case TYPEX_TUPLE:
    case TYPEX_FN:
        for (i = 0; i < x->param_count; i++) {
            refuse_abstract_part(c, x->params[i], true);
        }
        refuse_abstract_part(c, x->result, true);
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
        refuse_abstract_part(c, it->params[j].type, true);
    }
    refuse_abstract_part(c, it->result, true);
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
            refuse_abstract_part(c, it->params[j].type, false);
        }
        for (j = 0; j < it->member_count; j++) {
            if (it->members[j]->kind == ITEM_FN) {
                refuse_abstract_signature(c, it->members[j]);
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
        struct type *t = it->symbol != NULL && it->kind != ITEM_TYPE
                             ? it->symbol->type
                             : NULL;
        if (types_has_fields(t)) {
            check_implements(c, it, t);
        }
    }
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct type *t = it->symbol != NULL && it->kind != ITEM_TYPE
                             ? it->symbol->type
                             : NULL;
        if (types_has_fields(t)) {
            refuse_abstract_fields(c, t);
        }
    }
    check_free_operators(c);
    refuse_abstract_values(c);
    for (i = 0; i < module->item_count; i++) {
        struct item *it = module->items[i];
        struct type *t = it->symbol != NULL && it->kind != ITEM_TYPE
                             ? it->symbol->type
                             : NULL;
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
        require_equals_and_hash(c, it, t);
        require_filled_chain(c, it, t);
        check_operator_names(c, it, t);
        check_one_construct(c, it);
        check_qualifiers(c, it, t);
        require_filled_interfaces(c, it, t);
        if (it->kind == ITEM_CLASS && it->nested_count > 0) {
            struct context outer;
            sema_enter_within(c, it, &outer);
            refuse_nested_in_signatures(c, it, t);
            sema_leave(c, &outer);
        }
    }
}

/* DESIGN: anti.lang.Object declares seven public functions whose bodies
   live in the runtime, and nine hooks with empty bodies after them.
   Every class inherits all sixteen, so they take the first entries of
   every table. A class replaces one with a concrete function of the same
   name. The order of the nine is `enum anti_hook` of src/rt/object.h, and
   the unit test records_hook_entries pins the two together. */
const struct root_fn sema_root_fns[SEMA_ROOT_COUNT] = {
    {ROOT_TYPE_NAME, 0, TYPE_STR, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_TO_TEXT, 0, TYPE_STR, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_EQUALS, 1, TYPE_BOOL, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_HASH, 0, TYPE_U64, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_SERIALIZE, 1, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_DESTRUCT, 0, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_COPY, 1, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_CREATED, 0, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_DESTROYED, 0, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_COPIED, 1, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_DISPATCHED, 0, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_JOINED, 0, TYPE_VOID, {ROOT_P_OBJECT, ROOT_P_OBJECT}},
    {ROOT_ENTER, 1, TYPE_VOID, {ROOT_P_STR, ROOT_P_OBJECT}},
    {ROOT_LEAVE, 1, TYPE_VOID, {ROOT_P_STR, ROOT_P_OBJECT}},
    {ROOT_FAILED, 2, TYPE_VOID, {ROOT_P_STR, ROOT_P_ERROR}},
    {ROOT_CHANGED, 1, TYPE_VOID, {ROOT_P_FIELD, ROOT_P_OBJECT}}
};

/* The parameters of the member m, `self` among them. The out pointer of
   a `may fail` function is no parameter of the declaration. */
static size_t member_params(const struct item *m)
{
    return m->symbol != NULL && m->symbol->type != NULL
               ? m->symbol->type->param_count
               : (size_t)m->param_count + (m->has_self ? 1 : 0);
}

/* Fill the entry of name and params, or add one after the count entries
   of out. Returns the new count. */
static size_t table_add(struct table_entry *out, size_t count,
                        struct name name, size_t params,
                        const struct item *m, const char *runtime)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (types_same_name(&out[i].name, &name) && out[i].params == params) {
            out[i].fn = m;
            return count;
        }
    }
    out[count].name = name;
    out[count].params = params;
    out[count].fn = m;
    out[count].runtime = runtime;
    return count + 1;
}

size_t sema_table_bound(const struct type *t)
{
    size_t bound = SEMA_ROOT_COUNT;

    for (; t != NULL; t = t->kind == TYPE_CLASS ? t->base : NULL) {
        bound += t->member_count;
    }
    return bound;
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
    if (t->kind == TYPE_CLASS && t->base == NULL) {
        for (i = 0; i < SEMA_ROOT_COUNT; i++) {
            struct name name;
            name.text = sema_root_fns[i].name;
            name.length = strlen(sema_root_fns[i].name);
            count = table_add(out, count, name, sema_root_fns[i].params + 1,
                              NULL, sema_root_fns[i].name);
        }
    }
    /* DESIGN: `concrete fn I::f` fills the table of I alone, and the
       primary table keeps the inherited entry or a plain body. A body
       qualified by a base fills the primary table. It wins over a plain
       body of the same level, so it is added after it. The rule is
       types_body_table's. A function with type parameters of its own
       stands in no table, since each of its copies is called directly. */
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->pub && m->type_param_count == 0 &&
            types_body_table(t, m) == BODY_PLAIN) {
            count = table_add(out, count, m->name, member_params(m), m, NULL);
        }
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->pub && m->type_param_count == 0 &&
            types_body_table(t, m) == BODY_BASE) {
            count = table_add(out, count, m->name, member_params(m), m, NULL);
        }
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

bool sema_root_hook(const struct name *name)
{
    size_t i;

    for (i = SEMA_ROOT_FIRST_HOOK; i < SEMA_ROOT_COUNT; i++) {
        if (sema_name_is(name, sema_root_fns[i].name)) {
            return true;
        }
    }
    return false;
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

/* DESIGN: a `construct` with arguments makes the object without a
   literal, so it sets every field that has no default. A path that
   succeeds ends at a `return;` or at the closing brace. Each such path
   assigns each such field of the chain, or calls the `construct` of a
   base, which sets the fields from that base up. The checker refuses
   the construct and names the field otherwise. A path that fails leaves
   no object behind and needs nothing. It is definite assignment, as a
   local has it, applied to the fields of self. A loop body may not run,
   so what it assigns counts only inside it. */
/* The paths that leave the body of the `do ... while` the walk is in:
   those that reach its condition, a `continue` among them, and those of
   a `break`. Each holds what every such path set, once one has. */
struct loop_exits {
    bool *turns;
    bool turned;
    bool *breaks;
    bool broke;
};

struct required {
    const struct item *fn;
    const struct type *owner;
    const struct struct_field **fields;
    const struct type **levels;
    size_t count;
    /* The `do ... while` whose body the walk is in, or NULL outside one
       and inside a `while` or a `for`. */
    struct loop_exits *loop;
};

static bool sets_block(struct checker *c, const struct required *r,
                       const struct block *b, bool *set);

static bool sets_stmt(struct checker *c, const struct required *r,
                      const struct stmt *s, bool *set);

/* Report the first field that a path which succeeds at pos leaves
   unset. */
static void require_set(struct checker *c, const struct required *r,
                        const bool *set, struct pos pos)
{
    size_t i;

    for (i = 0; i < r->count && set[i]; i++) {
    }
    if (i < r->count) {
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

/* Mark every field from the class whose `construct` e calls up, when e
   is the call of a base's `construct`. */
static void set_by_base(const struct required *r, const struct expr *e,
                        bool *set)
{
    const struct item *callee;
    const struct type *from;
    const struct type *up;
    size_t i;

    if (e == NULL || e->kind != EXPR_CALL ||
        e->as.call.callee->kind != EXPR_NAME ||
        e->as.call.callee->symbol == NULL) {
        return;
    }
    callee = e->as.call.callee->symbol->item;
    if (callee == NULL || callee == r->fn ||
        !sema_name_is(&callee->name, "construct")) {
        return;
    }
    from = sema_declaring_class(callee);
    for (up = from; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        for (i = 0; i < r->count; i++) {
            if (r->levels[i] == up) {
                set[i] = true;
            }
        }
    }
}

/* The call that carries the handler of a statement: the value itself,
   or the call after a `?.`. */
static const struct expr *handled_call(const struct expr *e)
{
    if (e->kind == EXPR_OPTIONAL) {
        e = e->as.optional.access;
    }
    return e->kind == EXPR_CALL ? e : NULL;
}

/* The handler of a failing call runs on a path of its own. What it
   assigns does not count after the call. */
static void sets_handler(struct checker *c, const struct required *r,
                         const struct handler *h, const bool *set)
{
    bool *copy;

    if (h->kind != HANDLE_BLOCK || h->body == NULL) {
        return;
    }
    copy = arena_alloc(c->arena, r->count + 1);
    memcpy(copy, set, r->count);
    sets_block(c, r, h->body, copy);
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


/* DESIGN: the body of a `do ... while` runs before its condition, so
   what it sets counts after the loop as the definite assignment of a
   local counts it, by item 2 of "Answers of 2026-11-19" in
   docs/decisions.md. The paths of the body that reach the condition
   leave the loop where the condition can be false, and every `break`
   leaves it. What all of them set counts after the loop. A loop that no
   path leaves ends the path, as sema_ends_path reads it. */
static bool sets_do(struct checker *c, const struct required *r,
                    const struct stmt *s, bool *set)
{
    const struct expr *cond = s->as.loop.cond;
    bool forever = cond->kind == EXPR_BOOL && cond->as.boolean;
    bool *copy = arena_alloc(c->arena, r->count + 1);
    bool *out = arena_alloc(c->arena, r->count + 1);
    struct loop_exits exits;
    struct required inner = *r;
    bool any = false;

    exits.turns = arena_alloc(c->arena, r->count + 1);
    exits.turned = false;
    exits.breaks = arena_alloc(c->arena, r->count + 1);
    exits.broke = false;
    inner.loop = &exits;
    memcpy(copy, set, r->count);
    if (sets_block(c, &inner, s->as.loop.body, copy)) {
        meet(r, exits.turns, copy, &exits.turned);
    }
    if (!forever && exits.turned) {
        meet(r, out, exits.turns, &any);
    }
    if (exits.broke) {
        meet(r, out, exits.breaks, &any);
    }
    if (!any) {
        return false;
    }
    memcpy(set, out, r->count);
    return true;
}

static bool sets_stmt(struct checker *c, const struct required *r,
                      const struct stmt *s, bool *set)
{
    bool *copy = arena_alloc(c->arena, r->count + 1);
    bool *out = arena_alloc(c->arena, r->count + 1);
    struct required inner;
    bool any = false;
    size_t i;

    switch (s->kind) {
    case STMT_ASSIGN:
        if (s->as.assign.op == TOKEN_ASSIGN) {
            set_target(r, s->as.assign.target, set);
        }
        return true;
    case STMT_EXPR:
        set_by_base(r, s->as.expr, set);
        if (handled_call(s->as.expr) != NULL) {
            sets_handler(c, r, &handled_call(s->as.expr)->as.call.handler,
                         set);
        }
        /* A call of a function that returns `never` ends the path. */
        return !sema_calls_never(s);
    case STMT_LET:
        if (s->as.let.value != NULL && handled_call(s->as.let.value) != NULL) {
            sets_handler(c, r, &handled_call(s->as.let.value)->as.call.handler,
                         set);
        }
        return true;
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
    /* An arm that ends in `fallthrough;` goes on into the next arm and
       not past the switch. The next arm starts from what the switch
       started from, since its test reaches it with that much set. */
    case STMT_SWITCH:
        for (i = 0; i < s->as.switch_stmt.count; i++) {
            const struct stmt *body = s->as.switch_stmt.arms[i].body;
            memcpy(copy, set, r->count);
            if (sets_stmt(c, r, body, copy) &&
                sema_arm_fallthrough(body) == NULL) {
                meet(r, out, copy, &any);
            }
        }
        memcpy(copy, set, r->count);
        if (s->as.switch_stmt.otherwise == NULL) {
            if (!sema_switch_runs_an_arm(s)) {
                meet(r, out, copy, &any);
            }
        } else if (sets_stmt(c, r, s->as.switch_stmt.otherwise, copy) &&
                   sema_arm_fallthrough(s->as.switch_stmt.otherwise) ==
                       NULL) {
            meet(r, out, copy, &any);
        }
        break;
    /* `catch fatal` ends the program, so its handler is no path that
       goes on, as `try_ends` of sema_stmt.c reads it. T286 of
       docs/audit/tests-findings.md. */
    case STMT_TRY:
        memcpy(copy, set, r->count);
        if (sets_block(c, r, s->as.try_block.body, copy)) {
            meet(r, out, copy, &any);
        }
        memcpy(copy, set, r->count);
        if (s->as.try_block.handler.kind == HANDLE_FATAL) {
            break;
        }
        if (s->as.try_block.handler.kind != HANDLE_BLOCK ||
            sets_block(c, r, s->as.try_block.handler.body, copy)) {
            meet(r, out, copy, &any);
        }
        break;
    /* A loop that ends the path, a `while true` without a `break` of its
       own or a `do` whose body ends it, goes on to no statement after
       it, by R003 of "Rules of 2026-10-13". T287 of
       docs/audit/tests-findings.md. */
    case STMT_WHILE:
        inner = *r;
        inner.loop = NULL;
        memcpy(copy, set, r->count);
        sets_block(c, &inner, s->as.loop.body, copy);
        return !sema_ends_path(s);
    case STMT_DO_WHILE:
        return sets_do(c, r, s, set);
    case STMT_FOR:
        inner = *r;
        inner.loop = NULL;
        memcpy(copy, set, r->count);
        sets_block(c, &inner, s->as.for_loop.body, copy);
        return true;
    case STMT_BLOCK:
        return sets_block(c, r, s->as.block, set);
    case STMT_SYNC:
        return sets_block(c, r, s->as.sync.body, set);
    /* One arm of a `select` runs, and any of them may. */
    case STMT_SELECT:
        for (i = 0; i < s->as.select.count; i++) {
            memcpy(copy, set, r->count);
            if (sets_stmt(c, r, s->as.select.arms[i].body, copy)) {
                meet(r, out, copy, &any);
            }
        }
        break;
    case STMT_RETURN:
        if (s->as.return_value == NULL) {
            require_set(c, r, set, s->pos);
        }
        return false;
    case STMT_BREAK:
        if (r->loop != NULL) {
            meet(r, r->loop->breaks, set, &r->loop->broke);
        }
        return false;
    case STMT_CONTINUE:
        if (r->loop != NULL) {
            meet(r, r->loop->turns, set, &r->loop->turned);
        }
        return false;
    case STMT_FAIL:
    case STMT_YIELD:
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

void sema_check_construct_sets(struct checker *c, const struct item *it)
{
    const struct type *owner = sema_declaring_class(it);
    const struct type *up;
    struct required r;
    bool *set;
    size_t n = 0;
    size_t i;

    if (owner == NULL || owner->kind != TYPE_CLASS || !it->has_self ||
        it->param_count == 0 || !sema_name_is(&it->name, "construct") ||
        it->body == NULL) {
        return;
    }
    for (up = owner; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        n += up->field_count;
    }
    r.fn = it;
    r.owner = owner;
    r.fields = types_alloc_array(c->arena, n + 1, sizeof *r.fields);
    r.levels = types_alloc_array(c->arena, n + 1, sizeof *r.levels);
    r.count = 0;
    r.loop = NULL;
    for (up = owner; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if ((f->form != FIELD_PLAIN && f->form != FIELD_USE) ||
                types_field_is_unit_break(f) || f->value != NULL ||
                f->constant != NULL || sema_field_takes_literal(f)) {
                continue;
            }
            r.fields[r.count] = f;
            r.levels[r.count++] = up;
        }
    }
    if (r.count == 0) {
        return;
    }
    set = arena_alloc(c->arena, r.count + 1);
    if (sets_block(c, &r, it->body, set)) {
        require_set(c, &r, set, it->body->end);
    }
}
