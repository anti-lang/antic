#ifndef ANTIC_SEMA_CHECKER_H
#define ANTIC_SEMA_CHECKER_H

/* The state of the checker and the functions its files share. sema.c
   holds the helpers every file uses, scopes and lookup, and the
   resolution of types and signatures, and runs the passes over the
   items. sema_declare.c declares the items of a module and checks the
   `link` lines. sema_class.c checks the class model: the tables, the
   contracts and the bodies that fill them, the interfaces, the hooks and
   the operators. sema_chain.c takes chains of declarations apart, and
   sema_const.c evaluates constants. sema_expr.c checks expressions, and
   sema_call.c calls and members. sema_operator.c checks the binary
   operators and finds the `operator fn` functions of a type, and
   sema_thread.c what one thread gives another. sema_stmt.c checks
   statements and function bodies, and sema_changes.c finds where a part of
   one changes a name. sema_closure.c checks the anonymous
   functions and what they capture. sema_value.c holds the value rules:
   what a teardown reaches, and where a class value is made and refused.
   sema_escape.c refuses a reference to a local that would outlive the
   local, and sema_facts.c finds what each body does with its parameters.
   sema_json.c refuses a type that JSON has no text for.
   sema_generic.c checks generics, sema_place.c finds how each uses its
   type parameters, and sema_copies.c compiles their copies. sema_hash.c checks hashing and the default `==`, and
   sema_pattern.c the pattern literals. sema_export.c
   checks what crosses to C and writes the interface of a module.

   DESIGN: every node, type, name and list a function of the checker
   makes lies in the arena of the checker, c->arena, which the pool of
   types c->types allocates from as well. The arena owns it, and
   arena_free frees all of it at once. No function here returns memory
   that its caller frees alone. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arena.h"
#include "attributes.h"
#include "ast.h"
#include "diagnostic.h"
#include "lexer.h"
#include "ptrset.h"
#include "sema.h"
#include "text.h"
#include "types.h"

struct scope_entry {
    struct name name;
    struct symbol *symbol;
};

/* DESIGN: narrowing is per block. A block that a check opened records
   the names the check proved are not `none`. The record dies with the
   block, so after it the name is `?*T` again. An assignment to the name
   puts the declared type back in the record that holds it, wherever that
   block is. The value the check proved is gone. */
struct narrowing {
    struct symbol *symbol;
    struct type *type;
    const struct item *function;    /* the one whose body holds the test */
};

/* DESIGN: the context of the code being checked is where it stands and how it
   is checked. sema_enter makes one current and sema_leave puts the one before
   it back, and nothing else writes it. A switch written by hand saved some
   fields and not others, so a constant first evaluated in a signature
   resolved its names there (S04 of the audit). A constant is
   resolved on its first use, and it is resolved in the context of the
   declaration, which sema_declaration_context gives. That context is never
   quiet, so a probe caches no result a loud check would not, and the
   declaration reports its own errors at its place. */
struct context {
    struct scope *scope;        /* the innermost block, or the module's */
    struct item *function;      /* the function whose body is checked */
    /* The item whose body is checked, whose constants and type
       parameters are named as written. NULL at module level. */
    const struct item *within;
    /* The function whose signature is resolved now, whose type
       parameters its types name. NULL outside a signature. */
    const struct item *signature;
    int quiet;                  /* above 0, errors are not reported */
    bool target_sized;          /* a symbolic array length is allowed */
    /* A function type holds one C function pointer in every place, a
       parameter of it included. The signature of an `extern fn` and of an
       `export fn` and the fields of an exported struct are checked so. */
    bool plain_fns;
};

struct scope {
    struct scope *parent;
    struct scope_entry *entries;
    size_t count;
    size_t capacity;
    struct narrowing *narrowed;
    size_t narrowed_count;
    size_t narrowed_capacity;
    int depth;                  /* the blocks around it, 0 for a module */
    struct context outer;       /* the context sema_leave_scope puts back */
};

/* The handler a `yield` belongs to: the innermost `catch` handler that
   holds it, by R015 of "Rules of 2026-10-13". */
struct handler_state {
    struct type *yields;    /* the type `yield` gives */
    int depth;              /* above 0, a `yield` has a place to go */
    int deferring;          /* the checker's deferring where it began */
    /* The call stands as a statement, which drops the value, so `yield;`
       ends the handler as its end does, by `E-5` of docs/v2-spec.md. */
    bool dropped;
    /* The call gives nothing or a type its place cannot take, which has its
       message. gives is the type of the call and yields that of the place,
       and the value of a `yield` may have either. Both are the error type
       for a call that gives nothing. */
    bool unfit;
    struct type *gives;
};

