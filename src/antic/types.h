#ifndef ANTIC_TYPES_H
#define ANTIC_TYPES_H

/* The interface of types.c: the checked types of a compilation, their
   constructors and predicates, and the names of the library modules the
   compiler knows. Every type exists once, so two types are the same type
   exactly when their pointers are equal. Structs are the exception the
   language makes: each declaration is a new type. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arena.h"
#include "ast.h"
#include "shared.h"
#include "text.h"

enum type_kind {
    TYPE_VOID,      /* the result of a function without -> R */
    /* The scalars, from TYPE_BOOL to TYPE_F64, in one range. */
    TYPE_BOOL,
    TYPE_CHAR,
    TYPE_I8,
    TYPE_I16,
    TYPE_I32,
    TYPE_I64,
    TYPE_CLONG,     /* 32 bits on Windows, 64 bits elsewhere */
    TYPE_U8,
    TYPE_U16,
    TYPE_U32,
    TYPE_U64,
    TYPE_CULONG,    /* 32 bits on Windows, 64 bits elsewhere */
    TYPE_CWCHAR,    /* 16 bits on Windows, 32 bits elsewhere, unsigned */
    TYPE_F32,
    TYPE_F64,
    TYPE_STR,
    TYPE_NONE,      /* the type of `none` before a context gives it one */
    TYPE_ERROR,     /* an expression that already produced a diagnostic */
    TYPE_BUILTIN_COUNT,
    TYPE_POINTER = TYPE_BUILTIN_COUNT,
    TYPE_ARRAY,
    TYPE_SLICE,
    TYPE_FN,
    TYPE_STRUCT,
    TYPE_ENUM,      /* a named integer type with its own namespace */
    TYPE_CLASS,     /* a table pointer, a base at offset 0, then fields. */
    /* DESIGN: a tuple is an anonymous struct with C layout. It is a type
       with fields, and every rule of layout, passing and returning is
       the struct's. It carries no module and no name. Two tuples of the
       same elements in the same order are one type, so the elements
       intern it. */
    TYPE_TUPLE,
    /* DESIGN: a type parameter, `T` inside the generic that declares it.
       Each parameter is a type of its own, so two parameters are never
       the same type. It meets the hooks and the interfaces of its
       constraints and nothing else. The passes after the checker never
       see one, since a copy of the generic replaces every parameter. */
    TYPE_PARAM,
    /* DESIGN: `?T` of a value type, a T or `none`. It is a struct of the
       value and one flag byte with C layout, `value` at offset 0 and `has`
       after it, padded to the alignment of T. element is the T. `?*T` and
       `?fn(...)` stay the pointer that may hold `none`, so `?` before a
       pointer or a function type never makes one of these. Every rule of
       layout, passing and returning is the struct's, so the passes after
       the checker see a struct. The checker never gives out its fields: a
       program reads the value after a test proves it is there. */
    TYPE_OPTIONAL,
    /* DESIGN: `interface Drawable { ... }`, functions alone and no value,
       by `C-13` of docs/v2-spec.md. Its functions are members, and a
       generic one has copies as a class has. Only a pointer to it is a
       type of a value: two words, the object and the table that the type
       of the object has for the interface, by `C-15`. */
    TYPE_INTERFACE
};

struct struct_field {
    struct name name;
    struct pos pos;
    struct pos name_pos;            /* the name of a field of a class body */
    struct type *type;
    uint8_t bits;                   /* the width of a bitfield, or 0 */
    struct doc_text doc;            /* the /// text */
    enum field_form form;           /* plain, base, table or impl */
    enum visibility vis;            /* the level the declaration gave it. */
    const struct type *home;        /* the struct or class that declares it */
    bool owned;                     /* `own`: the object frees the memory */
    const struct expr *value;       /* a field default or an enum value */
    /* DESIGN: the value of a field default, which the checker evaluates.
       A library file carries it, so a module that builds a class of
       another module writes the defaults that module declared. */
    const struct const_value *constant;
    /* DESIGN: the checker folds a default once, where the fields of the
       file are declared or where a constant literal that leaves the field
       out meets it first, whichever comes first. 0 is not yet, 1 while the
       fold runs and 2 once it ran. */
    uint8_t default_state;
    uint64_t number;                /* TYPE_ENUM: the value of the name */
};

/* LAYOUT_OPEN marks a type measured in one walk of types_nest that holds
   a copy not filled yet, whose height that walk alone keeps. */
enum layout_state { LAYOUT_NONE, LAYOUT_BUSY, LAYOUT_DONE, LAYOUT_OPEN };

enum symbolic_kind {
    SYMBOLIC_INT,
    SYMBOLIC_SIZE_OF,
    SYMBOLIC_UNARY,
    SYMBOLIC_BINARY,
    SYMBOLIC_CAST
};

/* A constant integer or bool whose value depends on the target, because
   it is computed from size_of. Nodes are interned, so two equal values
   are one pointer. */
struct symbolic {
    enum symbolic_kind kind;
    struct type *type;
    uint64_t value;                 /* SYMBOLIC_INT */
    struct type *of;                /* SYMBOLIC_SIZE_OF */
    enum token_kind op;             /* SYMBOLIC_UNARY, SYMBOLIC_BINARY */
    const struct symbolic *a;       /* the operand of an operation or cast */
    const struct symbolic *b;       /* SYMBOLIC_BINARY */
    struct symbolic *next;          /* the list of interned nodes */
};

