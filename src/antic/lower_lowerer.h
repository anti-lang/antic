#ifndef ANTIC_LOWER_LOWERER_H
#define ANTIC_LOWER_LOWERER_H

/* The state of lowering and the functions its files share. Each file
   holds one part:
   - lower.c the helpers every part uses, the declarations of runtime
     functions, and the items of a module, which lower_module lowers.
   - lower_place.c places, addresses and constant data.
   - lower_check.c the checks of a dev build. Two build part of what they
     guard and stand with it: the check of a walk in lower_stmt.c and
     the bounds of the lanes of `load` and `store` in lower_simd.c.
   - lower_hook.c the sites of the hooks and which classes are traced.
   - lower_function.c function bodies, anonymous functions and closures.
   - lower_pattern.c pattern literals and the constructor that compiles
     them.
   - lower_class.c the functions lowering writes for a class: its init,
     `construct`, the `get` of a singleton and the thunks.
   - lower_desc.c the descriptors, the tables and the records of classes,
     structs and interfaces.
   - lower_expr.c expressions and calls.
   - lower_error.c the error channel of calls, `fail` and the guards.
   - lower_worker.c `parallel` and `dispatch`.
   - lower_sync.c locks and channels.
   - lower_stmt.c statements, loops and the exits of a block.
   - lower_eq.c the default `==`, lower_hash.c the default hash and
     lower_simd.c the operations of simd structs.
   - lower_owning.c the one teardown, copy and clear of an owning value,
     the teardown and the copy of each class and the one preparation of
     a new object. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ast.h"
#include "ir.h"
#include "rt_abi.h"
#include "sema.h"
#include "text.h"
#include "types.h"

/* Lowering walks the checked tree of one function. Expressions become
   instructions in the current block. if, while and do while become new
   blocks joined by jumps and branches. */

struct defers;

struct loop {
    struct ir_block *continue_to;
    struct ir_block *break_to;
    struct loop *outer;
    struct defers *defers_at;   /* the block scope the loop started in */
    /* The temporaries kept when the loop started. `break` and `continue`
       end those kept since, which statements inside the loop made. */
    size_t temps_at;
};

/* DESIGN: the statements of `defer` are recorded per block and run at
   every exit of it, in reverse order of declaration. A `return` runs the
   scopes of the whole function, and `break` or `continue` those the loop
   encloses. Nothing unwinds. */
/* One exit action of a block: a deferred statement, the statement of an
   `undo`, the end of a local whose class has to be torn down, or the
   delete of the error a handler binds. */
struct exit_action {
    const struct stmt *stmt;
    const struct symbol *local; /* the local, or the name of the error */
    bool undo;                  /* `undo`: the error exits alone run it */
    bool error;                 /* delete the error in error_temp */
    uint32_t error_temp;
    const struct type *error_type;
    bool unlock;                /* `sync`: unlock the mutex in mutex. */
    uint32_t mutex;             /* the address of the lock. */
    /* `sync a, b`: the address of the second lock. Both go back
       through lower_unlock_pair_call. */
    bool pair;
    uint32_t second;
    /* The function of the runtime that unlocks, and RT_FUNCTION_COUNT
       where the action unlocks nothing. */
    enum rt_function unlock_fn;
    /* DESIGN: the `leave` hook of an instrumented function is an exit
       action of a scope around its body. Every exit therefore runs it,
       after the locals of the body are gone. An exit that gives an error
       runs `failed` before it. */
    bool leave;
    /* The end of the lifetime of the slot of a `let`, the temporary that
       IR_SLOT gave in slot. */
    bool life_end;
    uint32_t slot;
    /* The end of the value of received_type that a `recv` gave, whose
       address the slot holder holds, or zero once it ended. */
    bool received;
    uint32_t holder;
    const struct type *received_type;
    /* A `construct` that may fail: an exit that gives an error tears
       down what was built before it. See lower_unbuild. */
    bool unbuild;
};

/* Where lowering stands in a `construct` that may fail, relative to its
   call of the `construct` of its base. An error exit reads it to know
   what of the base part is built. */
enum base_stage {
    BASE_NOT_CALLED,    /* in the arguments of the call */
    BASE_FAILED,        /* on the error path of the call */
    BASE_CALLED         /* after the call, or in a body without one */
};

struct defers {
    struct exit_action *items;
    size_t count;
    size_t capacity;
    struct defers *outer;
};

/* Where a handler sends control, and where `yield` puts its value. */
struct handling {
    struct ir_block *join;      /* the block after the call */
    struct ir_operand out;      /* where the result is written */
    uint32_t error;             /* the error the handler binds */
    const struct type *error_type;  /* its class, or NULL */
    bool has_out;
    const struct defers *defers_at; /* the scope around the handler */
    struct handling *outer;
};

/* The one handler of a `try` block, which every failing call inside it
   reaches. */
struct try_scope {
    struct ir_block *handler;
    uint32_t error;             /* the temporary the error lands in */
    const struct defers *defers_at; /* the scope around the `try` block */
    struct try_scope *outer;
};

/* One pattern literal of the module. It holds the global of its bytes,
   their count and the global of its compiled Regex or ByteRegex. bytes
   marks a byte pattern. */
struct lower_pattern {
    uint32_t text;
    int64_t length;
    uint32_t slot;
    bool bytes;
};

/* A fresh value of type that a statement keeps to its end. holder is a
   slot that holds zero until the value is made, and then its address. */
