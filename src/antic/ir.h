#ifndef ANTIC_IR_H
#define ANTIC_IR_H

/* The intermediate representation of antic: typed three-address code in
   functions of basic blocks. It is the same for all six targets. It holds
   no register, no calling convention and no symbol mangling, because the
   back end decides those per target. */

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arena.h"
#include "attributes.h"
#include "text.h"

/* DESIGN: the IR records types, never sizes, offsets or register classes.
   A size, an offset or an array stride is a symbolic value that names the
   type. The back end folds it after it lays out the types for its target,
   so a library file holds the same bytes on every host. */

/* Scalar value types. bool is i8, char is i32, and every pointer and
   function pointer is ptr. Signedness lives in the operations. */
enum ir_type {
    IR_VOID,
    IR_I8,
    IR_I16,
    IR_I32,
    IR_I64,
    IR_F32,
    IR_F64,
    IR_PTR,
    IR_AGG,     /* a struct, union, array, str or slice passed by value. */
    IR_CLONG,   /* c_long and c_ulong: 32 bits on Windows, else 64. */
    IR_CWCHAR,  /* c_wchar: 16 bits on Windows, else 32. */
    IR_LOCK     /* the word of a Mutex: 64 bits on Windows, else 32. */
};

#define IR_NO_AGG UINT32_MAX

/* The type of a value in memory: a scalar, or IR_AGG with the index of an
   aggregate in the module's type table. */
struct ir_vtype {
    enum ir_type type;
    uint32_t agg;
};

enum ir_agg_kind { IR_AGG_STRUCT, IR_AGG_UNION, IR_AGG_ARRAY };

/* How a parameter of 8 or 16 bits extends to 32 bits. The IR keeps
   signedness in operations, and a parameter has none, so the signature
   records it for the conventions whose callers extend. */
enum ir_ext { IR_EXT_NONE, IR_EXT_SIGN, IR_EXT_ZERO };

/* A field of a struct or union, or the element of an array. A bitfield
   has a width in bits and extends by its signedness when it is read. */
struct ir_field {
    const char *name;               /* NULL for an array element */
    struct ir_vtype type;
    uint8_t bits;                   /* 0 for a field that is not a bitfield */
    enum ir_ext ext;
    bool atomic;                    /* `atomic`: read and written by calls */
};

/* The form of the type an aggregate stands for, which a message names. */
enum ir_agg_form {
    IR_FORM_NONE,       /* a str, a slice, an array, a tuple, a ?T, a pair */
    IR_FORM_STRUCT,
    IR_FORM_UNION,
    IR_FORM_CLASS,
    IR_FORM_VARIANT
};

/* An aggregate type. A struct or union lists its fields, and an array has
   one field for its element and a symbolic length. */
struct ir_aggtype {
    enum ir_agg_kind kind;
    const char *name;               /* main.Vec2, str, []i32 or [4]i32 */
    /* DESIGN: the module that declares a struct, a union, a class or a
       variant, and the form of that type, NULL and IR_FORM_NONE for any
       other aggregate. A nested type has the name of its class before its
       own, so the name alone does not tell its module, and the reader of
       a library file compares the modules of two aggregates of one name.
       See add_agg in ir.c. */
    const char *module;
    enum ir_agg_form form;
    struct ir_field *fields;
    size_t field_count;
    bool packed;
    /* DESIGN: a simd struct is a struct of lanes of one scalar type. The
       back end aligns it to its size or to sixteen, whichever is less.
       It passes it in vector registers where its convention passes the
       vector type of C. */
    bool simd;
    uint64_t align;                 /* the N of align(N), or 0 */
    uint32_t length;                /* IR_AGG_ARRAY: a symbolic value */
    const char *length_text;        /* IR_AGG_ARRAY: the length as written */
};

enum ir_sym_kind {
    IR_SYM_INT,         /* a number */
    IR_SYM_SIZE_OF,     /* size_of T */
    IR_SYM_OFFSET_OF,   /* offset_of T.f */
    IR_SYM_OP           /* an operation on one or two symbolic values */
};

/* A symbolic value, an integer that depends on the target. */
struct ir_sym {
    enum ir_sym_kind kind;
    enum ir_type type;
    uint64_t value;                 /* IR_SYM_INT */
    struct ir_vtype of;             /* IR_SYM_SIZE_OF, IR_SYM_OFFSET_OF */
    uint32_t field;                 /* IR_SYM_OFFSET_OF */
    int op;                         /* IR_SYM_OP, an enum ir_op */
    uint32_t a;                     /* IR_SYM_OP */
    uint32_t b;                     /* IR_SYM_OP, IR_NO_AGG for one operand */
};

