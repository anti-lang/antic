/* The types that `json.write` and `json.read` refuse, by `J-4` of
   docs/v2-spec.md. The checker refuses a call for what the type itself
   reaches. The shape of a type carries its own reason, so the pass over the
   whole program refuses one that stands below the type of a field. */

#include <stdarg.h>
#include <string.h>

#include "../rt/shape.h"
#include "sema_checker.h"

/* The last words of the messages about a pointer. */
#define OR_CUSTOM "or implement `json.Custom`"

/* The last words of the messages about the root. */
#define ANY_CLASS "which may hold any class of the library, write a base " \
                  "class of the program instead"

/* The level of t that implements `json.Custom`, from t up, or NULL. *form
   receives the interface. */
static const struct type *custom_level(const struct type *t,
                                       const struct type **form)
{
    const struct type *up;
    size_t i;

    if (t->kind != TYPE_CLASS && t->kind != TYPE_STRUCT) {
        return NULL;
    }
    for (up = t; up != NULL; up = up->kind == TYPE_CLASS ? up->base : NULL) {
        for (i = 0; i < up->implement_count; i++) {
            if (sema_is_copy_of(up->implements[i], JSON_MODULE, JSON_CUSTOM)) {
                *form = up->implements[i];
                return up;
            }
        }
    }
    return NULL;
}