struct statement_temp {
    uint32_t holder;
    const struct type *type;
};

/* A value of type that a `recv` of the function f gave, whose address
   the slot holder holds until it ends. */
struct received_value {
    const struct ir_function *f;
    uint32_t holder;
    const struct type *type;
};

struct lowerer {
    struct ir_module *m;
    const char *file;           /* the source path, for an assertion */
    uint32_t file_index;        /* the same path in the module's table */
    const char *module_name;
    /* The functions and the globals the library files brought, which
       come before those of the module. A copy of a generic of another
       module that one of them holds is used and not made again. */
    size_t first_function;
    size_t first_global;
    struct ir_function *f;
    struct ir_block *b;         /* NULL after a terminator */
    struct loop *loop;
    struct defers *defers;
    /* The exit actions run for an exit of the function, which ends the
       lifetime of every slot itself. */
    bool leaving;
    struct handling *handling;  /* the handler being lowered */
    struct try_scope *try_scope;
    struct ir_operand out_address;  /* the out parameter of a failing call */
    /* The out parameter of the `may fail` function being lowered, where
       `return v` puts what the function computed. */
    struct ir_operand result_out;
    const struct symbol *moved;     /* the local a `return` hands over */
    /* The fresh values the statements being lowered read through a field
       or pass as a receiver, which each statement tears down where it
       ends. Each has a slot that holds its address once it is made. */
    struct statement_temp *temps;
    size_t temp_count;
    size_t temp_capacity;
    /* The values the `recv` expressions of the function being lowered
       give, which `destroy` ends before their block does. */
    struct received_value *received;
    size_t received_count;
    size_t received_capacity;
    bool may_fail;              /* the function was written `may fail` */
    bool no_reflect;            /* --no-reflect: no field list */
    bool dev;                   /* --dev: every dispatch checks its table */
    bool hooks;                 /* the hook sites are written. */
    /* The memory of its own on the heap that an object is being built
       at in heap_function, whose `created` hook carries HOOK_ON_HEAP, or
       IR_NONE. lower_build_on_heap sets both. */
    struct ir_operand heap_object;
    const struct ir_function *heap_function;
    bool trace_marked;          /* code marked `trace` is instrumented. */
    bool trace_writes;          /* --trace writes: the changed hook. */
    /* The field of an object that the last address of a field lowered
       reached through a pointer, or of a class value, which an element of
       an array field and a field of a struct field lie inside. root_owner
       is NULL where no such field holds the place. place_address reads it
       for the `changed` hook. */
    struct ir_operand root_object;
    const struct type *root_owner;
    const struct name *root_field;
    const char *const *patterns;    /* --trace <pattern>. */
    size_t pattern_count;
    const char *version;        /* --package-version, of the descriptors. */
    /* The function being lowered when it is instrumented: the literal of
       its full name and the `self` it hooks. NULL where it is not. */
    const struct ir_global *trace_name;
    int64_t trace_name_length;
    struct ir_operand trace_self;
    /* The error of the exit that runs the deferred statements, which the
       `failed` hook takes. */
    struct ir_operand failing_error;
    /* DESIGN: R025 of "Rules of 2026-10-13". The `construct` that may
       fail under lowering, or NULL. base_call is its call of the
       `construct` of its base, the first statement of its body, or NULL.
       base_built is a temporary that holds 1 once that call gave no
       error, and base_stage says where lowering stands. */
    const struct item *unbuilds;
    const struct stmt *base_call;
    uint32_t base_built;
    enum base_stage base_stage;
    /* DESIGN: an anonymous function is lowered after the function it
       stands in, as a function of the module of its own. The list holds
       the ones met and not lowered yet, and count numbers each, which
       names it `<enclosing>.<count>`. */
    struct item **anonymous;
    /* The pattern literals of the module, which the function
       IR_PATTERNS_START compiles before main. */
    struct lower_pattern *regex_literals;
    size_t regex_count;
    size_t regex_capacity;
    size_t anonymous_count;
    size_t anonymous_capacity;
    size_t anonymous_named;
};

/* The alignment of the memory of malloc on every target. `alloc(T, n)` of
   a type that `align(N)` raises above it takes its memory from the
   runtime, by R050 of "Rules of 2026-10-13". */
#define LOWER_MALLOC_ALIGN 16

/* A place is where an assignment writes: a variable that lives in a
   temporary, or an address in memory. */
struct place {
    bool in_temp;
    uint32_t temp;
    struct ir_operand address;      /* of a bitfield: of its aggregate */
    enum ir_type type;
    const struct type *of;          /* the type of the value */
    bool bitfield;
    uint32_t agg;                   /* bitfield */
    uint32_t field;                 /* bitfield */
    const struct struct_field *bits; /* bitfield: its declaration */
    /* A field of a struct or a class: the start of the value that holds
       it and its type. The `changed` hook takes both. */
    struct ir_operand object;
    const struct type *owner;
    /* The field of the object whose array or struct value holds the
       place in place, or a NULL root_owner. The `changed` hook takes it
       where the owner is no instrumented class. */
    struct ir_operand root_object;
    const struct type *root_owner;
    const struct name *root_field;
    /* The type of "Aliasing of views" that a load or a store of the place
       reads memory as, and the field of it, see ir_type_access. */
    struct ir_vtype typed;
    uint32_t member;
};