/* What a generic does with the values of a type parameter, beside keeping
   them in place, by `G-7` of docs/v2-spec.md. No class is an argument of a
   parameter with PARAM_COPIED. The next two say which form makes a value
   of it, and PARAM_HELD that an inline field holds one. */
enum param_use {
    PARAM_COPIED,
    PARAM_LITERAL,                  /* `alloc T { }` */
    PARAM_CALL,                     /* `alloc T()` */
    PARAM_HELD
};
#define TYPE_PARAM_USE_COUNT 4

struct type {
    enum type_kind kind;
    struct type *element;           /* TYPE_POINTER, TYPE_ARRAY, TYPE_SLICE */
    /* DESIGN: `?*T` is a pointer that may hold `none` and `*T` is one
       that never does. The two are distinct types, so the difference is
       a pointer comparison like every other, and the flag belongs to the
       key that interns them. They have the same layout: nothing is
       emitted for the difference, and the checks are the ones the
       program wrote. */
    bool nullable;                  /* TYPE_POINTER and TYPE_FN: `?*T` */
    uint64_t length;                /* TYPE_ARRAY, 0 when symbolic */
    const struct symbolic *length_of; /* TYPE_ARRAY, a symbolic length */
    struct type **params;           /* TYPE_FN */
    /* DESIGN: a parameter of function type holds two words, the code and
       a context pointer, by `F-5` of docs/v2-spec.md. Its type is the
       function type with context set, so a value of it converts to
       nothing that outlives the call: a field, a module variable, a
       result and a parameter of C hold the one C function pointer. A
       named function converts to it with the context `none`. */
    bool context;                   /* TYPE_FN: the code and a context */
    /* DESIGN: `fn(A) -> R may fail` is a type of its own. It holds the
       ABI form that the checker gives a `may fail` function: `?*Error` as
       the result, and the out pointer last when the type names a result.
       The passes after the checker then see an ordinary signature. Both
       flags belong to the key that interns the type, so
       `fn(A, *R) may fail` and `fn(A) -> R may fail` are two types. */
    bool may_fail;                  /* TYPE_FN: written `may fail` */
    bool has_out;                   /* TYPE_FN, may_fail: the out pointer */
    /* DESIGN: `-> never` is the result of a function that ends the
       program on every path. The type has no values, so the result is
       TYPE_VOID and the flag says that a call does not come back. It
       belongs to the key, so `fn(int) -> never` and `fn(int)` are two
       types. */
    bool never;                     /* TYPE_FN: written `-> never` */
    /* DESIGN: `worker fn(A) -> R` is a type of its own, by `F-5` of
       docs/v2-spec.md. A value of it is always a named worker, so it is
       one word and never has the form of two. A value of the type
       converts to `fn(A) -> R`, since a worker is an ordinary function
       to its caller, and nothing converts the other way. */
    bool worker;                    /* TYPE_FN: written `worker fn` */
    size_t param_count;
    struct type *result;            /* TYPE_FN, TYPE_VOID without a result */
    struct name module;             /* TYPE_STRUCT */
    struct name name;               /* TYPE_STRUCT */
    struct struct_field *fields;    /* TYPE_STRUCT */
    size_t field_count;

    /* The modifiers of a struct or union: union, packed, the N of
       align(N) or 0, and export. */
    bool is_union;
    bool packed;
    uint64_t align;
    bool item_exported;

    /* The object model. A struct or an enum owns the functions and
       constants of its body. */
    struct item **members;
    size_t member_count;
    /* TYPE_STRUCT, TYPE_CLASS: the interfaces its header names after
       `implements`, those of its base left out. */
    struct type **implements;
    size_t implement_count;
    /* The names of the private functions and constants of a body of
       another module, which its library file carries alone, so that a
       use of one is reported as private. */
    struct name *private_names;
    size_t private_name_count;
    struct type *base;              /* TYPE_ENUM: the underlying integer,
                                       TYPE_CLASS: the class it inherits */
    bool has_abstract;              /* TYPE_CLASS: an open function */
    /* DESIGN: a match of a pattern is the struct `Match` of `anti.lang`,
       and a result that may be `none` is its `?Match`, a `?T` as any
       other. A match found with a pattern literal carries the literal, so
       its groups are fields the checker knows. Every such struct is one
       type per literal, and each converts to the plain `Match` of its
       form, since all of them have one layout. */
    const struct expr *pattern;     /* Match: the literal, or NULL */