struct checker {
    /* DESIGN: `escaping-local` reads the facts of the functions that a body
       calls, so it runs once every body of the module is checked, over late.
       After that, a copy of a generic is checked at once. */
    struct item **late;
    size_t late_count;
    size_t late_capacity;
    bool late_done;
    struct types *types;
    struct arena *arena;
    struct diagnostics *diags;
    struct module *module;
    struct name module_name;
    const struct interface *const *libraries;
    size_t library_count;
    bool header;                /* the build writes a C header */
    struct scope module_scope;
    struct symbol *lang;        /* `anti.lang` as a module name, or NULL */
    struct symbol *object;      /* `Object` as an item of it, or NULL */
    struct context ctx;         /* written by sema_enter and sema_leave */
    /* The enums of the module whose values are declared or being
       declared, and those whose values are declared. */
    struct ptr_set enums_started;
    struct ptr_set enums_declared;
    bool enums_ready;           /* every enum of the module has its values */
    /* The types sema_note_type met, for used_types of the module. */
    struct ptr_set used;
    struct type **used_types;
    size_t used_type_count;
    size_t used_type_capacity;
    struct used_value *used_values; /* by sema_note_value */
    size_t used_value_count;
    size_t used_value_capacity;
    int loop_depth;
    /* The enum whose value checked now is enum_value, so a name of a
       later value of it gets a message of its own. */
    const struct item *enum_item;
    size_t enum_value;
    /* The type of each field value of the literal checked next that
       inference checked already, or NULL. sema_check_field_inits takes
       it and clears it. */
    struct type **field_given;
    struct handler_state handler;   /* the handler under check */
    bool saw_construct;         /* the body calls a `construct` */
    bool saw_fail;              /* the body holds a `fail` or a `try` */
    const struct expr *top_call; /* the first statement's call, or NULL */
    /* The call of the expression statement checked now, whose value
       nothing takes, or NULL. */
    const struct expr *discarded;
    /* The value that the call checked last calls `write` on, the one place
       of a `Format` beside an argument, by W-2. */
    const struct expr *format_written;
    /* The expression that stands where a class value is made, see
       sema_place_class. */
    const struct expr *placed;
    /* The value of the `let` checked now, or NULL. A tuple literal there
       leaves a value of an abstract class to the `let`, which names its
       local as `let s = *sp;` does, by Q6 of "Answers of 2026-11-10". */
    const struct expr *let_value;
    int deferring;              /* above 0, a `defer` is checked */
    int deferred_loops;         /* loop_depth where the innermost began */
    int const_depth;            /* constants evaluated inside each other */
    int variable_depth;         /* types of module variables, the same */
    /* The structs, unions and classes of the module whose fields are
       declared or being declared, and those whose fields are declared. */
    struct ptr_set fields_started;
    struct ptr_set fields_declared;
    bool fields_ready;          /* every type of the module has its fields */
    int fields_depth;           /* types declared inside each other */
    /* The constant whose value is being folded, innermost first, which a
       field default that reaches its own fold names as the cycle. */
    const struct symbol *folding;
    /* The callee of the call checked now, which may name a generic
       function without its arguments. */
    const struct expr *callee;
    /* The expression checked now that stands where a function parameter
       may, or a function literal: an argument of a call. An operand of a
       comparison takes the parameter alone. */
    const struct expr *fn_place;
    /* The expression checked now that stands where the result of a call
       cannot: the target of a `=`, the operand of `&` or a function value. */
    const struct expr *no_call;
    /* The copies named before the functions had their types, whose
       constraints are checked once they do. */
    struct pending_check *pending;
    size_t pending_count;
    size_t pending_capacity;
    bool pending_done;
    /* The arguments that wait until the bodies say how each generic uses
       its type parameters, by `G-7`, and whether they do. */
    struct pending_check *placing;
    size_t placing_count;
    size_t placing_capacity;
    bool placing_done;
    /* The type arguments refused so far. A later use of the same copy,
       and a call that takes a value of it, gives no second message, by
       item 4 of "Answers of 2026-11-24" in docs/decisions.md. */
    struct refused_arg *refused_args;
    /* The call of a generic function whose arguments are checked against
       its constraints now, or NULL. */
    const struct expr *meets_call;
    /* The copies being filled, one inside another, and whether a chain
       too deep was refused. */
    int copy_depth;
    size_t copy_count;          /* the copies of generic types made */
    bool copy_refused;
    bool copy_name_refused;         /* a cut copy name was reported */
    bool deep_refused;              /* a type too deep was reported */
    const struct type *copy_root;   /* the generic the chain began with */
    const struct type *copy_cut;    /* a copy in the chain has a cut name */
    /* The place in the module being compiled that asks for the copies made
       now, directly or through other copies. A message on a generic of
       another module stands there, see sema_generic_pos. */
    struct pos copy_at;
    /* The generic whose copy is asking for a deeper copy of it now, or
       NULL, see sema_grows. */
    const struct type *growing_type;
    /* The answers of the question of a default being asked, which
       sema_has_default keeps while its parts ask again: of `==`, then of
       `hash`. */
    struct default_answers *default_answers[2];
    /* The functions and the functions of class bodies have their types,
       so a call in a constant finds its callee. */
    bool fns_typed;
    /* The messages that a trial at the quiet level trial_quiet would have
       given, see yield_mistakes of sema_stmt.c. */
    int trial_quiet;
    size_t trial_mistakes;
    /* The unknown names of the module that have their message. */
    struct unknown_name *unknown;
    size_t unknown_count;
    size_t unknown_capacity;
    bool ok;
};

enum unknown_kind {
    UNKNOWN_MODULE,
    UNKNOWN_TYPE,
    UNKNOWN_IMPORT              /* a refused import would have declared it */
};

/* An unknown name that a message has named. A type counts in one signature or
   body, that of in, and in is NULL for the others. */
struct unknown_name {
    struct name name;
    enum unknown_kind kind;
    const struct item *in;
    bool body;
};

/* Report an unknown module at pos, once in a module. */
void sema_unknown_module(struct checker *c, const struct name *name,
                         struct pos pos);

/* Record a name that a refused import would have declared, whose message
   stands at the import. */
void sema_note_lost(struct checker *c, const struct name *name);

/* Whether a refused import would have declared name. */
bool sema_is_lost(const struct checker *c, const struct name *name);

/* Where a refusal of the copies of a generic stands, whose first type
   parameter or whose name stands at pos. */
struct pos sema_generic_pos(const struct checker *c, struct pos pos);

/* A copy of a generic whose arguments are checked against the
   constraints of type parameter param once every function has its type. */
/* The parameters of a generic and what stands in their place, a type or
   a constant, and the generic type whose copy it is. */
struct generic_map {
    struct types *types;
    const struct type *from;
    struct type *to;
    struct type *const *params;
    struct type **args;
    size_t count;
};

struct pending_check {
    struct type *type;
    const struct type *param;
    const struct type *of;          /* the generic type, NULL for a function */
    struct name generic;
    struct pos pos;
    struct generic_map map;         /* the arguments of the use */
    const struct expr *call;        /* the call of a generic function */
    bool unlocked;                  /* only PARAM_UNLOCKED is judged */
};

