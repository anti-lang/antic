/* The types that `json.write` and `json.read` refuse, by `J-4` of
   docs/v2-spec.md. The checker refuses a call for what the type itself
   reaches. The shape of a type carries its own reason, so the pass over the
   whole program refuses one that stands below the type of a field. */

#include <string.h>

#include "sema_checker.h"

/* The last words of the messages about a pointer. */
#define OR_CUSTOM "or implement `json." JSON_CUSTOM "`"

const struct type *sema_json_custom(const struct type *t)
{
    const struct type *up;
    size_t i;

    if (t->kind != TYPE_CLASS && t->kind != TYPE_STRUCT) {
        return NULL;
    }
    for (up = t; up != NULL; up = up->kind == TYPE_CLASS ? up->base : NULL) {
        for (i = 0; i < up->implement_count; i++) {
            if (sema_is_copy_of(up->implements[i], JSON_MODULE, JSON_CUSTOM)) {
                return up->implements[i];
            }
        }
    }
    return NULL;
}

bool sema_json_holds_args(const struct type *t)
{
    return t->generic != NULL && t->args != NULL &&
           (sema_is_collection(t) || sema_is_shared(t));
}

static bool is_interface(const struct type *pointer)
{
    return pointer->element->kind == TYPE_INTERFACE;
}

/* Whether an `own` slice or collection deletes an element of the type t. */
static bool deletable(const struct type *t)
{
    return t->kind == TYPE_POINTER || t->kind == TYPE_SLICE ||
           t->kind == TYPE_STR;
}

/* Why a value of the type t at place has no text, up to the structs and the
   classes in it, which have reasons of their own. owned says that the value is
   `own`. verb is `is`, or `holds` for a part of the value at place. */