    /* DESIGN: generics. A generic struct or class holds its
       type parameters. A copy of it names the generic and holds the
       arguments, a type per parameter. Two copies with the same arguments are one type, so the
       copies of a generic form a list on it that the checker searches. A
       copy has the members of its generic, whose signatures name the
       parameters, and the checker puts the arguments in at each use. */
    struct type **type_params;      /* a generic: its TYPE_PARAMs */
    size_t type_param_count;
    struct type *generic;           /* a copy: the generic it copies */
    struct type **args;             /* a copy: its arguments */
    struct type *copies;            /* a generic: its copies */
    struct type *next_copy;
    bool generic_ready;             /* a generic: its fields are known */
    /* A copy whose generic has not given it its fields yet, or a struct,
       union or class of the module before its fields are declared.
       types_nest measures it as empty and keeps no height of a type that
       holds it. A copy is measured when it is filled, and a type of the
       module after every type has its fields. */
    bool unfilled;
    /* TYPE_PARAM: the declaration, the hooks its constraints give and
       the interfaces they name. The hooks hold one bit per entry of the
       hook table. The item is the generic that declares it. */
    const struct type_param *param;
    const struct item *declared_by;
    uint32_t hooks;                 /* and TYPE_PARAM_CLOSED */
    struct type **ifaces;
    size_t iface_count;
    /* TYPE_PARAM: the value a walk of it gives and the value `e[i]`
       reads, each made on its first use. */
    struct type *walked;
    struct type *indexed;
    /* TYPE_PARAM: the parameter whose walk or `e[i]` gives this value,
       NULL for any other parameter. */
    struct type *hook_owner;
    /* TYPE_PARAM: how the generic uses the values of the parameter, by
       `G-7` of docs/v2-spec.md, as TYPE_PARAM_USE_COUNT bits of enum
       param_use. sema_place.c sets them after the bodies are checked, and
       a library file carries them. used_in names the function, or the
       field of a struct, where each use stands. Empty for a use of the
       generic function itself. */
    uint32_t uses;
    struct name used_in[TYPE_PARAM_USE_COUNT];

    /* DESIGN: how many levels of pointers, arrays, slices, function
       types, tuples, `?T` and type arguments the type stands above
       the names in it, 0 for a name. Each constructor sets it from the
       parts, and marks `deep` of the types for one past TYPES_NEST_MAX.
       The checker reads the mark where a program makes a type and
       refuses it there, so a library file never holds a type its reader
       refuses, and no walk over the parts of a type recurses past the
       limit. The limit of the parser is not enough. A function type that
       may fail holds a pointer to its result, two levels for one of the
       source, and a copy of a generic puts its argument inside the types
       of the generic. */
    uint32_t depth;
    /* The walk of types_nest: its state, and the number of levels the
       values of the type nest once it is done. */
    enum layout_state layout;
    uint32_t nest;
    /* A type of another module: the digest of antl_type_digest, or 0
       before it was asked. */
    uint64_t definition;
    struct type *next;              /* the list of derived types */
};

struct types {
    struct arena *arena;
    struct type builtins[TYPE_BUILTIN_COUNT];
    struct type *derived;
    struct symbolic *symbolics;
    struct type *object;            /* anti.lang.Object, the class root */
    struct type *regex;             /* anti.lang.Regex */
    struct type *match;             /* anti.lang.Match without a literal */
    struct type *byte_regex;        /* anti.lang.ByteRegex */
    struct type *byte_match;        /* anti.lang.ByteMatch without one */
    /* A constructor gave a type deeper than TYPES_NEST_MAX since the
       checker last cleared this. */
    bool deep;
};

/* Make types empty, with its built-in types in place, taking every later
   type from arena, which outlives types and frees them. Nothing is
   allocated here. */
void types_init(struct types *types, struct arena *arena);
/* Memory for count items of size bytes each, zeroed, in the pool, which
   frees it. antic stops when the product does not fit in a size_t, as on
   any failed allocation. */
void *types_alloc_array(struct arena *arena, size_t count, size_t size);
/* The one type of the built-in kind, from TYPE_VOID to TYPE_ERROR. kind
   is below TYPE_BUILTIN_COUNT. The type lives in types and is never
   freed apart. */
struct type *types_builtin(struct types *types, enum type_kind kind);
/* `*T`, the pointer that never holds `none`. */
struct type *types_pointer(struct types *types, struct type *element);
/* `?*T`, the pointer that may hold `none`. */
struct type *types_pointer_nullable(struct types *types,
                                    struct type *element);
/* Either of the two, for a caller that carries the answer in a value. */
struct type *types_pointer_of(struct types *types, struct type *element,
                              bool nullable);
/* Whether t is `?*T`, `?fn(...)` or `?T` of a value type. */
bool types_is_nullable(const struct type *t);
/* The same type without `none`: `*T` of a `?*T`, `fn()` of a `?fn()`, T
   of a `?T`. */
struct type *types_without_none(struct types *types, struct type *t);
/* The same type with `none`: `?*T` of a `*T`, `?fn()` of a `fn()`, and
   `?T` of any other type. A type that already holds `none` makes a `?T`
   of its own, so `?T` of a `?*U` still tells the two `none` apart. The
   error type stays itself. */
struct type *types_with_none(struct types *types, struct type *t);
/* `[element; length]` of a constant length, interned, so one element
   and one length give one type. An array whose length is symbolic comes
   from types_array_symbolic, and its length field holds 0. */
struct type *types_array(struct types *types, struct type *element,
                         uint64_t length);
/* `[]element`, interned. */
struct type *types_slice(struct types *types, struct type *element);
/* An array whose length is a symbolic value. */
struct type *types_array_symbolic(struct types *types, struct type *element,
                                  const struct symbolic *length);
/* The interned node equal to key. */
const struct symbolic *types_symbolic(struct types *types,
                                      const struct symbolic *key);
/* Append a symbolic value as a program writes it. With qualified set, a
   struct name carries its module. */
