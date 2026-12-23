#ifndef ANTIC_AST_H
#define ANTIC_AST_H

/* The syntax tree of one module, the fields the checker adds to it, and
   the entry points of the dump and the walk. Every node lives in the
   compilation's memory pool, and names point into the source text, which
   outlives the tree. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lexer.h"
#include "text.h"

/* A name as written in the source. */
struct name {
    const char *text;
    size_t length;
};

struct pos {
    int line;
    int column;
};

struct type;    /* a checked type, filled in by semantic analysis */
struct symbol;  /* what a name refers to, filled in by semantic analysis */
struct struct_field;    /* a field of a checked type */
struct expr;
struct item;
struct symbolic;

/* The type names of `anti.lang`, by L-12 of docs/v2-spec.md, and the C
   types of `anti.c`, by P-9, each with the type types.c gives it. */
enum type_name {
    TYPE_NAME_NONE,
    TYPE_NAME_BOOL, TYPE_NAME_BYTE, TYPE_NAME_CHAR, TYPE_NAME_F32,
    TYPE_NAME_F64, TYPE_NAME_I8, TYPE_NAME_I16, TYPE_NAME_I32,
    TYPE_NAME_I64, TYPE_NAME_INT, TYPE_NAME_STR, TYPE_NAME_U8,
    TYPE_NAME_U16, TYPE_NAME_U32, TYPE_NAME_U64,
    /* The C types start here, up to the end of the list. */
    TYPE_NAME_C_CHAR, TYPE_NAME_C_UCHAR, TYPE_NAME_C_SHORT,
    TYPE_NAME_C_USHORT, TYPE_NAME_C_INT, TYPE_NAME_C_UINT,
    TYPE_NAME_C_LONG, TYPE_NAME_C_ULONG, TYPE_NAME_C_LONGLONG,
    TYPE_NAME_C_ULONGLONG, TYPE_NAME_C_SIZE_T, TYPE_NAME_C_FLOAT,
    TYPE_NAME_C_DOUBLE, TYPE_NAME_C_WCHAR,
    TYPE_NAME_COUNT
};

enum type_expr_kind {
    TYPEX_BUILTIN,  /* int, f32, str, c.int and the other type names */
    TYPEX_NAMED,    /* Vec2 or geometry.Vec2 */
    TYPEX_POINTER,  /* *T */
    TYPEX_ARRAY,    /* [N]T */
    TYPEX_SLICE,    /* []T */
    TYPEX_FN,       /* fn(T, U) -> R */
    TYPEX_TUPLE,    /* (int, str) */
    TYPEX_OPTIONAL  /* ?T */
};

struct type_expr {
    enum type_expr_kind kind;
    struct pos pos;
    enum type_name builtin;         /* TYPEX_BUILTIN */
    /* The whole type of a parameter, where a `Format` stands alone. The
       checker sets it. */
    bool of_param;
    /* TYPEX_NAMED, empty when unqualified. TYPEX_BUILTIN: the `lang` of
       `lang.int`, until the checker has looked it up. */
    struct name module;
    struct name name;               /* TYPEX_NAMED */
    struct type_expr *element;      /* TYPEX_POINTER, TYPEX_ARRAY, TYPEX_SLICE,
                                       TYPEX_OPTIONAL */
    /* TYPEX_POINTER: `?*T`, and TYPEX_FN: `?fn(...)` */
    bool nullable;
    struct expr *length;            /* TYPEX_ARRAY */
    struct type_expr **params;      /* TYPEX_FN, TYPEX_TUPLE */
    size_t param_count;
    /* TYPEX_NAMED: the type arguments of `Pair<int, str>`, none for a
       name without `<`. */
    struct type_expr **args;
    size_t arg_count;
    struct type_expr *result;       /* TYPEX_FN, NULL without a result */
    bool may_fail;                  /* TYPEX_FN: `fn(T) -> R may fail` */
    bool never;                     /* TYPEX_FN: `fn(T) -> never` */
    bool worker;                    /* TYPEX_FN: `worker fn(T) -> R` */
    struct type *type;              /* set by semantic analysis */
};

