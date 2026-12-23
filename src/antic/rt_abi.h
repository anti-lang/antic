#ifndef ANTIC_RT_ABI_H
#define ANTIC_RT_ABI_H

/* The contract between the code antic writes and the runtime of src/rt/:
   the runtime functions that generated code calls and the records that
   antic writes for the runtime to read.

   DESIGN: the functions and the records of the contract stand here once.
   A row of RT_FUNCTIONS names a function, its result and its parameters,
   each type as a pair of its IR type and its C type. A row of a record
   names a field the same way, by the member of the C struct. antic
   declares every call and lays out every record from the IR column
   alone. The tests runtime_functions and runtime_records of
   tests/unit/test_lower.c read the C column against the declarations of
   src/rt/, the prototype of each function and the offset of each member,
   so a change on one side that the other lacks fails the unit tests on
   the host.

   The rest of the contract stands in four other places. Two enums of
   antic mirror one of src/rt/object.h or src/rt/fail.h: enum check_kind
   of lower_lowerer.h and enum type_id of lower_desc.c, which
   records_check_kinds and records_type_ids of test_lower.c hold. The
   order of sema_root_fns is that of enum anti_entry, which
   records_root_entries holds. whole_tables.c takes the flags of a class
   from src/rt/registry.h itself, so those numbers stand once. antic
   declares anti.lang.Match, which match_layout compares with its struct.
   The modules of the standard library declare the frames of anti.lang,
   the walk, the growing bytes and the codes of anti.regex, and
   tests/unit/test_contract.c compares each with src/rt/. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ir.h"

/* The runtime calls the program's main through the symbol of function
   RUNTIME_ENTRY in module RUNTIME_MODULE, anti.rt.main. That module path
   is reserved. */
#define RUNTIME_MODULE "anti.rt"
#define RUNTIME_ENTRY "main"

/* The C functions of the runtime carry this prefix. Their C side takes
   and gives a `str`, a slice, a tuple and a `?T` in the layout antic
   gives each, so an `extern fn` of the standard library that names one
   takes those types where C takes none of them. */
#define RUNTIME_PREFIX "anti_rt_"

/* The runtime defines the functions of the root class anti.lang.Object,
   its descriptor and its ancestors under this C prefix. */
#define RUNTIME_ROOT "anti_lang_Object_"

/* The runtime defines the descriptor of the module anti.lang beside the
   descriptor of the root, under this name. */
#define RUNTIME_LANG_MODULE "anti_rt_lang_module"

/* The most parameters a runtime function in RT_FUNCTIONS takes. */
#define RT_PARAMS_MAX 5

/* The count of parameters of a row, the arguments after its result. */
#define RT_COUNT(...) RT_COUNT_(__VA_ARGS__, 5, 4, 3, 2, 1, 0, -1)
#define RT_COUNT_(r, a1, a2, a3, a4, a5, n, ...) n

#define RT_CAT(a, b) RT_CAT_(a, b)
#define RT_CAT_(a, b) a##b

/* m applied to the result and to each parameter of a row, with commas
   between. */
#define RT_EACH(m, ...) RT_CAT(RT_EACH_, RT_COUNT(__VA_ARGS__))(m, __VA_ARGS__)
#define RT_EACH_0(m, r) m r
#define RT_EACH_1(m, r, a) m r, m a
#define RT_EACH_2(m, r, a, b) m r, m a, m b
#define RT_EACH_3(m, r, a, b, c) m r, m a, m b, m c
#define RT_EACH_4(m, r, a, b, c, d) m r, m a, m b, m c, m d
#define RT_EACH_5(m, r, a, b, c, d, e) m r, m a, m b, m c, m d, m e

/* The memory effects of a row: a class of enum ir_effects and the
   guarantees of the function. Each is read from the C body in src/rt/,
   and the unit test runtime_effects holds the same reading. */
#define RT_ANY (IR_EFFECTS_ANY, 0)
/* Reads the memory its arguments point to and nothing else. */
#define RT_READS (IR_EFFECTS_READS_ARGS, IR_GUARANTEES)
/* Copies between the memory its arguments point to. */
#define RT_WRITES (IR_EFFECTS_WRITES_ARGS, IR_GUARANTEES)