void types_symbolic_print(struct text *out, const struct symbolic *s,
                          bool qualified);
/* The plain function type of param_count params and result, interned:
   not bound to a context, not `may fail`, with no out pointer. params is
   read and not kept. */
struct type *types_fn(struct types *types, struct type *const *params,
                      size_t param_count, struct type *result);
/* A function type in the ABI form of `may fail`: params end with the out
   pointer when has_out is set, and result is `?*Error`. */
struct type *types_fn_failing(struct types *types, struct type *const *params,
                              size_t param_count, struct type *result,
                              bool has_out);
/* A function type with each flag given, as a library file records it. */
struct type *types_fn_flagged(struct types *types, struct type *const *params,
                              size_t param_count, struct type *result,
                              bool may_fail, bool has_out);
/* The same function type in another form. With context set it is the
   form of a parameter. Without, it is the plain form of one C function
   pointer. The `?` stays. */
struct type *types_fn_form(struct types *types, struct type *fn, bool context);
/* The same function type with the result `never`. */
struct type *types_fn_never(struct types *types, struct type *fn);
/* The same function type as a `worker fn` in the form of one word, or as a
   plain `fn` without worker. The `?` stays. Any other type is itself. */
struct type *types_fn_worker(struct types *types, struct type *fn,
                             bool worker);

/* The root class `anti.lang.Object`, whose one field is the table
   pointer. The first call makes it, and every later call returns the
   same type. */
struct type *types_object(struct types *types);

/* DESIGN: `anti.lang` is the root of the standard library and imports
   nothing, so every module can name its classes without a cycle. The
   compiler knows these of them by name: `Error`, which a failing function
   returns, `SourceLocation`, the value of `here`, and `StackTrace`, whose
   `capture` a `fail` calls. It declares the others of the module itself, as
   the list lang_declared of types.c names them: `Object`, the root of every
   class chain, `Regex` and `ByteRegex`, and `Match` and `ByteMatch`. The
   names are defined here and nowhere else, and so are the fields of them
   that the compiler writes. */
#define LANG_MODULE "anti.lang"
#define LANG_OBJECT "Object"
/* The interface a type meets to stand in an `f"..."`, and the value that
   an `f"..."` is. */
#define LANG_TEXT "Text"
#define LANG_SINK "Sink"
#define LANG_FORMAT "Format"
/* DESIGN: the private functions of `Format` that write the parts of an
   `f"..."`, defined here and nowhere else in antic. FORMAT_HELD is the code
   of a `str` in the place of a literal. */
#define FORMAT_HELD "held"
#define FORMAT_TEXT "text"
#define FORMAT_FIELD "field"
#define FORMAT_WHOLE "whole"
#define FORMAT_NATURAL "natural"
#define FORMAT_REAL "real"
#define FORMAT_TRUTH "truth"
#define FORMAT_LETTER "letter"
#define FORMAT_NAME "name"
#define LANG_ERROR "Error"
#define LANG_SOURCE_LOCATION "SourceLocation"
#define LANG_STACK_TRACE "StackTrace"
#define LANG_TRACE_CAPTURE "capture"
#define LANG_ERROR_AT "at"
#define LANG_ERROR_FRAMES "frames"
#define LANG_ERROR_OF_COPY "of_copy"
#define LANG_ERROR_OF_FORMAT "of_format"
#define LANG_CACHE_TEXT "text_cache"
#define LANG_CACHE_NAMED "named"
#define LANG_LOCATION_FILE "file"
#define LANG_LOCATION_LINE "line"
#define LANG_LOCATION_COLUMN "column"
#define LANG_LOCATION_FUNCTION "function"
#define LANG_LOCATION_MODULE "module"

/* DESIGN: `Regex` is the built-in struct of a pattern of text, which the
   compiler declares in `anti.lang` as it does `Object`. It holds one field,
   the handle of the pattern that the runtime compiled, so a copy names the
   same pattern. A compiled pattern never changes, so any number of threads
   read one at once. A type named `Regex` in the module wins over the
   built-in one. It carries no descriptor, since no module declares it.
   `Regex.compile(text)` is a call of `compile` of `anti.regex`, which the
   module then imports, and so is a pattern literal, whose errors are
   classes of that module. */
#define LANG_REGEX "Regex"
/* DESIGN: `Float` is the constraint of anti.math, which `f32` and `f64`
   meet and no other type, by Q1 of "Answers of 2026-11-06" in
   docs/decisions.md. The compiler declares it as it does `Regex`. It
   gives the hooks of the arithmetic, `lt` and `eq`, and a value of a
   parameter it constrains converts with `as` as an `f32` or an `f64`
   does. The set is closed, so the bit TYPE_PARAM_FLOAT of the hooks of
   the parameter marks it, above the bits of the hook table. A type or a
   function named `Float` in the module wins over it. */
#define LANG_FLOAT "Float"
/* The bit of the hooks of a TYPE_PARAM that `Float` sets. The hook table
   of sema_generic.c holds 12 entries, bits 0 to 11, so the bit stands
   after them, and a library file carries it with the hooks. */