enum expr_kind {
    EXPR_INT,
    EXPR_FLOAT,
    EXPR_CHAR,
    EXPR_STRING,
    EXPR_BYTES,
    EXPR_BOOL,
    EXPR_NONE,
    EXPR_NAME,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CAST,
    EXPR_CALL,
    EXPR_INDEX,
    EXPR_SLICE,
    EXPR_FIELD,
    EXPR_STRUCT_LIT,
    EXPR_TUPLE,                     /* (a, b) */
    EXPR_SLICE_LIT,
    EXPR_ARRAY_LIT,
    EXPR_ARRAY_REPEAT,
    EXPR_ALLOC,
    EXPR_DELETE,
    EXPR_SIZE_OF,
    EXPR_HERE,                      /* `here` of the library, a name that
                                       the checker reads as its position */
    EXPR_FORMAT,                    /* `f"..."` and `rf"..."` */
    EXPR_FN,                        /* `fn(params) { body }`, anonymous */
    EXPR_PATTERN                    /* `re"..."`, its bytes in text */
};

/* The format specification after the colon of an `{expr}`, as the
   parser read it. */
struct format_spec {
    char align;                     /* '<', '>', '^', or 0 when not written */
    bool zero;                      /* `0` before the width */
    int32_t width;                  /* -1 when not written */
    int32_t precision;              /* -1 when not written */
    char kind;                      /* 'x', 'X', 'b', 'o', 'e', 'f', or 0 */
};

/* One `{expr}` of an `f"..."` with the text before it. The last part
   holds the text after the last `{expr}` and no value. */
struct format_part {
    struct token_text text;         /* the bytes before the `{` */
    struct expr *value;             /* NULL in the last part */
    struct format_spec spec;
    struct pos pos;                 /* the `{` */
    struct token_text source;       /* `{x:q}` as written, for messages */
    /* Set by the checker. The value is bound to a local of its own.
       The two calls append the text and then the value to the builder
       of the literal. */
    struct symbol *bound;
    struct expr *text_call;         /* NULL for empty text */
    struct expr *value_call;        /* NULL in the last part */
};

/* name: value inside a struct or slice literal. */
struct field_init {
    struct name name;
    struct pos pos;
    struct expr *value;
};

/* How a failing call hands its error on. A handler is a block, `fatal`
   prints and exits, and `try` returns the error to the caller. */
enum handler_kind {
    HANDLE_NONE,
    HANDLE_BLOCK,
    HANDLE_FATAL,
    HANDLE_TRY
};

/* `catch e { }` on a call. */
struct handler {
    enum handler_kind kind;
    struct name name;               /* the error, empty in `catch { }` */
    struct pos pos;                 /* the name, or else `catch` */
    struct pos at;                  /* `catch`, or `try` */
    struct block *body;             /* HANDLE_BLOCK */
    struct symbol *symbol;          /* the error the handler binds */
    /* The call stands in one of the four places of E-3 of
       docs/v2-spec.md. Set by the checker as it checks the statement. */
    bool placed;
};

/* Written by the checker for `for x in e` over a collection or an
   iterator: the hidden local that holds the iterator, the expression that
   gives it, and the call of `next` on that local. The local holds the iterator itself when start
   makes one, and a pointer to it when e is an iterator in a place. */
struct iteration {
    struct symbol *cursor;
    struct expr *start;
    struct expr *step;              /* the call of `next`, a `?T` or a `?*T` */
    /* DESIGN: the check of the changes of a collection, where the
       iterator holds an `anti.lang.Watch`. changed compares the count of
       the collection with the count the watch remembers. The three
       others give the file and the line of the last change. All four
       are NULL for an iterator without a watch. The checker builds them
       on the loop, because it knows the type of the iterator, and
       lowering writes them into the turn of a dev build alone. */
    struct expr *changed;
    struct expr *change_file;
    struct expr *change_file_length;
    struct expr *change_line;
};