enum ir_op {
    /* result = op a, b: both operands and the result have the same type */
    IR_ADD, IR_SUB, IR_MUL, IR_SDIV, IR_UDIV, IR_SREM, IR_UREM,
    IR_AND, IR_OR, IR_XOR, IR_SHL, IR_SHR_S, IR_SHR_U,
    IR_FADD, IR_FSUB, IR_FMUL, IR_FDIV,
    /* result = op a */
    IR_NEG, IR_NOT, IR_FNEG, IR_COPY,
    /* result i8 = op a, b: 1 when the comparison holds, else 0 */
    IR_EQ, IR_NE, IR_SLT, IR_SLE, IR_SGT, IR_SGE,
    IR_ULT, IR_ULE, IR_UGT, IR_UGE,
    IR_FEQ, IR_FNE, IR_FLT, IR_FLE, IR_FGT, IR_FGE,
    /* result = op a, b: the signed operation, which also records whether
       it left the range of the type. IR_BRANCH_OV reads that. The back
       end emits one instruction where it sets the overflow flag, and a
       multiply into twice the width where none does. */
    IR_ADD_OV, IR_SUB_OV, IR_MUL_OV,
    /* result = op a, b: the upper half of the full product, signed or
       unsigned. */
    IR_MULH_S, IR_MULH_U,
    /* result = op a, b: the operation clamped at the minimum or the
       maximum of the type, signed or unsigned. The back end expands each
       into plain operations once it knows the width. */
    IR_ADD_SAT_S, IR_ADD_SAT_U, IR_SUB_SAT_S, IR_SUB_SAT_U, IR_MUL_SAT_S,
    IR_MUL_SAT_U,
    /* DESIGN: a flag operation gives the result of its arithmetic and
       leaves the four flags of it, which IR_FLAG reads. The reads follow
       the operation with nothing between, which the verifier checks, so a
       target whose instruction sets a flag reads it there. c of + and -
       is a carry or a borrow of type i8, or none. */
    IR_ADD_FL, IR_SUB_FL, IR_MUL_FL, IR_SHL_FL, IR_SHR_S_FL, IR_SHR_U_FL,
    IR_NEG_FL,
    /* result i8 = the flag field of the flag operation that gave a */
    IR_FLAG,
    /* result = op a, with the result type named by the instruction */
    IR_TRUNC, IR_SEXT, IR_ZEXT, IR_SITOF, IR_UITOF, IR_FTOSI, IR_FTOUI,
    IR_FEXT, IR_FTRUNC,
    /* DESIGN: an f16 is its sixteen bits in an i16, since nothing but
       these two operations reads it as a number. hext widens the bits in a
       to an f32 and htrunc rounds the f32 in a to the bits, to nearest
       with ties to even. */
    IR_HEXT, IR_HTRUNC,
    /* Memory. */
    IR_SLOT,        /* Result ptr: a stack slot for a value of type of. */
    IR_LOAD,        /* Result: load type from a. field is an ir_access. */
    IR_STORE,       /* Store a of type into b. field is an ir_access. */
    IR_PTRADD,      /* Result ptr: a plus b bytes. */
    IR_MEMCOPY,     /* Copy a value of type of from b to a. */
    IR_ADDR,        /* Result ptr: address of a. */
    IR_BITLOAD,     /* Result: load bitfield field of aggregate of from a. */
    IR_BITSTORE,    /* Store a into bitfield field of aggregate of at b. */
    /* DESIGN: an operation on simd structs works on whole values in
       memory, as memcopy does, so the IR holds no vector type and no
       width. of is the simd aggregate of the operands, type the type of
       one lane and field the operation of one lane, an ir_op. The back
       end maps each to the native width of its target and level. It
       expands one it has no instruction for into an operation per
       lane. */
    IR_VBINARY,     /* The lane operation field of b and c into a. A
                       comparison writes a mask, one i8 per lane. */
    IR_VUNARY,      /* The lane operation field of b into a. */
    IR_VSPLAT,      /* The scalar b into every lane of a. */
    IR_VSELECT,     /* Into a the lane of c where the mask b holds, and
                       the lane of args[0] where it does not. */
    IR_VSHUFFLE,    /* Into lane i of a the lane args[i] of b. */
    IR_VREDUCE,     /* Result: the lanes at a folded by field. IR_ADD or
                       IR_FADD sums, a less-than keeps the least, a
                       greater-than the greatest, and IR_OR and IR_AND
                       fold a mask. */
    /* DESIGN: the lifetime of the slot a names, the result of an IR_SLOT,
       as "Arithmetic, addresses and ranges" in
       docs/work-order-llvm-optimization.md gives it. Lowering writes the
       start where a `let` binds the slot and the end on every exit of its
       block. The slot holds no value outside the two, so the back end may
       give its memory to another slot that never lives at the same
       time. */
    IR_LIFE_START,
    IR_LIFE_END,
    /* Calls. */
    IR_CALL,        /* Result: call a with args, as signature b if set.
                       A call through a table names in c the descriptor
                       of the class whose table it reads and in field
                       the slot. */
    /* Terminators, the last instruction of a block. */
    IR_JUMP,        /* Go to block a. */
    IR_BRANCH,      /* Go to b when a is nonzero, else c. */
    IR_BRANCH_OV,   /* Go to b when the operation that gave a left the
                       range of its type, else c. a is the result of an
                       IR_ADD_OV, IR_SUB_OV or IR_MUL_OV, which is the
                       instruction right before this one. */
    IR_RET,         /* Return a, or nothing. */
    IR_UNREACHABLE  /* Nothing reaches here: the end of a block after a
                       call of a function that never returns. */
};

/* DESIGN: what a load or a store reaches, for the table facts of "Tables
   and dispatch" in docs/work-order-llvm-optimization.md. The table pointer
   of an object is stored when the object is made and loaded for a call
   through its table and for `is`. An entry is a slot of a table, which no
   program writes. The LLVM text of a program whose module sets table_facts
   writes !invariant.group on the first two and !invariant.load on the
   third. Every other access is IR_ACCESS_PLAIN, the load of a table that
   `=` and the teardown test for zero among them, since an unfilled place
   holds the table zero until `=` fills it. */
enum ir_access {
    IR_ACCESS_PLAIN,
    IR_ACCESS_TABLE,    /* the table pointer of an object */
    IR_ACCESS_ENTRY     /* an entry of a table, a load */
};

/* DESIGN: the facts of "Arithmetic, addresses and ranges" in
   docs/work-order-llvm-optimization.md, which the LLVM text writes and
   LLVM cannot check. Each stands only where the rules of the language
   guarantee it, under condition C2 of that document.

   The field of an IR_ADD, IR_SUB or IR_MUL holds the wrap facts: IR_NSW
   when the signed result never leaves the range of its type, IR_NUW when
   the unsigned one never does. Anti wraps in release mode, so an
   operation carries a fact only where the language rules out the wrap:
   the step of a range loop. The field of an IR_ADD_OV, IR_SUB_OV or
   IR_MUL_OV holds IR_NSW when no path through the overflow block reads
   its result, so the value the other path reads never wrapped. Dropping
   the checks clears it with the overflow.

   The field of an IR_PTRADD holds IR_INBOUNDS when the address stays
   inside the object its operand points at: the address of a field of an
   object that a non-optional reference reaches.

   An IR_LOAD whose b and c are integers of its type reads a value in the
   range from b up to c, without c, and the range may wrap as in LLVM. A
   load of a bool reads 0 or 1, and a load of an enum one of its values. */
enum {
    IR_NSW = 1,
    IR_NUW = 2,
    IR_WRAP_FACTS = 3,
    IR_INBOUNDS = 1
};

/* The field of an IR_CALL through the table of a class holds its slot,
   which c names with the descriptor. The field of any other indirect call
   holds IR_CALL_CONTEXT when the call goes through a function with its
   context, whose last argument is the context. */
enum {
    IR_CALL_CONTEXT = 1
};

/* The flags IR_FLAG reads, in the order of the fields of Flags. */
enum ir_flag {
    IR_FLAG_OVERFLOW,   /* the signed result does not fit */
    IR_FLAG_CARRY,      /* the carry of +, the borrow of -, the bit a shift
                           moved out last, the unsigned product too wide */
    IR_FLAG_ZERO,
    IR_FLAG_NEGATIVE    /* the top bit of the result */
};