#define TYPE_PARAM_FLOAT_BIT 12
#define TYPE_PARAM_FLOAT (1u << TYPE_PARAM_FLOAT_BIT)
/* DESIGN: `Default` is the constraint of a type with a default of `T-15` of
   docs/v2-spec.md, by `G-4`. The compiler declares it as it does `Float`,
   and it has the bit after it. `alloc [n]T` of a type parameter needs it. */
#define LANG_DEFAULT "Default"
#define TYPE_PARAM_DEFAULT_BIT 13
#define TYPE_PARAM_DEFAULT (1u << TYPE_PARAM_DEFAULT_BIT)
/* DESIGN: `Text` as a constraint takes every type that stands in the `{}`
   of an `f"..."`, by `G-4` of docs/v2-spec.md, a number and a `str` among
   them, which implement no interface. So it is a bit of the parameter as
   `Default` is, whether a constraint names it bare or as the interface
   `anti.lang.Text`, and it gives `f"{x}"` and no call of `to_text`. */
#define TYPE_PARAM_TEXT_BIT 14
#define TYPE_PARAM_TEXT (1u << TYPE_PARAM_TEXT_BIT)
/* The bits of the hooks of a TYPE_PARAM that stand for no hook. */
#define TYPE_PARAM_CLOSED                                                      \
    (TYPE_PARAM_FLOAT | TYPE_PARAM_DEFAULT | TYPE_PARAM_TEXT)
/* DESIGN: `ByteRegex` is the built-in struct of a pattern of bytes, in
   the form of `Regex`, which searches a `[]byte`. A pattern literal takes
   its mode from where it stands, so it is a `ByteRegex` where one is
   expected and a `Regex` everywhere else. `ByteRegex.compile(text)` is a
   call of `compile_bytes` of `anti.regex`. */
#define LANG_BYTE_REGEX "ByteRegex"
#define REGEX_COMPILE_BYTES "compile_bytes"
#define REGEX_HANDLE "handle"
#define REGEX_COMPILE "compile"
/* The fields of a `?T`, as the C header names them: the value and the
   flag that says it is there. */
#define OPTIONAL_VALUE "value"
#define OPTIONAL_HAS "has"
/* DESIGN: `Match` is the built-in struct of a match of a pattern, which
   the compiler declares in `anti.lang` as it does `Regex`. Its first
   field is the pattern that found it. The fields a program reads follow,
   and then the search that found the match, from which `group` finds the
   groups again. The hidden fields have names the lexer never reads. A
   match that may be `none` is a `?Match`, the match and its flag. The
   methods of `str` are functions of `anti.regex`, which the checker calls
   in their place. */
#define LANG_MATCH "Match"
/* DESIGN: `ByteMatch` is the match of a byte pattern. It has the fields of
   a `Match` in the same order, and `all`, `pre`, `post` and its groups are
   `[]byte` slices of the searched data. */
#define LANG_BYTE_MATCH "ByteMatch"
/* DESIGN: `Changes` and `Watch` are the structs of `anti.lang` through
   which a collection counts its changes and its iterator watches them.
   `src/std/anti/lang.anti` declares both. A `for` over an iterator with
   a field of type `Watch` compares `changes.count` with `count` before
   every turn, and a dev build stops the program when they differ, at the
   `at` of the last change. */
#define LANG_WATCH "Watch"
#define COLLECTION_MODULE "anti.collection"
#define WATCH_CHANGES "changes"
#define WATCH_COUNT "count"
#define CHANGES_COUNT "count"
#define CHANGES_AT "at"
#define MATCH_PATTERN "(pattern)"
#define MATCH_ALL "all"
#define MATCH_PRE "pre"
#define MATCH_POST "post"
#define MATCH_COUNT "count"
#define MATCH_SUBJECT "(subject)"
#define MATCH_FROM "(from)"
#define MATCH_OPTIONS "(options)"
#define MATCH_GROUP "group"
#define MATCH_TOOK_PART "took_part"

/* DESIGN: `anti.thread` holds the types through which threads share data,
   by the rules `K-1` to `K-11` of docs/v2-spec.md. The checker knows them
   and the functions that hand an argument to a worker by the names here,
   and lowering knows `Locked.with`, whose place a dev build records. */
#define THREAD_MODULE "anti.thread"
#define THREAD_ATOMIC "Atomic"
#define THREAD_LOCKED "Locked"
#define THREAD_LOCKED_WITH THREAD_LOCKED ".with"
#define THREAD_CHANNEL "Channel"
#define THREAD_PARALLEL "parallel"
#define THREAD_START "start"

/* DESIGN: each call of `json.write` and `json.read` makes a copy of the class
   `Place` of its type. The checker holds the copy to `J-4` of docs/v2-spec.md,
   lowering writes the shape of the type into its record, and the pass over the
   whole program finds the types of a text from the copies. */
#define JSON_MODULE "anti.json"
#define JSON_PLACE "Place"
#define JSON_CUSTOM "Custom"
#define COLLECTION_LIST "List"
#define COLLECTION_MAP "Map"
#define COLLECTION_SET "Set"
/* `Handle` of `anti.lang`, a struct of two numbers that names an entry of
   the table of the runtime. */
#define LANG_HANDLE "Handle"

/* The module of `list`, whose result is heap text by `M-10` of
   docs/v2-spec.md. */
#define FS_MODULE "anti.fs"