struct expr {
    enum expr_kind kind;
    struct pos pos;
    /* DESIGN: the type arguments written after a name in an expression,
       `max<int>` and `List<int>` of `List<int> { }`. EXPR_NAME,
       EXPR_FIELD and EXPR_STRUCT_LIT carry them. The parser reads them by
       the rule of C#, and none are written when the count is 0. */
    struct type_expr **type_args;
    size_t type_arg_count;
    struct pos type_args_pos;       /* the `<` */
    struct token_text spelling;     /* source text of a literal */
    struct type *type;              /* set by semantic analysis */
    struct symbol *symbol;          /* EXPR_NAME, set by semantic analysis. */
    /* EXPR_NAME: a name the checker rewrote from `module.name`, whose symbol
       is that item. A second check of the node takes the symbol as it
       stands, since the name alone names nothing of this module. */
    bool qualified;
    /* A plain function where the form of two words is expected. Lowering
       pairs the code with the context `none`. Set by the checker. */
    bool to_context;
    /* DESIGN: a T where a `?T` is expected becomes the `?T` that holds
       it. The checker records the `?T` here and lowering writes the value
       and the flag. The type stays T, so every rule of the value applies
       to the expression. In a copy of a generic the `?T` may be a `?*U`,
       which holds a `*U` as it is, and lowering then writes nothing. */
    struct type *to_optional;
    /* DESIGN: the copy of a generic reads its checked tree again with
       the arguments in place. A node the copy has already made carries
       prechecked, and the checker then takes its type as it stands. */
    bool prechecked;
    /* The type a value of a type parameter had before the checker read
       it as a pointer to an interface of its constraints. The checker
       does so to call a function of that interface. The copy converts
       the value of its argument there. NULL on every other node. */
    struct type *param_type;
    /* `try` before an operand that is no call: the `try`, and the token
       after the operand. The checker refuses it once it knows whether
       the operand may be `none`. A line of 0 marks no `try`. */
    struct pos tried;
    struct pos tried_after;
    union {
        uint64_t integer;           /* EXPR_INT */
        uint32_t character;         /* EXPR_CHAR */
        bool boolean;               /* EXPR_BOOL */
        struct token_text text;     /* EXPR_FLOAT digits, EXPR_STRING, EXPR_BYTES */
        struct name name;           /* EXPR_NAME */
        struct {
            enum token_kind op;
            struct expr *operand;
        } unary;
        struct {
            enum token_kind op;
            struct expr *left;
            struct expr *right;
            /* DESIGN: `a == b` on a struct, a tuple, an array or a `?T`
               without `operator fn eq` is the default equality, which lowering
               writes from the type. A struct or a class value inside
               the operands that has an `operator fn eq` is compared by
               it. Each such type has one checked call in eq_calls, as a
               default hash has in hash_calls. Set by the checker. */
            bool equals;
            struct expr **eq_calls;
            size_t eq_count;
        } binary;
        struct {
            struct expr *operand;
            struct type_expr *type;
            bool checked;           /* `as?`, which gives `none` on a mismatch */
            bool apart;             /* its `?` stood apart from `as` */
        } cast;
        struct {
            struct expr *callee;
            struct expr **args;
            size_t arg_count;
            /* The class whose table holds the entry, when the call goes
               through one, and the name of that entry. dispatch is NULL
               for a direct call. */
            struct type *dispatch;
            struct name entry;
            /* The last argument runs first, as the left operand of `a > b`
               does, which is `b.lt(&a)`. */
            bool reversed;
            /* The call stands for an operator of a struct or a class, so
               each `&` before an argument is the operand itself and no
               pointer of the program. Set by the checker. */
            bool of_operator;
            /* DESIGN: a call that can fail carries its handler. The
               checker refuses one that has none, so no program drops an
               error by writing nothing. */
            struct handler handler;
            struct expr *out;       /* the place the result is written to */
            /* `T(args)` and `alloc T(args)` build a value and run its
               `construct` with the arguments. */
            struct type *builds;
            bool on_heap;
            /* A call of a generic function, or of a function of a
               generic class, keeps the arguments of its copy. Those of
               the class come first and then those of the function. Set by
               the checker. */
            struct type **copy_args;
            size_t copy_count;
            /* DESIGN: `x.hash()` on a type without `operator fn hash` is
               the default hash of x, which lowering writes
               from the type. A struct or a class value inside
               x that has a function of its own is hashed by it. Each such
               type has one checked call in hash_calls, whose callee names
               the function, and a copy of a generic names its copy there.
               Set by the checker. */
            bool hashes;
            struct expr **hash_calls;
            size_t hash_count;
            /* The function of `anti.thread` that a dev build checks as it
               calls it. Set by the checker. */
            enum thread_call {
                THREAD_CALL_NONE,
                THREAD_CALL_PARALLEL,   /* the size of the chunks */
                THREAD_CALL_WITH        /* the name of the lock */
            } thread;
        } call;
        struct {
            struct expr *base;
            struct expr *index;
        } index;
        struct {
            struct expr *base;
            struct expr *low;
            struct expr *high;
        } slice;
        struct {
            struct expr *base;
            struct name name;
            /* The checker checked the base already, and every later
               reading takes its type as it stands. A second check would
               repeat what the first did, the move of an `own` argument
               and the rewrite of a call among them. */
            bool checked;
            uint32_t enum_value;    /* the index of an enum value, plus 1 */
            bool promoted;          /* the checker wrote it, not the program */
            bool element;           /* `t.0`, which names the field `_0` */
        } field;
        struct {
            struct name module;     /* empty when unqualified */
            struct name name;
            struct field_init *fields;
            size_t field_count;
            /* `T()` of a type parameter in `alloc T()`. The copy of a
               generic makes it the call of the `construct` of the
               argument. Set by the checker. */
            bool called;
        } struct_lit;
        struct {
            struct type_expr *element;
            struct field_init *fields;
            size_t field_count;
        } slice_lit;
        struct {
            struct expr **elements;
            size_t count;
        } array_lit;
        struct {
            struct expr **elements;
            size_t count;
        } tuple;                    /* EXPR_TUPLE */
        struct {
            struct expr *value;
            struct expr *count;
        } array_repeat;
        struct {
            struct type_expr *type; /* the T of `alloc [n]T`, or NULL */
            struct expr *count;     /* its n, or NULL */
            struct expr *value;     /* `alloc T { ... }`, or NULL */
        } alloc;
        struct expr *delete_operand; /* EXPR_DELETE */
        struct type_expr *size_of;  /* EXPR_SIZE_OF */
        struct {
            struct format_part *parts;
            size_t count;
            bool raw;               /* `rf"..."` */
            /* DESIGN: set by the checker, which leaves one of three
               forms. closure is the anonymous function that writes a
               literal, whose parts moved into the one node of its
               body. body marks that node. text is a `str` in the
               place of a literal, and writer names the function that
               writes it. */
            bool body;
            struct expr *closure;
            struct expr *text;
            struct expr *writer;
        } format;                   /* EXPR_FORMAT */
        /* EXPR_FN: the anonymous function, an ITEM_FN whose enclosing
           names the function it is written in. */
        struct item *fn;
    } as;
};

