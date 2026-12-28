#ifndef ANTIC_SEMA_H
#define ANTIC_SEMA_H

/* The interface of the checker to the driver, lowering and the C header:
   the symbols, the constants, the interface of a module, sema_check and
   the queries of the later passes. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arena.h"
#include "ast.h"
#include "diagnostic.h"
#include "shared.h"
#include "text.h"
#include "types.h"

enum symbol_kind {
    SYMBOL_LOCAL,
    SYMBOL_PARAM,
    SYMBOL_CONST,
    SYMBOL_FN,
    SYMBOL_EXTERN_FN,
    SYMBOL_STRUCT,
    SYMBOL_MODULE,  /* the name an import declares */
    SYMBOL_GLOBAL   /* a module variable */
};

enum const_kind {
    CONST_INT,
    CONST_FLOAT,
    CONST_BOOL,
    CONST_CHAR,
    CONST_NULL,
    CONST_TEXT,     /* a string or byte string literal */
    CONST_ARRAY,
    CONST_STRUCT,
    CONST_SYMBOLIC, /* an integer or bool computed from size_of */
    CONST_DEFAULT,  /* a field of a class value the literal leaves out */
    /* DESIGN: `[v; n]` of a length that the target or a copy of a generic
       decides holds v once, as its one item. The type of its place gives
       the count, so one value serves every target and every copy, and
       lowering writes it in a loop. The default of a field of a class is
       the one place that makes it. */
    CONST_REPEAT
};

/* The value of a constant, computed at compile time. */
struct const_value {
    enum const_kind kind;
    struct type *type;
    union {
        uint64_t integer;           /* the bits of the value in its type */
        double floating;
        bool boolean;
        uint32_t character;
        struct token_text text;
        struct {
            struct const_value *items;  /* elements, or fields in order */
            size_t count;
        } aggregate;
        const struct symbolic *symbolic;
        /* CONST_NULL: the optionals around the `none` that hold a value.
           `none` of a `??T` has 0, and a `?T` of `none` as the value of a
           `??T` has 1, by T1441 of docs/audit/tests-findings.md. It counts
           from outside, so a type argument in the place of T changes
           nothing. */
        uint32_t holders;
    } as;
};

enum eval_state { EVAL_NONE, EVAL_BUSY, EVAL_DONE };

struct interface;

/* The default of one parameter: a constant, `here`, or neither when the
   parameter has none. */
struct param_default {
    const struct const_value *value;
    bool here;                      /* the position of each call */
};

/* One read on the way into a value: the field at index of the struct or the
   class of, or with of NULL the element at index minus 1 of an array, a slice
   or a tuple. The element 0 is one at an index known at run time alone. */
struct fact_step {
    const struct type *of;
    uint32_t index;
};

/* DESIGN: a longer path gives no fact. Each function that hands a part on adds
   its reads to the path, so the limit bounds a fact, here and in a library
   file. */
enum { FACT_STEPS = 4 };
enum { FACT_ELEMENTS = 1000 };      /* an element from here on is 0 */
enum { FACT_PARAMS = 32 };          /* a function of more has no facts */
enum { FACT_OUTSIDE = 255 };        /* the memory of a module variable */
enum { FACTS_MAX = 64 };            /* of one function */

/* The reads in order. No step is the value itself. */
struct fact_path {
    struct fact_step steps[FACT_STEPS];
    size_t count;
};

/* What every run of a body does with a parameter: what the path from reads of
   it lies at the path in of the result, or with stores set goes to memory that
   the parameter to leads to, or a module variable for FACT_OUTSIDE. With walked
   set it is one of an `operator fn next`: each value that is not `none` holds
   it, and no run writes more than numbers in the iterator or gives its
   address away. */
struct fact {
    uint8_t param;
    bool stores;
    uint8_t to;
    bool inside;                    /* the result is the address of a place in
                                       the object, which lives as long */
    bool walked;
    struct fact_path from;
    struct fact_path in;
};

struct fn_facts {
    struct fact *items;
    size_t count;
};