const struct type *sema_json_custom(const struct type *t)
{
    const struct type *form = NULL;

    custom_level(t, &form);
    return form;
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

/* The root `Object`, below which every class stands. */
static bool is_root(const struct type *t)
{
    return t->kind == TYPE_CLASS && t->base == NULL;
}

/* Write why a type is refused into out, and give true. */
static bool refuse(struct text *out, const char *format, ...)
    ATTRIBUTE_PRINTF(2, 3);
static bool refuse(struct text *out, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    text_vappendf(out, format, args);
    va_end(args);
    return true;
}

/* Why a value of the type t at place has no text, up to the structs and the
   classes in it, which have reasons of their own. own says how the place is
   `own`. verb is `is`, or `holds` for a part of the value at place. */
static bool value_refusal(const struct type *t, enum anti_own own,
                          const char *place, const char *verb,
                          struct text *out)
{
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        if (own == ANTI_OWN_NONE && !t->nullable) {
            return refuse(out, "%s %s a `%s` without `own`, write `?%s` "
                         OR_CUSTOM, place, verb, sema_tn(t), sema_tn(t));
        }
        /* DESIGN: the pass over the whole program would refuse each of these
           for the first class of the library it finds below the root, which
           the reader of the message never wrote. */
        if (own != ANTI_OWN_NONE && is_root(t->element)) {
            return refuse(out, "%s %s a `%s`, " ANY_CLASS " " OR_CUSTOM,
                         place, verb, sema_tn(t));
        }
        return own != ANTI_OWN_NONE && !is_interface(t) &&
               value_refusal(t->element, ANTI_OWN_NONE, place, "holds", out);
    case TYPE_FN:
        if (!t->nullable) {
            return refuse(out, "%s %s a function, which has no text", place,
                         verb);
        }
        return false;
    case TYPE_SLICE:
        /* The slice would stand in the arena, where no teardown reaches. */
        if (own == ANTI_OWN_NONE && sema_needs_teardown(t->element)) {
            return refuse(out, "%s %s a `%s` without `own`, write `own` before "
                          "it " OR_CUSTOM, place, verb, sema_tn(t));
        }
        return value_refusal(t->element, anti_own_inside(own), place, "holds",
                             out);
    case TYPE_ARRAY:
    case TYPE_OPTIONAL:
        return value_refusal(t->element, ANTI_OWN_NONE, place, "holds", out);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count; i++) {
            if (value_refusal(t->params[i], ANTI_OWN_NONE, place, "holds",
                              out)) {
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
            if (own != ANTI_OWN_ELEMENTS && sema_is_collection(t) &&
                arg->kind == TYPE_POINTER) {
                return refuse(out, "%s %s a `%s` without `own`, write `own` "
                             "before it " OR_CUSTOM, place, verb, sema_tn(t));
            }
            if (value_refusal(arg, anti_own_inside(own), place, "holds", out)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

/* DESIGN: a union is read byte for byte, so a text gives its members any bits.
   An integer and a float take them all. A `bool`, an enum, a `char`, the mark
   of a `?T`, a handle or an address has bits that no program can make, and a
   `switch` or an index would go anywhere from there. So the list is of what may
   stand in a union, and a new kind of type stays out. */
static bool takes_any_bytes(const struct type *t)
{
    size_t i;

    switch (t->kind) {
    case TYPE_ARRAY:
        return takes_any_bytes(t->element);
    case TYPE_TUPLE:
    case TYPE_STRUCT:
        if (types_is_regex(t) || types_is_match(t) ||
            sema_is_copy_of(t, LANG_MODULE, LANG_HANDLE)) {
            return false;
        }
        for (i = 0; i < t->field_count; i++) {
            if (!types_field_is_unit_break(&t->fields[i]) &&
                !takes_any_bytes(t->fields[i].type)) {
                return false;
            }
        }
        return true;
    default:
        return types_is_integer(t) || t->kind == TYPE_F32 ||
               t->kind == TYPE_F64;
    }
}

/* DESIGN: a class or a struct of the library that keeps a bare pointer has the
   count and the room of what stands behind it in fields beside it. JSON has no
   text for the memory, `own` or not, and a text could name any count. The
   object would then read and write past its memory. A pointer to a class or an
   interface stays, since the type behind it decides. */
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
        if (sema_json_field(t, f) && f->type->kind == TYPE_POINTER &&
            f->type->element->kind != TYPE_CLASS &&
            f->type->element->kind != TYPE_INTERFACE) {
            return true;
        }
    }
    return false;
}

/* The `construct` that runs for a new object of the class t, or NULL. A level
   that has one calls that of its base, by `C-10` of docs/v2-spec.md. */
static const struct item *construct_of(const struct type *t)
{
    const struct item *made = NULL;

    for (; made == NULL && t != NULL && t->kind == TYPE_CLASS; t = t->base) {
        made = sema_construct_of(t);
    }
    return made;
}

/* Whether the reader cannot make an object of the class t, with the message.
   The init of a class runs a `construct` without parameters that cannot fail,
   and leaves any other to the caller. */
static bool construct_refusal(const struct type *t, struct text *out)
{
    const struct item *made = t->has_abstract ? NULL : construct_of(t);

    if (made == NULL || (made->param_count == 0 && !made->may_fail)) {
        return false;
    }
    return refuse(out, "`%s` has a `construct` %s, which the reader cannot call",
                  sema_tn(t),
                  made->param_count > 0 ? "with parameters" : "that may fail");
}

/* DESIGN: `read_json` may fail half way and may leave a field alone, and
   nothing tells the reader which ones it set. Each field of a type with a form
   of its own has a default for that reason, those of its bases among them. So
   the object is whole before `read_json` starts, and its `destruct` runs over
   it after a failure as well. A `construct` sets the fields of its level and
   of the levels above it. */
static bool custom_refusal(const struct type *t, struct text *out)
{
    const struct type *form;
    const struct type *level = custom_level(t, &form);
    size_t i;

    /* DESIGN: the form of a collection, an `Atomic` or a `Locked` reads the
       shapes of the type arguments from the shape of its object, and the shape
       of a class below it carries none. That form would leave the fields of
       the class out as well. T1067 of docs/audit/tests-findings.md. */
    if (level != t && sema_json_holds_args(level)) {
        return refuse(out, "`%s` stands below `%s`, whose form in JSON is for "
                      "no class below it, keep the `%s` in a field " OR_CUSTOM,
                      sema_tn(t), sema_tn(level), sema_tn(level));
    }
    if (t->has_abstract) {
        return refuse(out, "`%s` is abstract, and its form of `json.Custom` "
                      "names no class to make", sema_tn(t));
    }
    if (construct_refusal(t, out)) {
        return true;
    }
    for (; t != NULL && sema_construct_of(t) == NULL;
         t = t->kind == TYPE_CLASS ? t->base : NULL) {
        for (i = 0; !t->is_union && i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if (sema_json_field(t, f) && f->value == NULL &&
                f->constant == NULL && !sema_field_takes_literal(f)) {
                return refuse(out, "`%s.%.*s` has no default, which `json.read` "
                             "needs before `read_json` runs", sema_tn(t),
                             (int)f->name.length, f->name.text);
            }
        }
    }
    return false;
}

/* Why the type t has no text or no reader whatever its fields are. */
static bool type_refusal(const struct type *t, struct text *out)
{
    size_t i;

    if (types_is_regex(t) || types_is_match(t)) {
        return refuse(out, "`%s` holds memory of the patterns, which has no "
                     "text", sema_tn(t));
    }
    if (sema_is_copy_of(t, THREAD_MODULE, THREAD_CHANNEL)) {
        return refuse(out, "`%s` holds values in flight between threads",
                     sema_tn(t));
    }
    if (t->kind == TYPE_STRUCT && t->is_union) {
        for (i = 0; i < t->field_count; i++) {
            const struct struct_field *f = &t->fields[i];
            if (!takes_any_bytes(f->type)) {
                return refuse(out, "`%s.%.*s` is a `%s` in a union, whose bytes "
                             "hold integers and floats alone", sema_tn(t),
                             (int)f->name.length, f->name.text,
                             sema_tn(f->type));
            }
        }
        return false;
    }
    if (holds_library_memory(t)) {
        return refuse(out, "`%s` holds memory of the library, which has no "
                     "text", sema_tn(t));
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

static enum anti_own own_of(const struct struct_field *f)
{
    return f->owned ? ANTI_OWN_ELEMENTS : ANTI_OWN_NONE;
}

bool sema_json_refusal(const struct type *t, struct text *out)
{
    size_t i;

    if (sema_json_holds_args(t)) {
        return false;
    }
    if (sema_json_custom(t) != NULL) {
        return custom_refusal(t, out);
    }
    if (type_refusal(t, out) || construct_refusal(t, out)) {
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
        refused = value_refusal(f->type, own_of(f), text_cstr(&place), "is",
                                out);
        text_free(&place);
        if (refused) {
            return true;
        }
    }
    return false;
}

/* The walk of the types that a call reaches. path is the way from its type to
   the value, and the walk ends at the first refusal. whole_type says that the
   refusal is about the type at path, so it names no field that leads there. */
struct json_walk {
    struct ptr_set seen;
    struct text path;
    struct text refusal;
    bool whole_type;
};

static bool walk_type(struct json_walk *w, const struct type *t);

/* Take the end of the path past length away. */
static void cut(struct text *path, size_t length)
{
    path->length = length;
    path->data[length] = 0;
}

/* The types of the value t, whose place path names. */
static bool walk_value(struct json_walk *w, const struct type *t,
                       enum anti_own own)
{
    size_t length = w->path.length;
    bool refused = false;
    size_t i;

    switch (t->kind) {
    case TYPE_POINTER:
        return own != ANTI_OWN_NONE && !is_interface(t) &&
               walk_value(w, t->element, ANTI_OWN_NONE);
    case TYPE_SLICE:
    case TYPE_ARRAY:
        text_append(&w->path, "[]");
        refused = walk_value(w, t->element, t->kind == TYPE_SLICE
                                                ? anti_own_inside(own)
                                                : ANTI_OWN_NONE);
        break;
    case TYPE_OPTIONAL:
        return walk_value(w, t->element, ANTI_OWN_NONE);
    case TYPE_TUPLE:
        for (i = 0; i < t->param_count && !refused; i++) {
            text_appendf(&w->path, ".%zu", i);
            refused = walk_value(w, t->params[i], ANTI_OWN_NONE);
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
            refused = walk_value(w, t->args[i], anti_own_inside(own));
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

    if (!ptr_set_add(&w->seen, t)) {
        return false;
    }
    w->whole_type = sema_json_custom(t) != NULL
                        ? custom_refusal(t, &w->refusal)
                        : type_refusal(t, &w->refusal) ||
                              construct_refusal(t, &w->refusal);
    if (w->whole_type || sema_json_custom(t) != NULL) {
        return w->whole_type;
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
            refused = value_refusal(f->type, own_of(f), text_cstr(&place),
                                    "is", &w->refusal) ||
                      walk_value(w, f->type, own_of(f));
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
    if (is_root(t)) {
        return refuse(&w->refusal, "the value is an `%s`, " ANY_CLASS,
                      sema_tn(t));
    }
    return value_refusal(t, ANTI_OWN_NONE, "the value", "is", &w->refusal) ||
           walk_value(w, t, ANTI_OWN_NONE);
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
        /* A message about a field of the type itself has the whole path in
           the name of the field. */
        dot = strchr(text_cstr(&w.path) + strlen(sema_tn(t->args[0])), '.');
        if (dot != NULL &&
            (w.whole_type || strpbrk(dot + 1, ".[") != NULL)) {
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