/* The kinds of enum anti_check in src/rt/fail.h, in its order. The unit test
   records_check_kinds pins the two together. */
enum check_kind {
    CHECK_BOUNDS, CHECK_OVERFLOW, CHECK_VALUE, CHECK_VALUE_U, CHECK_LEFT,
    CHECK_LEFT_U, CHECK_SHIFT, CHECK_TEXT
};

/* ANTI_HOOK_ON_HEAP of src/rt/object.h, which records_hook_entries pins. */
#define HOOK_ON_HEAP 0x100

/* The nine hooks of enum anti_hook in src/rt/object.h, in its order. The
   unit test records_hook_entries pins the two together, and pins the
   entries they take in the table of every class. */
enum hook_kind {
    HOOK_CREATED, HOOK_DESTROYED, HOOK_COPIED, HOOK_DISPATCHED, HOOK_JOINED,
    HOOK_ENTER, HOOK_LEAVE, HOOK_FAILED, HOOK_CHANGED, HOOK_COUNT
};

/* DESIGN: the table of a class holds the class descriptor at entry 0 and
   one entry per public function of its chain. The entries of the base
   come first, in declaration order. The class's own entries follow. One
   name therefore keeps one index in every class of a chain. A call
   through a base pointer reads the entry the derived class filled. A
   `concrete fn` takes the entry of the function it replaces. An
   `abstract fn` leaves its entry zero until a class fills it. */

/* The entries of the primary table of a class, struct table_entry of
   sema.h, which sema_table_of orders for lowering and the C header. */
struct table {
    struct table_entry *entries;
    size_t count;
};

/* lower.c */

struct ir_operand lower_none(void);
struct ir_operand lower_temp(const struct lowerer *l, uint32_t t);
enum ir_type lower_ir_type_of(const struct type *t);
bool lower_is_aggregate(const struct type *t);
uint32_t lower_agg_of(struct lowerer *l, const struct type *t);
struct ir_vtype lower_vtype_of(struct lowerer *l, const struct type *t);
struct ir_operand lower_size_operand(struct lowerer *l, const struct type *t);
bool lower_narrows(enum ir_type from, enum ir_type to);
struct ir_block *lower_new_block(struct lowerer *l);
char *lower_cstr(const struct name *name);
struct ir_function *lower_find_function(const struct ir_module *m,
                                        const char *module, const char *name);
struct ir_global *lower_find_global(const struct ir_module *m,
                                    const char *module, const char *name);
char *lower_copy_text(const struct text *t);
uint32_t lower_result_agg(struct lowerer *l, const struct type *t);
void lower_add_param(struct lowerer *l, struct ir_function *f,
                     const struct type *t);
void lower_add_params(struct lowerer *l, struct ir_function *f,
                      const struct type *t, const struct symbol *sym);
void lower_mark_allocates(struct ir_function *f);
struct ir_function *lower_c_function(struct lowerer *l, const char *name,
                                     enum ir_type result, enum ir_type param);
struct ir_function *lower_callee_function(struct lowerer *l,
                                          const struct symbol *sym);
const struct ir_function *lower_signature(struct lowerer *l,
                                          const struct type *t);
const struct ir_function *lower_provider_signature(struct lowerer *l);
bool lower_is_context(const struct type *t);
/* Whether t is an aggregate that may be `none`, which its first word
   says: a function with its context. */
bool lower_none_in_first_word(const struct type *t);
/* The flag byte of the `?T` of type t at address, as an I8. */
struct ir_operand lower_optional_flag(struct lowerer *l, const struct type *t,
                                      struct ir_operand address);
/* Write the flag of the `?T` of type t at address, and of each `?T`
   inside it down to the type value that stands at offset 0. */
void lower_set_optional(struct lowerer *l, const struct type *t,
                        const struct type *value, struct ir_operand address,
                        int flag);
const struct ir_function *lower_context_signature(struct lowerer *l,
                                                  const struct type *t);
/* The thunk through which an exported function calls a callback of C
   with the context C gave it, whose context is the address of a slot of
   two words: the callback and that context. */
struct ir_function *lower_c_callback(struct lowerer *l, const struct type *t);
void lower_push_argument(struct lowerer *l, struct ir_operand *args,
                         size_t *count, struct ir_operand value,
                         const struct type *param);
struct ir_operand lower_context_word(struct lowerer *l, const struct type *t,
                                     struct ir_operand pair);
const struct ir_function *lower_bound_signature(struct lowerer *l,
                                                const struct type *t);
double lower_float_literal(const struct expr *literal, enum ir_type type);
struct ir_operand lower_constant(struct lowerer *l,
                                 const struct const_value *v,
                                 enum ir_type type);
struct ir_operand lower_offset_address(struct lowerer *l,
                                       struct ir_operand address,
                                       struct ir_operand offset);
struct ir_operand lower_field_at(struct lowerer *l, struct ir_operand address,
                                 struct ir_operand offset);
struct ir_operand lower_zero(void);
const struct type *lower_field_owner(const struct type *t,
                                     const struct name *name);
bool lower_name_is(const struct name *name, const char *text);
extern const struct name lower_len_name;
extern const struct name lower_entry_name;
struct ir_operand lower_field_offset(struct lowerer *l, const struct type *s,
                                     const struct name *name);
struct ir_operand lower_element_offset(struct lowerer *l,
                                       const struct type *t, uint64_t index);