/* A type argument that lacked a part of a constraint of the generic
   named generic and had its message. The part is a hook, `Float` or an
   interface. */
struct refused_arg {
    const struct type *type;
    const void *part;
    struct name generic;
    struct refused_arg *next;
};

/* What a call gives the inference of a generic. It holds the type
   arguments written after the callee's name, the expression that wrote
   them and the name as written. It holds the type before the `.` of
   `List<int>.new()` or the type of the receiver. It has one slot per
   argument for the type of each argument checked while inferring. */
struct generic_call {
    struct type_expr *const *written;
    size_t count;
    const struct expr *written_at;
    const struct name *name;
    struct type *owner;
    struct type **prechecked;
};

/* The names one condition proves, as many as it holds, by Q2 of
   "Answers of 2026-11-10" in docs/decisions.md. The list grows on the
   heap, and sema_proved_free gives it back. A zero value is empty. */
struct proved {
    struct symbol **names;
    size_t count;
    size_t capacity;
};

/* Copy the spelling of an operator without its backticks into buffer.
   The longest is `<<=`. */
#define OP_TEXT 16

/* The language hooks of the operator table. `for x in e` calls the
   first two, `e[i]` and `e[i] = v` the next two, and a hashing
   collection `hash`. */
#define LANG_HOOK_ITER "iter"
#define LANG_HOOK_NEXT "next"
#define LANG_HOOK_INDEX "index"
#define LANG_HOOK_SET_INDEX "set_index"
#define LANG_HOOK_HASH "hash"
/* The operators of the table a struct and a class have by default, and
   the one they never have by default. */
#define LANG_HOOK_EQ "eq"
#define LANG_HOOK_LT "lt"

/* The bounds of the copies of generics, in sema_generic.c and
   sema_copies.c: how deep a chain of copies goes, how many copies of
   types and of functions a module names, and how long the name of a copy
   is. */
#define COPY_DEPTH_MAX 64
#define COPY_COUNT_MAX 16384
#define COPY_NAME_MAX 65536

/* sema.c */

/* Note that the module names the type t or uses a value of it. */
void sema_note_type(struct checker *c, struct type *t);
/* Note that the module reads the constant sym, or leaves the parameter
   param out of a call of the function sym. One of its own needs no note. */
void sema_note_value(struct checker *c, const struct symbol *sym,
                     size_t param);

int64_t sema_signed_bits(uint64_t v);
void sema_error_at(struct checker *c, struct pos pos, const char *format,
                   ...)
    ATTRIBUTE_PRINTF(3, 4);
/* A safety check at pos, an error with a name, which nothing silences. It
   leaves c->ok, so the checker goes on as after a warning. */
void sema_check_at(struct checker *c, enum diag_name name, struct pos pos,
                   const char *format, ...)
    ATTRIBUTE_PRINTF(4, 5);
const char *sema_tn(const struct type *t);
struct type *sema_builtin(struct checker *c, enum type_kind kind);
bool sema_is_error(const struct type *t);
bool sema_name_is(const struct name *a, const char *text);
/* A node of kind at pos, in the arena of the checker, which owns it. */
struct expr *sema_new_node(struct checker *c, enum expr_kind kind,
                           struct pos pos);
struct symbol *sema_scope_find_local(const struct scope *s,
                                     const struct name *name);
struct symbol *sema_lookup(const struct checker *c, const struct name *name);
const struct item *sema_within(const struct item *it);
struct symbol *sema_module_find(const struct checker *c,
                                const struct name *name);
const struct interface *sema_find_library(const struct checker *c,
                                          const struct name *module);
struct symbol *sema_library_item(const struct interface *lib,
                                 const struct name *name);
/* The item name of the module lib as the module of c sees it, `Regex` and
   `Match` of `anti.lang` included, or NULL. */
struct symbol *sema_module_item(const struct checker *c,
                                const struct interface *lib,
                                const struct name *name);
bool sema_direct_item(const struct symbol *sym);
/* Put name with its symbol sym into the scope s. */
void sema_scope_put(struct scope *s, const struct name *name,
                    struct symbol *sym);
/* Declare name of kind at pos in the current scope. A name the scope
   holds already is refused with duplicate_message, a format that holds
   exactly one `%.*s`, which takes the name. */
struct symbol *sema_declare(struct checker *c, enum symbol_kind kind,
                            const struct name *name, struct pos pos,
                            const char *duplicate_message);
void sema_warn_catch_shadow(struct checker *c, const struct name *name,
                            struct pos pos);
void sema_enter_scope(struct checker *c, struct scope *s);
void sema_leave_scope(struct checker *c, struct scope *s);
/* The only writers of c->ctx. sema_enter makes next the context and
   keeps the one it replaces in saved, and sema_leave puts saved back. */
void sema_enter(struct checker *c, const struct context *next,
                struct context *saved);
void sema_leave(struct checker *c, const struct context *saved);
/* sema_enter with the context that differs from the current one in the
   one field each names. */
void sema_enter_quiet(struct checker *c, struct context *saved);
void sema_enter_sized(struct checker *c, struct context *saved);
void sema_enter_within(struct checker *c, const struct item *within,
                       struct context *saved);
/* The context of a declaration at module level, or in the body of the
   class within: the module scope, no function and no signature, and
   never quiet. */
struct context sema_declaration_context(struct checker *c,
                                        const struct item *within);
struct type *sema_narrowed_type(const struct checker *c,
                                const struct symbol *sym);
void sema_narrow(struct checker *c, struct symbol *sym, struct type *t);
void sema_set_narrowed(struct checker *c, struct symbol *sym, struct type *t);
void sema_end_narrowing(struct checker *c, const struct symbol *sym);
/* End the narrowing of each name that a loop of body assigns. */
void sema_end_narrowing_in_loop(struct checker *c, const struct block *body);
/* Give the current scope, that of a `defer`, the declared type of each
   name that the statements after it assign. */