/* DESIGN: one name of a destructuring. `let (a, b) = e;` and
   `for i, x in items` are the two places a program writes one. Both take
   the elements of a tuple in order, so both carry this list and the
   checker binds them by one rule. */
struct binding {
    struct name name;
    struct pos pos;
    struct symbol *symbol;
};

struct stmt;

struct block {
    struct pos pos;
    struct pos end;             /* the closing brace */
    struct stmt **stmts;
    size_t count;
    /* The checker wrote the block for an `if let`: a `let` and an `if`,
       which are one statement of the program. */
    bool if_let;
};

/* An arm of a `switch`. `if let x = v` is a `switch` whose one arm holds
   the name x as its one value. */
struct switch_arm {
    struct expr **values;       /* in the order of the text, one or more */
    size_t value_count;
    struct pos pos;
    struct stmt *body;
};

struct if_branch {
    struct expr *cond;
    struct block *body;
};

enum stmt_kind {
    STMT_LET,
    STMT_CONST,
    STMT_EXPR,
    STMT_ASSIGN,
    STMT_IF,
    STMT_WHILE,
    STMT_FOR,
    STMT_DEFER,
    STMT_FAIL,
    STMT_SWITCH,
    STMT_ASSERT,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_RETURN,
    STMT_YIELD,
    STMT_BLOCK
};