const struct ir_global *lower_literal_global(struct lowerer *l,
                                             const struct token_text *text);
struct ir_operand lower_literal_address(struct lowerer *l,
                                        const struct token_text *text);
uint32_t lower_table_agg(struct lowerer *l, size_t n);
const struct type *lower_struct_of_expr(const struct expr *e);
bool lower_bound_is_direct(const struct expr *e, const struct type *s);
struct ir_operand lower_new_memory(struct lowerer *l, const struct type *t,
                                   struct ir_operand size);
struct ir_operand lower_rt_call(struct lowerer *l, enum rt_function f,
                                const struct ir_operand *args);
/* lower_rt_call with the result read as result, which holds the bits of
   the result of the row: a pointer, or a bool of a compare and swap, for
   the i64 that the runtime gives back. */
struct ir_operand lower_rt_call_as(struct lowerer *l, enum rt_function f,
                                   enum ir_type result,
                                   const struct ir_operand *args);
struct ir_operand lower_slice_length(struct lowerer *l, struct ir_operand p,
                                     const struct type *slice);
struct ir_function *lower_rt_declare(struct lowerer *l, enum rt_function f);
struct ir_operand lower_object_call(struct lowerer *l, enum rt_function f,
                                    struct ir_operand object,
                                    const struct type *t);
size_t lower_globals_of_module(struct lowerer *l);

/* DESIGN: the values a load of type t may read, from low up to high and
   without it, for the !range of a load and range() of a result in
   "Arithmetic, addresses and ranges" of
   docs/work-order-llvm-optimization.md. A bool holds 0 or 1, since no
   operation makes another byte of one and `as` refuses to make one from
   an integer. An enum holds one of its values, which a dev build checks
   where `as` makes one, and 0, the value of memory that `alloc` zeroed
   before the program wrote the field. A range that covers its whole type
   and an enum whose integer follows the target give no range. */
bool lower_range_of(const struct type *t, uint64_t *low, uint64_t *high);
/* A load of a value of type t from address, with its range. */
struct ir_operand lower_load_value(struct lowerer *l, const struct type *t,
                                   struct ir_operand address);

/* lower_place.c */

struct ir_operand lower_field_address(struct lowerer *l,
                                      const struct expr *e);
struct ir_operand lower_first_element(struct lowerer *l, const struct expr *e,
                                      struct ir_operand *length);
struct ir_operand lower_element_address(struct lowerer *l,
                                        const struct expr *e);
struct ir_global *lower_static_global(struct lowerer *l,
                                      const struct symbol *sym);
bool lower_place(struct lowerer *l, const struct expr *e,
                 struct place *p);
struct ir_operand lower_const_address(struct lowerer *l,
                                      const struct const_value *v,
                                      const struct type *t);
/* Write the constant v of type t to dest. */
void lower_store_constant(struct lowerer *l, const struct type *t,
                          const struct const_value *v, struct ir_operand dest);
const struct const_value *lower_location_value(struct lowerer *l,
                                               struct pos pos,
                                               const struct type *t);
struct ir_operand lower_read_place(struct lowerer *l, const struct place *p);


/* lower_check.c */

const struct ir_global *lower_check_text(struct lowerer *l, int line,
                                         const char *operation);
struct ir_operand lower_widen_operand(struct lowerer *l, struct ir_operand v,
                                      const struct type *t);
void lower_check_branch(struct lowerer *l, struct ir_operand cond, bool bad,
                        const struct ir_global *text, enum check_kind kind,
                        struct ir_operand a, struct ir_operand b,
                        const struct type *widen);
/* Unary `-` of the signed integer v of type t, with the overflow check
   of a dev build. */
struct ir_operand lower_negate_checked(struct lowerer *l,
                                       const struct type *t,
                                       struct ir_operand v, int line);
struct ir_operand lower_binary_checks(struct lowerer *l, enum token_kind op,
                                      const struct type *t,
                                      struct ir_operand left,
                                      struct ir_operand right, int line);
void lower_bounds_check(struct lowerer *l, const struct expr *e,
                        struct ir_operand index, struct ir_operand length);
/* The check of a dev build that v fits the width of the bitfield field,
   and v held to the ends of that width. */
void lower_bitfield_check(struct lowerer *l, const struct struct_field *field,
                          struct ir_operand v, int line);
struct ir_operand lower_bitfield_saturate(struct lowerer *l,
                                          const struct struct_field *field,
                                          struct ir_operand v);
void lower_slice_bounds_check(struct lowerer *l, const struct expr *e,
                              struct ir_operand low, struct ir_operand high,
                              struct ir_operand whole);
void lower_check_table(struct lowerer *l, struct ir_operand table,
                       const struct type *t);
/* The check of a dev build that the integer, char or enum v of type from
   is a value of type to, for `v as to`. */
void lower_narrow_check(struct lowerer *l, const struct expr *e,
                        const struct type *from, const struct type *to,
                        struct ir_operand v);

/* lower_hook.c */

void lower_hook_object(struct lowerer *l, enum hook_kind hook,
                       struct ir_operand object);
struct ir_operand lower_build_on_heap(struct lowerer *l,
                                      struct ir_operand at);
bool lower_traced_class(const struct lowerer *l, const struct type *t);
void lower_hook_call(struct lowerer *l, enum hook_kind hook);
void lower_hook_failed(struct lowerer *l, struct ir_operand err);
void lower_hook_copied(struct lowerer *l, struct ir_operand made,
                       struct ir_operand from);