void sema_widen_deferred(struct checker *c, const struct block *after);
/* The type `[]element` that stands at pos, or the error type after a
   refusal. */
struct type *sema_slice_of(struct checker *c, struct pos pos,
                           struct type *element);
struct type *sema_array_of(struct checker *c, struct expr *e,
                           struct type *element);
struct type *sema_imported_struct(struct checker *c,
                                  const struct name *module,
                                  const struct name *name, struct pos pos);
struct type *sema_resolve_type(struct checker *c, struct type_expr *t);
/* Refuse at pos the type t where a value has it, when t is an interface.
   Returns whether it did. */
bool sema_refuse_interface_value(struct checker *c, struct pos pos,
                                 const struct type *t);
/* The same for a type that a pointer or the header of a type names, which
   may be an interface. */
struct type *sema_resolve_pointee(struct checker *c, struct type_expr *t);
/* Refuse at pos a type deeper than TYPES_NEST_MAX that was made since the
   last call. A module gets one such message, and none after a refused
   chain of copies. A quiet check leaves the mark to the next one that
   gives messages. generic is the name of the generic whose copy made the
   type, or NULL. Returns whether there was such a type. */
bool sema_refuse_deep(struct checker *c, struct pos pos,
                      const struct name *generic);
struct type *sema_param_form(struct checker *c, struct type *t,
                             struct pos pos);
struct symbol *sema_std_item(struct checker *c, const struct name *module,
                             const struct name *name, bool own);
struct type *sema_error_class(struct checker *c, struct pos pos);
struct type *sema_location_type(struct checker *c);
/* The type of the function item it, fn(params) -> result. */
struct type *sema_function_type(struct checker *c, struct item *it);

/* sema_changes.c */
/* The ways a part of a function gives a name another value. */
struct name_changes {
    bool assigned;              /* by a statement of the part itself */
    bool by_closure;            /* by an anonymous function in it, which
                                   assigns the name or takes its address */
    bool address_taken;
};
/* Add to found the ways b changes sym. b begins in the scope the checker is
   in. */
void sema_name_changes(struct checker *c, const struct symbol *sym,
                       const struct block *b, struct name_changes *found);
/* Whether the function of sym changes it where the checker cannot see, so no
   check narrows it. */
bool sema_changes_unseen(struct symbol *sym);
/* Whether the function of the local sym may give it another value than its
   `let` does, in a statement or where the checker cannot see it. */
bool sema_ever_changes(const struct symbol *sym);

/* sema_declare.c */
bool sema_later_enum_value(struct checker *c, const struct expr *e);

/* The passes of sema_check that declare the items, in the order it runs
   them. */
void sema_declare_root(struct checker *c);
void sema_declare_import(struct checker *c, const struct import *imp);
void sema_declare_items(struct checker *c);
void sema_declare_direct_names(struct checker *c, const struct import *imp);
void sema_resolve_bases(struct checker *c);
/* The interfaces each header names after `implements`. */
void sema_resolve_implements(struct checker *c);
void sema_declare_enums(struct checker *c);
bool sema_enum_values_ready(struct checker *c, const struct type *t,
                            struct pos use);
void sema_declare_body_constants(struct checker *c);
/* Mark every struct, union and class of the module as one without its
   fields, before anything can ask for them. */
void sema_open_fields(struct checker *c);
void sema_declare_all_fields(struct checker *c);
/* Whether the fields of t can be read at use, which declares them where
   they are not yet. */
bool sema_fields_ready(struct checker *c, const struct type *t,
                       struct pos use);
/* Check and fold the default of field j of the struct, union or class it,
   once, and whether it has a constant. */
bool sema_field_default(struct checker *c, struct item *it, size_t j);
void sema_declare_function_types(struct checker *c);
void sema_declare_all_members(struct checker *c);
void sema_check_signatures(struct checker *c);
/* The check of the names of the `link framework` lines of a module, which
   check_boundary of sema.c runs. */
void sema_check_frameworks(struct checker *c, const struct link_name *names,
                           size_t count);
void sema_check_nesting(struct checker *c, struct type *t, struct pos pos);
/* sema_expr.c */
bool sema_is_place(const struct expr *e);
const struct expr *sema_literal_of(const struct expr *e);
/* Whether e is bytes of the source that are not empty. */
bool sema_is_constant_bytes(const struct expr *e);
/* Refuse value, which goes to an `own` place, where it is a literal text or
   the bytes of a literal. True when it reported. */
bool sema_refuse_owned_literal(struct checker *c, const struct expr *value);
/* The same for value, the default of an `own` field, which folded to v. */
bool sema_refuse_owned_default(struct checker *c, const struct expr *value,
                               const struct const_value *v);
/* Report that `&` of operand, or a `for` by pointer over it, finds no memory
   of the program: a constant, or a value that is no place. True when it
   reported. operand is checked. */
bool sema_refuse_no_place(struct checker *c, const struct expr *operand);
/* Refuse the module variable name at pos in the body of a worker. Returns
   whether it refused. */
bool sema_refuse_worker_variable(struct checker *c, struct pos pos,
                                 const struct name *name);
const struct struct_field *sema_bitfield_of(const struct expr *e);
void sema_mark_address_taken(struct expr *e);
/* The same for an address that lowering takes without `&` and that ends with
   the expression: an object that `to_text` writes, and the operand of a
   default `==` or hash that calls the hook of a part. e needs no place of
   its own for it. */
void sema_mark_address_given(struct expr *e);
bool sema_spell(struct text *out, const struct expr *e);
struct type *sema_usable_pointer(struct checker *c, const struct expr *e,
                                 struct type *t);
struct type *sema_whole_optional(struct type *t, struct expr *e);
bool sema_require(struct checker *c, struct expr *e, struct type *got,
                  struct type *expected);
/* The checked call of the hook name on base with count arguments, in the
   arena of the checker, which owns it. */