struct stmt {
    enum stmt_kind kind;
    struct pos pos;
    union {
        struct {
            struct name name;
            struct pos name_pos;
            struct type_expr *type; /* NULL when a let omits it */
            struct expr *value;
            struct symbol *symbol;
            /* `let m = p else { }`: the block that runs when p is
               `none`, and which leaves the block the `let` stands in. */
            struct block *otherwise;
            /* `let (a, b) = e;`: the names that take the elements of the
               tuple apart. The list is empty in the one-name form, and
               the `let` then binds `name` itself. A destructuring binds
               no name of its own, so `symbol` is the value the names
               come from and stands in no scope. */
            struct binding *names;
            size_t name_count;
        } let;                      /* STMT_LET, STMT_CONST */
        struct expr *expr;          /* STMT_EXPR */
        struct {
            enum token_kind op;     /* TOKEN_ASSIGN or a compound op */
            struct expr *target;
            struct expr *value;
        } assign;
        struct {
            struct if_branch *branches;
            size_t count;
            struct block *else_body; /* NULL without else */
        } if_chain;
        struct {
            struct expr *cond;
            struct block *body;
        } loop;                     /* STMT_WHILE */
        /* `for i in lo..hi` and `for x in slice`. over is set for the
           second form, and by_pointer for `for x in &slice`. The binding
           is optional in the range form, and step holds the constant of
           `by k`, which walks the set backwards when it is negative. */
        struct {
            /* The names the loop binds, the element last. A range names
               its counter or nothing, `for x in items` names its element,
               and `for i, x in items` destructures the `(int, T)` of each
               element into the index and the element. */
            struct binding *names;
            size_t name_count;
            /* DESIGN: `for (k, v) in e` names the parts of the tuple each
               element is, and sets pattern. The checker gives the loop
               element, a symbol in no scope that holds the whole element,
               or the pointer to it in the form `for (k, v) in &e`.
               Lowering binds each name from it, and no pair is built. */
            bool pattern;
            struct symbol *element;
            struct expr *low;
            struct expr *high;
            struct expr *over;
            struct expr *step;
            struct pos step_pos;
            /* The folded `by k`: its size, 1 without one, and whether k is
               negative, which walks the range in reverse. */
            uint64_t step_value;
            bool step_down;
            bool by_pointer;
            /* The source of over, which the messages of a walk name. */
            struct token_text over_text;
            struct block *body;
            /* Set by the checker where e is a collection or an
               iterator. cursor is NULL for a range, a slice and an
               array. */
            struct iteration hooks;
        } for_loop;
        struct stmt *deferred;      /* STMT_DEFER */
        /* `fail e;` and `fail "text";`. The second form names the
           function of `anti.lang.Error` that builds the error from the text,
           and value is then the text. */
        struct {
            struct expr *value;
            struct symbol *make;
            /* DESIGN: the class `anti.lang.Error`, whose `at` the
               statement writes when it holds no position yet, and
               `StackTrace.capture`, which fills `frames` there when
               backtraces are on. The checker resolves both, so lowering
               reads the fields and calls the function directly. */
            struct type *error;
            struct symbol *capture;
        } fail;
        struct expr *yielded;       /* STMT_YIELD, NULL without a value */
        /* `assert(cond)` and `assert(cond, "message")`. text is the
           source of the condition, for the failure message. */
        struct {
            struct expr *cond;
            struct token_text message;
            struct token_text text;
        } assertion;
        /* `switch e { A, B => stmt, else => stmt }`. An arm holds one
           value or more and one statement, and the else arm has no value.
           otherwise_at is the number of arms the text writes before
           `else`. The checker reads it for the order of its messages and
           of its narrowing, and the library file does not store it. */
        struct {
            struct expr *value;
            struct switch_arm *arms;
            size_t count;
            struct stmt *otherwise;
            size_t otherwise_at;
            /* DESIGN: `if let x = v { } else { }` is a switch on v with
               one arm and an `else`, which is empty when the text writes
               none. The flag names the form for the messages and
               for the missing-return rule, which reads it as an `if`. */
            bool if_let;
        } switch_stmt;
        struct expr *return_value;  /* STMT_RETURN, NULL for return; */
        struct block *block;        /* STMT_BLOCK */
    } as;
};