enum ir_operand_kind {
    IR_NONE,
    IR_TEMP,        /* A temporary, %n. */
    IR_INT,         /* An integer constant. */
    IR_FLOAT,       /* A float constant. */
    IR_GLOBAL,      /* a global data item, by index */
    IR_FUNC,        /* a function, by index */
    IR_BLOCK,       /* a basic block, by index */
    IR_SYM          /* a symbolic value, by index */
};

struct ir_operand {
    enum ir_operand_kind kind;
    enum ir_type type;
    union {
        uint32_t temp;
        uint64_t integer;
        double floating;
        uint32_t index;
    } as;
};

#define IR_NO_RESULT UINT32_MAX

/* A global or a function that a class record does not have. */
#define IR_NO_INDEX UINT32_MAX

struct ir_inst {
    enum ir_op op;
    enum ir_type type;              /* the result type, or the stored type */
    uint32_t line;                  /* the source line, or 0 for none */
    uint32_t result;                /* a temporary, or IR_NO_RESULT */
    struct ir_operand a;
    struct ir_operand b;
    struct ir_operand c;
    struct ir_vtype of;             /* IR_SLOT, IR_MEMCOPY, the bitfield ops,
                                       the type of an access */
    uint32_t field;                 /* IR_BITLOAD, IR_BITSTORE, IR_FLAG */
    uint32_t member;                /* the field of the type of an access */
    struct ir_operand *args;        /* IR_CALL */
    size_t arg_count;
};

/* DESIGN: the failure arm of an assertion and the failure arm of a
   dev-mode check carry which one they are. The build that compiles the
   program drops each under its own switch. A library file holds both,
   and the build that links decides. The arm of a none guard, the path of
   `p catch fatal` and `p catch e { }` where p is `none`, carries its
   kind as well. No switch drops it, since the program wrote it, and the
   back end gives it the weights of a cold block as it gives the other
   two. */
enum ir_fail {
    IR_FAIL_NONE,
    IR_FAIL_ASSERT,     /* the failure arm of an assertion */
    IR_FAIL_CHECK,      /* the failure arm of a dev-mode check */
    IR_FAIL_GUARD       /* the arm of a none guard, never dropped */
};

struct ir_block {
    uint32_t index;
    struct ir_inst *insts;
    size_t count;
    size_t capacity;
    enum ir_fail fail;
};

/* A parameter. An aggregate parameter's temporary holds a pointer to the
   value, and the back end copies it in as its ABI requires. */
/* DESIGN: the facts of a pointer parameter, which lowering reads from its
   Anti type and the LLVM text writes as attributes, as "Parameters and
   results" in docs/work-order-llvm-optimization.md gives them. A `*T`
   never holds `none`, so it is nonnull and dereferenceable for the size
   of T, a symbolic value the back end folds. An `own` pointer is the one
   holder of what it points at. A parameter that is no pointer holds
   none of them. */
struct ir_param {
    enum ir_type type;
    enum ir_ext ext;
    uint32_t agg;                   /* IR_AGG: the aggregate, else IR_NO_AGG */
    uint32_t temp;
    bool nonnull;                   /* a `*T`: never `none` */
    bool own;                       /* an `own` pointer parameter */
    uint32_t deref_size;            /* size_of T, or IR_NO_INDEX */
};

/* DESIGN: the memory a C function reads and writes, in the classes of
   "Memory effects of runtime functions" in
   docs/work-order-llvm-optimization.md. The LLVM text writes each class
   as the attribute in its comment on the declaration of the function.
   IR_EFFECTS_ANY writes none and is the class of every function the IR
   knows nothing of, since a class that says less than the C body does
   lets LLVM move a load or a store across the call. A function that
   allocates calls malloc or realloc of the C library, which set errno
   when they fail, so its class writes errno as well. */
enum ir_effects {
    IR_EFFECTS_ANY,         /* no attribute */
    IR_EFFECTS_NONE,        /* memory(none) */
    IR_EFFECTS_READS_ARGS,  /* memory(argmem: read) */
    /* memory(argmem: readwrite, inaccessiblemem: readwrite,
       errnomem: write): it writes through its arguments and allocates */
    IR_EFFECTS_WRITES_ARGS,
};

/* The guarantees of a C function of a class other than IR_EFFECTS_ANY,
   which the LLVM text writes as the attributes of the same names. */
enum {
    IR_WILLRETURN = 1,      /* no path of its body ends the program or waits */
    IR_NOSYNC = 2,          /* no lock, no atomic operation, no handler */
    IR_NOFREE = 4,          /* it frees no memory */
    IR_GUARANTEES = 7,      /* every guarantee */
};

/* DESIGN: a source position is one line and one file per function. The
   file is an index into the module's table, so a function names its
   source in four bytes and the IR holds each path once. at_line is the
   cursor that lowering moves from statement to statement, and every
   instruction the appenders add takes it. A pass that adds an
   instruction of its own leaves it at 0, and no `.loc` names it. */
struct ir_function {
    uint32_t index;
    uint32_t file;                  /* the source, or IR_NO_INDEX */
    uint32_t decl_line;             /* the line of `fn`, or 0 */
    uint32_t at_line;               /* the line the appenders stamp */
    const char *module;             /* NULL for a C function */
    const char *name;
    /* DESIGN: the signature of a function of a module as its source
       declares it, by types_signature without `self`, which a library
       file carries. By the third answer of "Answers of 2026-11-12" in
       docs/decisions.md the read refuses a declaration of a function of
       another library whose signature differs from that of the
       definition the program holds. NULL for a function that no item
       declares. */
    const char *signature;
    /* DESIGN: the module whose object defines the function when that is
       not module. A module that uses a generic of another module makes
       the copy under the path of that module. Every module that makes it
       then writes one symbol, and the link keeps one. The object of the
       module that made it holds it. NULL for every other function. */
    const char *unit;
    struct ir_param *params;
    size_t param_count;
    size_t param_capacity;
    enum ir_type result;
    uint32_t result_agg;            /* IR_AGG: the aggregate, else IR_NO_AGG */
    /* How a result of 8 or 16 bits extends to 32 bits, from the
       signedness of its Anti type. */
    enum ir_ext result_ext;
    /* A C function that returns fresh memory, or none, and keeps no other
       pointer to it. */
    bool allocates;
    /* The result lies from result_low up to result_high, without it, as
       the range of a load: a bool or an enum of an Anti function. */
    bool result_range;
    uint64_t result_low;
    uint64_t result_high;
    bool is_extern;                 /* no body: C or another module */
    bool variadic;
    bool exported;                  /* an export fn, with a C symbol */
    /* Code outside the program reaches the function by its name alone,
       so the link keeps it although nothing refers to it. */
    bool by_name;
    /* The function returns what a callback of C returned, as it came: the
       thunk of lower_c_callback. Its result takes no canonical NaN. */
    bool result_of_c;
    bool worker;                    /* a worker fn */
    /* The function ends the program on every path. Each call of it ends
       its block with IR_UNREACHABLE. */
    bool never_returns;
    /* The memory a C function reads and writes, and its guarantees, a
       set of IR_WILLRETURN, IR_NOSYNC and IR_NOFREE. */
    enum ir_effects effects;
    uint8_t guarantees;
    /* The function may give an object another table than the one it
       holds: `=` through a pointer to a class that is not final, which may
       point at an object of a class below it, or a view by `as` outside
       the standard library of memory as class values or of class values
       as other memory. */
    bool writes_tables;
    struct ir_block **blocks;
    size_t block_count;
    size_t block_capacity;
    enum ir_type *temps;            /* the type of each temporary */
    uint32_t temp_count;
    size_t temp_capacity;
};