/* The module of `Arena` and `slice`, whose copies live in the arena. */
#define MEM_MODULE "anti.mem"

#define TEXT_MODULE "anti.text"
#define ROOT_TO_TEXT "to_text"
/* The three functions of `anti.lang.Object` whose bodies live in the
   runtime, in the order of its table. ROOT_TO_TEXT is the second. */
#define ROOT_TYPE_NAME "type_name"
#define ROOT_DESTRUCT "destruct"

/* DESIGN: `StackTrace` of `anti.lang` keeps the bytes its text and its names
   were made from in the fields `text_cache` and `named`. The shape of a class
   passes over these fields, so `json.write` writes a trace the same
   whether or not it formed its text. The language has no mark for such state,
   and the class is known by its module and name, as `Error` is for `fail`.
   Whether field f of the level owner of a class is one of them. */
bool types_is_lang_cache(const struct type *owner,
                         const struct struct_field *f);
/* Whether t is the struct `anti.lang.Format`, the type of an `f"..."`. */
bool types_is_format(const struct type *t);

/* Whether t is the interface `Text` of anti.lang. */
bool types_is_lang_text(const struct type *t);
/* Whether t is the class `anti.lang.Error` itself. */
bool types_is_lang_error(const struct type *t);

/* The function of the chain of t that the table of t holds under name.
   It sits at the level nearest to t that declares one. NULL when no level
   does. The checker, lowering and the header read the table through this
   function, so the three agree. */
const struct item *types_primary_member(const struct type *t,
                                        const struct name *name);
/* Whether the function m stands in a table: a public one, one of a
   contract at either level, and in a class every one with `self`, by
   `C-5` of docs/v2-spec.md. of_class says that the body is one of a
   class. A private `construct` or `destruct` runs once per level and no
   call reaches it, so neither has an entry of its own. */
bool types_in_table(const struct item *m, bool of_class);
/* The level of the chain of t that declares the member m, or NULL. */
const struct type *types_member_level(const struct type *t,
                                      const struct item *m);
/* Whether m holds its entry in the table of its level of the chain of
   t. A function with type parameters of its own holds none. */
bool types_holds_entry(const struct type *t, const struct item *m);
/* Whether t is `*I` or `?*I` of an interface, a value of two words. The
   checker, the lowering and the reader of library files ask it alone. */
bool types_is_interface_pointer(const struct type *t);
/* DESIGN: a type of the library gives `json.Custom` without `pub`. The
   functions of `anti.json` alone call them, through the shape of the type. So
   the table of a class has no entry for them, no pointer converts to the
   interface, and a program without JSON links neither the reader nor the
   writer with its first `List`. Whether t is such a type for iface. */
bool types_hides_interface(const struct type *t, const struct type *iface);
/* The level of the chain of the struct or class t whose header names the
   interface iface, or NULL when t does not implement it. */
const struct type *types_implements(const struct type *t,
                                    const struct type *iface);
/* Whether the function type mine, of a function that takes `self`, has the
   signature of theirs besides the type of that `self`, by `C-14` of
   docs/v2-spec.md. */
bool types_same_besides_self(const struct type *mine,
                             const struct type *theirs);
/* The symbol name `T.f` of the member m of the class named owner. The
   text lies in the memory pool and ends in a NUL, and the pool frees
   it. */
struct name types_member_symbol(struct arena *arena, const struct name *owner,
                                const struct item *m);

/* The type name of `anti.lang` that the compiler declares, or NULL. With
   literal set, NULL as well for one that no struct literal builds. */
struct type *types_declared(struct types *types, const struct name *name,
                            bool literal);
/* Whether t is a type of `anti.lang` that the compiler declares, which a
   library file names and never declares. */
bool types_is_declared(const struct type *t);
/* Whether module and name name a type the compiler declares. kind gets
   its kind. */
bool types_names_declared(const struct name *module, const struct name *name,
                          enum type_kind *kind);
/* Whether t is the struct `Watch` of `anti.lang`, through which an
   iterator watches the changes of its collection. A NULL t is not. */
bool types_is_watch(const struct type *t);
/* The struct `anti.lang.Regex`, one for the compilation. */
struct type *types_regex(struct types *types);
/* The struct `anti.lang.ByteRegex`, one for the compilation. */
struct type *types_byte_regex(struct types *types);
/* Whether t is the struct that types_regex or types_byte_regex made. */
bool types_is_regex(const struct type *t);
/* Whether t is the struct that types_byte_regex made. */
bool types_is_byte_regex(const struct type *t);
/* The `Match` of the pattern literal pattern, or the plain one for NULL,
   and a `ByteMatch` for a literal that is a `ByteRegex`.
   types_with_none gives its `?Match`. */
struct type *types_match(struct types *types, const struct expr *pattern);
/* The plain `Match`, or the plain `ByteMatch` when bytes holds. */
struct type *types_match_of(struct types *types, bool bytes);
/* Whether t is a `Match` or a `ByteMatch` of any literal. */
bool types_is_match(const struct type *t);
/* Whether t is a `?Match` or a `?ByteMatch` of any literal. */
bool types_is_maybe_match(const struct type *t);
/* Whether t is a `ByteMatch` of any literal. */
bool types_is_byte_match(const struct type *t);
/* The match t without its literal, a `?Match` for a `?Match`. */
struct type *types_match_plain(struct types *types, struct type *t);
/* A new type parameter named name. Each call returns a distinct type. */
struct type *types_param(struct types *types, struct name name);