/* The text of the doc comments before a node, empty without one. The
   line form and the block form of a marker give the same text. */
struct doc_text {
    const char *text;
    size_t length;
};

/* How a field joins its class. A plain field is its own name. The checker
   adds two more that no declaration writes. One is the base of a class,
   named by `inherits` and carried as the field `super`. The other is the
   table pointer of the root `anti.lang.Object`. */
enum field_form { FIELD_PLAIN, FIELD_BASE, FIELD_TABLE };

/* DESIGN: the two levels of C-4 of docs/v2-spec.md. An item and a member
   are public, or private to the module that declares them. */
enum visibility { VIS_PRIVATE, VIS_PUB };

/* One constraint of a type parameter as written after its `:`: a hook
   of the operator table, an interface or a built-in constraint. module
   is empty when the name is not qualified. */
struct constraint_ref {
    struct name module;
    struct name name;
    struct pos pos;
    /* The type arguments of a generic interface, `Source<int>`. */
    struct type_expr **type_args;
    size_t type_arg_count;
    struct pos type_args_pos;       /* the `<` */
};

/* A type parameter of a generic, `T: lt + eq`. */
struct type_param {
    struct name name;
    struct pos pos;
    struct constraint_ref *constraints;
    size_t constraint_count;
    struct type *type;              /* set by semantic analysis */
    struct symbol *symbol;          /* set by semantic analysis */
};

/* A parameter, or a field of a struct declaration. */
struct param {
    struct name name;
    struct pos pos;
    /* The position of the name of a field of a class body, which a
       message about the field alone names. Zero elsewhere. */
    struct pos name_pos;
    struct type_expr *type;
    struct symbol *symbol;
    struct doc_text doc;            /* fields only */
    struct expr *bits;              /* the width of a bitfield, or NULL */
    /* A field default, an enum value or the default of a parameter. */
    struct expr *value;
    enum field_form form;           /* fields only */
    enum visibility vis;            /* fields only */
    bool owned;                     /* `own`: the object frees the memory */
    /* `keep`: the function may store the parameter, by `M-13` of
       docs/v2-spec.md. */
    bool keep;
};

enum item_kind {
    ITEM_FN,
    ITEM_EXTERN_FN,
    ITEM_STRUCT,
    ITEM_UNION,
    ITEM_CONST,
    ITEM_ENUM,
    ITEM_CLASS,
    ITEM_VAR,                       /* `let calls: int = 0;` */
    ITEM_INTERFACE                  /* `interface Drawable { fn draw(self); }` */
};

/* A function of a class body against the contracts of its chain. */
enum fn_contract { FN_PLAIN, FN_ABSTRACT, FN_CONCRETE };