/* An address the linker writes into a global. It names another global,
   or a function when fn is set, as a table entry does. */
struct ir_reloc {
    uint64_t offset;
    uint32_t global;
    bool fn;
};

enum ir_const_kind {
    IR_CONST_NONE,      /* no value, such as the break of a bitfield unit */
    IR_CONST_INT,       /* an integer, a bitfield among them */
    IR_CONST_FLOAT,
    IR_CONST_SYM,       /* a symbolic value, such as size_of T */
    IR_CONST_ADDR,      /* the address of another global. */
    IR_CONST_FUNC,      /* the address of a function, as a table entry */
    IR_CONST_AGG        /* a struct, a union or an array */
};

/* DESIGN: an aggregate constant reaches the back end as a typed tree and
   not as bytes. The IR holds no sizes. A field's offset, its padding and
   the bits of a bitfield belong to the back end, which lays the type out
   for its target. */
struct ir_const {
    enum ir_const_kind kind;
    struct ir_vtype type;           /* IR_CONST_AGG: the aggregate */
    enum ir_type scalar;            /* the value types */
    uint64_t integer;               /* IR_CONST_INT */
    double floating;                /* IR_CONST_FLOAT */
    uint32_t sym;                   /* IR_CONST_SYM */
    uint32_t global;                /* IR_CONST_ADDR, IR_CONST_FUNC */
    struct ir_const *items;         /* IR_CONST_AGG, one per field */
    size_t item_count;
};

/* Constant data, such as the bytes of a string literal. A global with a
   value holds an aggregate constant instead. The back end writes its
   bytes, its size and its alignment before anything reads them. */
struct ir_global {
    uint32_t index;
    const char *module;
    const char *name;
    const char *unit;               /* as for a function */
    uint8_t *bytes;
    uint64_t size;
    uint64_t align;
    struct ir_reloc *relocs;        /* in the arena of the module */
    size_t reloc_count;
    size_t reloc_capacity;
    struct ir_const *value;
    bool mutable;                   /* a static field, which the program
                                       writes. */
    bool exported;                  /* a C symbol that C code reads */
    /* DESIGN: a global the runtime defines, which every module refers to
       and none writes out. The root's descriptor is the one of them, so
       that two modules of one program share it. */
    bool is_extern;
    /* A literal that a failure block names, set when the build drops
       those blocks. It is no entry of the object of its module, which
       keeps it only while a function still names it. */
    bool dropped;
};

/* DESIGN: a class record tells the passes over the whole program what
   the functions and globals of the IR do not say. It names the tables a
   class fills, its base, its interfaces and the `mutable` fields of a
   singleton. The module that declares a class writes its record. Every
   reference in it is a global, a function or an aggregate of the module,
   so a library file maps it like the rest. */
enum ir_class_flag {
    IR_CLASS_ABSTRACT = 1,
    IR_CLASS_FINAL = 2,
    IR_CLASS_SINGLETON = 4,
    IR_CLASS_ARGS = 8,              /* its construct takes arguments */
    IR_CLASS_REQUIRED = 16          /* an inline class field no default fills */
};

/* The table of one interface sub-object of a concrete class, the ones it
   inherits among them.

   DESIGN: the sub-object of an interface sits at a field of the class
   that declares it. The aggregate and the index give its offset. A pass
   over the whole program then converts a pointer to the class into a
   pointer to the interface, without the types. */
struct ir_subtable {
    uint32_t interface;             /* the global of the interface's
                                       descriptor */
    uint32_t table;                 /* the global of the table */
    uint32_t agg;                   /* the aggregate of the sub-object */
    uint32_t field;                 /* its field of that aggregate */
};

/* One `inject` field of a class: the path of its interface, the name of
   the field and whether `inject final` keeps the run-time configuration
   from replacing the provider. */
struct ir_inject {
    const char *interface;
    const char *field;
    uint32_t descriptor;            /* the interface's descriptor */
    bool final;
};

/* One `provides Interface as Class;` line of the module that declares
   the class: the path of the interface and the global of its
   descriptor. The factory is written by the pass over the whole
   program, so the record carries what that pass needs and no more. */
struct ir_provides {
    const char *interface;
    uint32_t descriptor;            /* the interface's descriptor */
};

/* A class record. The descriptor, the base's descriptor and the tables
   are globals. The table of an abstract class is IR_NO_INDEX. The init
   function sets the tables of an object, writes the defaults and runs
   construct. */
struct ir_class {
    const char *module;
    const char *name;
    unsigned flags;                 /* enum ir_class_flag */
    uint32_t descriptor;
    uint32_t base;
    uint32_t table;
    uint32_t init;                  /* a function, or IR_NO_INDEX */
    uint32_t agg;                   /* its aggregate */
    struct ir_subtable *subtables;
    size_t subtable_count;
    uint32_t *mutable_fields;       /* fields of agg */
    size_t mutable_count;
    struct ir_inject *injects;      /* the `inject` fields it declares */
    size_t inject_count;
    struct ir_provides *provides;   /* the interfaces it is provided for */
    size_t provides_count;
};

/* DESIGN: by the second answer of "Answers of 2026-11-12" in
   docs/decisions.md, a library file names each function its code reads
   from the table of a class of another module. A call through a table
   names the descriptor and the slot alone, so without the name the read
   of the file cannot see that a later file of the class lacks the
   function or holds it at another slot. The record names the class by
   its module and its name, as the type table of a library file does, so
   the reader finds it as it finds a struct of another module. */