void lower_hook_changed(struct lowerer *l, const struct place *p,
                        const struct expr *target);

/* lower_function.c */

void lower_function(struct lowerer *l, const struct item *it);
struct ir_operand lower_pair(struct lowerer *l, const struct type *t,
                             struct ir_operand code,
                             struct ir_operand context);
struct ir_operand lower_closure(struct lowerer *l,
                                const struct expr *e);
const struct stmt *lower_base_construct_call(const struct item *it);

/* lower_pattern.c */

struct ir_operand lower_pattern(struct lowerer *l, const struct expr *e);
void lower_patterns_start(struct lowerer *l);

/* lower_class.c */

struct ir_block *lower_when_made(struct lowerer *l, struct ir_operand p);
struct ir_function *lower_reach_thunk(struct lowerer *l,
                                      const struct struct_field *sub,
                                      const struct symbol *sym);
void lower_run_construct(struct lowerer *l, const struct type *t,
                         struct ir_operand dest);
void lower_store_interface_tables(struct lowerer *l, const struct type *t,
                                  struct ir_operand dest);
bool lower_has_default(const struct struct_field *field);
void lower_init_name(const struct type *t, bool exported, struct text *out);
void lower_store_field_default(struct lowerer *l, const struct type *owner,
                               size_t i, struct ir_operand object);
struct ir_operand lower_construct(struct lowerer *l,
                                  const struct expr *e,
                                  struct ir_operand dest);
void lower_singleton_get(struct lowerer *l, const struct item *it);
void lower_class_init(struct lowerer *l, const struct item *it);
void lower_class_construct(struct lowerer *l, const struct item *it);
const struct item *lower_find_member_fn(const struct type *t,
                                        const struct name *name);
struct ir_function *lower_interface_thunk(struct lowerer *l,
                                          const struct type *t,
                                          const struct struct_field *sub,
                                          const struct item *fn);

/* lower_desc.c */

bool lower_same_name(const struct name *a, const struct name *b);
size_t lower_table_index(const struct type *t, const struct name *name,
                         size_t params);
/* Record in the module that the code reads entry slot, the function
   name with params parameters, from the table of the class t. */
void lower_note_table_read(struct lowerer *l, const struct type *t,
                           const struct name *name, size_t params,
                           size_t slot);
struct ir_operand lower_entry_offset(struct lowerer *l, size_t index);
uint32_t lower_fields_agg(struct lowerer *l, size_t n);
uint32_t lower_descriptor_agg(struct lowerer *l);
/* The descriptor of module, which every module that names it writes and
   the link keeps once. */
struct ir_global *lower_module_descriptor(struct lowerer *l,
                                          const char *module);
uint32_t lower_class_depth(const struct type *t);
/* DESIGN: the end of the name of a part the compiler writes for a class,
   `<Class>.<part>:written`. The init of the class, its table, its
   descriptor and the rest of its data carry it, apart from the data an
   export class exports under a C name. A function and a static
   of the class are `<Class>.<name>`, and a name a program writes holds a
   `:` only as `<operator>:<Type>` of an operator at module level, with no
   `.` before it. No member of a class then takes the name of a part, as
   `pub fn init(self)` took that of the init before (T209). The teardown,
   the copy, `equals` and `hash` keep `<Class>.<entry>`: each fills the
   entry of the root's table of its name, which a class declares only as
   that entry, and a chain that declares `copy` gets `copy:written`. */
#define LOWER_WRITTEN IR_WRITTEN
/* Append to out the name of the part `part` of class t. */
void lower_class_part(struct text *out, const struct type *t,
                      const char *part);
/* DESIGN: a part of the sub-object of the interface field `s` of a class
   is `<Class>.s:<part>`: its table `Circle.dr:table:written`, its
   descriptor and the thunk `Circle.dr:draw.thunk`. A type nested in the
   class may take the name of the field, `Circle.dr`, and its own parts are
   `Circle.dr.<part>:written`, so the `:` after the field keeps the two
   apart (T216). An export class keeps the C name `Circle_dr_table` of the
   table and the descriptor it exports. */
#define LOWER_SUB_PART ":"
/* Append to out `<field>:`, which every part of the sub-object of the
   field sub starts with. */
void lower_sub_object(struct text *out, const struct struct_field *sub);
struct ir_global *lower_class_global(struct lowerer *l, const struct type *t,
                                     const char *suffix, char **module_out,
                                     char **name_out);
bool lower_listed_field(const struct struct_field *f);
size_t lower_own_fields(const struct type *t);
struct ir_global *lower_class_fields(struct lowerer *l,
                                     const struct type *t);
struct ir_global *lower_class_descriptor(struct lowerer *l,
                                         const struct type *t);
struct ir_global *lower_struct_descriptor(struct lowerer *l,
                                          const struct type *t);
bool lower_has_body(const struct item *fn);
struct ir_function *lower_class_function(struct lowerer *l,
                                         const struct type *t,
                                         const char *part);
const struct item *lower_level_fn(const struct type *t,
                                  const struct name *name);
const struct item *lower_declared_copy(const struct type *t);
/* The copy the compiler writes for the class t, which fills the copy
   entry of its table and runs the `copy` its chain declares last. */
struct ir_function *lower_written_copy(struct lowerer *l,
                                       const struct type *t);