struct expr *sema_hook_call(struct checker *c, struct expr *base,
                            const char *name, struct expr **args,
                            size_t count);
bool sema_iterate(struct checker *c, struct expr *e, struct type *t,
                  struct iteration *it, struct type **element);
extern const struct name sema_hidden_value;
const char *sema_format_name(const struct expr *e);
/* Whether a value of type t stands in the `{}` of an `f"..."`, by `W-5`
   and `G-4` of docs/v2-spec.md. */
bool sema_meets_text(struct checker *c, const struct type *t);
/* The end of a message about a `?T` where a `T` that meets `Text` belongs, or
   an empty text for any other type. */
const char *sema_optional_advice(struct checker *c, struct type *t);
/* Give the open part of a copy, whose value and names the copy has made,
   the call that writes a value of its type. Returns false after an error. */
bool sema_format_close(struct checker *c, struct format_part *part);
struct type *sema_check_expr(struct checker *c, struct expr *e,
                             struct type *expected);
bool sema_is_untyped(const struct expr *e);
/* Whether e may be the receiver of a function with `self`: a place, a
   literal, the result of a call, or a part of one of these. */
bool sema_is_receiver(const struct expr *e);
/* Refuse e, a value of the type parameter p, as the receiver of the function
   name where it is neither what sema_is_receiver takes nor an operator.
   Returns false after the report. */
bool sema_param_receiver(struct checker *c, const struct expr *e,
                         const struct type *p, const struct name *name);
bool sema_refuse_void(struct checker *c, const struct expr *e,
                      const struct type *got);
void sema_error_may_be_none(struct checker *c, const struct expr *e,
                            const struct type *t);

/* sema_operator.c */

const char *sema_op_text(enum token_kind op, char buffer[OP_TEXT]);
/* Whether m, a member that sema_find_member finds on the type t, is an
   `operator fn`, or a `concrete fn` that replaces one of a base. */
bool sema_is_hook(const struct type *t, const struct item *m);
/* Whether e is `*p`, an object that may be of a class below its static
   type. */
bool sema_reached_by_pointer(const struct expr *e);
/* The hook `text` in the body of the type t or, for a class, of a base of
   it, or NULL. */
const struct item *sema_operator_item(const struct type *t, const char *text);
/* Whether e is an operator that a hook of `C-20` may give: the unary `-`,
   `+ - * /` and the comparisons. */
bool sema_is_operator(const struct expr *e);
/* The same for a `*T`, through the pointer. */
const struct item *sema_hook(const struct type *t, const char *text);
bool sema_is_iterator(const struct type *t);
/* The value of type t that a hidden operand or a value the caller holds
   stands for, `*p`, in the arena of the checker. It is checked already
   and never lowered. */
struct expr *sema_stand_in(struct checker *c, struct pos pos,
                           struct type *t);
struct type *sema_check_binary(struct checker *c, struct expr *e,
                               struct type *expected);

/* sema_call.c */
/* The refusal of the private member name that the class owner
   declares, where the code that names it stands in another module. */
void sema_refuse_hidden(struct checker *c, struct pos pos,
                        const struct name *name, const struct type *owner);

struct type *sema_struct_of(struct type *t);
/* Refuse a value of `Object`, which no program makes, by `C-19`. */
bool sema_refuse_root(struct checker *c, struct pos pos, const struct type *t);
bool sema_refuse_abstract_value(struct checker *c, struct pos pos,
                                const char *what, const struct type *t);

const struct type *sema_inherited(const struct type *t);
const struct type *sema_declaring_class(const struct item *m);
const struct type *sema_checking_class(const struct checker *c);
struct symbol *sema_method_symbol(const struct checker *c,
                                  const struct type *s,
                                  const struct name *name);
struct symbol *sema_error_maker(struct checker *c, struct pos pos,
                                bool format);
void sema_resolve_origin(struct checker *c, struct stmt *s);
struct type *sema_caught_error(struct checker *c, struct type *result);
void sema_refuse_try_on_optional(struct checker *c, struct pos at);
bool sema_in_failing_function(const struct checker *c);
/* The `construct` that the class t itself declares, or NULL. */
struct item *sema_construct_of(const struct type *t);
/* Refuse a value of type t made without a literal when its `construct`,
   or one that a field runs for an argument t was given, is private to
   another module, by C-4. */
bool sema_refuse_hidden_construct(struct checker *c, struct pos pos,
                                  const struct type *t);
/* The same for the fields of the class t and of its bases that inits does
   not name, without the `construct` of t itself. */
bool sema_refuse_hidden_fields(struct checker *c, struct pos pos,
                               const struct type *t,
                               const struct field_init *inits, size_t count);
/* The class whose `construct` a default value of the type argument t would
   run and that the module checked now does not reach, by C-4, or NULL. */
const struct type *sema_hidden_in_argument(const struct checker *c,
                                           const struct type *t);
/* Refuse a literal of the type type_name that leaves out the field f, by
   C-3 where f is an inline class field and by T-6 for any other. */
void sema_refuse_left_out(struct checker *c, struct pos pos,
                          const char *type_name, const struct struct_field *f);
/* Refuse a literal of a class t with a `construct`, by C-9. */
bool sema_refuse_made_by_literal(struct checker *c, struct pos pos,
                                 const struct type *t);
/* Mark the failing call that is the whole value e of a statement, a `let`,
   an `=` or a `return`. */
void sema_place_failing(struct expr *e);
void sema_refuse_escaping_error(struct checker *c, const struct expr *e);
struct type *sema_interface_named(struct checker *c,
                                  const struct name *qualifier,
                                  const struct name *name, struct pos pos);
struct type *sema_check_call(struct checker *c, struct expr *e,
                             struct type *expected);
struct item *sema_find_member(const struct type *t, const struct name *name);
struct type *sema_check_field(struct checker *c, struct expr *e);
size_t sema_chain_fields(const struct type *t, struct struct_field *out);
bool sema_check_field_inits(struct checker *c, struct expr *e,
                            const struct struct_field *fields,
                            size_t field_count, const char *literal_name,
                            bool skip_missing);