#define RT_EFFECTS_CLASS(effects) RT_EFFECTS_CLASS_ effects
#define RT_EFFECTS_CLASS_(c, g) c
#define RT_EFFECTS_GUARANTEES(effects) RT_EFFECTS_GUARANTEES_ effects
#define RT_EFFECTS_GUARANTEES_(c, g) g

/* The runtime functions that generated code calls, in the order of
   their names. A row is X(id, name, ends, effects, result,
   parameters...). ends is NEVER for a function that ends the program on
   every path, which its prototype in src/rt/ declares _Noreturn, and
   RETURNS for every other one. effects is one of the sets above. */
#define RT_FUNCTIONS(X)                                                    \
    X(RT_FN_ALLOC_ALIGNED, anti_rt_alloc_aligned, RETURNS, RT_ANY,         \
      (PTR, void *), (I64, int64_t), (I64, int64_t), (I64, int64_t),       \
      (I64, int64_t))                                                      \
    X(RT_FN_ASSERT_FAILED, anti_rt_assert_failed, NEVER, RT_ANY,           \
      (VOID, void), (PTR, const unsigned char *), (I64, int64_t))          \
    X(RT_FN_ATOMIC_ADD, anti_rt_atomic_add, RETURNS, RT_ANY,               \
      (I64, int64_t), (PTR, void *), (I64, int64_t), (I64, int64_t))       \
    X(RT_FN_ATOMIC_COMPARE_SWAP, anti_rt_atomic_compare_swap, RETURNS,     \
      RT_ANY, (I8, int8_t), (PTR, void *), (I64, int64_t), (I64, int64_t), \
      (I64, int64_t))                                                      \
    X(RT_FN_ATOMIC_LOAD, anti_rt_atomic_load, RETURNS, RT_ANY,             \
      (I64, int64_t), (PTR, const void *), (I64, int64_t))                 \
    X(RT_FN_ATOMIC_STORE, anti_rt_atomic_store, RETURNS, RT_ANY,           \
      (VOID, void), (PTR, void *), (I64, int64_t), (I64, int64_t))         \
    X(RT_FN_ATOMIC_SUB, anti_rt_atomic_sub, RETURNS, RT_ANY,               \
      (I64, int64_t), (PTR, void *), (I64, int64_t), (I64, int64_t))       \
    X(RT_FN_ATOMIC_SWAP, anti_rt_atomic_swap, RETURNS, RT_ANY,             \
      (I64, int64_t), (PTR, void *), (I64, int64_t), (I64, int64_t))       \
    X(RT_FN_BACKTRACE_ON, anti_rt_backtrace_on, RETURNS, RT_ANY,           \
      (I8, bool))                                                          \
    X(RT_FN_CHECK_FAILED, anti_rt_check_failed, NEVER, RT_ANY,             \
      (VOID, void), (PTR, const unsigned char *), (I64, int64_t),          \
      (I32, int32_t), (I64, int64_t), (I64, int64_t))                      \
    X(RT_FN_COMPARE_BYTES, anti_rt_compare_bytes, RETURNS, RT_READS,       \
      (I64, int64_t), (PTR, const unsigned char *), (I64, int64_t),        \
      (PTR, const unsigned char *), (I64, int64_t))                        \
    X(RT_FN_DELETE, anti_rt_delete, RETURNS, RT_ANY, (VOID, void),         \
      (PTR, void *), (PTR, const struct anti_descriptor *))                \
    X(RT_FN_DELETE_INTERFACE, anti_rt_delete_interface, RETURNS, RT_ANY,   \
      (VOID, void), (PTR, void *), (PTR, const void *const *))             \
    X(RT_FN_FLOAT_CHECK_FAILED, anti_rt_float_check_failed, NEVER, RT_ANY, \
      (VOID, void), (PTR, const unsigned char *), (I64, int64_t),          \
      (F64, double))                                                       \
    X(RT_FN_DELETE_TEXT, anti_rt_delete_text, RETURNS, RT_ANY,             \
      (VOID, void), (PTR, void *))                                         \
    X(RT_FN_HASH_BYTES, anti_rt_hash_bytes, RETURNS, RT_READS,             \
      (I64, uint64_t), (PTR, const unsigned char *), (I64, int64_t))       \
    X(RT_FN_INIT, anti_rt_init, RETURNS, RT_ANY, (VOID, void))             \
    X(RT_FN_LOCK_PLACE, anti_rt_lock_place, RETURNS, RT_ANY, (VOID, void), \
      (PTR, const char *), (PTR, const char *), (I64, int64_t))            \
    X(RT_FN_OUT_OF_MEMORY, anti_rt_out_of_memory, NEVER, RT_ANY,           \
      (VOID, void), (I64, int64_t))                                        \
    X(RT_FN_PATTERN_HASH, anti_rt_pattern_hash, RETURNS, RT_ANY,           \
      (I64, uint64_t), (PTR, const void *))                                \
    X(RT_FN_PATTERN_SAME, anti_rt_pattern_same, RETURNS, RT_ANY,           \
      (I8, int8_t), (PTR, const void *), (PTR, const void *))              \
    X(RT_FN_REGEX_LITERAL, anti_rt_regex_literal, RETURNS, RT_ANY,         \
      (PTR, void *), (PTR, const unsigned char *), (I64, int64_t))         \
    X(RT_FN_REGEX_LITERAL_BYTES, anti_rt_regex_literal_bytes, RETURNS,     \
      RT_ANY, (PTR, void *), (PTR, const unsigned char *), (I64, int64_t)) \
    X(RT_FN_SAME_BYTES, anti_rt_same_bytes, RETURNS, RT_READS, (I32, int), \
      (PTR, const unsigned char *), (I64, int64_t),                        \
      (PTR, const unsigned char *), (I64, int64_t))                        \
    X(RT_FN_ABSTRACT_CALLED, anti_rt_abstract_called, NEVER, RT_ANY,       \
      (VOID, void), (PTR, const unsigned char *), (I64, int64_t))          \
    X(RT_FN_TABLE_UNSET, anti_rt_table_unset, NEVER, RT_ANY, (VOID, void), \
      (PTR, const unsigned char *), (I64, int64_t))                        \
    X(RT_FN_WALK_CHANGED, anti_rt_walk_changed, NEVER, RT_ANY,             \
      (VOID, void), (PTR, const unsigned char *), (I64, int64_t),          \
      (PTR, const unsigned char *), (I64, int64_t), (I64, int64_t))