struct symbol {
    enum symbol_kind kind;
    struct name name;
    struct pos pos;
    struct type *type;
    const struct item *item;        /* a module-level item */
    struct stmt *stmt;              /* a const in a block */
    const struct const_value *value; /* SYMBOL_CONST */
    enum eval_state state;          /* SYMBOL_CONST */
    bool address_taken;             /* SYMBOL_LOCAL, SYMBOL_PARAM */
    /* The address of the variable or of a part of it is a value of the
       program: by `&`, a slice, the `self` of a call or the operand of a
       hook. A capture and the needs of the lowering set address_taken
       alone. */
    bool address_given;
    bool read_only;                 /* the variable of a `for` */
    /* Set for `for x in e`. The variable is a copy of each element of
       e, and this holds the source of e. Empty for every other one. */
    struct name copy_of;
    bool in_pattern;                /* a part of a `for (a, b) in e` */
    /* A part of `for (k, v) in &e` that the value of the iterator gives
       as a copy, with the source of e in copy_of. */
    bool walked_part;
    bool variadic;                  /* SYMBOL_EXTERN_FN */
    bool worker;                    /* SYMBOL_FN written `worker fn` */
    /* The bits of enum types_spelling that the declaration of an item of
       an interface spells, which the library file carries. */
    unsigned spelled;
    /* The types of other modules the same declaration spells with their
       module, which the library file carries as well. */
    const struct type_spelling *quals;
    size_t qual_count;
    bool may_fail;                  /* SYMBOL_FN written `may fail` */
    bool caught;                    /* the error a `catch` binds */
    /* A local that a `let` or a `=` gave an address that a view by `as`
       made, or that was made from one, see sema_value_view. */
    bool holds_view;
    /* The text, the bytes or the pattern of the source that the `let` of a
       local gave it, NULL for any other value. See sema_literal_of. */
    const struct expr *literal;
    /* The array or the slice whose elements the variable of a `for p in &e`
       points at, NULL for any other variable. */
    const struct expr *walks;
    /* A local or a parameter that a closure captures. */
    bool captured;
    /* The name of an `if let` on a `?T` that its block never assigns, so
       a closure in the block reads it narrowed as well. */
    bool steady;
    /* Whether the function of a local or a parameter may change it where
       the checker cannot see it, once changes_known is set. */
    bool changes_known;
    bool changes_unseen;
    /* A check for `none` narrowed it not, for that reason. */
    bool check_lost;
    const struct name *params;      /* a function of an interface */
    /* DESIGN: the defaults of a function's parameters, one per parameter
       the program writes, `self` included, in the order of the type.
       NULL when no parameter has one. They belong to the function and
       not to its type, so a call through a function value passes every
       argument. */
    const struct param_default *defaults;
    size_t default_count;
    /* DESIGN: the `keep` marks of a function, one per parameter the
       program writes, `self` included, in the order of the type. NULL when
       it keeps none. They belong to the function and not to its type, by
       `M-15` of docs/v2-spec.md, so a call through a function value keeps
       nothing. An interface function carries them as any other does, for
       step B10 of v2. A parameter of function type is never among them. */
    const bool *keeps;
    size_t keep_count;
    /* DESIGN: a local or a parameter belongs to the frame of one
       function. An anonymous function that names one of another frame
       captures it. depth counts the blocks around its declaration. */
    const struct item *frame;
    int depth;
    /* An export item, whose function has the C symbol of its name. */
    bool exported;
    struct doc_text doc;            /* the /// text of a pub item */
    const struct interface *home;   /* the library of an imported item */
    uint32_t ir;                    /* set by lowering, see lower.h */
    /* What the body of a function does with its parameters, NULL where nothing
       is known, see struct fn_facts. */
    struct fn_facts *facts;
    /* A class of this module or of a later one may replace the function, so a
       call through a pointer may run another body. */
    bool replaced;
};

/* What other modules see of a module: its imports and its pub items. A
   library file stores it, and an import reads it. */
struct interface {
    struct package package;
    const char *doc;                /* the `//!` text of the module */
    const char *module;
    const char **imports;           /* module names, not aliases */
    size_t import_count;
    struct symbol **items;          /* pub fn, extern fn, struct and const */
    size_t item_count;
    /* Every generic function, struct and class of the module,
       private ones among them, with the checked tree of each body. A
       module that uses one makes its copies from these. */
    struct item **generics;
    size_t generic_count;
    /* Every struct, class, interface and enum of the module that its
       library file declares, private ones among them. An importer reaches
       a private one through a public item, as the base of a class or the
       type of a parameter. */
    struct type **declared;
    size_t declared_count;
    const char **frameworks;        /* of its `link framework` lines */
    size_t framework_count;
};

/* The inputs of one compilation. A name resolves against the module, the
   libraries and the root that types holds. */
struct sema_inputs {
    const char *module_name;        /* the module path */
    const struct interface *const *libraries;   /* every loaded library */
    size_t library_count;
    struct types *types;
    struct arena *arena;
    struct diagnostics *diags;
    bool header;                    /* the build writes a C header, --lib */
};

/* Check one module against the rules of the language: resolve every name,
   give every expression its type and compute every constant. The method
   syntax v.f(args) and qualified names are rewritten into plain names.
   in names the module path, which sema_check needs. Returns true when no
   error occurred. */
bool sema_check(struct module *module, const struct sema_inputs *in);

/* Take the generics out of a checked module. The passes after the
   checker compile what remains. */
void sema_strip_generics(struct module *module, struct arena *arena);