struct ir_global *lower_class_table(struct lowerer *l, const struct type *t);
struct ir_global *lower_interface_table(struct lowerer *l,
                                        const struct type *t,
                                        const struct struct_field *sub);
bool lower_defines(const struct lowerer *l, const struct type *t,
                   const char *module);
struct ir_operand lower_static_descriptor(struct lowerer *l,
                                          const struct type *t);
void lower_class_record(struct lowerer *l, const struct module *module,
                        const struct item *it);

/* lower_expr.c */

void lower_store_value(struct lowerer *l, const struct type *t,
                       const struct expr *e, struct ir_operand address);
struct ir_operand lower_load_tag(struct lowerer *l, const struct type *v,
                                 struct ir_operand address);
/* Write the number of case index of the variant v as the tag at address. */
void lower_store_tag(struct lowerer *l, const struct type *v,
                     struct ir_operand address, size_t index);
struct ir_operand lower_case_address(struct lowerer *l, const struct type *v,
                                     struct ir_operand address);
void lower_build_into(struct lowerer *l, const struct expr *e,
                      struct ir_operand dest);
void lower_bind_value(struct lowerer *l, struct symbol *sym,
                      struct ir_operand v);
void lower_bind_cursor(struct lowerer *l, const struct iteration *it);
struct ir_operand lower_address(struct lowerer *l,
                                const struct expr *e);
enum ir_op lower_binary_op(enum token_kind op, const struct type *t);
bool lower_is_comparison(enum token_kind op);
struct ir_operand lower_shift_wrap(struct lowerer *l, const struct type *t,
                                   struct ir_operand value,
                                   struct ir_operand count);
struct ir_operand lower_flag_operation(struct lowerer *l,
                                       const struct expr *e,
                                       uint8_t want,
                                       struct ir_operand flags[4]);
struct ir_operand lower_load_table(struct lowerer *l, struct ir_operand p,
                                   const struct type *t);
const struct type *lower_integer_form(const struct type *t);
uint32_t lower_sym_of(struct lowerer *l, const struct symbolic *s);
struct ir_operand lower_argument(struct lowerer *l,
                                 const struct expr *arg);
struct ir_operand lower_call(struct lowerer *l, const struct expr *e);
struct ir_operand lower_expr(struct lowerer *l, const struct expr *e);
void lower_branch(struct lowerer *l, const struct expr *e,
                  struct ir_block *then_block,
                  struct ir_block *else_block);

/* A comparison op of two `str` values at a and b, of type t. */
struct ir_operand lower_compare_text(struct lowerer *l, enum token_kind op,
                                     const struct type *t,
                                     struct ir_operand a, struct ir_operand b);
/* The copy of every part of the value lent of an iterator at src into the
   tuple copy at dest. A lent part gives what it points at. */
void lower_copy_parts(struct lowerer *l, const struct type *lent,
                      const struct type *copy, struct ir_operand src,
                      struct ir_operand dest);
/* Tear down the call results and the literals among the count arguments
   args, lowered to values, that the call of sym with type fn took at
   parameters that neither keep them nor take a pointer. The first
   argument stands at parameter first. */
void lower_drop_arguments(struct lowerer *l, const struct symbol *sym,
                          const struct type *fn, const struct expr *const *args,
                          const struct ir_operand *values, size_t count,
                          size_t first);
/* Whether lower_drop_arguments tears down the argument arg at the
   parameter index of the call of sym with type fn. */
bool lower_drops_argument(const struct symbol *sym, const struct type *fn,
                          size_t index, const struct expr *arg);

/* The class pointer v of e moved to the interface sub-object that
   e->to_iface names. Where may_be_none holds, `none` stays `none`. */
struct ir_operand lower_to_interface(struct lowerer *l, const struct expr *e,
                                    struct ir_operand v, bool may_be_none);

/* lower_error.c */
void lower_bind_error(struct lowerer *l, struct symbol *sym, uint32_t error);

/* The value of the call e, whose error a handler takes, written into a
   slot of the frame whose tables are zeroed first. An aggregate is the
   address of its slot. */
struct ir_operand lower_handled_operand(struct lowerer *l,
                                        const struct expr *e);
void lower_handle_error(struct lowerer *l, const struct expr *call,
                        struct ir_operand err, struct ir_operand out,
                        bool has_out, struct ir_operand release);
/* lower_handle_error, and where converts moves to an interface, the
   move of the pointer in out on the success path alone. */
void lower_handle_converted(struct lowerer *l, const struct expr *call,
                            struct ir_operand err, struct ir_operand out,
                            bool has_out, struct ir_operand release,
                            const struct expr *converts);
/* Move the pointer in slot to the sub-object of the interface value
   converts to. */
void lower_convert_in_place(struct lowerer *l, const struct expr *value,
                            struct ir_operand slot);
/* Whether e converts to its interface in its slot. */
bool lower_converts_in_place(const struct expr *e);
bool lower_is_handled_call(const struct expr *e);
void lower_handler(struct lowerer *l, const struct handler *h,
                   uint32_t error, const struct type *error_type,
                   struct handling *handling);
void lower_pointer_guard(struct lowerer *l, const struct stmt *s);
void lower_guard_missing(struct lowerer *l, const struct stmt *s,
                         struct ir_block *join);
void lower_fail(struct lowerer *l, const struct stmt *s);

/* lower_worker.c */

struct ir_operand lower_dispatch(struct lowerer *l,
                                 const struct expr *e);