/* Whether the ends column of a row says the function never returns. */
#define RT_NEVER_RETURNS(ends) RT_CAT(RT_NEVER_RETURNS_, ends)
#define RT_NEVER_RETURNS_NEVER true
#define RT_NEVER_RETURNS_RETURNS false

#define RT_FUNCTION_ENUM(id, name, ...) id,
enum rt_function { RT_FUNCTIONS(RT_FUNCTION_ENUM) RT_FUNCTION_COUNT };
#undef RT_FUNCTION_ENUM

/* The IR form of one row of RT_FUNCTIONS. types[0] is the result and
   the parameters follow it. */
struct rt_signature {
    const char *name;
    bool never_returns;
    enum ir_effects effects;
    uint8_t guarantees;
    size_t param_count;
    enum ir_type types[1 + RT_PARAMS_MAX];
};

/* The IR form of the row of function f. */
const struct rt_signature *rt_signature(enum rt_function f);

/* The C name of function f, which the IR and the runtime share. */
const char *rt_name(enum rt_function f);

/* What the names of the runtime functions begin with that may end in
   anti_rt_trap, which reads the record anti_rt_backtrace_default: those of
   a handle, a lock and a channel. `HandleKind` of anti.lang and the classes
   of anti.thread declare them, so no row of RT_FUNCTIONS holds them. */
#define RT_HANDLE_PREFIX "anti_rt_handle_"
#define RT_MUTEX_PREFIX "anti_rt_mutex_"
#define RT_CHANNEL_PREFIX "anti_rt_chan_"

/* The records, each a list of rows F(id, member, IR type), in the order
   of the members of its C struct. */

/* struct anti_descriptor of src/rt/object.h, the record at entry 0 of the
   table of a class. A struct and a `?T` have one as well. */