bool sema_field_is_open(const struct struct_field *f);
/* The first field of the class t that the count inits of a literal leave
   out and that has no default, or NULL. A copy checks the literals of its
   generic with it, since the generic left the fields of a type parameter
   open. */
const struct struct_field *sema_missing_field(const struct type *t,
                                              const struct field_init *inits,
                                              size_t count);

/* sema_thread.c */
/* Check the declaration of the `worker fn` it against `K-2`: no type
   parameter, no `may fail`, and sendable parameters and result. */
void sema_check_worker(struct checker *c, const struct item *it);
/* Check the call e of the function sym of `anti.thread`, whose arguments
   have their types and whose copy is known. It refuses an argument of
   `start` that is not sendable, a worker of `start` or `parallel` without a
   result and a constant size of `parallel` below 1.
   Any other call passes. It marks a call of `parallel` and of `with` of a
   lock, which a dev build checks as it calls them. */
bool sema_thread_call(struct checker *c, struct expr *e,
                      const struct symbol *sym);
/* The same for the type arguments args of `start` and `parallel` alone. work
   and value are the positions of the worker and of the argument of
   `start`. A copy of a generic function checks its calls with it. */
bool sema_thread_copy(struct checker *c, const struct symbol *sym,
                      struct type *const *args, struct pos work,
                      struct pos value);
/* Whether generic takes the type argument t as far as `anti.thread` says:
   `Atomic` an integer type and `Channel` a sendable one. Every other
   generic takes any. */
bool sema_thread_takes(const struct type *generic, const struct type *t);
void sema_refuse_thread_argument(struct checker *c, struct pos pos,
                                 const struct type *generic,
                                 const struct type *t);
/* Refuse the copy that t is, points at or holds as its element, when
   `anti.thread` does not take its argument, and give whether it did. */
bool sema_refuse_thread_copy(struct checker *c, struct pos pos,
                             const struct type *t);

/* sema_json.c */
/* Refuse the copy t of the `Place` of `anti.json`, which each call of
   `json.write` and `json.read` makes, when `J-4` refuses its argument, and give
   whether it did. */
bool sema_refuse_json_copy(struct checker *c, struct pos pos,
                           const struct type *t);

/* sema_class.c */
/* The level of the member m. A `concrete fn` takes that of the function
   it replaces, by C-7. */
enum visibility sema_member_visibility(const struct item *m);
/* Whether a is b or a class below b, so a pointer to a converts to a
   pointer to b without a check. */
bool sema_descends_from(const struct type *a, const struct type *b);
/* Whether t is a class without a complete value: an abstract one or
   `Object`. */
bool sema_has_no_value(const struct type *t);

/* Check the class model of every type with fields of the module. */
void sema_check_classes(struct checker *c);
/* Refuse a `construct` that can end without setting a field that has no
   default. */
void sema_check_construct_sets(struct checker *c, struct item *it);

/* sema_chain.c */

/* The declarations that one depends on, collected on one stack. */
struct chain_deps {
    struct checker *c;
    struct symbol **items;
    size_t count;
    size_t capacity;
};

/* Add sym to d when it is not resolved yet. */
void sema_chain_add(struct chain_deps *d, struct symbol *sym);
/* Add to d the declarations that the declaration sym names. */
typedef void sema_chain_deps_fn(struct chain_deps *d, struct symbol *sym);
/* Resolve the declaration sym, which is not resolved yet. */
typedef void sema_chain_resolve_fn(struct checker *c, struct symbol *sym);
/* Resolve the declarations root depends on, each after the ones it
   names, when the chain below root is deeper than a few links. The
   caller resolves root. */
void sema_chain_prepare(struct checker *c, struct symbol *root,
                        sema_chain_deps_fn *deps_of,
                        sema_chain_resolve_fn *resolve);

/* sema_const.c */

bool sema_undefined_on_constants(struct checker *c, struct expr *e,
                                 const struct type *result);
/* Report a constant index of the checked base below zero, or past the end of
   a base whose length is a constant. True when it reported. */
bool sema_index_outside(struct checker *c, struct expr *base,
                        struct expr *index);
/* The same for the two bounds of the part base[low..high], which also start
   at or below their end. True when it reported. */
bool sema_part_outside(struct checker *c, struct expr *base, struct expr *low,
                       struct expr *high);
/* Report a constant count of `alloc [count]T` below zero. True when it
   reported. */
bool sema_count_below_zero(struct checker *c, struct expr *count);
/* Report a constant value that does not fit the width of the bitfield
   field. True when it reported. */
bool sema_bitfield_constant(struct checker *c, struct expr *value,
                            const struct struct_field *field);
bool sema_eval_const(struct checker *c, struct expr *e,
                     struct const_value *out);
/* Refuse the first call or `??` in e, a constant expression, in the order
   the evaluator meets them. True when it refused. */
bool sema_refuse_runtime_parts(struct checker *c, const struct expr *e);
/* sema_refuse_runtime_parts for a place whose value is a number, which
   refuses a name of a function as well while the functions have no
   types. True when it refused. */
bool sema_refuse_value_parts(struct checker *c, const struct expr *e);
/* Whether e, a constant expression, names a function of the module or of
   the body of a type of the module. */
bool sema_names_function(struct checker *c, const struct expr *e);
/* Refuse e, the default of a field, when it names an `extern fn` or a
   function of the body of a type, or holds a function inside it, which
   a library file cannot carry. True when it refused. */
bool sema_refuse_uncarried_function(struct checker *c, const struct expr *e);
bool sema_const_symbol(struct checker *c, struct symbol *sym,
                       struct pos use);

/* Give the module variable sym its type, once. Returns whether it
   stands. use is the place that names sym, where a type that names its
   own variable is refused. */