static bool value_refusal(const struct type *t, bool owned, const char *place,
                          const char *verb, struct text *out)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        if (!owned && !t->nullable) {
            text_appendf(out, "%s %s a `%s` without `own`, write `?%s` "
                         OR_CUSTOM, place, verb, sema_tn(t), sema_tn(t));
            return true;
        }
        return owned && !is_interface(t) &&
               value_refusal(t->element, false, place, "holds", out);
    case TYPE_FN:
        if (!t->nullable) {
            text_appendf(out, "%s %s a function, which has no text", place,
                         verb);
            return true;
        }
        return false;
    case TYPE_SLICE:
        return value_refusal(t->element, owned && deletable(t->element), place,
                             "holds", out);
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return value_refusal(t->element, false, place, "holds", out);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (value_refusal(t->params[i], false, place, "holds", out)) {
                return true;
            }
        }
        return false;
    case TYPE_CLASS:
        if (!sema_json_holds_args(t)) {
            return false;
        }
        for (i = 0; i < t->generic->type_param_count; i++) {
            const struct type *arg = t->args[i];
            if (!owned && sema_is_collection(t) &&
                arg->kind == TYPE_POINTER) {
                text_appendf(out, "%s %s a `%s` without `own`, write `own` "
                             "before it " OR_CUSTOM, place, verb, sema_tn(t));
                return true;
            }
            if (value_refusal(arg, owned && deletable(arg), place, "holds",
                              out)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* Whether a value of the type t holds an address in place. */
static bool holds_address(const struct type *t)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER: case TYPE_FN: case TYPE_SLICE: case TYPE_STR:
    case TYPE_CLASS:
        return true;
    case TYPE_ARRAY: case TYPE_OPTIONAL:
        return holds_address(t->element);
    case TYPE_TUPLE: case TYPE_STRUCT:
        for (i = 0; i < t->field_count; i++) {
            if (holds_address(t->fields[i].type)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* DESIGN: a class or a struct of the library that keeps a bare pointer has the
   count and the room of what stands behind it in fields beside it. JSON has no
   text for the memory, and a text could name any count, so a read would give an
   object that reads past its memory. */
static bool holds_library_memory(const struct type *t)
{
    static const char library[] = "anti.";
    size_t i;

    if (t->module.length < sizeof library - 1 ||
        memcmp(t->module.text, library, sizeof library - 1) != 0) {
        return false;
    }
    for (i = 0; i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        if (sema_json_field(t, f) && !f->owned &&
            f->type->kind == TYPE_POINTER) {
            return true;
        }
    }
    return false;
}

/* The `construct` that runs for a new object of the class t, or NULL. A level
   that has one calls that of its base where the base needs arguments. */
static const struct item *construct_of(const struct type *t)
{
    static const struct name name = {"construct", 9};
    size_t i;

    for (; t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        for (i = 0; i < t->member_count; i++) {
            const struct item *m = t->members[i];
            if (m->kind == ITEM_FN && m->runtime == NULL &&
                types_same_name(&m->name, &name) && m->symbol != NULL) {
                return m;
            }
        }
    }
    return NULL;
}

/* Why the type t has no text or no reader whatever its fields are. */
static bool type_refusal(const struct type *t, struct text *out)
{
    const struct item *made;
    size_t i;

    if (types_is_regex(t) || types_is_match(t)) {
        text_appendf(out, "`%s` holds memory of the patterns, which has no "
                     "text", sema_tn(t));
        return true;
    }
    if (sema_is_copy_of(t, THREAD_MODULE, THREAD_CHANNEL)) {
        text_appendf(out, "`%s` holds values in flight between threads",
                     sema_tn(t));
        return true;
    }
    if (t->kind == TYPE_STRUCT && t->is_union) {
        for (i = 0; i < t->field_count; i++) {
            if (holds_address(t->fields[i].type)) {
                text_appendf(out, "`%s` is a union that holds an address, "
                             "which has no text", sema_tn(t));
                return true;
            }
        }
        return false;
    }
    if (holds_library_memory(t)) {
        text_appendf(out, "`%s` holds memory of the library, which has no "
                     "text", sema_tn(t));
        return true;
    }
    made = t->has_abstract ? NULL : construct_of(t);
    if (made != NULL && made->symbol->type->param_count > 1) {
        text_appendf(out, "`%s` has a `construct` with parameters, which the "
                     "reader cannot call", sema_tn(t));
        return true;
    }
    if (made != NULL && made->may_fail) {
        text_appendf(out, "`%s` has a `construct` that may fail, which the "
                     "reader cannot call", sema_tn(t));
        return true;
    }
    return false;
}

bool sema_json_field(const struct type *t, const struct struct_field *f)
{
    return f->form == FIELD_PLAIN && !types_is_lang_cache(t, f) &&
           !types_field_is_unit_break(f);
}

/* `Type.field` in backquotes, as a message names it. */
static void name_field(struct text *out, const struct type *t,
                       const struct struct_field *f)
{
    text_appendf(out, "`%s.%.*s`", sema_tn(t), (int)f->name.length,
                 f->name.text);
}

bool sema_json_refusal(const struct type *t, struct text *out)
{
    size_t i;

    if (sema_json_holds_args(t) || sema_json_custom(t) != NULL) {
        return false;
    }
    if (type_refusal(t, out)) {
        return true;
    }
    for (i = 0; !t->is_union && i < t->field_count; i++) {
        const struct struct_field *f = &t->fields[i];
        struct text place = {0};
        bool refused;
        if (!sema_json_field(t, f)) {
            continue;
        }
        name_field(&place, t, f);
        refused = value_refusal(f->type, f->owned, text_cstr(&place), "is",
                                out);
        text_free(&place);
        if (refused) {
            return true;
        }
    }
    return false;
}

/* The walk of the types that a call reaches. path is the way from its type to
   the value, and the walk ends at the first refusal. */
struct json_walk {
    struct ptr_set seen;
    struct text path;
    struct text refusal;
};

static bool walk_type(struct json_walk *w, const struct type *t);

/* Take the end of the path past length away. */
static void cut(struct text *path, size_t length)
{
    path->length = length;
    path->data[length] = 0;
}

/* The types of the value t, whose place path names. */
static bool walk_value(struct json_walk *w, const struct type *t, bool owned)
{
    size_t length = w->path.length;
    bool refused = false;
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        return owned && !is_interface(t) &&
               walk_value(w, t->element, false);
    case TYPE_SLICE:
    case TYPE_ARRAY:
        text_append(&w->path, "[]");
        refused = walk_value(w, t->element,
                             owned && t->kind == TYPE_SLICE &&
                                 deletable(t->element));
        break;
    case TYPE_OPTIONAL:
        return walk_value(w, t->element, false);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count && !refused; i++) {
            text_appendf(&w->path, ".%zu", i);
            refused = walk_value(w, t->params[i], false);
            if (!refused) {
                cut(&w->path, length);
            }
        }
        break;
    case TYPE_CLASS:
    case TYPE_STRUCT:
        if (!sema_json_holds_args(t)) {
            return walk_type(w, t);
        }
        if (sema_is_collection(t)) {
            text_append(&w->path, "[]");
        }
        for (i = 0; i < t->generic->type_param_count && !refused; i++) {
            refused = walk_value(w, t->args[i],
                                 owned && deletable(t->args[i]));
        }
        break;
    default:
        return false;
    }
    if (!refused) {
        cut(&w->path, length);
    }
    return refused;
}

/* The struct or the class t, with the levels above it and what their fields
   hold. */
static bool walk_type(struct json_walk *w, const struct type *t)
{
    const struct type *up;
    size_t length = w->path.length;
    size_t i;

    if (sema_json_custom(t) != NULL || !ptr_set_add(&w->seen, t)) {
        return false;
    }
    if (type_refusal(t, &w->refusal)) {
        return true;
    }
    for (up = t; up != NULL && !up->is_union;
         up = up->kind == TYPE_CLASS ? up->base : NULL) {
        for (i = 0; i < up->field_count; i++) {
            const struct struct_field *f = &up->fields[i];
            struct text place = {0};
            bool refused;
            if (!sema_json_field(up, f)) {
                continue;
            }
            text_appendf(&w->path, ".%.*s", (int)f->name.length, f->name.text);
            name_field(&place, up, f);
            refused = value_refusal(f->type, f->owned, text_cstr(&place),
                                    "is", &w->refusal) ||
                      walk_value(w, f->type, f->owned);
            text_free(&place);
            if (refused) {
                return true;
            }
            cut(&w->path, length);
        }
    }
    return false;
}

/* The message about t itself, which stands in no field. */
static bool refuse_top(struct json_walk *w, const struct type *t)
{
    if (t->kind == TYPE_INTERFACE) {
        text_appendf(&w->refusal, "`%s` is an interface, and `$type` names a "
                     "class", sema_tn(t));
        return true;
    }
    return value_refusal(t, false, "the value", "is", &w->refusal) ||
           walk_value(w, t, false);
}

bool sema_refuse_json_copy(struct checker *c, struct pos pos,
                           const struct type *t)
{
    struct json_walk w;
    const char *dot;
    bool refused;

    if (t == NULL || t->kind != TYPE_CLASS || t->generic == NULL ||
        !sema_is_copy_of(t, JSON_MODULE, JSON_PLACE)) {
        return false;
    }
    memset(&w, 0, sizeof w);
    text_appendf(&w.path, "%s", sema_tn(t->args[0]));
    refused = refuse_top(&w, t->args[0]);
    if (refused) {
        /* A field of the type itself has its whole path in its name. */
        dot = strchr(text_cstr(&w.path) + strlen(sema_tn(t->args[0])), '.');
        if (dot != NULL && strpbrk(dot + 1, ".[") != NULL) {
            sema_error_at(c, pos, "%s, at `%s`", text_cstr(&w.refusal),
                          text_cstr(&w.path));
        } else {
            sema_error_at(c, pos, "%s", text_cstr(&w.refusal));
        }
    }
    ptr_set_free(&w.seen);
    text_free(&w.path);
    text_free(&w.refusal);
    return refused;
}