struct item {
    enum item_kind kind;
    struct pos pos;
    bool pub;
    bool exported;                  /* export, which implies pub */
    struct name name;
    struct pos name_pos;
    struct param *params;           /* parameters, or fields of a struct or union */
    size_t param_count;
    bool variadic;                  /* ITEM_EXTERN_FN */
    bool worker;                    /* ITEM_FN, may run on a worker */
    struct type_expr *result;       /* NULL without a result */
    /* `may fail` after the signature. The ABI is then `?*Error f(args,
       R *out)`, with `out` absent without a result. */
    bool may_fail;
    struct pos may_fail_pos;
    /* A `construct` whose first statement is `self.super.construct(...)`,
       which the checker sets. A library file carries it, since the
       teardown of a class below asks which bases ran. */
    bool calls_base;
    /* `-> never`: the function ends the program on every path. result
       is then NULL. */
    bool never;
    struct block *body;             /* ITEM_FN */
    struct type_expr *type;         /* ITEM_CONST, ITEM_VAR */
    /* The type parameters between `<` and `>` after the name of a
       function, a struct or a class. None for an item that is
       not generic. */
    struct type_param *type_params;
    size_t type_param_count;
    struct expr *value;             /* ITEM_CONST, ITEM_VAR */
    bool packed;        /* ITEM_STRUCT, ITEM_UNION, ITEM_CLASS */
    struct expr *align;             /* the same three, or NULL */
    struct symbol *symbol;
    struct doc_text doc;            /* the /// text */
    struct item **members;          /* the functions and constants of a body */
    size_t member_count;
    enum fn_contract contract;      /* ITEM_FN */
    bool in_tests;                  /* ITEM_FN: a function of `tests` */
    bool has_self;                  /* ITEM_FN: self is its first parameter */
    bool keep_self;                 /* ITEM_FN: `keep self` */
    struct symbol *self;            /* ITEM_FN: the symbol of self */
    const char *runtime;            /* ITEM_FN of the root: its C symbol. */
    const struct item *owner;       /* the class or enum that declares it. */
    struct type_expr *base;         /* ITEM_ENUM: the underlying type, or NULL */
    struct name base_name;          /* ITEM_CLASS: the base after `inherits` */
    struct name base_module;        /* ITEM_CLASS: the module of the base,
                                       empty when unqualified. */
    struct pos base_pos;
    /* ITEM_CLASS: the type arguments of a generic base,
       `inherits Stack<T>`. */
    struct type_expr **base_args;
    size_t base_arg_count;
    /* ITEM_CLASS, ITEM_STRUCT: the interfaces after `implements`. */
    struct type_expr **implements;
    size_t implement_count;
    bool is_abstract;               /* ITEM_CLASS, or ITEM_FN in a body */
    bool is_operator;               /* ITEM_FN that an operator calls */
    enum visibility vis;
    /* Of an anonymous function, the function whose body holds it. The
       captures are the variables of the functions around it that it
       uses. A parameter written without a type takes it from the
       target. */
    struct item *enclosing;
    /* DESIGN: a variable of an enclosing function that an anonymous
       function uses. The closure reaches it by reference through its
       context, which holds one address per capture in this order. */
    struct symbol **captures;
    /* The anonymous function the checker makes of an `f"..."`. */
    bool is_format;
    size_t capture_count;
    size_t capture_capacity;
    /* A copy of a generic of another module: the path of that module.
       Its functions and its data carry that module in their symbols, so
       every module that makes the copy writes the same ones. NULL for
       every other item. */
    const char *home_module;
    /* DESIGN: by the third answer of "Answers of 2026-11-12" in
       docs/decisions.md, a generic read from a library file carries the
       digest of its declaration and its trees, which the reader computes,
       see struct antl_digest of antl_io.h. antl_digest_generics gives a
       generic of the module that is compiled the same before the module
       is lowered to an object. 0 for every other item. A copy
       of a generic function or type names its generic in copied_from, so
       the library file of the module names the tree it was made from.
       NULL for every other item. */
    uint64_t digest;
    /* Of a generic read from a library file, the digest of the private
       functions its trees reach, which the file carries and those functions
       do not stand in, see reached_digests of antl_tree.c. */
    uint64_t reached;
    const struct item *copied_from;
};

/* One name of the list of a direct import. */
struct import_name {
    struct name name;
    struct pos pos;
};