struct ir_table_read {
    const char *module;             /* the module of the class */
    const char *class_name;         /* the class whose table is read */
    const char *function;           /* the name of the entry */
    uint32_t params;                /* its parameters, `self` among them */
    uint32_t slot;                  /* the entry the read takes */
    /* Its signature, by sema_entry_signature, empty for an entry of the
       root. By the third answer of "Answers of 2026-11-12" the read
       refuses a later entry with another. */
    const char *signature;
};

/* One entry of a table that a module writes, as the class it was laid
   out against held it: the name of the function, its parameters, `self`
   among them, and its signature, as struct ir_table_read holds one. */
struct ir_table_slot {
    const char *function;
    uint32_t params;
    const char *signature;
};

/* DESIGN: by "Answers of 2026-11-12" in docs/decisions.md, a library
   file carries the table of each class of another module that a table it
   writes was laid out against. A class of the file that inherits a class
   of another library, or implements an interface of one, takes its
   entries from the table of that base as the file of the base held it at
   the build. A later file of the base whose table changed leaves the
   table of the class wrong, and a call through it reaches past it or the
   wrong function. The record names the class whose table the module
   writes, for the message, and the base by its module and its name, as
   struct ir_table_read names a class, so the reader lays out the table
   of the base of the later file and compares the entries in order. */
struct ir_table_write {
    const char *class_name;         /* the class whose table is written */
    const char *module;             /* the module of the base */
    const char *base;               /* the base it is laid out against */
    struct ir_table_slot *slots;    /* the entries of the base, in order */
    size_t slot_count;
};

/* DESIGN: by the third answer of "Answers of 2026-11-12" in
   docs/decisions.md, a library file carries a digest of the tree of each
   generic of another module that it made a copy from. The program keeps
   the first copy of a generic it reads, so a copy made from an earlier
   tree would run a body the later file no longer holds. The reader of
   a library file computes the digest of each generic it reads, see
   struct antl_digest of antl_io.h, and the record holds the one the
   module was built against. */
struct ir_generic_copy {
    const char *module;             /* the module of the generic */
    const char *name;               /* the name of the generic */
    bool fn;                        /* a generic function, not a type */
    uint64_t digest;
};

struct ir_module {
    struct arena *arena;
    const char *name;
    /* The source files of the module, each once. A path is the one the
       search root gives, so a library file holds the same bytes on every
       host. `-g` writes a `.file` directive per entry. */
    const char **files;
    size_t file_count;
    size_t file_capacity;
    struct ir_aggtype **aggs;
    size_t agg_count;
    size_t agg_capacity;
    struct ir_sym *syms;
    size_t sym_count;
    size_t sym_capacity;
    struct ir_function **functions;
    size_t function_count;
    size_t function_capacity;
    struct ir_global **globals;
    size_t global_count;
    size_t global_capacity;
    struct ir_class **classes;
    size_t class_count;
    size_t class_capacity;
    /* DESIGN: the object of a plugin, whose functions and data of other
       modules the host defines. On ELF the code reaches each of them
       through the GOT, and on COFF through the __imp_ entry the import
       library of the host gives. */
    bool plugin;
    /* The program is a host of plugins, see whole_hosts_plugins. Every
       function and every datum it defines is then an entry of ir_reach,
       since a plugin resolves against any name of a module the host
       imports. The driver sets it before the passes over the whole
       program. */
    bool hosts;
    /* --memory-checks: memcheck_function puts a check before every load
       and store, a call of one of these two functions. memcheck_declare
       of src/antic/memcheck.c sets all three. */
    bool memory_checks;
    uint32_t memcheck_load;
    uint32_t memcheck_store;
    /* The table pointer of every object is written once, when the object
       is made, so the LLVM text writes the facts of enum ir_access. The
       pass over the whole program sets it, see whole_program. */
    bool table_facts;
    /* The name of a C function that the module declares with another
       signature than a library file of the program, or NULL. Lowering
       finds it and the driver refuses it, by R127 of "Rules of
       2026-10-13". */
    const char *extern_clash;
    /* The functions the module reads from the tables of classes of other
       modules, each once, which its library file carries. */
    struct ir_table_read *table_reads;
    size_t table_read_count;
    /* The tables the module writes against classes of other modules,
       each once, which its library file carries. */
    struct ir_table_write *table_writes;
    size_t table_write_count;
    /* The generics of other modules the module copied, each once, which
       its library file carries. */
    struct ir_generic_copy *generic_copies;
    size_t generic_copy_count;
};

/* Make m an empty module named name, whose names, globals and constants
   live in arena. */
void ir_module_init(struct ir_module *m, struct arena *arena,
                    const char *name);

/* Add to m the read of the entry slot of the table of the class
   class_name of module, which holds the function of that name and that
   count of parameters, unless m holds the same read already. */
void ir_table_read_add(struct ir_module *m, const char *module,
                       const char *class_name, const char *function,
                       uint32_t params, uint32_t slot, const char *signature);

/* Add to m the table of class_name, laid out against the class base of
   module, whose entries slots holds in order, unless m holds the same
   record already. The record keeps a copy of slots in the arena of m. */
void ir_table_write_add(struct ir_module *m, const char *class_name,
                        const char *module, const char *base,
                        const struct ir_table_slot *slots, size_t count);

/* Add to m the copy of the generic name of module, a function when fn
   is set, made from the tree of that digest, unless m holds it already. */
void ir_generic_copy_add(struct ir_module *m, const char *module,
                         const char *name, bool fn, uint64_t digest);

/* Release the heap memory of m, its functions and class records among it,
   and leave m zeroed. arena keeps the rest. */
void ir_module_free(struct ir_module *m);

/* Release b with its instructions and their argument lists. The
   optimizer uses it for blocks it removes. */
void ir_block_free(struct ir_block *b);

/* Release the blocks and the temporaries of f and leave their counts and
   capacities at 0, so f takes new ones afterwards. */
void ir_function_free_body(struct ir_function *f);
/* Release the lists of a class record and leave them empty. */
void ir_class_free(struct ir_class *c);

/* Release the body and the parameters of f, as ir_function_free_body does
   for the body. The optimizer uses both for functions it removes. */
void ir_function_free(struct ir_function *f);

/* The value type of the scalar type, with no aggregate. */
struct ir_vtype ir_scalar(enum ir_type type);

/* The value type of aggregate agg of the type table. */
struct ir_vtype ir_aggregate(uint32_t agg);

/* Add a source file to the module's table, or find the one of that path.
   Returns its index. */
uint32_t ir_file_add(struct ir_module *m, const char *path);