/* The tuple of the element types, interned. Its fields are `_0`, `_1`
   and on, in the order the elements were written. */
struct type *types_tuple(struct types *types, struct type *const *elements,
                         size_t count);
/* A struct named name of module, with no fields yet. Each call returns
   a distinct type, unlike the constructors above, since each declaration
   of a struct is a type of its own. module and name are kept as given
   and must outlive the type. */
struct type *types_struct(struct types *types, struct name module,
                          struct name name);
/* A named integer type over base. Each call returns a distinct type. */
struct type *types_enum(struct types *types, struct name module,
                        struct name name, struct type *base);
/* Give s a copy of the count fields, in the pool, and set the `home` of
   each copy to s, whatever the caller's fields held. The caller keeps
   fields. Fields s held before are replaced. */
void types_set_fields(struct types *types, struct type *s,
                      const struct struct_field *fields, size_t count);

/* DESIGN: the front end computes no layout, because the back end lays out
   types for its target. It checks that no struct contains itself by
   value, directly or through size_of in an array length, and that the
   values of a struct nest at most TYPES_NEST_MAX levels deep. A level is
   each struct, class, union, tuple, `?T` and array a value holds
   inside another. The checker, the layout and the passes walk the
   nesting by recursion, and a library file is held to the same limit.
   See docs/decisions.md. */
#define TYPES_NEST_MAX 256

/* The largest N of `align(N)`. */
#define TYPES_ALIGN_MAX 4096

enum nest_result { NEST_FITS, NEST_CYCLE, NEST_DEEP };

/* Measure how deep the values of s nest. The walk recurses no deeper
   than TYPES_NEST_MAX and measures each struct once. Without error it
   stops at the first field that closes a cycle or passes the limit.
   With error, each such field takes the type error and the walk goes on,
   so no later walk over fields recurses without end or past the limit,
   and each use of such a field is quiet. A cycle is reported before a
   nesting that is too deep. */
enum nest_result types_nest(struct type *s, struct type *error);

/* The depth of a type made of these parts: one above the deepest. */
uint32_t types_depth_above(struct type *const *parts, size_t count);

/* The name of t as a program writes it, with int and byte for the types
   of two names. */
void types_name(struct text *out, const struct type *t);
/* The second names of two types and the names of C, one bit each. A
   message names a type by its second name in a file that writes it. */
enum types_spelling {
    TYPES_SPELL_I64 = 1,            /* `i64` beside `int` */
    TYPES_SPELL_U8 = 2,             /* `u8` beside `byte` */
    /* The names of C, which the page of `anti doc` writes as the item
       spells them, by R178 of "Rules of 2026-10-13". A message never
       takes them. */
    TYPES_SPELL_C_CHAR = 4,         /* `c.char` beside `i8` */
    TYPES_SPELL_C_SHORT = 8,        /* `c.short` beside `i16` */
    TYPES_SPELL_C_INT = 16,         /* `c.int` beside `i32` */
    TYPES_SPELL_C_LONGLONG = 32,    /* `c.longlong` beside `int` */
    TYPES_SPELL_C_UCHAR = 64,       /* `c.uchar` beside `byte` */
    TYPES_SPELL_C_USHORT = 128,     /* `c.ushort` beside `u16` */
    TYPES_SPELL_C_UINT = 256,       /* `c.uint` beside `u32` */
    TYPES_SPELL_C_ULONGLONG = 512,  /* `c.ulonglong` beside `u64` */
    TYPES_SPELL_C_SIZE_T = 1024,    /* `c.size_t` beside `u64` */
    TYPES_SPELL_C_FLOAT = 2048,     /* `c.float` beside `f32` */
    TYPES_SPELL_C_DOUBLE = 4096     /* `c.double` beside `f64` */
};
/* DESIGN: a type name is an identifier that `anti.lang` declares, by L-12
   of docs/v2-spec.md, and no declaration may reuse it. The parser so
   resolves the name where it reads a type, and the checker never looks it
   up. `anti.c` declares its names the same way, by P-9, and the parser
   reads them behind the name of that module. The list of types.c holds
   both. The module holds nothing else, so
   the compiler reads no file of it: an `import anti.c;` finds it without a
   search root, and no library file records it. */
#define C_MODULE "anti.c"
/* The type name of `anti.lang` that text of n bytes spells, or
   TYPE_NAME_NONE. */
enum type_name types_find_name(const char *text, size_t n);
/* The C type of `anti.c` that text of n bytes spells without its module,
   `int` or `size_t`, or TYPE_NAME_NONE. */
enum type_name types_find_c_name(const char *text, size_t n);
/* The name as a program writes it, `int` or `c.int`. */
const char *types_name_text(enum type_name name);
/* The type a type name stands for. */
struct type *types_named(struct types *types, enum type_name name);
/* The bit of enum types_spelling of a type name, 0 for the first name of
   a type. */
unsigned types_spelling_of(enum type_name name);
/* The bits of enum types_spelling for the types an item spells in its
   declaration: its parameters, its result, its fields, its base and the
   declarations of its members, without a body. An enum
   without a base spells `c.int`, which stands for it. */