struct import {
    struct pos pos;
    struct pos module_pos;
    struct name module;
    struct name alias;              /* empty without as */
    /* `import anti.text.{Builder, equal};`: the names listed after the
       path, in the order written. None for a plain import. */
    struct import_name *names;
    size_t name_count;
    /* The parser made it for a pattern literal or a name of a pattern, by
       R-3 of docs/v2-spec.md. No name of the module reaches it. */
    bool implied;
};

/* `link framework "CoreAudio";` at module level names a framework of
   Apple's SDK that a program linking the module needs on macOS. */
struct link_name {
    struct pos pos;
    struct name name;               /* the decoded text of the literal */
};

/* DESIGN: `allow(name, "reason")` silences one warning. The parser
   reads it where it applies and records the source it covers, both ends
   included. That is the statement after it, the declaration whose header
   holds it, or the whole file. A warning stands at a position, so
   covering is a compare of positions, and no pass below the parser needs
   the clauses. A clause is no part of a signature, so the library file,
   the header and `anti doc` leave it out. */
struct clause {
    struct name name;               /* as written, `shadowed-catch` */
    struct pos pos;                 /* of the word */
    struct pos from;
    struct pos to;
    /* It stands in the `tests` block, which every build but `anti test`
       drops with the clause. */
    bool in_tests;
};

struct module {
    const char *file;               /* the source path, for a message */
    /* The bits of enum types_spelling for the second names of four
       types the file writes, which its messages follow. */
    unsigned spelled;
    struct doc_text doc;            /* the `//!` text */
    struct import *imports;
    size_t import_count;
    /* A name of `anti.lang` stands in the module without an import of it,
       by L-12. The checker sets it, and the library file then records the
       module as an import. */
    bool uses_lang;
    struct item **items;
    size_t item_count;
    struct link_name *frameworks;
    size_t framework_count;
    struct clause *clauses;         /* `allow` */
    size_t clause_count;
    /* Set by the driver on a build past the front end: the checker
       makes a compiled copy for every use of a generic. */
    bool compile_copies;
    /* The generics, which sema_strip_generics took out. The interface of
       the module carries them. */
    struct item **stripped;
    size_t stripped_count;
    /* The types that the module names or whose values it uses, each once
       and in the order the checker met them. The library file records the
       definitions they came from, see antl_note_uses of antl.h. */
    struct type **used_types;
    size_t used_type_count;
    /* The constants of other modules that the module names, and the
       defaults of the parameters that its calls of their functions leave
       out, each once. */
    struct used_value {
        const struct symbol *symbol; /* the constant or the function */
        size_t param;               /* the function: the parameter */
    } *used_values;
    size_t used_value_count;
};

/* Append the tree of module to out, one node per line, indented by two
   spaces per level. The test dump_ast_scale pins this output for the
   function scale. */
void ast_dump(struct text *out, const struct module *module);
/* The syntax tree as ast_dump prints it, with the type of every
   expression, parameter, variable and function on the right, once the
   checker has run. */
void ast_dump_typed(struct text *out, const struct module *module);

/* A visit of the walk in ast_walk.c. Each function returns whether the
   walk goes on into the children of the node, and each may be NULL,
   which goes on. data is passed to all three. block sees every block of
   the walk before its statements, that of a handler inside an expression
   among them. */
struct ast_visitor {
    bool (*expr)(void *data, const struct expr *e);
    bool (*stmt)(void *data, const struct stmt *s);
    void *data;
    bool (*block)(void *data, const struct block *b);
};

/* Visit e and every expression and statement inside it, in the order of
   the text, as ast_walk.c describes. A NULL e visits nothing. */
void ast_walk_expr(const struct ast_visitor *v, const struct expr *e);
/* Visit s and every expression and statement inside it. A NULL s visits
   nothing. */
void ast_walk_stmt(const struct ast_visitor *v, const struct stmt *s);
/* Visit every statement of b in turn and every statement and expression
   inside each. A NULL b visits nothing. */
void ast_walk_block(const struct ast_visitor *v, const struct block *b);

#endif