/* Add the struct, union or simd struct key to the type table, with its
   fields, its module and its form, or find the one of that name and
   module. Returns its index. */
uint32_t ir_agg_add(struct ir_module *m, const struct ir_aggtype *key);
/* Add a struct or union to the type table, or find the one of that name.
   Returns its index. */
uint32_t ir_struct_add(struct ir_module *m, enum ir_agg_kind kind,
                       const char *name, const struct ir_field *fields,
                       size_t count, bool packed, uint64_t align);
/* The bytes of a lane of type type in a simd struct, or 0 for a type
   that is no lane: one whose width follows the target, an aggregate or
   void. */
unsigned ir_lane_bytes(enum ir_type type);
/* Add a simd struct of count lanes, or find the one of that name. */
uint32_t ir_simd_add(struct ir_module *m, const char *name,
                     const struct ir_field *fields, size_t count);
/* Add an array of a symbolic length, or find the one of that name. */
uint32_t ir_array_add(struct ir_module *m, const char *name,
                      struct ir_vtype element, uint32_t length,
                      const char *length_text);
/* The array of n elements of type element, named `[n]element_name`, or
   the one of that name. Every use of one length shares it, as any two
   equal array types do. The caller builds element first, since that may
   add an aggregate, and the length adds a symbol. */
uint32_t ir_array_of(struct ir_module *m, const char *element_name,
                     struct ir_vtype element, size_t n);
/* count as an index of 32 bits, the width of every index the IR holds.
   An index stops below UINT32_MAX, which IR_NO_AGG and IR_NO_INDEX take,
   and a count past it ends the run as a failed allocation does. */
uint32_t ir_index(size_t count);
/* The offset basis of FNV-1a, the hash of no bytes. */
#define IR_HASH_START 0xcbf29ce484222325u
/* The FNV-1a hash of length bytes of bytes, continued from the hash h of
   the bytes before them. */
uint64_t ir_hash_bytes(uint64_t h, const char *bytes, size_t length);
/* The FNV-1a hash of module, a NULL one as empty, then a byte 0xff and
   name, for the tables that find a function or a global by its two
   names. */
uint64_t ir_hash_name(const char *module, const char *name);
/* The index of the aggregate named name, or IR_NO_AGG. */
uint32_t ir_agg_find(const struct ir_module *m, const char *name);
/* The index of the aggregate named name whose type module declares, a
   NULL module for one of no module, or IR_NO_AGG. */
uint32_t ir_agg_find_of(const struct ir_module *m, const char *name,
                        const char *module);

/* Add the symbolic value of the integer value of type, or find an equal
   one. Returns its index. */
uint32_t ir_sym_int(struct ir_module *m, enum ir_type type, uint64_t value);

/* The symbolic size of a value of type of, an i64, added or found as
   ir_sym_int is. */
uint32_t ir_sym_size_of(struct ir_module *m, struct ir_vtype of);

/* The symbolic offset of field field of aggregate agg, an i64, added or
   found as ir_sym_int is. */
uint32_t ir_sym_offset_of(struct ir_module *m, uint32_t agg, uint32_t field);

/* The symbolic value of op of type on the symbolic values a and b, added
   or found as ir_sym_int is. b is unused for an operation of one operand. */
uint32_t ir_sym_op(struct ir_module *m, enum ir_op op, enum ir_type type,
                   uint32_t a, uint32_t b);
/* The operand of symbolic value sym: an integer constant for a number,
   else a symbolic operand. */
struct ir_operand ir_sym_operand(const struct ir_module *m, uint32_t sym);

/* DESIGN: the mark of a name the compiler writes beside the names of a
   program. A name a program writes holds a `:` only in `<operator>:<Type>`
   of an operator at module level, so no program spells `:written`. */
#define IR_WRITTEN ":written"

/* DESIGN: the function of a module that compiles its pattern literals
   before main. The back end writes it as a constructor of the object, and
   the removal of unused code keeps it, since nothing calls it. Its name
   carries IR_WRITTEN, which no program spells. A dot alone did not keep it
   apart: a function `start` of a class `patterns` is `patterns.start`
   (T215). Eddie chose the name on 2026-11-09. */
#define IR_PATTERNS_START "patterns.start" IR_WRITTEN

/* Whether f is the IR_PATTERNS_START of its module, defined here. */
bool ir_is_patterns_start(const struct ir_function *f);
/* Whether a function or a global of module, made in unit, belongs to the
   object of module entry. */
bool ir_in_unit(const char *module, const char *unit, const char *entry);
/* Whether f is the function main that the object of module defines, the
   main of a program whose main module is module, which the runtime calls
   through its entry. */
bool ir_is_main_of(const struct ir_function *f, const char *module);

/* DESIGN: whether name is that of a copy of a generic, or of a function
   or a datum of one. types_symbol_name writes the arguments of a copy in
   `<>`, as `List<int>.push`, and no other name holds `<`. The link-once
   copies of a dev build, the merge of identical copies in a release
   build and the library reader all ask here. */
bool ir_is_copy_name(const char *name);

/* Add a function that module defines, named name, with an empty body.
   result is its result type, and result_agg the aggregate of an IR_AGG
   result or IR_NO_AGG. */
struct ir_function *ir_function_add(struct ir_module *m, const char *module,
                                    const char *name, enum ir_type result,
                                    uint32_t result_agg);

/* Add the declaration of a C function, which has no module and no body.
   variadic marks one that takes more arguments than its parameters. */
struct ir_function *ir_extern_add(struct ir_module *m, const char *name,
                                  enum ir_type result, bool variadic);
/* A function of another Anti module, which that module's IR defines. */
struct ir_function *ir_declare_add(struct ir_module *m, const char *module,
                                   const char *name, enum ir_type result,
                                   uint32_t result_agg);

/* Add a parameter of type to f, with agg the aggregate of an IR_AGG one.
   Returns the temporary that holds it in the body, a pointer for an
   aggregate, or IR_NO_RESULT for a function without a body. */
uint32_t ir_param_add(struct ir_function *f, enum ir_type type, uint32_t agg);

/* Add an empty block to f. Returns it, numbered by its place in f. */
struct ir_block *ir_block_add(struct ir_function *f);

/* Add a temporary of type to f. Returns its index. A function past the
   last index ends the run as a failed allocation does. */
uint32_t ir_temp(struct ir_function *f, enum ir_type type);

/* Add a global that module defines, named name, with a copy of the size
   bytes at bytes and the alignment align. Its relocations are added after
   it. */
struct ir_global *ir_global_add(struct ir_module *m, const char *module,
                                const char *name, const uint8_t *bytes,
                                uint64_t size, uint64_t align);