bool sema_variable_type(struct checker *c, struct symbol *sym,
                        struct pos use);
/* Check the module variable sym and give it its value, once. */
void sema_module_variable(struct checker *c, struct symbol *sym);

/* sema_stmt.c */
bool sema_refuse_in_deferred(struct checker *c, struct pos pos,
                             const char *word);

void sema_proved_names(const struct expr *cond, bool want_true,
                       struct proved *out);
void sema_proved_free(struct proved *p);
struct type *sema_proved_type(struct checker *c, const struct symbol *sym);
void sema_check_block(struct checker *c, struct block *b);
/* Report that place lies in a read-only variable, that of a `for` or the
   error of a handler, whose copy alone a write through it would change. True
   when it reported. place is checked. */
bool sema_refuse_read_only(struct checker *c, struct pos pos,
                           const struct expr *place);
/* e[i] = v in the statement s, which a copy reads again with the type of
   its argument. Returns false when the base has no hook, and s is then a
   plain assignment. */
bool sema_set_index(struct checker *c, struct stmt *s);
void sema_check_function(struct checker *c, struct item *it);
void sema_check_main(struct checker *c, struct item *it);
void sema_check_test_fn(struct checker *c, struct item *it);
/* Whether the last statement of b returns on every path, the form the
   rule of the missing `return` reads. */
bool sema_block_returns(const struct block *b);
/* Whether s is a call of a function that returns `never`. */
bool sema_calls_never(const struct stmt *s);
/* Whether the `switch` s without `else` runs one of its arms for every
   value, as switch_ends reads it: one on an enum, whose every value the
   checker makes an arm name. T288 and T405 of
   docs/audit/tests-findings.md. */
bool sema_switch_runs_an_arm(const struct stmt *s);
struct type *sema_declared_result(struct checker *c);

/* sema_closure.c */
/* Whether what is checked now reads sym where its frame stands, itself or
   through the function of an `f"..."`. */
bool sema_reads_in_place(const struct checker *c, const struct symbol *sym);
const struct item *sema_named_function(const struct checker *c);
bool sema_checks_as_part_of(const struct checker *c, const char *text,
                            size_t length);
void sema_capture(struct checker *c, struct symbol *sym);
/* sema_check_expr of e, an argument of a call: a function literal and a
   function parameter may stand there. */
struct type *sema_check_fn_place(struct checker *c, struct expr *e,
                                 struct type *expected);
/* The same of an operand, which is a function parameter and no literal. */
struct type *sema_check_fn_operand(struct checker *c, struct expr *e,
                                   struct type *expected);
bool sema_refuse_fn_param(struct checker *c, const struct expr *e,
                          const struct symbol *sym);
bool sema_refuse_c_function(struct checker *c, const struct symbol *callee,
                            const struct expr *arg, const struct type *got,
                            const struct type *param);
struct type *sema_check_anonymous(struct checker *c, struct expr *e,
                                  struct type *expected);

/* sema_value.c */

/* The message of `M-2` of docs/v2-spec.md. */
#define CLASS_COPY "a class value cannot be copied, pass `&x`"
/* Mark e, which is checked next, as the place of a class value. */
void sema_place_class(struct checker *c, const struct expr *e);
/* Refuse value of type t where it copies a class value that stands
   somewhere, a type t of a parameter or a result that is a class value,
   and a type t of a part of what, which holds none. Each returns whether
   it refused. */
bool sema_refuse_class_copy(struct checker *c, const struct expr *value,
                            const struct type *t);
bool sema_refuse_class_value(struct checker *c, struct pos pos,
                             const struct type *t);
bool sema_refuse_class_part(struct checker *c, struct pos pos,
                            const char *what, const struct type *t);

/* sema_place.c */

/* Find how each generic of the module uses its type parameters, by `G-7`
   of docs/v2-spec.md. */
void sema_find_uses(struct checker *c);
/* Note for each type parameter in t that the function in hands a value of t
   out of a lock, by `M-14`. in is empty for the generic function itself. */
void sema_note_unlocked(struct type *t, struct name in);

/* sema_facts.c */

/* A reference to a local that surely outlives it, by the facts of the functions
   that a body calls. */
struct sema_leak {
    const struct expr *at;          /* the argument, or the value of a `=` or a
                                       `return` */
    const struct symbol *local;
    const struct expr *made;        /* what `&` stands before */
    int ends;                       /* the line where the local ends */
    const struct symbol *into;      /* the local of a block around that holds it
                                       then, or NULL */
    const struct symbol *by;        /* the function that stores it, or NULL */
    uint8_t param;                  /* the parameter of by, and the part of it */
    struct fact_path from;
    size_t lent;                    /* where local is NULL, the parameter of the
                                       caller without `keep` that by stores */
    struct sema_leak *next;
};

/* Find the facts of the count functions of items, whose bodies have no error,
   and the leaks of each in the list of its index. */
void sema_find_facts(struct checker *c, struct item *const *items,
                     size_t count, struct sema_leak **leaks);
/* The facts of the function that the call e surely runs, or NULL. */
const struct fn_facts *sema_facts_of(const struct expr *e);

/* sema_escape.c */

/* The safety check `escaping-local` over the body of it, which the
   checker checked, and the leaks of it. It reads nothing when a diagnostic
   from index first on is an error. */
void sema_check_escapes(struct checker *c, const struct item *it,
                        const struct sema_leak *leaks, size_t first);
/* Whether t is a pointer to an `Atomic`, a `Channel` or a `Locked`, which
   leaves a lock once it is read, by `M-14`. */
bool sema_guards_itself(const struct type *t);
/* Whether the place target is an `own` field. */
bool sema_is_own_place(const struct expr *target);

/* sema_generic.c */
/* Whether an argument of the copy t was refused with a message. */
bool sema_argument_refused(const struct checker *c, const struct type *t);
bool sema_generic_open(struct checker *c, const struct expr *e,
                       const struct type *t, struct type *expected);