struct ir_operand lower_join(struct lowerer *l, const struct expr *e);
struct ir_operand lower_parallel(struct lowerer *l,
                                 const struct expr *e);

/* lower_sync.c */

void lower_zero_lock(struct lowerer *l, const struct type *t,
                     struct ir_operand at);
struct ir_operand lower_object_lock_address(struct lowerer *l,
                                            const struct type *t,
                                            struct ir_operand object);
void lower_hold_lock(struct lowerer *l, struct ir_operand at, bool object,
                     int line);
void lower_object_lock_call(struct lowerer *l, struct ir_operand at, int line);
void lower_object_unlock_call(struct lowerer *l, struct ir_operand at);
void lower_lock_pair_call(struct lowerer *l, struct ir_operand a,
                          struct ir_operand b, int line);
void lower_unlock_pair_call(struct lowerer *l, struct ir_operand a,
                            struct ir_operand b);
struct ir_operand lower_sync_op(struct lowerer *l,
                                const struct expr *e);
void lower_sync(struct lowerer *l, const struct stmt *s);
void lower_select(struct lowerer *l, const struct stmt *s);

/* lower_stmt.c */

void lower_push_leave_action(struct lowerer *l);
void lower_push_unbuild_action(struct lowerer *l);
void lower_push_own_action(struct lowerer *l, const struct symbol *param);
struct ir_operand lower_move_argument(struct lowerer *l, const struct expr *arg,
                                      struct ir_operand value);
void lower_clear_moved(struct lowerer *l, const struct expr *value);
/* Whether e makes a fresh value at each use: a call, a literal, a class
   literal that defaults a parameter, `dup(x)` of a value, `as` of a
   fresh value to its own type or `a ?? b` of two fresh sides. */
bool lower_is_fresh(const struct expr *e);
/* Keep the fresh value that expression e gave at address to the end of
   its statement, when e is a call result or a literal whose type has a
   teardown. */
void lower_keep_temp(struct lowerer *l, const struct expr *e,
                     struct ir_operand address);
/* Keep the value of type type at address to the end of its statement,
   which tears it down, on the path that reaches this point alone. */
void lower_keep_value(struct lowerer *l, const struct type *type,
                      struct ir_operand address);
/* The value of type t that a `recv` gave into its slot, whose address
   the slot holder holds, belongs to the block that holds the `recv`. */
void lower_push_received(struct lowerer *l, uint32_t holder,
                         const struct type *t);
/* Tear down the value of type t whose address holder holds, unless it is
   zero, and write zero there. */
void lower_end_received(struct lowerer *l, uint32_t holder,
                        const struct type *t);
/* `destroy(p)` of a value of type t ended it. A value that a `recv` gave
   at p is no longer for its block to tear down. */
void lower_forget_received(struct lowerer *l, const struct type *t,
                           struct ir_operand p);
/* Tear down the values kept since mark, last first. pop forgets them,
   which the end of a statement does and an exit of the function does
   not, since other paths still reach them. */
void lower_end_temps(struct lowerer *l, size_t mark, bool pop);
void lower_run_defers(struct lowerer *l, const struct defers *scope,
                      bool failing);
void lower_block(struct lowerer *l, const struct block *b);
void lower_reserve_slots(struct lowerer *l, struct ir_block *entry,
                         const struct block *b);
bool lower_has_defers(const struct lowerer *l);
void lower_push_error_action(struct lowerer *l, const struct symbol *sym,
                             uint32_t error, const struct type *error_type);
void lower_push_unlock_action(struct lowerer *l, uint32_t mutex,
                              enum rt_function unlock_fn);
void lower_jump_to_join(struct lowerer *l, struct ir_block **join);
void lower_stmt(struct lowerer *l, const struct stmt *s);
void lower_run_defers_to(struct lowerer *l, const struct defers *stop,
                         bool failing);

/* lower_eq.c */

/* How the default `==` and the default hash take a part of a value of
   type t. Both switch over every kind without a default case, so a kind
   one of them leaves out is a warning. */
enum lower_part {
    LOWER_PART_NONE,     /* a lock, an array of locks: no data */
    LOWER_PART_VALUE,    /* a scalar, read as lower_part_scalar gives it */
    LOWER_PART_TEXT,     /* a `str`: its bytes */
    LOWER_PART_VIEW,     /* a slice: its address and its length */
    LOWER_PART_CODE,     /* a function with its context: its code */
    LOWER_PART_OWN,      /* a type with an operator the checker listed */
    LOWER_PART_CLASS,    /* a class value: the function of its chain */
    LOWER_PART_PATTERN,  /* a Regex: its text and its mode */
    LOWER_PART_UNION,    /* a union without an operator: its bytes */
    LOWER_PART_FIELDS,   /* a struct or a tuple: its fields in order */
    LOWER_PART_ARRAY,    /* an array: its elements through every level */
    LOWER_PART_CASES,    /* a variant: its tag, then the fields of its case */
    LOWER_PART_OPTIONAL  /* a `?T`: its flag, then the value it holds */
};

/* The kind of a part of type t. calls holds the count operator calls the
   checker gave the default, and *own receives the one of t for
   LOWER_PART_OWN. */
enum lower_part lower_part_of(const struct type *t, struct expr *const *calls,
                              size_t count, const struct expr **own);

/* The scalar v of type t as the default `==` and hash read it, with its
   IR type in *type. An `f16` reads as its `f32`. */