/* Which loops have a `break` of their own, as a caller that walked them
   before knows it. */
struct loop_breaks {
    bool (*breaks)(const void *data, const struct stmt *loop);
    const void *data;
};

/* Whether control never goes on to the statement after s, by the rules
   of the checker for the `else` of a `let`. R003 of "Rules of
   2026-10-13" adds a `switch` whose every arm and `else` end the path
   and a `while true` without a `break` of its own. by says which loops
   have such a `break`. Where it is NULL, a walk of the body finds it. */
bool sema_ends_path(const struct stmt *s, const struct loop_breaks *by);

/* Whether t is a `thread.Atomic` or a `thread.Locked`, whose bytes the
   threads of a program reach at once. */
bool sema_is_shared(const struct type *t);
/* Whether t is a copy of the type name of the module, or the generic
   itself. */
bool sema_is_copy_of(const struct type *t, const char *module,
                     const char *name);

/* Write the default of `T-15` of docs/v2-spec.md for the type t into out,
   and give whether t has one of a single value: a number, a `bool`, a
   `char`, an enum with values, a `str` and `none`. */
bool sema_single_default(const struct type *t, struct const_value *out);

/* Whether the type t has a default of `T-15` of docs/v2-spec.md. A type
   parameter has one when `Default` constrains it. */
bool sema_type_has_default(const struct type *t);

/* Whether a field without a written default takes the one of its type: an
   inline class value whose class a literal may write with no field named,
   and in a copy of a generic class the default of the type argument that
   the field holds. */
bool sema_field_takes_literal(const struct struct_field *f);
/* DESIGN: whether the address e gives, or the address of the place e
   names, comes from a view by `as` or from an address made from an
   integer. Such an address may point at no object of its type, so the
   address of a field reached through it is no `inbounds` address, as
   "Arithmetic, addresses and ranges" in
   docs/work-order-llvm-optimization.md says. An `as` that gives a pointer
   or a slice is a view, a local that ever held one carries holds_view,
   and `&`, a field, an element, a part of a slice and a tuple pass the
   view on. A field read through a view gives memory and no view. */
bool sema_value_view(const struct expr *e);
/* Whether the place e names lies in memory that a view gives: a field or
   an element of a base that is a view or lies in one, `*` of a view, or
   an `as`. A NULL e is no view. */
bool sema_place_view(const struct expr *e);
/* Whether e is `x.hash()` in the form that sema_hash_call gives: the
   default hash, or the hook of a value of a type parameter, which the
   copy pass reads again. The verifier of library files asks it of a
   callee without a type. */
bool sema_is_hash_call(const struct expr *e);
/* Whether a value of type t holds a pointer, by `M-11` of docs/v2-spec.md:
   a pointer, a slice, a `str`, a value of a type parameter, or an aggregate
   with a part that holds one. The fields of a struct count once they are
   declared. */
bool sema_holds_pointer(const struct type *t);
/* The same, but a value of a type parameter counts as none. */
bool sema_holds_own_pointer(const struct type *t);
/* Whether the function sym keeps its parameter at index i of its type,
   `self` included. sym may be NULL, for a call through a value. */
bool sema_keeps(const struct symbol *sym, size_t i);
/* Whether t names a type parameter, itself or in a type it holds. */
bool sema_has_params(const struct type *t);
/* Whether arg holds param and more, so a generic that names a copy of itself
   with it in place of param names ever deeper copies. */
bool sema_grows(const struct type *arg, const struct type *param);

/* A type parameter of the generics among the count items of a library file
   that their checked trees use in a way the file does not name, or NULL. */
const struct type *sema_use_unnamed(struct item *const *items, size_t count);
/* The type parameter that argument i of a copy of the function sym stands
   for: those of the generic type that holds it come first. NULL past the
   last. */
struct type *sema_param_at(const struct symbol *sym, size_t i);

/* Whether sym is a module variable, of this module or of another. */
bool sema_is_module_variable(const struct symbol *sym);
/* Whether fn has a body: here, in the runtime, or in the module whose
   library file declared it. */
bool sema_has_body(const struct item *fn);
/* Whether a value of type t needs a teardown at the end of its block, and
   so owns something. A class value does when its chain declares
   `destruct` or owns memory, and an array of such values does. Lowering
   tears down what this names. */
bool sema_needs_teardown(const struct type *t);
/* Whether t is a copy of `List`, `Map` or `Set` of `anti.collection`, whose
   elements an `own` field deletes. */
bool sema_is_collection(const struct type *t);
/* Whether t declares a `construct` that no run of its own reaches: one
   with parameters or one that may fail. */
bool sema_construct_needs_call(const struct type *t);

/* sema_json.c */
/* The interface `json.Custom` when the struct or the class t implements it, or
   NULL. */