#define RT_DESCRIPTOR_RECORD(F)                                            \
    F(RT_DESCRIPTOR_NAME, name, PTR)                                       \
    F(RT_DESCRIPTOR_NAME_LENGTH, name_length, I64)                         \
    F(RT_DESCRIPTOR_PARENT, parent, PTR)                                   \
    F(RT_DESCRIPTOR_SIZE, size, I64)                                       \
    F(RT_DESCRIPTOR_DEPTH, depth, I64)                                     \
    F(RT_DESCRIPTOR_ANCESTORS, ancestors, PTR)                             \
    F(RT_DESCRIPTOR_FIELD_COUNT, field_count, I64)                         \
    F(RT_DESCRIPTOR_FIELDS, fields, PTR)                                   \
    F(RT_DESCRIPTOR_TYPE_ARG_COUNT, type_arg_count, I64)                   \
    F(RT_DESCRIPTOR_TYPE_ARGS, type_args, PTR)                             \
    F(RT_DESCRIPTOR_MODULE, module, PTR)

/* struct anti_module of src/rt/object.h, the descriptor of a module. */
#define RT_MODULE_RECORD(F)                                                \
    F(RT_MODULE_PATH, path, PTR)                                           \
    F(RT_MODULE_PATH_LENGTH, path_length, I64)

/* struct anti_field of src/rt/object.h, one field of a descriptor. */
#define RT_FIELD_RECORD(F)                                                 \
    F(RT_FIELD_NAME, name, PTR)                                            \
    F(RT_FIELD_NAME_LENGTH, name_length, I64)                              \
    F(RT_FIELD_OFFSET, offset, I64)                                        \
    F(RT_FIELD_TYPE, type, I64)                                            \
    F(RT_FIELD_OWNED, owned, I64)                                          \
    F(RT_FIELD_DESCRIPTOR, descriptor, PTR)

/* struct anti_class of src/rt/registry.h, one class of the registry. */
#define RT_CLASS_RECORD(F)                                                 \
    F(RT_CLASS_DESCRIPTOR, descriptor, PTR)                                \
    F(RT_CLASS_INIT, init, PTR)                                            \
    F(RT_CLASS_MODULE, module, PTR)                                        \
    F(RT_CLASS_MODULE_LENGTH, module_length, I64)                          \
    F(RT_CLASS_FLAGS, flags, I64)

/* struct anti_registry of src/rt/registry.h. */
#define RT_REGISTRY_RECORD(F)                                              \
    F(RT_REGISTRY_COUNT, count, I64)                                       \
    F(RT_REGISTRY_CLASSES, classes, PTR)

/* struct anti_shape_field of src/rt/shape.h, one field of a shape. */
#define RT_SHAPE_FIELD_RECORD(F)                                           \
    F(RT_SHAPE_FIELD_NAME, name, PTR)                                      \
    F(RT_SHAPE_FIELD_NAME_LENGTH, name_length, I64)                        \
    F(RT_SHAPE_FIELD_OFFSET, offset, I64)                                  \
    F(RT_SHAPE_FIELD_SHAPE, shape, PTR)                                    \
    F(RT_SHAPE_FIELD_FLAGS, flags, I64)                                    \
    F(RT_SHAPE_FIELD_NUMBER, number, I64)

/* struct anti_shape of src/rt/shape.h, the record of one type. */
#define RT_SHAPE_RECORD(F)                                                 \
    F(RT_SHAPE_KIND, kind, I64)                                            \
    F(RT_SHAPE_SIZE, size, I64)                                            \
    F(RT_SHAPE_ALIGN, align, I64)                                          \
    F(RT_SHAPE_COUNT, count, I64)                                          \
    F(RT_SHAPE_FLAGS, flags, I64)                                          \
    F(RT_SHAPE_ELEMENT, element, PTR)                                      \
    F(RT_SHAPE_FIELD_COUNT, field_count, I64)                              \
    F(RT_SHAPE_FIELDS, fields, PTR)                                        \
    F(RT_SHAPE_ARG_COUNT, arg_count, I64)                                  \
    F(RT_SHAPE_ARGS, args, PTR)                                            \
    F(RT_SHAPE_NAME, name, PTR)                                            \
    F(RT_SHAPE_NAME_LENGTH, name_length, I64)                              \
    F(RT_SHAPE_DESCRIPTOR, descriptor, PTR)                                \
    F(RT_SHAPE_PARENT, parent, PTR)                                        \
    F(RT_SHAPE_INIT, init, PTR)                                            \
    F(RT_SHAPE_DROP, drop, PTR)                                            \
    F(RT_SHAPE_BITS, bits, PTR)                                            \
    F(RT_SHAPE_CUSTOM, custom, PTR)                                        \
    F(RT_SHAPE_INTERFACE, interface, PTR)                                  \
    F(RT_SHAPE_REFUSAL, refusal, PTR)                                      \
    F(RT_SHAPE_REFUSAL_LENGTH, refusal_length, I64)

