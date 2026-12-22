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

/* Whether a level of the chain of t declares a function named name that
   has an entry in the table and that the module checked may name. A
   function of a contract has an entry at either level, by C-4, and one
   private to another module is no entry a class here fills: the `concrete
   fn` that fills a private abstract function keeps the private level, by
   C-7. */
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
        same_signature(c, m, entry, owner);
        return;
    }
    entry = types_holds_entry(t, m)
                ? chain_entry(sema_inherited(t), &m->name, &owner)
                : NULL;
    /* A private function has no entry and is called
       directly, by "Visibility" in docs/anti-object-model.md, so a
       `concrete fn` of its name replaces nothing, by T188 of
       docs/audit/tests-findings.md. A name that a public function above
       it declares keeps its entry, as `destruct` of `anti.lang.Error`
       keeps the one of `Object`. A static function of the base keeps
       the message of same_signature, which names the `self` it lacks. */
    if (entry != NULL && entry->has_self &&
        !public_in_chain(c, sema_inherited(t), &m->name)) {
        entry = NULL;
    }
    if (entry != NULL && !same_signature(c, m, entry, owner)) {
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
            if (entry != NULL && !same_signature(c, m, entry, owner)) {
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

/* A plain field of an abstract class is refused here, after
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
            refuse_written_level(c, it, t, m, above);
            m->vis = sema_member_visibility(m);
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
                abstract_lifecycle(a)) {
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
        text_append(&right, "(self) -> bool");
    } else if (sema_name_is(&m->name, LANG_HOOK_VALUE)) {
        text_append(&right, "(self) -> T");
    } else if (sema_name_is(&m->name, LANG_HOOK_ITER)) {
        text_append(&right, "(self) -> I");
    } else {
        text_appendf(&right, "(self, o: %s) -> %s", t, t);
    }
    sema_error_at(c, m->name_pos, "`operator fn %.*s` is written `operator "
                  "fn %.*s%s`%s", (int)m->name.length, m->name.text,
                  (int)m->name.length, m->name.text, text_cstr(&right),
                  sema_name_is(&m->name, LANG_HOOK_ITER)
                      ? ", where `I` has `operator fn next` and `operator fn "
                        "value`"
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

/* DESIGN: one `construct` per class, and every alternative is a static
   function with a name of its own. A `construct` without arguments
   cannot fail and returns nothing. */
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
        } else if (m->param_count == 0 && m->result != NULL) {
            sema_error_at(c, m->name_pos, "a `construct` without "
                          "arguments cannot fail and returns nothing");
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

/* The function that t, or a class above it, gives for the function f of
   an interface: the one of its name that the table of t holds, or that a
   struct declares. */
const struct item *sema_implementation(const struct type *t,
                                       const struct item *f)
{
    return types_primary_member(t, &f->name);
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
                !types_same_besides_self(
                    sema_member_type_in(c, g->symbol->type, g->owner, iface),
                    type)) {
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
    size_t i;
    bool same;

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
    if (m == NULL || m->vis != VIS_PUB || !m->has_self ||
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
    same = types_same_besides_self(got, want);
    for (i = 1; same && i < got->param_count; i++) {
        same = owns_param(m->symbol, i) == owns_param(f->symbol, i);
    }
    if (!same) {
        types_signature(&given, got, true);
        sema_error_at(c, m->owner == it ? m->name_pos : pos,
                      "`%s.%.*s` has the signature `%s`, and `%s` declares "
                      "`%s`", sema_tn(t), (int)f->name.length, f->name.text,
                      text_cstr(&given), sema_tn(iface), text_cstr(&wanted));
        text_free(&given);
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
            check_implements(c, it, t);
        }
    }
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
        check_qualifiers(c, it, t);
        check_interfaces(c, it, t);
        require_filled_interfaces(c, it, t);
    }
}

/* DESIGN: anti.lang.Object declares five public functions whose bodies
   live in the runtime. Every class inherits all five, so they take the
   first entries of every table. A class replaces one with a concrete
   function of the same name. The order is `enum anti_entry` of
   src/rt/object.h. */
const struct root_fn sema_root_fns[SEMA_ROOT_COUNT] = {
    {ROOT_TYPE_NAME, 0, TYPE_STR},
    {ROOT_TO_TEXT, 0, TYPE_STR},
    {ROOT_SERIALIZE, 1, TYPE_VOID},
    {ROOT_DESTRUCT, 0, TYPE_VOID},
    {ROOT_COPY, 1, TYPE_VOID}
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
        count = table_add(out, count, name, TABLE_INTERFACE_PARAMS, NULL,
                          NULL);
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
       types_body_table's. */
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->pub &&
            types_body_table(t, m) == BODY_PLAIN) {
            count = table_add(out, count, m->name, member_params(m), m, NULL);
        }
    }
    for (i = 0; i < t->member_count; i++) {
        const struct item *m = t->members[i];
        if (m->kind == ITEM_FN && m->pub &&
            types_body_table(t, m) == BODY_BASE) {
            count = table_add(out, count, m->name, member_params(m), m, NULL);
        }
    }
    for (i = 0; t->kind == TYPE_CLASS && i < t->implement_count; i++) {
        out[count].name = t->implements[i]->name;
        out[count].params = TABLE_INTERFACE_PARAMS;
        out[count].fn = NULL;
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
struct required {
    const struct item *fn;
    const struct type *owner;
    const struct struct_field **fields;
    const struct type **levels;
    size_t count;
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

static bool sets_stmt(struct checker *c, const struct required *r,
                      const struct stmt *s, bool *set)
{
    bool *copy = arena_alloc(c->arena, r->count + 1);
    bool *out = arena_alloc(c->arena, r->count + 1);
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
        if (s->as.expr->kind == EXPR_CALL) {
            sets_handler(c, r, &s->as.expr->as.call.handler, set);
        }
        /* A call of a function that returns `never` ends the path. */
        return !sema_calls_never(s);
    case STMT_LET:
        if (s->as.let.value != NULL && s->as.let.value->kind == EXPR_CALL) {
            sets_handler(c, r, &s->as.let.value->as.call.handler, set);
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
        return !sema_ends_path(s);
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
    for (up = owner; up != NULL && up->kind == TYPE_CLASS; up = up->base) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            if (f->form != FIELD_PLAIN ||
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