const struct type *sema_json_custom(const struct type *t);
/* Whether t is a copy of a collection, of `Atomic` or of `Locked`, which JSON
   writes as its type arguments. */
bool sema_json_holds_args(const struct type *t);
/* Whether the field f of the level t is a member of the JSON of t. */
bool sema_json_field(const struct type *t, const struct struct_field *f);
/* Whether `J-4` of docs/v2-spec.md refuses the struct or the class t for
   itself or for a field it declares, and the reason into out. Its base and the
   types of its fields have reasons of their own. */
bool sema_json_refusal(const struct type *t, struct text *out);

/* The class of a class value or of the elements of an array of them, or
   NULL for every other type. */
const struct type *sema_class_of_value(const struct type *t);

/* The name a message gives the place e: the name of its field or its
   variable. */
struct name sema_place_name(const struct expr *e);
/* The largest `align(N)` of t and of the parts it holds in place, or 0. */
uint64_t sema_declared_align(const struct type *t);

/* One entry of the primary table of a class, after the descriptor: the
   name and the parameters of the function with `self` among them, and
   the function of the chain that fills it. An entry of the root keeps the
   name of its runtime function in runtime, and fn is NULL until a
   function of the chain declares it. */
/* DESIGN: an entry is keyed by its name and its parameter count. Anti
   has no overloading, so two functions of one name in a chain have one
   signature everywhere but the statics. Two statics of one name and of
   different parameters take two entries. A private function is known in
   its module alone, by `C-4` of docs/v2-spec.md, so a function of its
   name in a class of another module takes an entry of its own and never
   replaces it. Lowering and
   the reader of a library file both take the table from sema_table_of. */
/* DESIGN: a slot for each interface that a level names after `implements`
   follows the functions of that level, by `C-15` of docs/v2-spec.md. It
   holds the table of the class for the interface. A pointer to a base
   then converts to an interface pointer with the table of the class of
   the object, which it reads at one slot in every class of the chain. */
struct table_entry {
    struct name name;
    size_t params;
    const struct item *fn;
    const struct type *level;   /* the class that added the entry */
    const char *runtime;
    const struct type *iface;   /* the interface of its slot, or NULL */
};

/* The parameters of the entry of an interface, which no function has. */
#define TABLE_INTERFACE_PARAMS UINT32_MAX

/* The entries that start the table of a type for an interface, by `C-15`.
   The functions of the interface follow from TABLE_FIRST. */
enum { TABLE_TEARDOWN, TABLE_TYPE, TABLE_FIRST };

/* One function of anti.lang.Object: its name, its parameters besides
   `self` and its result. A parameter is a `*anti.lang.Sink`. */
struct root_fn {
    const char *name;
    size_t params;
    enum type_kind result;
};
/* The three functions of anti.lang.Object in the order of every table.
   sema_declare_root of sema_declare.c builds their items from it, and the
   tables of sema_class.c take their first entries from it. The reader of a
   library file holds a call through such an entry to it. */
#define SEMA_ROOT_COUNT 3
extern const struct root_fn sema_root_fns[SEMA_ROOT_COUNT];

/* The most entries the table of t can hold, which bounds the out array
   of sema_table_of. */
size_t sema_table_bound(const struct type *t);
/* The entries of the primary table of t in order, base first, into out,
   which holds sema_table_bound(t) of them. Returns their count. */
size_t sema_table_of(const struct type *t, struct table_entry *out);
/* The signature of the function of e, which types_signature writes
   without `self`, into out. An entry of the root that no function of the
   chain declares has none, and out stays as it is. The compiler fixes the
   signature of such an entry, and a function that replaces it has the
   same. */
void sema_entry_signature(const struct table_entry *e, struct text *out);
/* Append the name that a record of the entry e carries to out: that of its
   function, or the name of its interface with the path of its module. */
void sema_entry_name(const struct table_entry *e, struct text *out);
/* Append the classes above the class t to out, nearest first and each with
   the path of its module, without the root. An interface has none. */
void sema_chain_name(const struct type *t, struct text *out);
/* The function that the struct or class t, or a class above it, gives for
   the function f of an interface it implements, or NULL. */
const struct item *sema_implementation(const struct type *t,
                                       const struct item *f);

/* Whether the hook of the body of a type has the signature of `C-20` of
   docs/v2-spec.md. */
bool sema_hook_well_formed(const struct item *hook);

/* Whether name is one of the twelve of the hook table, by `C-20` of
   docs/v2-spec.md. */
bool sema_operator_named(const struct name *name);
/* Fill out with the interface of a checked module. The items are new
   symbols whose home is out. */
void sema_interface(const struct module *module, const char *module_name,
                    struct arena *arena, struct interface *out);

/* Whether part writes a value of a type parameter, so that each copy
   makes the call that writes it. */
bool sema_format_open(const struct format_part *part);

#endif