/* struct anti_shape_table of src/rt/shape.h, a type behind an interface. */
#define RT_SHAPE_TABLE_RECORD(F)                                           \
    F(RT_SHAPE_TABLE_INTERFACE, interface, PTR)                            \
    F(RT_SHAPE_TABLE_TABLE, table, PTR)

/* struct anti_shapes of src/rt/shape.h, the types that a text may name. */
#define RT_SHAPES_RECORD(F)                                                \
    F(RT_SHAPES_COUNT, count, I64)                                         \
    F(RT_SHAPES_SHAPES, shapes, PTR)                                       \
    F(RT_SHAPES_TABLE_COUNT, table_count, I64)                             \
    F(RT_SHAPES_TABLES, tables, PTR)

/* struct anti_backtrace_default of src/rt/trace.h. */
#define RT_BACKTRACE_DEFAULT_RECORD(F)                                     \
    F(RT_BACKTRACE_DEFAULT_ON, on, I64)

/* Every record, as R(id, IR name, C struct, list, count). The IR name
   names the aggregate in the IR and in an array of the record. */
#define RT_RECORDS(R)                                                      \
    R(RT_RECORD_DESCRIPTOR, "anti.rt.Descriptor", anti_descriptor,         \
      RT_DESCRIPTOR_RECORD, RT_DESCRIPTOR_ITEM_COUNT)                      \
    R(RT_RECORD_MODULE, "anti.rt.Module", anti_module, RT_MODULE_RECORD,   \
      RT_MODULE_ITEM_COUNT)                                                \
    R(RT_RECORD_FIELD, "anti.rt.Field", anti_field, RT_FIELD_RECORD,       \
      RT_FIELD_ITEM_COUNT)                                                 \
    R(RT_RECORD_CLASS, "anti.rt.Class", anti_class, RT_CLASS_RECORD,       \
      RT_CLASS_ITEM_COUNT)                                                 \
    R(RT_RECORD_REGISTRY, "anti.rt.Registry", anti_registry,               \
      RT_REGISTRY_RECORD, RT_REGISTRY_ITEM_COUNT)                          \
    R(RT_RECORD_SHAPE_FIELD, "anti.rt.ShapeField", anti_shape_field,       \
      RT_SHAPE_FIELD_RECORD, RT_SHAPE_FIELD_ITEM_COUNT)                    \
    R(RT_RECORD_SHAPE, "anti.rt.Shape", anti_shape, RT_SHAPE_RECORD,       \
      RT_SHAPE_ITEM_COUNT)                                                 \
    R(RT_RECORD_SHAPE_TABLE, "anti.rt.ShapeTable", anti_shape_table,       \
      RT_SHAPE_TABLE_RECORD, RT_SHAPE_TABLE_ITEM_COUNT)                    \
    R(RT_RECORD_SHAPES, "anti.rt.Shapes", anti_shapes, RT_SHAPES_RECORD,   \
      RT_SHAPES_ITEM_COUNT)                                                \
    R(RT_RECORD_BACKTRACE_DEFAULT, "anti.rt.BacktraceDefault",             \
      anti_backtrace_default, RT_BACKTRACE_DEFAULT_RECORD,                 \
      RT_BACKTRACE_DEFAULT_ITEM_COUNT)

#define RT_ITEM_ENUM(id, member, type) id,
#define RT_RECORD_ITEM_ENUM(id, ir_name, c_struct, list, count)            \
    enum { list(RT_ITEM_ENUM) count };
RT_RECORDS(RT_RECORD_ITEM_ENUM)
#undef RT_RECORD_ITEM_ENUM
#undef RT_ITEM_ENUM

#define RT_RECORD_ENUM(id, ir_name, c_struct, list, count) id,
enum rt_record { RT_RECORDS(RT_RECORD_ENUM) RT_RECORD_COUNT };
#undef RT_RECORD_ENUM

/* The name of record r in the IR. */
const char *rt_record_name(enum rt_record r);

/* The aggregate of record r in m, added on its first use. */
uint32_t rt_record_agg(struct ir_module *m, enum rt_record r);

#endif