struct ir_operand lower_part_scalar(struct lowerer *l, const struct type *t,
                                    struct ir_operand v, enum ir_type *type);

/* Whether the field f of a struct, a tuple or a case holds no part of the
   value: a unit break or a lock. */
bool lower_field_skipped(const struct struct_field *f);

/* How the default `equals` and `hash` of a class take the field f. */
enum lower_member {
    LOWER_MEMBER_NONE,     /* no part of the value, a lock or a union */
    LOWER_MEMBER_BITS,     /* a bitfield: its value */
    LOWER_MEMBER_ELEMENTS, /* an `own` slice: its elements */
    LOWER_MEMBER_SNAPSHOT, /* an `own fn`: its code and its snapshot */
    LOWER_MEMBER_TARGET,   /* an `own` pointer: what it points at */
    LOWER_MEMBER_PART      /* every other field: as a part of a struct */
};

/* The function of the root that a value of the class t reaches through
   its own table, `anti_lang_Object_equals` or `anti_lang_Object_hash`
   for the name `equals` or `hash`. */
const struct symbol *lower_root_fn(const struct type *t,
                                   const struct name *name);

enum lower_member lower_member_of(const struct struct_field *f);

/* The default `==` or `!=` e, which the checker marked `equals`. */
struct ir_operand lower_equals(struct lowerer *l, const struct expr *e);

/* Write the default `equals` of the class it, from the checked `==` the
   checker gave it. */
void lower_class_equals(struct lowerer *l, const struct item *it);

/* lower_hash.c */

/* The default hash of the receiver of e, a call that the checker marked
   `hashes`. */
struct ir_operand lower_hash(struct lowerer *l, const struct expr *e);

/* Write the default `hash` of the class it, from the checked `x.hash()`
   the checker gave it. */
void lower_class_hash(struct lowerer *l, const struct item *it);

/* lower_simd.c */

struct ir_operand lower_simd_compound(struct lowerer *l, enum token_kind op,
                                      const struct type *t,
                                      struct ir_operand old,
                                      struct ir_operand v, int line);
struct ir_operand lower_simd_binary(struct lowerer *l,
                                    const struct expr *e);
struct ir_operand lower_simd_unary(struct lowerer *l,
                                   const struct expr *e);
struct ir_operand lower_simd_cast(struct lowerer *l,
                                  const struct expr *e);
struct ir_operand lower_simd(struct lowerer *l, const struct expr *e);

/* lower_owning.c */

/* The teardown of the value of type t at at, part by part for a struct,
   a tuple, an array and a `?T`. A class value runs its teardown, which
   gives what it owns back to the allocator from. made_only passes over a
   class value whose table is zero, which moved away or was never made.
   The caller asks sema_needs_teardown first. */
void lower_destroy_owned(struct lowerer *l, const struct type *t,
                         struct ir_operand at, struct ir_operand from,
                         bool made_only);
/* The `own` pointer or slice field that the place e names, or NULL. */
const struct struct_field *lower_own_field(const struct expr *e);
/* `=` to the `own` pointer or slice of type t at at, which is about to
   take a buffer whose address is next. */
void lower_replace_buffer(struct lowerer *l, const struct type *t,
                          struct ir_operand at, struct ir_operand next);
/* `take(x.f)`, e, which gives the pointer the field held and leaves
   `none` there. */
struct ir_operand lower_take(struct lowerer *l, const struct expr *e);
/* The copy of what the value of type t at from owns into the value at
   into, whose bytes are already the same. Each class value, each `own fn`
   and each part that holds one is copied as `dup` copies it. */
void lower_copy_owned(struct lowerer *l, const struct type *t,
                      struct ir_operand from, struct ir_operand into);
/* Clear what the value of type t at at would tear down, so that its
   teardown passes over it. That is the table of each class value, the
   flag of each `?T` and the snapshot of each `own fn`. The caller asks
   sema_needs_teardown first. */
void lower_clear_owned(struct lowerer *l, const struct type *t,
                       struct ir_operand at);
/* The clear of memory of type t at at that holds no value yet, the slot
   a failing call writes through its out pointer. The caller asks
   sema_needs_teardown first. */
void lower_init_owned(struct lowerer *l, const struct type *t,
                      struct ir_operand at);
/* The count of elements of the innermost element type of the array t. */
struct ir_operand lower_array_count(struct lowerer *l, const struct type *t);
void lower_dup_snapshot(struct lowerer *l, const struct type *t,
                        struct ir_operand from, struct ir_operand into);
/* Store the table of the class t and those of its interfaces into the
   object at dest. */
void lower_store_tables(struct lowerer *l, const struct type *t,
                        struct ir_operand dest);
/* The functions `Class.destroy` and `Class.copy` of the class t. */
void lower_class_teardown(struct lowerer *l, const struct type *t);
bool lower_chain_unbuilds(const struct type *t);
void lower_unbuild(struct lowerer *l);
void lower_class_copy(struct lowerer *l, const struct type *t);
/* Write the tables, the fields the literal lit names and the defaults of
   every other field into the new object of type t at dest. */
void lower_prepare_object(struct lowerer *l, const struct type *t,
                          const struct expr *lit, struct ir_operand dest);
/* The same from value, the constant of a class literal. */
void lower_prepare_value(struct lowerer *l, const struct type *t,
                         const struct const_value *value,
                         struct ir_operand dest);

#endif