unsigned types_item_spelled(const struct item *it);
/* The name of t as types_name gives it, with the second name of each
   type whose bit stands in spelled. */
void types_name_spelled(struct text *out, const struct type *t,
                        unsigned spelled);
/* DESIGN: by 1 of "Answers of 2026-11-23" in docs/decisions.md, a page
   of `anti doc` writes a type of another module as the declaration of
   its item spells it, `*random.Random`. The item records the module
   before the name of each such type, as the alias of an import or the last
   segment of its path, and the library file carries the records beside
   the bits of enum types_spelling. module and name are the path and the
   name of the type, of its generic for a copy, and qualifier what the
   source writes before the name. */
struct type_spelling {
    struct name module;
    struct name name;
    struct name qualifier;
};
/* The records of the types the declaration of it spells with a module
   before their name, the first spelling of each type, in the order of
   the declaration. type is the type the checker gave it, NULL for none,
   whose base the header of a class names. *out is grown with
   alloc_grow, and the caller frees it. The walk reads what
   types_item_spelled reads, and the base of a class. */
size_t types_item_qualifiers(const struct item *it, const struct type *type,
                             struct type_spelling **out);
/* types_name_spelled, where a struct, a class or an enum that
   a record of quals names stands with the qualifier of the record. */
void types_name_doc(struct text *out, const struct type *t, unsigned spelled,
                    const struct type_spelling *quals, size_t qual_count);
/* The name of t with the module of every struct in it, as main.Vec2. A
   copy of a generic qualifies its arguments as well. */
void types_name_qualified(struct text *out, const struct type *t);
/* DESIGN: the signature of a function as a library file carries it, by
   the third answer of "Answers of 2026-11-12" in docs/decisions.md. It
   is the type of the function as types_name_qualified writes it, its
   parameters, its result and its `may fail` mark with the module of
   every struct, `fn(int) -> f64 may fail`. With self set the first
   parameter stays out, since a function of a table and the one that
   replaces it in a class below differ in the type of `self` alone. */
void types_signature(struct text *out, const struct type *fn, bool self);
/* DESIGN: the name of a struct or a class in a symbol of its
   module. It is the name of t, and for a copy of a generic the name of
   the generic with the arguments qualified by their modules,
   `List<geo.Point>`. Two copies whose arguments share a name in two
   modules then never share a symbol, while `types_name` still gives
   `List<Point>` as the program writes it. */
void types_symbol_name(struct text *out, const struct type *t);
/* The name of the copy of the generic g with the arguments args,
   `Pair<int, str>`, with the modules of the arguments when qualified is
   set. */
void types_copy_name(struct text *out, const struct type *g,
                     struct type *const *args, bool qualified);
/* The arguments of a copy as its name spells them, `<int, str>`. */
void types_copy_args(struct text *out, struct type *const *args,
                     size_t count, bool qualified);

/* Whether t is an integer type: i8 to i64, u8 to u64 and the three
   target-sized types. `char`, `bool` and an enum are not. t is not
   NULL. */
bool types_is_integer(const struct type *t);
/* Whether f is a zero-width bitfield, written `_: T : 0`, which breaks the
   unit of the bitfields and holds no value. */
bool types_field_is_unit_break(const struct struct_field *f);
/* The field of s named name, or NULL. A unit break is no field a name
   reaches, so `_` finds none. The checker and lowering both find a field
   here. */
const struct struct_field *types_find_field(const struct type *s,
                                            const struct name *name);
/* c.long, c.ulong and c.wchar, whose width the target decides. */
bool types_is_target_sized(const struct type *t);
/* Whether t is a signed integer type, i8 to i64 and c.long. t is not
   NULL. */
bool types_is_signed(const struct type *t);
/* Whether t is f32 or f64. t is not NULL. */
bool types_is_float(const struct type *t);
/* Whether t is an integer or a float type, as types_is_integer and
   types_is_float say. t is not NULL. */
bool types_is_numeric(const struct type *t);
/* The width in bits. A target-sized type has the narrower of its widths,
   the range a value must fit on every target. */
int types_bits(const struct type *t);

/* A type with no pointer inside it, whose value is copied at an `own`
   parameter. str counts as pointer-free, because its bytes never change. */
bool types_pointer_free(const struct type *t);

/* Whether the names a and b spell the same bytes. */
bool types_same_name(const struct name *a, const struct name *b);
/* Whether t has fields: a struct, a union, a class, a tuple and a
   `?T`, whose parts the walks over fields reach as fields. */
bool types_has_fields(const struct type *t);
/* Whether a value of t holds a class: t itself, the element of an array or
   a field, at any depth, of a type with fields. A pointer holds nothing.
   Each type with fields is walked once. */
bool types_holds_class(const struct type *t);
/* Whether t is plain data, by `T-13` of docs/v2-spec.md: a value of it holds
   no class value and no pointer to an interface. */
bool types_is_plain_data(const struct type *t);

/* The one of the count checked calls that names the hook of a value of
   type t, whose first parameter is t or a class above it, through a
   pointer. The default `==` and the default hash hold one call per type
   with the hook. NULL when no call does. */
const struct expr *types_hook_call(struct expr *const *calls, size_t count,
                                   const struct type *t);

#endif