/* Put the address of global target into g at offset. */
void ir_global_reloc(struct ir_module *m, struct ir_global *g,
                     uint64_t offset, uint32_t target);

/* Put the address of the function of index function into g at offset. */
void ir_global_reloc_fn(struct ir_module *m, struct ir_global *g,
                        uint64_t offset, uint32_t function);

/* A global that holds the aggregate constant value. Its bytes stay empty
   until the back end lays the type out. */
struct ir_global *ir_global_add_value(struct ir_module *m, const char *module,
                                      const char *name,
                                      struct ir_const *value);

/* Add the record of a class with no tables, no base and no fields. */
struct ir_class *ir_class_add(struct ir_module *m, const char *module,
                              const char *name);

/* Add to c the table of an interface sub-object: the global of the
   interface's descriptor, the global of the table, and the aggregate and
   the field of the sub-object. */
void ir_class_subtable(struct ir_class *c, uint32_t interface,
                       uint32_t table, uint32_t agg, uint32_t field);

/* Add field of the aggregate of c to the fields a singleton declares
   `mutable`, which the singleton check of the pass over the whole program
   reads. */
void ir_class_mutable(struct ir_class *c, uint32_t field);

/* Add to c an interface its module provides it for, by the path of the
   interface and the global of its descriptor. */
void ir_class_provides(struct ir_module *m, struct ir_class *c,
                       const char *interface, uint32_t descriptor);

/* Add to c an `inject` field it declares: the path of the interface, the
   name of the field, the global of the interface's descriptor and whether
   the field is `inject final`. */
void ir_class_inject(struct ir_module *m, struct ir_class *c,
                     const char *interface, const char *field,
                     uint32_t descriptor, bool final);

/* Room for an aggregate constant of count items, in the memory pool. */
struct ir_const *ir_const_agg(struct ir_module *m, struct ir_vtype type,
                              size_t count);

/* An integer constant of the scalar type, in the memory pool. A global
   that holds one takes the size of the type on the target that lays it
   out. */
struct ir_const *ir_const_int(struct ir_module *m, enum ir_type type,
                              uint64_t integer);

/* Whether the two constants hold the same value. */
bool ir_const_equal(const struct ir_const *a, const struct ir_const *b);

/* Whether the operands a and b, of one kind among IR_NONE, IR_TEMP,
   IR_INT and IR_FLOAT, name the same value. Each kind compares the member
   of the union it writes, since the bytes of a wider member that no store
   wrote are unspecified in C11 6.2.6.1. The reference kinds are left to
   the caller, which knows what makes two of them the same. */
bool ir_same_scalar(const struct ir_operand *a, const struct ir_operand *b);

/* The operand of temporary temp of f, with its type. */
struct ir_operand ir_temp_op(const struct ir_function *f, uint32_t temp);

/* An integer constant of the scalar type, cut to the width of i8, i16 or
   i32. */
struct ir_operand ir_int_op(enum ir_type type, uint64_t value);

/* A floating constant of type f32 or f64. */
struct ir_operand ir_float_op(enum ir_type type, double value);

/* The address of function f, a pointer. */
struct ir_operand ir_func_op(const struct ir_function *f);

/* The address of global g, a pointer. */
struct ir_operand ir_global_op(const struct ir_global *g);

/* Append a copy of inst, with a copy of its argument list. The library
   file reader uses it for instructions whose operands it has checked. */
void ir_inst_add(struct ir_block *b, const struct ir_inst *inst);

/* The appenders below add one instruction to the end of b. The ones with
   a result create a new temporary and return it. ir_assign writes to an
   existing temporary, because the IR is not in static single assignment
   form. */

/* Append op of type on x and y. Returns the temporary of the result. */
uint32_t ir_binary(struct ir_function *f, struct ir_block *b, enum ir_op op,
                   enum ir_type type, struct ir_operand x,
                   struct ir_operand y);

/* Append op of type on x. Returns the temporary of the result. */
uint32_t ir_unary(struct ir_function *f, struct ir_block *b, enum ir_op op,
                  enum ir_type type, struct ir_operand x);
/* A flag operation of x and y, with the carry or borrow c of an add or a
   subtract, or none. */
uint32_t ir_flag_op(struct ir_function *f, struct ir_block *b, enum ir_op op,
                    enum ir_type type, struct ir_operand x,
                    struct ir_operand y, struct ir_operand c);
/* Read flag of the flag operation whose result is of, right after it. */
uint32_t ir_flag(struct ir_function *f, struct ir_block *b, enum ir_flag flag,
                 struct ir_operand of);

/* Append a copy of src into the temporary dst, of the type of dst. */
void ir_assign(struct ir_function *f, struct ir_block *b, uint32_t dst,
               struct ir_operand src);

/* Append a stack slot for a value of type of. Returns the temporary of its
   address. */
uint32_t ir_slot(struct ir_function *f, struct ir_block *b,
                 struct ir_vtype of);
/* Add a slot to the entry block, after the slots already there. Lowering
   uses it for a value that it needs in the middle of a function. */
uint32_t ir_entry_slot(struct ir_function *f, struct ir_vtype of);
/* Add a slot of one pointer to the entry block, which holds zero from the
   start of the function. */
uint32_t ir_entry_zero_slot(struct ir_function *f);

/* Append a load of a value of type from pointer. Returns the temporary of
   the value. */
uint32_t ir_load(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand pointer);

/* Append a store of value, of type, at pointer. */
void ir_store(struct ir_function *f, struct ir_block *b, enum ir_type type,
              struct ir_operand value, struct ir_operand pointer);
/* Append a load of a pointer from pointer, which reaches what access
   names. Returns the temporary of the pointer. */
uint32_t ir_load_access(struct ir_function *f, struct ir_block *b,
                        struct ir_operand pointer, enum ir_access access);

/* Append a store of the pointer value at pointer, which reaches what
   access names. */
void ir_store_access(struct ir_function *f, struct ir_block *b,
                     struct ir_operand value, struct ir_operand pointer,
                     enum ir_access access);

/* Append the address pointer plus the byte offset. Returns the temporary
   of the address. */
uint32_t ir_ptradd(struct ir_function *f, struct ir_block *b,
                   struct ir_operand pointer, struct ir_operand offset);
/* ir_binary with the wrap facts wrap of "Arithmetic, addresses and
   ranges": IR_NSW, IR_NUW, both or none. */
uint32_t ir_binary_wrap(struct ir_function *f, struct ir_block *b,
                        enum ir_op op, enum ir_type type, struct ir_operand x,
                        struct ir_operand y, unsigned wrap);