struct type *sema_infer_literal(struct checker *c, struct expr *e,
                                struct type *t, struct type ***given);
/* The end of a refusal of the hook named hook on type t: what a struct
   or a class without `lt` declares, and "" for any other. */
const char *sema_no_order(const struct type *t, const char *hook);
/* Whether name is a hook whose whole signature `C-20` gives: `eq`, `lt`,
   `hash`, `add`, `sub`, `mul`, `div` or `neg`. */
bool sema_operator_signs(const struct name *name);

struct symbol *sema_type_param_find(const struct checker *c,
                                    const struct name *name);
void sema_declare_generics(struct checker *c);
void sema_resolve_generics(struct checker *c);
void sema_run_pending(struct checker *c);
/* Check the arguments that waited for sema_find_uses. */
void sema_run_placing(struct checker *c);
/* t with the arguments of map in place of its parameters. */
struct type *sema_subst(struct checker *c, struct type *t,
                        const struct generic_map *map);
const struct symbolic *sema_subst_symbolic(struct checker *c,
                                           const struct symbolic *s,
                                           const struct generic_map *map);
/* The constant v with the arguments of map in place. */
const struct const_value *sema_subst_const(struct checker *c,
                                           const struct const_value *v,
                                           const struct generic_map *map);
/* The map of the generic of copy to the arguments of copy. */
struct generic_map sema_copy_map(const struct type *copy);
struct type *sema_copy_in_chain(struct type *t, const struct type *g);
struct name sema_copy_name(struct checker *c, struct text *out, bool *cut);
/* The copy of generic with these arguments, made on its first use. */
struct type *sema_copy_named(struct checker *c, struct type *generic,
                             struct type **args);
void sema_generic_ready(struct checker *c, struct type *generic);
/* Give every filled copy of generic the values of the defaults of its
   fields, once the defaults of generic are evaluated. */
void sema_generic_defaults(struct checker *c, struct type *generic);
struct type *sema_copy_of(struct checker *c, struct type *generic,
                          struct type_expr *const *written, size_t count,
                          struct pos pos);
struct type *sema_member_type(struct checker *c, struct type *fn,
                              const struct type *copy);
struct type *sema_member_type_in(struct checker *c, struct type *fn,
                                 const struct item *owner, struct type *s);
/* Whether t is a type parameter that `Float` constrains, an `f32` or an
   `f64` in every copy. */
bool sema_float_param(const struct type *t);
void sema_refuse_type_args(struct checker *c, const struct expr *e,
                           const struct name *name);
struct type *sema_generic_named(struct checker *c, struct expr *e,
                                struct type *t, const struct name *name,
                                struct type *expected);
struct type *sema_generic_call(struct checker *c, struct expr *e,
                               struct type *fn, const struct symbol *sym,
                               size_t fixed, const struct generic_call *g);
bool sema_param_operator(struct checker *c, struct expr *e,
                         enum token_kind op, const char *hook,
                         struct type *operand);
bool sema_param_iterate(struct checker *c, struct expr *e, struct type *p,
                        struct type **element);
struct type *sema_param_index(struct checker *c, struct expr *e,
                              struct type *p, bool write);
struct type *sema_param_iface(const struct type *p, const struct name *name);
/* Whether the constraints of the parameter p give the hook named hook. */
bool sema_param_has(const struct type *p, const char *hook);
bool sema_param_hash(struct checker *c, struct expr *e, const struct type *p);
/* Report that the generic that declares the parameter p uses the form
   form on it, which the hook hook would give. */
void sema_param_lacks(struct checker *c, struct pos pos, const char *form,
                      const struct type *p, const char *hook);
/* Whether the type t meets the hook named hook, as a constraint asks. */
bool sema_meets_hook(struct checker *c, struct type *t, const char *hook);
void sema_check_generic_item(struct checker *c, const struct item *it);

/* sema_copies.c */

/* Make a compiled copy of every generic the module uses with concrete
   arguments, and add each to the items of the module. */
void sema_compile_copies(struct checker *c);

/* sema_hash.c */

/* Whether the call e, `x.hash()` with x of type t, is the default hash
   of x or the hook of a type parameter. The call then has its type in
   *result. Returns false when `hash` is a function of t, which the call
   of a method reaches. */
bool sema_hash_call(struct checker *c, struct expr *e, struct type *t,
                    struct type **result);
/* Whether a value of type t has the default of hook, `eq` or `hash`. A
   struct, a tuple, an array and a `?T` have it when every part has the
   hook, its own or the default. */
bool sema_has_default(struct checker *c, struct type *t, const char *hook);
/* The first field of the struct or tuple t without hook, or NULL. */
const struct struct_field *sema_default_gap(struct checker *c,
                                            const struct type *t,
                                            const char *hook);
/* Report at pos that t has no default of hook, which form asks for, and
   what is missing. */
void sema_refuse_default(struct checker *c, struct pos pos, const char *form,
                         const struct type *t, const char *hook);
/* Make e, `a == b` or `a != b` on two values of type t, the default
   equality. Returns false when t has none. */
bool sema_equals(struct checker *c, struct expr *e, struct type *t);
/* sema_pattern.c */

/* `Regex` or `Match` of `anti.regex`, which name names in `anti.lang`, or
   NULL for any other name and where the module reads no `anti.regex`. */
struct symbol *sema_regex_type(const struct checker *c,
                               const struct name *name);
/* The type of the pattern literal e, `*Regex`, with the function that
   makes its object as the symbol of e. */
struct type *sema_check_pattern(struct checker *c, struct expr *e);
/* Turn the call e of `group` of a match with a `str` into one of
   `group_named`. Any other call stays. */
void sema_group_call(struct checker *c, struct expr *e,
                     struct generic_call *g);

/* sema_export.c */

void sema_check_extern_fn(struct checker *c, struct item *it);
void sema_check_export(struct checker *c, struct item *it);
void sema_check_c_names(struct checker *c);

#endif