/* ir_ptradd of an address that stays inside the object pointer points at,
   IR_INBOUNDS. */
uint32_t ir_ptradd_inbounds(struct ir_function *f, struct ir_block *b,
                            struct ir_operand pointer,
                            struct ir_operand offset);
/* DESIGN: the type an access reads memory as, by the rules of "Aliasing
   of views" in docs/anti-language-additions.md, which the LLVM text writes
   as !tbaa. LLVM cannot check it, so it stands only where the rules
   guarantee it, under condition C2 of
   docs/work-order-llvm-optimization.md. The of of an IR_LOAD or an
   IR_STORE is void for an access the rules give no type of its own: an
   access through a view, of bytes, along a path through a union, of a
   table, and every access that lowering makes for itself. It is the
   scalar type of the access for an element, a `*p` and a variable whose
   memory a pointer may reach. It is the aggregate of a struct, a class or
   a tuple, with member the index of the field, for a field of one. An i8
   is bytes, which reach any memory, and carries no type.
   ir_type_access gives the last instruction of b, a load or a store, of
   and member. */
void ir_type_access(struct ir_block *b, struct ir_vtype of, uint32_t member);

/* ir_load of a value that lies from low up to high, without high. */
uint32_t ir_load_range(struct ir_function *f, struct ir_block *b,
                       enum ir_type type, struct ir_operand pointer,
                       uint64_t low, uint64_t high);

/* Append the start or the end of the lifetime of slot, with op
   IR_LIFE_START or IR_LIFE_END. */
void ir_lifetime(struct ir_function *f, struct ir_block *b, enum ir_op op,
                 struct ir_operand slot);

/* Append a copy of a value of type of from src to dst. */
void ir_memcopy(struct ir_function *f, struct ir_block *b,
                struct ir_operand dst, struct ir_operand src,
                struct ir_vtype of);

/* Append the address of target, a function or a global. Returns the
   temporary of the address. */
uint32_t ir_addr(struct ir_function *f, struct ir_block *b,
                 struct ir_operand target);
/* Read or write bitfield field of aggregate agg in the aggregate at
   pointer. The back end lowers both to shifts and masks. */
uint32_t ir_bitload(struct ir_function *f, struct ir_block *b,
                    enum ir_type type, struct ir_operand pointer, uint32_t agg,
                    uint32_t field);

/* Append a store of value into bitfield field of aggregate agg at pointer. */
void ir_bitstore(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand value, struct ir_operand pointer,
                 uint32_t agg, uint32_t field);
/* The operations on simd structs. lane is the type of one lane of agg,
   and dst, x, y and mask are addresses of values. ir_vbinary appends the
   lane operation op of x and y into dst. */
void ir_vbinary(struct ir_function *f, struct ir_block *b, enum ir_op op,
                enum ir_type lane, struct ir_operand dst, struct ir_operand x,
                struct ir_operand y, uint32_t agg);

/* Append the lane operation op of x into dst. */
void ir_vunary(struct ir_function *f, struct ir_block *b, enum ir_op op,
               enum ir_type lane, struct ir_operand dst, struct ir_operand x,
               uint32_t agg);

/* Append the scalar value into every lane of dst. */
void ir_vsplat(struct ir_function *f, struct ir_block *b, enum ir_type lane,
               struct ir_operand dst, struct ir_operand value, uint32_t agg);

/* Append, into dst, the lane of x where mask holds and the lane of y where
   it does not. */
void ir_vselect(struct ir_function *f, struct ir_block *b, enum ir_type lane,
                struct ir_operand dst, struct ir_operand mask,
                struct ir_operand x, struct ir_operand y, uint32_t agg);

/* Append, into lane i of dst, lane lanes[i] of x, for each of the count
   lanes. */
void ir_vshuffle(struct ir_function *f, struct ir_block *b, enum ir_type lane,
                 struct ir_operand dst, struct ir_operand x,
                 const uint32_t *lanes, size_t count, uint32_t agg);

/* Append the lanes of x folded by op into one value of type, as IR_VREDUCE
   gives it. Returns the temporary of the value. */
uint32_t ir_vreduce(struct ir_function *f, struct ir_block *b, enum ir_op op,
                    enum ir_type type, struct ir_operand x, uint32_t agg);

/* Append a call of callee with the arg_count operands at args, which the
   call copies. type is the result type. Returns the temporary of the
   result, a pointer for an aggregate, or IR_NO_RESULT for void. */
uint32_t ir_call(struct ir_function *f, struct ir_block *b, enum ir_type type,
                 struct ir_operand callee, const struct ir_operand *args,
                 size_t arg_count);
/* A call of the address in target. Operand b names the declared function
   whose parameters and result the call follows. */
uint32_t ir_call_indirect(struct ir_function *f, struct ir_block *b,
                          enum ir_type type, struct ir_operand target,
                          const struct ir_function *signature,
                          const struct ir_operand *args, size_t arg_count);

/* End b with a jump to target. */
void ir_jump(struct ir_function *f, struct ir_block *b,
             const struct ir_block *target);

/* End b with a branch to then_block when the operation that gave value
   left the range of its type, else to else_block. That operation is the
   last one of b. */
void ir_branch_ov(struct ir_function *f, struct ir_block *b,
                  struct ir_operand value, const struct ir_block *then_block,
                  const struct ir_block *else_block);

/* End b with a branch to then_block when cond is nonzero, else to
   else_block. */
void ir_branch(struct ir_function *f, struct ir_block *b,
               struct ir_operand cond, const struct ir_block *then_block,
               const struct ir_block *else_block);

/* End b with a return of value of type, or of nothing for void. */
void ir_ret(struct ir_function *f, struct ir_block *b, enum ir_type type,
            struct ir_operand value);

/* End b as a block that nothing reaches, after a call of a function that
   never returns. */
void ir_unreachable(struct ir_function *f, struct ir_block *b);

/* The name of type in the text form. */
const char *ir_type_name(enum ir_type type);

/* The name of op in the text form. */
const char *ir_op_name(enum ir_op op);

/* Append `module.name`, or the name alone for a symbol without a module:
   a global of the runtime or a function of a library. Every text that
   names a function or a global writes it through this one. */
void ir_name_append(struct text *out, const char *module, const char *name);

/* Append the text form of m to out. */
void ir_print(struct text *out, const struct ir_module *m);

/* Check the structural and type rules of the IR. Every violation goes to
   errors, one per line. Returns true when there is none. */
bool ir_verify(const struct ir_module *m, struct text *errors);

#endif
