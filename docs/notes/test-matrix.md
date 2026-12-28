# The test matrix

This note holds the lists the matrix steps of the test run work from. It names
every construct of the language, every place a construct can stand and every
kind of value the compiler treats apart. The matrix then crosses them, area by
area. A cell names a source under `tests/` that holds the construct in that
place, or it is open. The last sections describe the two guards of the
diagnostics and the options.

The lists were read on 2026-10-12 from the code of antic 0.2.0. Decision 28 of
"Decisions of 2026-10-11" in `docs/decisions.md` gives the matrix its
directory, `tests/matrix/`. A matrix step takes one area and writes the tests
of its open cells. It names each test in its cell in the same commit.

## How the lists were read

The constructs come from the sources of the front end:

- `src/antic/lexer.c` holds the table `kinds`, with every keyword and every
  symbol, and the table `string_prefixes`. `type_names` of
  `src/antic/types.c` holds the names of the types.
- `src/antic/parser.c`, `parser_item.c`, `parser_decl.c`, `parser_stmt.c`,
  `parser_expr.c`, `parser_type.c` and `parser_clause.c` build the tree.
- `src/antic/ast.h` names the node kinds, and each list below says which
  parser file builds a kind.
- `src/antic/types.h` and the `sema_*.c` files give the kinds of value.

The cells come from the 710 `.anti` files under `tests/`:

- `antic --tests --dump-ast <file>` prints the tree of 694 of them. The lexer
  or the parser refuses the other 16, which are sources of `tests/errors/`.
- `antic --tests --runtime <dir> --dump-types <file>` prints the checked tree
  of 513, with the type of every expression. The kinds are read from these
  alone.
- Neither dump shows the functions of a `tests` block. The
  body of each block was therefore dumped as a file of its own.
- A node stands in a context when one of its ancestors in the tree is that
  context. "The contexts" below says which node each context is.
- A few forms leave no node in the dump, `own` among them. Their rows were read from the source text with a pattern, and
  such a row has one cell.

A held cell names the first source that holds the construct there. The order
is `matrix/`, `programs/`, `std/`, `modules/`, `traps/` and the other
directories, with `errors/` last, and then the name. A name is the path under
`tests/` without `.anti`.

Three limits of this reading matter to a matrix step:

- A held cell says that a source holds the construct in that place. It does
  not say what the test checks. Read the source before counting on it.
- A cell that names a source of `errors/` is held by a program antic
  refuses. The construct may stand beside the refusal and never run.
- A kind is held when the construct or one of its operands has a type of that
  kind in a checked tree. The 181 sources without a checked tree add no kind.

## The constructs

### Keywords and symbols

`src/antic/lexer.c` holds the 41 words of `L-10` in `kinds`:

`abstract` `alloc` `as` `assert` `break` `catch` `class` `concrete` `const`
`continue` `defer` `delete` `do` `else` `enum` `export` `extern` `fail`
`false` `fn` `for` `if` `implements` `import` `in` `inherits` `interface`
`let` `none` `pub` `return` `self` `size_of` `struct` `switch` `tests`
`true` `try` `union` `while` `yield`

`here` is no word of the language. A module of the standard library alone reads
the name as its position, and `EXPR_HERE` is that node.

`src/antic/types.c` holds the names of the types in `type_names`. The 15 of
`anti.lang` are `bool` `byte` `char` `f32` `f64` `i8` `i16` `i32` `i64`
`int` `str` `u8` `u16` `u32` `u64`, and the 14 of `anti.c` are `c.char`
`c.uchar` `c.short` `c.ushort` `c.int` `c.uint` `c.long` `c.ulong`
`c.longlong` `c.ulonglong` `c.size_t` `c.float` `c.double` `c.wchar`.

The 56 symbols of `kinds`:

`(` `)` `{` `}` `[` `]` `,` `;` `:` `::` `.` `..` `...` `->` `=>` `+` `-` `*`
`/` `%` `&` `|` `^` `~` `!` `?` `?*` `??` `<<` `>>` `&&` `||` `==` `!=`
`<` `<=` `>` `>=` `=` `+=` `-=` `*=` `/=` `%=` `&=` `|=` `^=` `<<=` `>>=` `+%`
`-%` `*%` `+%=` `-%=` `*%=`

The literals of the lexer:

- Integers in decimal and with `0x`, floats, and characters in `'...'`.
- Strings by the table `string_prefixes`: `"..."`, `r"..."`, `b"..."`,
  `br"..."`, `f"..."`, `rf"..."`, `x"..."` and `re"..."`. Every form but
  `x"..."` takes `#` delimiters. `fr"` is refused with a message of its own.
- The comments, the doc comment `///` and the module doc comment `//!`, each
  in a line form and a block form.

### Contextual words

A contextual word is a name everywhere but in the one place a parser file
asks for it with `parser_is_word`:

| File | Words |
|---|---|
| `parser.c` | `framework`, `link`, `linux` |
| `parser_clause.c` | `allow` |
| `parser_decl.c` | `allow`, `keep`, `may`, `never`, `operator`, `own`, `packed` |
| `parser_item.c` | `align`, `may`, `operator`, `own`, `packed`, `worker` |
| `parser_stmt.c` | `by`, `fatal` |
| `parser_type.c` | `may`, `own` |

### Items

`parser.c` reads what stands once per file, and `parser_item.c` with
`parser_decl.c` the items. The kinds are `enum item_kind` of `ast.h`.

| Form | Node kind | Built in |
|---|---|---|
| `//!` at the top of the file | the doc of the module | `parser.c` |
| `allow(...)` at the top of the file | a clause | `parser.c` |
| `import a.b;`, `import a.b as c;`, `import a.b.{x, y};` | an import | `parser.c` |
| `link framework "Name";` | a link line | `parser.c` |
| `tests { }` | `in_tests` of each function | `parser.c` |
| `fn f<T>(a: A) -> R may fail { }` | `ITEM_FN` | `parser_item.c`, `parser_decl.c` |
| `worker fn`, `operator fn` | `ITEM_FN` with a mark | `parser_item.c`, `parser_decl.c` |
| `extern fn f(a: A, ...) -> R;` | `ITEM_EXTERN_FN` | `parser_item.c` |
| `struct S<T> { }`, `packed struct`, `align(n)` | `ITEM_STRUCT` | `parser_item.c` |
| `union U { }` | `ITEM_UNION` | `parser_item.c` |
| `enum E: u8 { A, B = 4 }` | `ITEM_ENUM` | `parser_item.c` |
| `class C<T> inherits B { }` | `ITEM_CLASS` | `parser_item.c` |
| `abstract` before `class` | `ITEM_CLASS` with a mark | `parser_item.c` |
| `const N: T = e;` | `ITEM_CONST` | `parser_item.c` |
| `let name: T = e;` | `ITEM_VAR` | `parser_item.c` |
| `pub`, `export` before an item | `enum visibility`, the export mark | `parser_item.c` |

The members of a class body, from `parser_item.c` and `parser_decl.c`:

| Form | Node kind |
|---|---|
| field `x: T = e`, with `pub` or private | `FIELD_PLAIN` |
| `implements` of a class or a struct | the interfaces of the header |
| field mark `own` | a mark of a field |
| bitfield `x: u8 : 3` | a field with bits |
| `fn f(self, a: A)`, a static `fn f(a: A)` | `ITEM_FN`, `FN_PLAIN` |
| `abstract fn`, `concrete fn` | `FN_ABSTRACT`, `FN_CONCRETE` |
| `operator fn` | `ITEM_FN` with a mark |
| `const N: T = e;` | `ITEM_CONST` |

The body of a struct, from `struct_item` of `parser_item.c` and
`parser_struct_members` of `parser_decl.c`, and of an enum, from
`enum_item`:

| Form | Node kind |
|---|---|
| field of a struct `x: T = e` | a field with a default |
| `fn f(self, a: A)`, `fn g(a: A)` after the fields of a struct | `ITEM_FN`, `FN_PLAIN` |
| `fn f(self)`, `fn g()` after the values of an enum | `ITEM_FN`, `FN_PLAIN` |
| `const N: T = e;` in a struct or an enum body | `ITEM_CONST` |

The parts of a signature, from `parser_decl.c`:

- A parameter `name: T`, with `self` first in a function of a class.
- The mark `keep` on a parameter that holds a pointer.
- A default value `name: T = e` and the variadic `...` of an `extern fn`.
- The result `-> T` and `-> never`, and `may fail` after it.
- The type parameters `<T>` and `<T: A + B>`.

### Statements

`parser_stmt.c` builds every kind of `enum stmt_kind`:

| Form | Node kind |
|---|---|
| `let x = e;`, `let x: T = e;` | `STMT_LET` |
| `let (a, b) = e;` | `STMT_LET` with names |
| `let x = e else { }` | `STMT_LET` with a block |
| `const N = e;` | `STMT_CONST` |
| an expression and `;` | `STMT_EXPR` |
| `=` and the 13 compound assignments | `STMT_ASSIGN` |
| `if c { } else if d { } else { }` | `STMT_IF` |
| `if let x = e { } else { }` | `STMT_SWITCH` marked `if_let` |
| `while c { }` | `STMT_WHILE` |
| `for i in lo..hi { }`, with `by k` | `STMT_FOR` |
| `for x in e { }`, `for x in &e { }`, `for i, x in e { }` | `STMT_FOR` |
| `switch e { A => s, B => { }, else => { } }` | `STMT_SWITCH` |
| `defer s;` | `STMT_DEFER` |
| `fail e;`, `fail "text";` | `STMT_FAIL` |
| `assert c;`, `assert c, "text";` | `STMT_ASSERT` |
| `break;`, `continue;` | `STMT_BREAK`, `STMT_CONTINUE` |
| `return;`, `return e;` | `STMT_RETURN` |
| `yield e;` | `STMT_YIELD` |
| `{ }` | `STMT_BLOCK` |

A call takes a handler, from `enum handler_kind`:

| Form | Node kind | Built in |
|---|---|---|
| `f() catch e { }`, `f() catch { }` | `HANDLE_BLOCK` | `parser_stmt.c` |
| `f() catch fatal` | `HANDLE_FATAL` | `parser_stmt.c` |
| `try f()` | `HANDLE_TRY` | `parser_expr.c` |

### Expressions

`parser_expr.c` builds these kinds of `enum expr_kind`:

| Form | Node kind |
|---|---|
| `42`, `0xFF`, `1.5`, `'a'` | `EXPR_INT`, `EXPR_FLOAT`, `EXPR_CHAR` |
| `"text"`, `r"text"` | `EXPR_STRING` |
| `b"text"`, `br"text"`, `x"00 ff"` | `EXPR_BYTES` |
| `f"{x:>8}"`, `rf"..."` | `EXPR_FORMAT` |
| `re"..."` | `EXPR_PATTERN` |
| `true`, `false`, `none` | `EXPR_BOOL`, `EXPR_NONE` |
| a name, `self`, `self.super` | `EXPR_NAME` |
| a prefix operator | `EXPR_UNARY` |
| a binary operator | `EXPR_BINARY` |
| `e as T` | `EXPR_CAST` |
| `f(a, b)`, `f<T>(a)` | `EXPR_CALL` |
| `e[i]` | `EXPR_INDEX` |
| `e[lo..hi]` | `EXPR_SLICE` |
| `e.x`, `t.0` | `EXPR_FIELD` |
| `S { x: 1 }`, `S<T> { }` | `EXPR_STRUCT_LIT` |
| `(a, b)` | `EXPR_TUPLE` |
| `[]T { ptr: p, len: n }` | `EXPR_SLICE_LIT` |
| `[a, b]` | `EXPR_ARRAY_LIT` |
| `[v; n]` | `EXPR_ARRAY_REPEAT` |
| `alloc S { }`, `alloc [n]T`, `alloc C(args)` | `EXPR_ALLOC` |
| `delete(p)` | `EXPR_DELETE` |
| `size_of(T)` | `EXPR_SIZE_OF` |
| `fn(x) { }`, `fn(x: T) -> R { }` | `EXPR_FN` |

### Operators

`parser_precedence` of `parser_expr.c` gives each binary operator its level,
from 1, the loosest, to 11:

| Level | Operators |
|---|---|
| 1 | `\|\|` |
| 2 | `&&` |
| 3 | `\|` |
| 4 | `^` |
| 5 | `&` |
| 6 | `==`, `!=` |
| 7 | `<`, `<=`, `>`, `>=` |
| 8 | `??` |
| 9 | `<<`, `>>` |
| 10 | `+`, `+%`, `-`, `-%` |
| 11 | `*`, `*%`, `/`, `%` |

The other operators of `parser_expr.c`:

- The prefix operators `-`, `!`, `~`, `*` and `&`, and `try`.
- `as` and `as?`, which bind tighter than every binary operator.
- The postfix forms: a call, an index, a slice, `.` and a handler.

`parser_is_assign_op` of `parser_stmt.c` takes the 14 assignments: `=`, `+=`,
`-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=`, `+%=`, `-%=` and
`*%=`.

### Patterns

Anti has two things called a pattern. The first is what an arm of a `switch`
or an `if let` matches, from `parser_stmt.c`:

- A constant or a string. An arm of a `switch` names one value or more, apart
  by commas.
- `else`, which takes every other value.
- The tuple pattern of `let (a, b) = e;` and of `for i, x in e`.

The second is the text of a pattern literal `re"..."`. PCRE2 compiles it, and
antic reads nothing in it.

The rows of one NaN on every target follow. Q1 of "Answers of 2026-11-06, fourth set" gives a NaN the canonical bits at
every place where a program sees them. Each row below runs in release mode,
in dev mode and with `--memory-checks` on the host, and in release mode at
`v1` under Rosetta. Each line holds three NaNs. `abi/abi_nan` holds the
boundary to C: an argument, a variadic argument, a struct by value, the
result of an exported function and of a callback.

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| a NaN through a union | function, method, loop body, switch arm, `if let`, `defer`, closure and generic body `matrix/values_nan_through_a_union` | none |
| a NaN through a pointer view and in bytes | function, method, loop body, switch arm, `if let`, `defer`, closure and generic body `matrix/values_nan_through_a_pointer_view` | none |
| a NaN in the default hash | function, method, loop body, switch arm, `if let`, `defer`, closure and generic body `matrix/values_nan_in_the_hash` | none |
| a NaN as the sign of `copysign` | function, method, loop body, switch arm, `if let`, `defer`, closure and generic body `matrix/values_nan_as_the_sign_of_copysign` | none |

### Types

`parser_type.c` builds the kinds of `enum type_expr_kind`:

| Form | Node kind |
|---|---|
| `int`, `u8`, `f32`, `str`, `c.int` and the other built-in names | `TYPEX_BUILTIN` |
| `Name`, `module.Name`, `Name<A, B>` | `TYPEX_NAMED` |
| `*T`, `?*T` | `TYPEX_POINTER` |
| `[N]T` | `TYPEX_ARRAY` |, slice literal `matrix/types_forms`, call `matrix/types_forms` | none |
| `[]T` | `TYPEX_SLICE` |, `as` `matrix/types_as_to_a_slice`, `size_of` `matrix/types_forms`, `const` `matrix/values_const_slice` | none |
| `fn(A) -> R`, `fn(A) -> R may fail`, `?fn(A)` | `TYPEX_FN` |
| `(A, B)` | `TYPEX_TUPLE` |
| `?T` | `TYPEX_OPTIONAL` |, `as` `matrix/types_as_to_an_optional`, `const` `matrix/values_const_optional` T012, call `matrix/types_forms` | none |

The mark `own` stands before the type of a field.

### Clauses

`parser_clause.c` reads `allow(name, "reason")`. It stands in three places:
before a statement, last in the header of a declaration and at the top of the
file.

## The contexts

A context is a place a construct can stand. The matrix uses 14 for a
statement or an expression:

| Context | The node that makes it |
|---|---|
| module level | no function around it: a constant, a default of a field or of a parameter |
| function | a `fn` that stands in no class |
| method | a `fn` in a class body |
| loop body | a `for` or a `while` |
| switch arm | an arm of a `switch` |
| `if let` | the statement, its arm and its `else` |
| `defer` | the statement of a `defer` |
| catch handler | the block of `catch e { }` |
| closure | an anonymous function |
| worker | a `worker fn` |
| `tests` block | a function of a `tests` block |
| generic body | an item with type parameters |
| library module | a source that another source of `tests/` imports |

A statement has no cell at module level. An item has five contexts, and each
row holds the ones that apply to it: module level, class body, generic,
`tests` block and library module. A type form
stands in a position instead: a `let`, a parameter, a result, a field, an
`as`, an `alloc`, a `size_of`, a `const`, a slice literal, a call and a
library module.

The library module is the nearest the dumps come to "a type in a library
file". A matrix step that takes it compiles the module with `-c` and uses
the `.antl`, as `tests/modules/` does.

## The kinds of value

`enum type_kind` of `src/antic/types.h` names the kinds the checker holds
apart, and marks of `struct type` and of a symbol split them further:

| Kind | Read from |
|---|---|
| `i8`, `i16`, `i32`, `i64` and `int` | `TYPE_I8` to `TYPE_I64`, `types_is_signed` |
| `u8`, `u16`, `u32`, `u64` and `byte` | `TYPE_U8` to `TYPE_U64`, `types_is_integer` |
| the C types, `c.int` to `c.wchar` | `TYPE_CLONG`, `TYPE_CULONG`, `TYPE_CWCHAR`, and the width of the others |
| `f32` and `f64` | `TYPE_F32`, `TYPE_F64`, `types_is_float` |
| `bool` and `char` | `TYPE_BOOL`, `TYPE_CHAR` |
| `str` | `TYPE_STR` |
| slice `[]T` | `TYPE_SLICE` |
| fixed array `[N]T` | `TYPE_ARRAY` |
| pointer `*T` and nullable pointer `?*T` | `TYPE_POINTER` with `nullable` |
| optional value `?T` | `TYPE_OPTIONAL` |
| class value with a teardown | `owned` of a field, `sema_value.c` |
| may-fail result | `may_fail` and `has_out` of a function type |
| a function that never returns | `never` of a function type |
| struct | `TYPE_STRUCT` |
| packed struct | `packed` of a struct |
| union | `is_union`, `types_holds_union` |
| enum | `TYPE_ENUM` |
| tuple | `TYPE_TUPLE` |
| class | `TYPE_CLASS` |
| interface | `ITEM_INTERFACE`, `TYPE_INTERFACE` |
| generic parameter | `TYPE_PARAM` |
| function value | `TYPE_FN` |
| closure | `context` of a function type |
| `Regex`, `Match` | `sema_regex_type` and `types_is_match` |

The kinds tables of the matrix use 33 of them, the ones a checked
tree names in the type of a node:

- i8, i16, i32, i64, int, u8, u16, u32, u64, uint, byte
- f32, f64, bool, char, str
- slice, fixed array, pointer, nullable pointer, optional value, may-fail function value, function value, tuple
- struct, packed struct, union, enum
- class, interface, generic parameter

A checked tree does not tell the others apart, so each is a row of the
matrix instead of a kind:

- A class value stands in a `let`, an inline field of a class, an element
  and an object of `alloc` alone [M-2].
- A closure is the row "anonymous function" and the context "closure".
- A C type prints as the integer of its width, so `c.int` counts as `i32`.

## The matrix

Each area has a table of contexts and, where kinds apply, a table of kinds.
A cell of the second column names a context or a kind and the first source
that holds it. The third column lists the open cells. "none" in the second
column means that no source holds the row at all.

| Area | Rows | Cells held | Cells open | Kinds held | Kinds open |
|---|---|---|---|---|---|
| Flow | 23 | 256 | 0 | 71 | 0 |
| Values | 37 | 474 | 0 | 845 | 1 |
| Types | 28 | 151 | 9 | 0 | 0 |
| Ownership | 16 | 152 | 6 | 74 | 0 |
| Errors | 11 | 93 | 0 | 34 | 0 |
| Threads | 10 | 107 | 1 | 120 | 0 |
| Classes | 17 | 39 | 0 | 0 | 0 |
| Modules | 16 | 28 | 0 | 0 | 0 |
| Checks | 6 | 54 | 0 | 0 | 0 |
| All | 164 | 1354 | 16 | 1144 | 1 |

### Flow

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `if` | function `programs/alias_access`, method `programs/construct_args`, loop body `programs/args`, switch arm `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `if let` `matrix/flow_if`, `defer` `matrix/flow_if`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/classes_generics`, library module `modules/chain/com/example/animal` | none |
| `else` of an `if` | function `programs/argument_order`, method `matrix/flow_else`, loop body `matrix/flow_else`, switch arm `matrix/flow_else`, `if let` `matrix/flow_else`, `defer` `matrix/flow_else`, catch handler `matrix/flow_else`, closure `matrix/flow_else`, worker `matrix/flow_else`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_else`, library module `modules/flow/com/example/flow` | none |
| `while` | function `matrix/errors_failing_function_of_a_generic_class`, method `matrix/flow_while`, loop body `matrix/flow_while_true_around_a_while_with_a_break`, switch arm `matrix/flow_while`, `if let` `matrix/flow_while`, `defer` `matrix/flow_while`, catch handler `matrix/flow_while`, closure `matrix/flow_while`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/types_generic_stack_with_a_node_for_text_and_struct`, library module `modules/defaults/com/example/greeter` | none |
| `for i in lo..hi` | function `programs/arith_facts`, method `programs/generic_copies`, loop body `matrix/flow_nested_arrays_with_break_and_continue`, switch arm `matrix/flow_for_range`, `if let` `matrix/flow_for_range`, `defer` `matrix/flow_for_range`, catch handler `matrix/flow_for_range`, closure `matrix/flow_for_range`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/classes_generics`, library module `modules/closures/com/example/walk` | none |
| `for x in e` | function `matrix/threads_statements_of_a_worker`, method `matrix/flow_for_each`, loop body `programs/iteration`, switch arm `matrix/flow_for_each`, `if let` `matrix/flow_for_each`, `defer` `matrix/flow_for_each`, catch handler `matrix/flow_for_each`, closure `matrix/classes_operators`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `programs/for_patterns`, library module `modules/closures/com/example/walk` | none |
| `for x in &e` | function `programs/for_loop`, method `matrix/flow_for_lent`, loop body `matrix/flow_for_lent`, switch arm `matrix/flow_for_lent`, `if let` `matrix/flow_for_lent`, `defer` `matrix/flow_for_lent`, catch handler `matrix/flow_for_lent`, closure `matrix/flow_for_lent`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `programs/walk_generic`, library module `modules/generics/com/example/gen` | none |
| `for i, x in e` | function `programs/for_patterns`, method `matrix/flow_for_index`, loop body `matrix/flow_for_index`, switch arm `matrix/flow_for_index`, `if let` `matrix/flow_for_index`, `defer` `matrix/flow_for_index`, catch handler `matrix/flow_for_index`, closure `matrix/flow_for_index`, worker `matrix/flow_for_index`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_for_index`, library module `modules/flow/com/example/flow` | none |
| `break` | function `programs/by_ends`, method `matrix/flow_break`, loop body `programs/by_ends`, switch arm `matrix/flow_break`, `if let` `matrix/flow_break`, `defer` `matrix/flow_break`, catch handler `programs/catch_exits`, closure `matrix/flow_break`, worker `matrix/flow_break`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_break`, library module `modules/flow/com/example/flow` | none |
| `continue` | function `programs/arith_facts`, method `matrix/flow_continue`, loop body `programs/arith_facts`, switch arm `matrix/flow_continue`, `if let` `matrix/flow_continue`, `defer` `matrix/flow_continue`, catch handler `programs/catch_exits`, closure `matrix/flow_continue`, worker `matrix/flow_continue`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_continue`, library module `modules/flow/com/example/flow` | none |
| `return` of a value | function `programs/alias_access`, method `matrix/classes_statics`, loop body `programs/args`, switch arm `programs/switch_stmt`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `matrix/flow_return_value_in_defer` T001 T001, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, generic body `programs/generic_copies`, library module `modules/access/com/example/ledger`, `tests` block `anti-test/com/example/flow` | none |
| `return` alone | function `programs/handler_yields_none`, method `matrix/classes_construct_sets_through_statements`, loop body `matrix/classes_construct_loop_that_ends_the_path`, switch arm `matrix/flow_return_plain_in_arm`, `if let` `matrix/flow_return_plain_in_if_let`, `defer` `matrix/flow_return_plain_in_defer` T001 T001, catch handler `matrix/classes_construct_fails_in_each_kind_of_class`, closure `matrix/flow_return_plain_in_closure`, worker `matrix/flow_return_plain_in_worker`, `tests` block `anti-test/com/example/flow`, generic body `programs/generic_copies`, library module `modules/flow/com/example/flow` | none |
| `switch` | function `programs/alias_unions`, method `matrix/flow_switch`, loop body `matrix/threads_statements_of_a_worker`, switch arm `matrix/flow_switch`, `if let` `matrix/flow_switch`, `defer` `matrix/flow_switch`, catch handler `matrix/flow_switch`, closure `matrix/flow_switch`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, library module `modules/flow/com/example/flow` | none |
| `else` of a `switch` | function `programs/nested_locals`, method `matrix/classes_construct_sets_through_statements`, loop body `matrix/threads_statements_of_a_worker`, switch arm `matrix/flow_switch_else`, `if let` `matrix/flow_switch_else`, `defer` `matrix/flow_switch_else`, catch handler `matrix/flow_switch_else`, closure `matrix/flow_switch_else`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_switch_else`, library module `modules/flow/com/example/flow` | none |
| arm that is a call or an assignment | function `programs/alias_unions`, method `matrix/flow_arm_call`, loop body `matrix/threads_statements_of_a_worker`, switch arm `programs/alias_unions`, `if let` `matrix/flow_arm_call`, `defer` `matrix/flow_arm_call`, catch handler `matrix/flow_arm_call`, closure `matrix/flow_arm_call`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, library module `modules/flow/com/example/flow` | none |
| `if let` | function `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, method `matrix/flow_if_let`, loop body `matrix/flow_if_let`, switch arm `matrix/flow_if_let`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `matrix/flow_if_let`, catch handler `matrix/flow_if_let`, closure `matrix/flow_if_let`, worker `matrix/flow_if_let`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, library module `modules/generics/com/example/gen` | none |
| `else` of an `if let` | function `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, method `matrix/flow_if_let_else`, loop body `matrix/flow_if_let_else`, switch arm `matrix/flow_if_let_else`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `matrix/flow_if_let_else`, catch handler `matrix/flow_if_let_else`, closure `matrix/flow_if_let_else`, worker `matrix/flow_if_let_else`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, library module `modules/generics/com/example/gen` | none |
| `defer` | function `programs/closures`, method `matrix/flow_defer`, loop body `programs/defer_stmt`, switch arm `matrix/flow_defer_in_an_arm_of_a_switch`, `if let` `matrix/flow_defer`, catch handler `matrix/flow_defer`, closure `matrix/flow_defer`, worker `matrix/flow_defer`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_defer`, library module `modules/flow/com/example/flow` | none |
| `assert` | function `programs/asserts`, method `matrix/flow_assert`, loop body `matrix/flow_assert`, switch arm `matrix/flow_assert`, `if let` `matrix/flow_assert`, `defer` `matrix/flow_assert`, catch handler `matrix/flow_assert`, closure `matrix/flow_assert`, worker `matrix/flow_assert`, `tests` block `programs/test_blocks`, generic body `matrix/flow_assert`, library module `modules/flow/com/example/flow` | none |
| block as a statement | function `programs/argument_order`, method `matrix/flow_block`, loop body `matrix/checks_escaping_local_passes_in_contexts`, switch arm `matrix/flow_block`, `if let` `matrix/flow_block`, `defer` `matrix/flow_block`, catch handler `matrix/flow_block`, closure `matrix/flow_block`, worker `matrix/flow_block`, `tests` block `anti-test/com/example/flow`, generic body `matrix/flow_block`, library module `modules/flow/com/example/flow` | none |
| `&&` | module level `matrix/flow_and_at_module_level`, function `programs/eq_parts`, method `programs/operators`, loop body `matrix/errors_defer_with_a_flag_on_each_exit`, switch arm `matrix/flow_and`, `if let` `matrix/flow_and`, `defer` `matrix/flow_and`, catch handler `matrix/flow_and`, closure `matrix/flow_and`, worker `matrix/flow_and`, `tests` block `anti-test/com/example/flow`, generic body `programs/eq_parts`, library module `modules/access/com/example/ledger` | none |
| `\|\|` | module level `matrix/flow_or_at_module_level`, function `matrix/threads_statements_of_a_worker`, method `matrix/flow_or`, loop body `matrix/threads_statements_of_a_worker`, switch arm `matrix/flow_or`, `if let` `matrix/flow_or`, `defer` `matrix/flow_or`, catch handler `matrix/flow_or`, closure `bench/ablate/mixed_work`, worker `matrix/flow_or`, `tests` block `anti-test/com/example/flow`, generic body `programs/hash_generic`, library module `modules/flow/com/example/flow` | none |
| `for ... by k` | `programs/arith_facts`, a negative step over an unsigned range and a named one `matrix/flow_for_step_down_over_unsigned`, an expression `matrix/flow_for_step_expression`, a literal bound `matrix/flow_for_range_literal_bound` | none |
| `let x = e else { }` | `programs/alias_integers` | none |

The kinds of flow:

| Construct | Kinds held | Kinds open |
|---|---|---|
| `for i in lo..hi` | i8 `programs/arith_facts`, i16 `programs/by_ends`, int `programs/arith_facts`, u64 `programs/by_ends`, byte `programs/arith_facts`, i32 `matrix/flow_for_range_kinds`, i64 `matrix/flow_for_range_kinds`, u8 `matrix/flow_for_range_kinds`, u16 `matrix/flow_for_range_kinds`, u32 `matrix/flow_for_range_kinds`, uint `matrix/flow_for_range_kinds` | none |
| `for x in e` | slice `matrix/values_regex_split`, class `matrix/threads_statements_of_a_worker`, struct `matrix/values_regex_find_all`, str `programs/for_patterns`, generic parameter `programs/for_patterns`, fixed array `matrix/flow_for_each` | none |
| `for x in &e` | slice `matrix/flow_for_lent_kinds`, fixed array `matrix/flow_for_lent_kinds`, struct `matrix/flow_for_lent_kinds` | none |
| `return` of a value | i8 `programs/param_facts`, i16 `programs/alias_integers`, i32 `programs/alias_c_functions`, int `programs/alias_access`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/hash_default`, byte `programs/param_facts`, f32 `programs/classes`, bool `programs/alias_pointers`, char `matrix/errors_yield_kinds`, str `programs/effects_edges`, slice `programs/eq_kinds`, fixed array `matrix/errors_yield_kinds`, pointer `programs/alias_access`, nullable pointer `programs/catch_exits`, optional value `programs/argument_order`, may-fail function value `programs/fn_may_fail`, function value `programs/closures`, tuple `matrix/errors_failing_function_gives_a_tuple_taken_apart`, struct `programs/arith_facts`, union `clib/com/example/geo`, enum `dump/arith`, generic parameter `programs/generic_copies`, i64 `matrix/flow_return_kinds`, u8 `matrix/flow_return_kinds`, uint `matrix/flow_return_kinds`, f64 `matrix/flow_return_kinds`, packed struct `matrix/flow_return_packed_struct`, interface `matrix/flow_return_interface` | none |
| `switch` | int `matrix/threads_statements_of_a_worker`, str `programs/switch_str`, enum `programs/arith_facts`, i8 `matrix/flow_switch_kinds`, i16 `matrix/flow_switch_kinds`, i32 `matrix/flow_switch_kinds`, i64 `matrix/flow_switch_kinds`, u8 `matrix/flow_switch_kinds`, u16 `matrix/flow_switch_kinds`, u32 `matrix/flow_switch_kinds`, u64 `matrix/flow_switch_kinds`, uint `matrix/flow_switch_kinds`, byte `matrix/flow_switch_kinds`, char `matrix/flow_switch_on_char`, bool `matrix/flow_switch_on_bool`, generic parameter `matrix/flow_switch_on_generic` | none |
| `if let` | optional value `matrix/flow_if_let`, nullable pointer `matrix/flow_if_let_pointer` | none |

The step `flow` of the test run filled both tables on 2026-10-12. How to
read a cell it wrote:

- `matrix/flow_<construct>` is a program of `tests/matrix/` that holds the
  construct in every place its row names it for. Each place is a function
  `in_<context>` of its own, and the program prints one line per place and
  input, so the line that differs names the cell. One program per row
  keeps the suite inside its limit, by "Repository layout" in
  `docs/decisions.md`. A cell that shows a defect gets a program of its
  own.
- `anti-test/com/example/flow` is the module of the test `anti_test_flow`.
  It holds each construct in a function of a `tests` block and in a helper
  the tests call, since every build but `anti test` drops the block.
- `modules/flow/com/example/flow` is the library of the test
  `modules_flow`. It holds each construct in a plain function and in a
  generic one, and `client` calls both across the module boundary.
- A cell that the rules refuse names a refusal, a source with an `.err`
  file. `flow_switch_on_bool` and `flow_switch_on_generic` are
  refusals. `flow_switch_on_char` is a program
  since R009 of "Answers of 2026-10-18".
- An id after a source, as `T001`, names the finding of
  `docs/audit/tests-findings.md` that the test shows. The suite expects
  that test to fail.
- The step replaced a cell that a source of `errors/` or of `fmt/` held
  with a program, since that source never ran the construct.

A `break` and a `continue` in a `defer` or a closure have two
tests each. `in_defer` of `flow_break` holds a loop that stands inside the
`defer` with its `break`. `flow_break_out_of_defer` holds a `break` whose
loop stands around the `defer`, which decision 19 refuses.

The tests of the step beside the cells, where two rules of the checker or
of lowering meet:

| Test | What it holds | Finding |
|---|---|---|
| `flow_break_out_of_defer`, `flow_continue_out_of_defer` | decision 19: a `break` or a `continue` that leaves a `defer` | T001 |
| `flow_fail_in_defer`, `flow_try_in_defer` | decision 19: a `fail` and a `try` inside a `defer` | T001 |
| `flow_yield_in_defer`, `flow_yield_in_handler_in_defer` | R002 of "Rules of 2026-10-13": a `yield` inside a `defer` of a handler is refused, and one in a handler that the statement holds is taken | |
| `flow_if_let_binding_in_closure` | the name of an `if let` read by a closure in its block | T004 |
| `flow_closure_reads_caught_error` | the error of a handler read by a closure | T005 |
| `flow_defer_directly_in_defer` | the refusal of a `defer` in a `defer` | T006 |
| `flow_defer_inside_a_defer`, `flow_defer_of_a_function_inside_a_defer` | `S-21`: a `defer` deeper in the statement of a `defer` is refused, and one of a function written there is taken | |
| `flow_defer_in_a_library` | `S-21`, `S-15`: a `defer` with a block, a loop, a function and a `switch`, a `switch` on a call, a field and a cast, and handlers that end in the arms of one, in generics of a library file | |
| `flow_break_out_of_closure`, `flow_continue_out_of_closure` | a `break` and a `continue` do not reach the loop around a closure | |
| `flow_loop_exits_in_arm`, `flow_loop_exits_in_if_let` | a `break` and a `continue` in an arm leave the loop around the statement | |
| `flow_defer_closure_two_exits` | a `defer` with a closure, written out at two exits | |
| `flow_defer_loop_at_loop_exits` | a `defer` with a loop of its own at the `continue`, the `break` and the brace of a turn | |
| `flow_return_value_and_defer` | a result is fixed before the deferred statements run, that of a scalar and that of a struct local | |
| `flow_closure_return_and_defer`, `flow_worker_return_and_defer` | the same order in a closure and in a worker | |
| `flow_handler_leaves_loop_with_defer`, `flow_let_else_leaves_loop_with_defer` | a handler and the `else` of a `let` leave a loop through the `defer` of the turn | |
| `flow_yield_in_loop_in_handler`, `flow_yield_in_nested_handler` | a `yield` in a loop of a handler, and in a handler inside a handler | |
| `flow_continue_in_for_by` | a `continue` goes to the step of a `for` | |
| `flow_defer_in_an_arm_of_a_switch` | the `defer` of an arm runs where the arm is left: at its end and at a `return`, a `break` and a `continue` in it | |
| `flow_switch_with_its_else_between_arms` | an arm after the `else` takes its value, and an arm that ends a narrowing leaves it in the `else` before the arm | |
| `errors_defer_with_a_flag_on_each_exit` | a `defer` that reads a flag, at each exit of a turn of a loop and of a function that may fail | |
| `flow_words_of_v1_as_names` | a word that v1 reserved and v2 does not, as the name of a function, a parameter, a local and a field | |
| `flow_fallthrough_as_a_statement`, `flow_do_before_its_condition`, `flow_in_with_a_range_as_a_condition`, `flow_question_dot_after_a_pointer`, `errors_catch_with_none`, `errors_catch_on_a_pointer`, `errors_catch_on_a_call_that_gives_a_pointer`, `errors_try_before_a_block`, `errors_undo_as_a_statement` | the one message that a form of v1 gets where v2 has none | |
| `flow_for_iterator_exits` | the exits of a `for` over an iterator of the program, with a `defer` | |
| `flow_switch_value_once` | the value of a `switch` is computed once | |
| `flow_switch_arm_of_several_values`, `flow_switch_arms_in_a_library` | `S-15`: an arm of two or more values on each of the four types, and the same in a generic of a library file, copied for three types | |
| `flow_enum_arms_of_each_form_across_a_library_file` | `S-15`: a `switch` on an enum without `else` in a generic of a library file, whose arms name a value, a constant, a field of one and an element of one | |
| `flow_switch_on_a_str_without_an_import` | `S-15`: a `switch` on a `str` in a module without an import, compared by its bytes in the order of the arms | |
| `flow_switch_on_a_str_with_a_zero_byte` | `S-15`: a text made at run time that holds a zero byte, against the text before it | |
| `flow_switch_arm_of_a_statement` | `S-15`: each statement as an arm, ended by the comma or the `}` | |
| `flow_switch_value_in_two_arms`, `flow_switch_value_twice_in_one_arm`, `flow_switch_misses_one_value`, `flow_switch_second_value_of_another_type`, `flow_switch_arm_with_a_comma_before_its_arrow`, `flow_switch_arm_of_a_value_and_else`, `flow_switch_arm_of_a_let`, `flow_switch_arm_of_a_const`, `flow_switch_arm_of_a_defer`, `flow_switch_arm_that_ends_with_a_semicolon` | `S-15`: the refusals of the list of an arm, of its end, of a missing value and of the three statements an arm takes in a block alone | |
| `flow_range_as_two_comparisons` | a range test of two comparisons, whose high bound is computed only when the value reaches the low one | |
| `flow_switch_arm_of_a_size_beside_its_number`, `flow_switch_arm_of_a_number_beside_its_size`, `flow_switch_arms_of_two_sizes_that_are_equal`, `flow_switch_arm_of_a_size_the_target_decides` | R010 of "Rules of 2026-10-13": two arms of one value are refused where one or both are a size that no target decides, and a size the target decides keeps its arm | |
| `flow_for_range_no_binding` | a range without a binding, an empty one and one that runs backwards | |
| `flow_if_let_chain` | `else if let`, `else if` and `else` after an `if let` | |
| `flow_fail_in_catch`, `flow_try_in_catch`, `flow_fail_in_closure`, `flow_try_in_closure`, `flow_catch_in_worker` | `fail` and `try` in a handler and in a closure, and a handler in a worker | |
| `flow_loop_variable_in_closure`, `flow_arm_binding_in_closure`, `flow_bindings_in_defer` | the names a `for`, an arm, an `if let` and a `catch` bind, read by a closure or a `defer` | |
| `flow_switch_arms_all_return`, `flow_while_true_no_return`, `flow_let_else_that_leaves_through_a_switch`, `flow_paths_that_end` | R003 of "Rules of 2026-10-13": a `switch` whose every arm and `else` end the path and a `while true` without a `break` of its own end the path of a function, and the `else` of a `let` | |
| `flow_switch_on_an_integer_without_else_arms_all_return`, `flow_switch_with_an_arm_that_does_not_return`, `flow_while_true_with_a_break` | R003: a `switch` on an integer without `else`, a `switch` with an arm that reaches its end and a `while true` with a `break` do not end the path | |
| `flow_if_let_arms_all_return` | an `if let` whose arm and `else` return ends the path, on a `?T` | T007 |
| `flow_switch_two_else`, `flow_switch_arm_not_statement`, `flow_for_step_not_integer`, `flow_for_range_not_integer` | four refusals of the parser and the checker | |
| `flow_yield_needs_value`, `flow_yield_takes_no_value`, `flow_yield_outside_handler` | three refusals of `yield` | |
| `flow_paths_<kind>_after_<way>`, 35 refusals | C3 of "Compile-time checks of 2026-10-20": a path that reaches its end without what its kind requires. The kinds are `result`, `may_fail`, `never`, `handler` of a value and `let_else`. The ways are `switch`, `loop`, `defer`, `catch_handler`, `let_else`, `nested` and `combined` | |
| `flow_paths_that_end_nested` | C3: the paths that end, nested and combined, for each kind, in all three modes | |

The triples among them, each a rule that reads three things at once:

- `return`, `defer` and the kind of the result: `flow_return_value_and_defer`.
- A loop, a handler and a `defer`: `flow_handler_leaves_loop_with_defer`
  and `flow_yield_in_loop_in_handler`.
- A `defer`, a closure and the number of exits:
  `flow_defer_closure_two_exits`.
- A construct, a generic function and a library file: every function
  `gen_<construct>` of `modules/flow/com/example/flow`.
- A `for` with a step, a closure and a `continue`:
  `flow_loop_variable_in_closure`.

Anti 0.2.0 has no labels and no `unreachable`, so neither has a row.

### Values

An operator stands in the first table once per family, since the place does
not change what it does. The second table holds each operator by itself.

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| integer literal | module level `programs/alias_arrays`, function `programs/alias_access`, method `matrix/classes_construct_loop_that_ends_the_path`, loop body `matrix/classes_calls`, switch arm `programs/alias_unions`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/closures`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, `tests` block `programs/test_blocks`, generic body `matrix/classes_conversions`, library module `modules/access/com/example/ledger` | none |
| float literal | module level `programs/classes`, function `programs/alias_bytes`, method `programs/classes`, loop body `programs/effects_edges`, switch arm `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, catch handler `programs/construct_args`, closure `matrix/values_bindings_and_calls`, library module `modules/blocks/com/example/geo`, `defer` `matrix/values_literals`, worker `matrix/values_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_literals` | none |
| character literal | module level `matrix/values_types_and_constants`, function `programs/alias_integers`, loop body `programs/utf8`, method `matrix/values_literals`, switch arm `matrix/values_literals`, `if let` `matrix/values_literals`, `defer` `matrix/values_literals`, catch handler `matrix/values_literals`, closure `matrix/values_literals`, worker `matrix/values_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_literals`, library module `modules/values/com/example/values` | none |
| string literal `"..."` | module level `programs/class_literal_defaults`, function `programs/alias_access`, method `programs/array_local`, loop body `programs/arith_facts`, switch arm `programs/generic_copies`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/may_fail`, catch handler `programs/catch_exits`, closure `programs/closures`, `tests` block `anti-test/com/example/values`, generic body `programs/generic_copies`, library module `modules/chain/com/example/animal`, worker `matrix/values_literals` | none |
| raw string `r"..."` | function `matrix/values_regex_compile`, loop body `matrix/values_regex_compile`, module level `matrix/values_at_module_level`, method `matrix/values_text_literals`, switch arm `matrix/values_text_literals`, `if let` `matrix/values_text_literals`, `defer` `matrix/values_text_literals`, catch handler `matrix/values_text_literals`, closure `matrix/values_text_literals`, worker `matrix/values_text_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_text_literals`, library module `modules/values/com/example/values` | none |
| byte string `b"..."` and `br"..."` | function `programs/args`, loop body `programs/args`, module level `matrix/values_at_module_level`, method `matrix/values_text_literals`, switch arm `matrix/values_text_literals`, `if let` `matrix/values_text_literals`, `defer` `matrix/values_text_literals`, catch handler `matrix/values_text_literals`, closure `matrix/values_text_literals`, worker `matrix/values_text_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_text_literals`, library module `modules/values/com/example/values` | none |
| hex string `x"..."` | function `programs/hex_bytes`, module level `matrix/values_at_module_level`, method `matrix/values_text_literals`, loop body `matrix/values_text_literals`, switch arm `matrix/values_text_literals`, `if let` `matrix/values_text_literals`, `defer` `matrix/values_text_literals`, catch handler `matrix/values_text_literals`, closure `matrix/values_text_literals`, worker `matrix/values_text_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_text_literals`, library module `modules/values/com/example/values` | none |
| interpolation `f"..."` and `rf"..."` | module level `errors/format_types`, function `programs/eq_default`, method `programs/format_strings`, loop body `programs/format_strings`, catch handler `matrix/errors_fail_in_the_arms_of_a_switch_on_an_enum`, generic body `modules/generics/com/example/gen`, library module `modules/generics/com/example/gen`, switch arm `matrix/values_text_literals`, `if let` `matrix/values_text_literals`, `defer` `matrix/values_text_literals`, closure `matrix/values_text_literals`, worker `matrix/values_text_literals`, `tests` block `anti-test/com/example/values` | none |
| pattern literal `re"..."` | module level `errors/pattern_malformed`, function `programs/eq_handles`, loop body `matrix/modules_pattern_literal_groups_over_lines_in_a_loop`, method `matrix/values_text_literals`, switch arm `matrix/values_text_literals`, `if let` `matrix/values_text_literals`, `defer` `matrix/values_text_literals`, catch handler `matrix/values_text_literals`, closure `matrix/values_text_literals`, worker `matrix/values_text_literals`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_text_literals`, library module `modules/values/com/example/values` | none |
| `true` and `false` | module level `matrix/values_as_other_kinds`, function `programs/args`, method `programs/eq_default`, loop body `programs/args`, `if let` `matrix/flow_and`, catch handler `programs/closures`, closure `std/map`, worker `matrix/threads_statements_of_a_worker`, generic body `modules/generic_hooks/com/example/row`, library module `modules/generic_hooks/com/example/row`, switch arm `matrix/values_literals`, `defer` `matrix/values_literals`, `tests` block `anti-test/com/example/values` | none |
| array literal `[a, b]` | module level `programs/const_data`, function `programs/alias_arrays`, method `matrix/classes_generics`, loop body `bench/ablate/mixed_work`, generic body `modules/generic_hooks/com/example/row`, library module `modules/generic_hooks/com/example/row`, switch arm `matrix/values_aggregates_arrays`, `if let` `matrix/values_aggregates_arrays`, `defer` `matrix/values_aggregates_arrays`, catch handler `matrix/values_aggregates_arrays`, closure `matrix/values_aggregates_arrays`, worker `matrix/values_aggregates_arrays`, `tests` block `anti-test/com/example/values` | none |
| array repeat `[v; n]` | module level `programs/index_hooks`, function `programs/structs`, method `matrix/classes_generics`, generic body `matrix/classes_generics`, library module `modules/iteration/com/example/bag`, loop body `matrix/values_aggregates_arrays`, switch arm `matrix/values_aggregates_arrays`, `if let` `matrix/values_aggregates_arrays`, `defer` `matrix/values_aggregates_arrays`, catch handler `matrix/values_aggregates_arrays`, closure `matrix/values_aggregates_arrays`, worker `matrix/values_aggregates_arrays`, `tests` block `anti-test/com/example/values` | none |
| slice literal | function `matrix/ownership_own_fields_in_contexts`, method `programs/generic_copies`, catch handler `std/fs`, generic body `programs/generic_copies`, library module `modules/generics/com/example/gen`, module level `matrix/values_slice_literal_at_module_level`, loop body `matrix/values_aggregates_arrays`, switch arm `matrix/values_aggregates_arrays`, `if let` `matrix/values_aggregates_arrays`, `defer` `matrix/values_aggregates_arrays`, closure `matrix/values_aggregates_arrays`, worker `matrix/values_aggregates_arrays`, `tests` block `anti-test/com/example/values` | none |
| struct literal | module level `programs/checked_once`, function `programs/alias_access`, method `programs/catch_exits`, loop body `programs/arith_facts`, switch arm `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, catch handler `programs/construct_args`, worker `matrix/values_aggregates_records_and_reads`, `tests` block `anti-test/com/example/values`, generic body `programs/eq_default`, library module `modules/access/com/example/ledger`, `defer` `matrix/values_aggregates_records_and_reads`, closure `matrix/values_aggregates_records_and_reads` | none |
| tuple `(a, b)` | module level `programs/for_patterns`, function `programs/alias_view_local`, method `programs/for_patterns`, loop body `matrix/errors_failing_function_gives_a_tuple_taken_apart`, catch handler `programs/generic_may_fail`, worker `matrix/values_aggregates_records_and_reads`, generic body `matrix/values_bindings_and_calls`, library module `modules/generics/com/example/gen`, switch arm `matrix/values_aggregates_records_and_reads`, `if let` `matrix/values_aggregates_records_and_reads`, `defer` `matrix/values_aggregates_records_and_reads`, closure `matrix/values_aggregates_records_and_reads`, `tests` block `anti-test/com/example/values` | none |
| tuple element `t.0` | function `programs/alias_view_local`, method `programs/index_hooks`, loop body `std/map_tuple`, closure `matrix/values_aggregates_records_and_reads`, worker `matrix/values_aggregates_records_and_reads`, module level `matrix/values_at_module_level`, switch arm `matrix/values_aggregates_records_and_reads`, `if let` `matrix/values_aggregates_records_and_reads`, `defer` `matrix/values_aggregates_records_and_reads`, catch handler `matrix/values_aggregates_records_and_reads`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_aggregates_records_and_reads`, library module `modules/values/com/example/values` | none |
| `let` | function `programs/alias_access`, method `matrix/classes_calls`, loop body `programs/arith_facts`, switch arm `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/nested_locals`, catch handler `matrix/classes_calls`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, `tests` block `programs/test_blocks`, generic body `matrix/classes_calls`, library module `modules/closures/com/example/walk`, `if let` `matrix/values_bindings_and_calls` | none |
| `let` with a type | function `programs/alias_bytes`, method `programs/none_operators`, loop body `programs/effects_edges`, generic body `dump/constraints`, library module `modules/classes/com/example/classes`, switch arm `matrix/values_bindings_and_calls`, `if let` `matrix/values_bindings_and_calls`, `defer` `matrix/values_bindings_and_calls`, catch handler `matrix/values_bindings_and_calls`, closure `matrix/values_bindings_and_calls`, worker `matrix/values_bindings_and_calls`, `tests` block `anti-test/com/example/values` | none |
| `let (a, b) = e` | function `matrix/errors_catch_on_a_call_in_parentheses`, loop body `matrix/errors_failing_function_gives_a_tuple_taken_apart`, worker `matrix/values_bindings_and_calls`, method `matrix/values_bindings_and_calls`, switch arm `matrix/values_bindings_and_calls`, `if let` `matrix/values_bindings_and_calls`, `defer` `matrix/values_bindings_and_calls`, catch handler `matrix/values_bindings_and_calls`, closure `matrix/values_bindings_and_calls`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_bindings_and_calls`, library module `modules/values/com/example/values` | none |
| `const` in a body | function `matrix/values_bindings_and_calls`, method `matrix/values_bindings_and_calls`, loop body `matrix/values_bindings_and_calls`, switch arm `matrix/values_bindings_and_calls`, `if let` `matrix/values_bindings_and_calls`, `defer` `matrix/values_bindings_and_calls`, catch handler `matrix/values_bindings_and_calls`, closure `matrix/values_bindings_and_calls`, worker `matrix/values_bindings_and_calls`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_bindings_and_calls`, library module `modules/values/com/example/values` | none |
| `=` | function `programs/alias_access`, method `programs/alias_class_pointers`, loop body `matrix/classes_generics`, switch arm `programs/alias_unions`, catch handler `programs/closures`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, generic body `matrix/classes_generics`, library module `modules/chain/com/example/animal`, `if let` `matrix/values_bits_and_assignments`, `defer` `matrix/values_bits_and_assignments`, `tests` block `anti-test/com/example/values` | none |
| compound assignment, `+=` to `>>=` | function `matrix/checks_escaping_local_passes_a_part_with_an_outer_reference`, method `programs/class_literal_defaults`, loop body `matrix/checks_escaping_local_passes_in_contexts`, switch arm `matrix/flow_switch`, `defer` `programs/closures`, catch handler `matrix/values_bits_and_assignments`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, generic body `programs/for_patterns`, library module `modules/access/com/example/ledger`, `if let` `matrix/values_bits_and_assignments`, `tests` block `anti-test/com/example/values` | none |
| wrapping assignment, `+%= -%= *%=` | function `programs/arith_facts`, loop body `programs/arith_facts`, method `matrix/values_bits_and_assignments`, switch arm `matrix/values_bits_and_assignments`, `if let` `matrix/values_bits_and_assignments`, `defer` `matrix/values_bits_and_assignments`, catch handler `matrix/values_bits_and_assignments`, closure `matrix/values_bits_and_assignments`, worker `matrix/values_bits_and_assignments`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_bits_and_assignments`, library module `modules/values/com/example/values` | none |
| arithmetic operator, `+ - * / %` | module level `programs/checker_context`, function `programs/alias_c_functions`, method `programs/alias_class_pointers`, loop body `programs/by_ends`, switch arm `programs/alias_unions`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/defer_stmt`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, generic body `matrix/classes_generics`, library module `modules/blocks/com/example/geo`, `tests` block `anti-test/com/example/values` | none |
| wrapping operator, `+% -% *%` | module level `programs/wrapping`, function `programs/arith_facts`, method `bench/objects`, loop body `programs/arith_facts`, switch arm `matrix/values_arithmetic`, `if let` `matrix/values_arithmetic`, `defer` `matrix/values_arithmetic`, catch handler `matrix/values_arithmetic`, closure `matrix/values_arithmetic`, worker `matrix/values_arithmetic`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_arithmetic`, library module `modules/values/com/example/values` | none |
| shift, `<< >>` | module level `matrix/values_types_and_constants`, function `programs/narrow_ops`, loop body `programs/llvm_division`, generic body `dump/generics_syntax`, method `matrix/values_bits_and_assignments`, switch arm `matrix/values_bits_and_assignments`, `if let` `matrix/values_bits_and_assignments`, `defer` `matrix/values_bits_and_assignments`, catch handler `matrix/values_bits_and_assignments`, closure `matrix/values_bits_and_assignments`, worker `matrix/values_bits_and_assignments`, `tests` block `anti-test/com/example/values`, library module `modules/values/com/example/values` | none |
| bitwise operator, `& \| ^ ~` | function `programs/compare_bits`, method `programs/union_name`, loop body `programs/scalar_ops`, module level `matrix/values_at_module_level`, switch arm `matrix/values_bits_and_assignments`, `if let` `matrix/values_bits_and_assignments`, `defer` `matrix/values_bits_and_assignments`, catch handler `matrix/values_bits_and_assignments`, closure `matrix/values_bits_and_assignments`, worker `matrix/values_bits_and_assignments`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_bits_and_assignments`, library module `modules/values/com/example/values` | none |
| comparison, `== != < <= > >=` | module level `programs/const_text_compare`, function `programs/alias_access`, method `matrix/classes_all_operators`, loop body `matrix/classes_conversions`, switch arm `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, `tests` block `programs/test_blocks`, generic body `matrix/classes_conversions`, library module `modules/access/com/example/ledger`, `if let` `matrix/values_bits_and_assignments`, `defer` `matrix/values_bits_and_assignments` | none |
| unary `-` and `!` | module level `matrix/types_bitfield_constants_at_the_ends`, function `programs/alias_bytes`, method `programs/eq_default`, loop body `programs/arith_facts`, catch handler `programs/closures`, closure `programs/generic_fn_args`, worker `matrix/values_arithmetic`, `tests` block `anti-test/com/example/greeting`, generic body `programs/generic_hooks`, library module `modules/generic_hooks/com/example/row`, switch arm `matrix/values_arithmetic`, `if let` `matrix/values_arithmetic`, `defer` `matrix/values_arithmetic` | none |
| `as` | module level `programs/eq_hash_agree`, function `programs/alias_access`, method `programs/array_local`, loop body `programs/arith_facts`, switch arm `programs/generic_copies`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, catch handler `programs/catch_exits`, closure `programs/effects_edges`, worker `matrix/values_arithmetic`, generic body `programs/generic_copies`, library module `modules/chain/com/example/animal`, `defer` `matrix/values_arithmetic`, `tests` block `anti-test/com/example/values` | none |
| index `e[i]` | function `programs/alias_arrays`, method `programs/for_patterns`, loop body `matrix/classes_identity`, closure `matrix/classes_generics`, worker `matrix/checks_unused_result_passes_in_contexts`, generic body `matrix/classes_generics`, library module `modules/generic_hooks/com/example/row`, module level `matrix/values_at_module_level`, switch arm `matrix/values_aggregates_records_and_reads`, `if let` `matrix/values_aggregates_records_and_reads`, `defer` `matrix/values_aggregates_records_and_reads`, catch handler `matrix/values_aggregates_records_and_reads`, `tests` block `anti-test/com/example/values` | none |
| slice `e[lo..hi]` | function `programs/alias_arrays`, method `matrix/values_slice_in_a_method`, loop body `std/fs`, closure `programs/closures`, module level `matrix/values_slice_at_module_level`, switch arm `matrix/values_aggregates_records_and_reads`, `if let` `matrix/values_aggregates_records_and_reads`, `defer` `matrix/values_aggregates_records_and_reads`, catch handler `matrix/values_aggregates_records_and_reads`, worker `matrix/values_aggregates_records_and_reads`, `tests` block `anti-test/com/example/values`, generic body `matrix/values_aggregates_records_and_reads`, library module `modules/values/com/example/values` | none |
| field `e.x` | module level `programs/alias_access`, function `programs/alias_access`, method `programs/alias_class_pointers`, loop body `programs/args`, switch arm `programs/alias_unions`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/may_fail`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/values`, generic body `programs/eq_default`, library module `modules/access/com/example/ledger` | none |
| call | function `programs/alias_access`, method `programs/array_local`, loop body `programs/args`, switch arm `programs/generic_copies`, `if let` `matrix/flow_and_values_in_an_arm_an_if_let_and_a_generic`, `defer` `programs/closures`, catch handler `programs/catch_exits`, closure `programs/closures`, worker `programs/closures`, `tests` block `programs/test_blocks`, generic body `matrix/classes_calls`, library module `modules/access/com/example/ledger`, module level `matrix/values_call_at_module_level` | none |
| `size_of` | module level `matrix/flow_range_as_two_comparisons`, function `programs/alias_view_passed`, method `programs/generic_copies`, generic body `programs/generic_copies`, library module `modules/generics/com/example/gen`, loop body `matrix/values_bindings_and_calls`, switch arm `matrix/values_bindings_and_calls`, `if let` `matrix/values_bindings_and_calls`, `defer` `matrix/values_bindings_and_calls`, catch handler `matrix/values_bindings_and_calls`, closure `matrix/values_bindings_and_calls`, worker `matrix/values_bindings_and_calls`, `tests` block `anti-test/com/example/values` | none |
| anonymous function `fn(x) { }` | module level `errors/closures`, function `programs/closures`, method `programs/closures`, loop body `programs/closures`, `defer` `programs/closures`, closure `programs/closures`, worker `matrix/values_bindings_and_calls`, generic body `programs/generic_copies`, library module `modules/generics/com/example/gen`, switch arm `matrix/values_bindings_and_calls`, `if let` `matrix/values_bindings_and_calls`, catch handler `matrix/values_bindings_and_calls`, `tests` block `anti-test/com/example/values` | none |

The kinds of values:

| Construct | Kinds held | Kinds open |
|---|---|---|
| integer literal | i8 `programs/alias_bytes`, i16 `programs/alias_integers`, i32 `programs/alias_c_functions`, int `programs/alias_access`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/alias_c_functions`, byte `programs/alias_bytes`, i64 `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, f32 `matrix/values_int_literal_as_f32`, f64 `matrix/values_int_literal_as_f64`, char `matrix/values_int_literal_as_char` | none |
| float literal | f32 `matrix/values_kinds_in_places`, i8 `matrix/values_float_literal_as_i8`, i16 `matrix/values_float_literal_as_i16`, i32 `matrix/values_float_literal_as_i32`, i64 `matrix/values_float_literal_as_i64`, int `matrix/values_float_literal_as_int`, u8 `matrix/values_float_literal_as_u8`, u16 `matrix/values_float_literal_as_u16`, u32 `matrix/values_float_literal_as_u32`, u64 `matrix/values_float_literal_as_u64`, byte `matrix/values_float_literal_as_byte`, f64 `matrix/values_float_kinds`, char `matrix/values_float_literal_as_char` | none |
| character literal | char `programs/alias_integers`, byte `matrix/values_char_literal_as_byte`, i8 `matrix/values_char_literal_as_i8`, i16 `matrix/values_char_literal_as_i16`, i32 `matrix/values_char_literal_as_i32`, i64 `matrix/values_char_literal_as_i64`, int `matrix/values_char_literal_as_int`, u8 `matrix/values_char_literal_as_u8`, u16 `matrix/values_char_literal_as_u16`, u32 `matrix/values_char_literal_as_u32`, u64 `matrix/values_char_literal_as_u64` | none |
| array literal `[a, b]` | i32 `programs/alias_c_functions`, int `programs/alias_arrays`, u64 `matrix/values_kinds_in_literals`, byte `programs/hash_builtin`, f32 `matrix/values_kinds_in_literals`, bool `matrix/types_arrays`, str `programs/eq_arrays`, fixed array `programs/alias_arrays`, pointer `programs/object_model`, optional value `matrix/types_arrays`, tuple `programs/for_patterns`, struct `matrix/threads_statements_of_a_worker`, enum `matrix/values_kinds_in_literals`, class `programs/array_local`, generic parameter `modules/generic_hooks/com/example/row`, i8 `matrix/values_kinds_in_literals`, i16 `matrix/values_kinds_in_literals`, i64 `matrix/values_kinds_in_literals`, u8 `matrix/values_kinds_in_literals`, u16 `matrix/values_kinds_in_literals`, u32 `matrix/values_kinds_in_literals`, uint `matrix/values_kinds_in_literals`, f64 `matrix/values_kinds_in_literals`, char `matrix/values_kinds_in_literals`, slice `matrix/values_kinds_in_literals`, nullable pointer `matrix/values_kinds_in_literals`, may-fail function value `matrix/values_kinds_in_literals`, function value `matrix/values_kinds_in_literals`, packed struct `matrix/values_kinds_in_literals`, union `matrix/values_kinds_in_literals`, interface `matrix/values_kinds_in_literals` | none |
| array repeat `[v; n]` | i16 `programs/structs`, int `programs/structs`, byte `matrix/values_kinds_in_literals`, bool `matrix/values_kinds_in_literals`, fixed array `programs/structs`, class `matrix/values_array_repeat_of_a_class`, generic parameter `matrix/classes_generics`, i8 `matrix/values_kinds_in_literals`, i32 `matrix/values_kinds_in_literals`, i64 `matrix/values_kinds_in_literals`, u8 `matrix/values_kinds_in_literals`, u16 `matrix/values_kinds_in_literals`, u32 `matrix/values_kinds_in_literals`, u64 `matrix/values_kinds_in_literals`, uint `matrix/values_kinds_in_literals`, f32 `matrix/values_kinds_in_literals`, f64 `matrix/values_kinds_in_literals`, char `matrix/values_kinds_in_literals`, str `matrix/values_kinds_in_literals`, slice `matrix/values_kinds_in_literals`, pointer `matrix/values_kinds_in_literals`, nullable pointer `matrix/values_kinds_in_literals`, optional value `matrix/values_kinds_in_literals`, may-fail function value `matrix/values_kinds_in_literals`, function value `matrix/values_kinds_in_literals`, tuple `matrix/values_kinds_in_literals`, struct `matrix/values_kinds_in_literals`, packed struct `matrix/values_kinds_in_literals`, union `matrix/values_kinds_in_literals`, enum `matrix/values_kinds_in_literals`, interface `matrix/values_kinds_in_literals` | none |
| slice literal | slice `matrix/types_forms`, i8 `matrix/values_kinds_in_literals`, i16 `matrix/values_kinds_in_literals`, i32 `matrix/values_kinds_in_literals`, i64 `matrix/values_kinds_in_literals`, int `matrix/values_kinds_in_literals`, u8 `matrix/values_kinds_in_literals`, u16 `matrix/values_kinds_in_literals`, u32 `matrix/values_kinds_in_literals`, u64 `matrix/values_kinds_in_literals`, uint `matrix/values_kinds_in_literals`, byte `matrix/values_kinds_in_literals`, f32 `matrix/values_kinds_in_literals`, f64 `matrix/values_kinds_in_literals`, bool `matrix/values_kinds_in_literals`, char `matrix/values_kinds_in_literals`, str `matrix/values_kinds_in_literals`, fixed array `matrix/values_kinds_in_literals`, pointer `matrix/values_kinds_in_literals`, nullable pointer `matrix/values_kinds_in_literals`, optional value `matrix/values_kinds_in_literals`, may-fail function value `matrix/values_kinds_in_literals`, function value `matrix/values_kinds_in_literals`, tuple `matrix/values_kinds_in_literals`, struct `matrix/values_kinds_in_literals`, packed struct `matrix/values_kinds_in_literals`, union `matrix/values_kinds_in_literals`, enum `matrix/values_kinds_in_literals`, class `matrix/values_kinds_in_literals`, interface `matrix/values_kinds_in_literals`, generic parameter `matrix/values_kinds_in_literals` | none |
| struct literal | struct `programs/bitfields`, union `clib/com/example/geo`, class `programs/alias_class_pointers`, packed struct `matrix/values_kinds_in_places`, generic parameter `matrix/values_kinds_in_places` | none |
| tuple element `t.0` | i32 `clib/com/example/names`, int `matrix/classes_generic_kinds`, str `matrix/types_arrays`, pointer `programs/alias_view_local`, function value `clib/com/example/names`, tuple `programs/alias_view_local`, struct `clib/com/example/names`, i8 `matrix/values_kinds_in_literals`, i16 `matrix/values_kinds_in_literals`, i64 `matrix/values_kinds_in_literals`, u8 `matrix/values_kinds_in_literals`, u16 `matrix/values_kinds_in_literals`, u32 `matrix/values_kinds_in_literals`, u64 `matrix/values_kinds_in_literals`, uint `matrix/values_kinds_in_literals`, byte `matrix/values_kinds_in_literals`, f32 `matrix/values_kinds_in_literals`, f64 `matrix/values_kinds_in_literals`, bool `matrix/values_kinds_in_literals`, char `matrix/values_kinds_in_literals`, slice `matrix/values_kinds_in_literals`, fixed array `matrix/values_kinds_in_literals`, nullable pointer `matrix/values_kinds_in_literals`, optional value `matrix/values_kinds_in_literals`, may-fail function value `matrix/values_kinds_in_literals`, packed struct `matrix/values_kinds_in_literals`, union `matrix/values_kinds_in_literals`, enum `matrix/values_kinds_in_literals`, interface `matrix/values_kinds_in_literals`, generic parameter `matrix/values_kinds_in_literals` | none |
| `let` | i8 `programs/arith_facts`, i16 `programs/atomic_widths`, i32 `programs/alias_same`, int `programs/alias_pointers`, u16 `programs/hash_builtin`, u32 `matrix/values_kinds_in_places`, u64 `matrix/values_kinds_in_places`, byte `programs/arith_facts`, f32 `programs/effects_edges`, bool `programs/atomic_widths`, char `matrix/values_kinds_in_places`, str `programs/alias_pointers`, slice `programs/alias_view_local`, fixed array `programs/alias_pointers`, pointer `programs/alias_access`, nullable pointer `programs/alias_integers`, optional value `programs/argument_order`, may-fail function value `programs/handler_yields_none`, function value `programs/alias_pointers`, tuple `programs/alias_view_local`, struct `programs/bitfields`, enum `matrix/values_kinds_in_places`, class `matrix/classes_calls`, generic parameter `programs/generic_copies`, i64 `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, f64 `matrix/values_kinds_in_places`, packed struct `matrix/values_kinds_in_places`, union `matrix/values_kinds_in_places`, interface `matrix/values_kinds_in_places` | none |
| `const` in a body | i8 `matrix/values_kinds_in_places`, i16 `matrix/values_kinds_in_places`, i32 `matrix/values_kinds_in_places`, i64 `matrix/values_kinds_in_places`, int `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, u16 `matrix/values_kinds_in_places`, u32 `matrix/values_kinds_in_places`, u64 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, byte `matrix/values_kinds_in_places`, f32 `matrix/values_kinds_in_places`, f64 `matrix/values_kinds_in_places`, bool `matrix/values_kinds_in_places`, char `matrix/values_kinds_in_places`, str `matrix/values_kinds_in_places`, slice `matrix/values_const_slice`, fixed array `matrix/values_kinds_in_places`, pointer `matrix/values_const_pointer`, nullable pointer `matrix/values_kinds_in_places`, optional value `matrix/values_const_optional` T012, may-fail function value `matrix/values_const_may_fail_fn` T014, function value `matrix/values_const_fn` T014, tuple `matrix/values_kinds_in_places`, struct `matrix/values_kinds_in_places`, packed struct `matrix/values_kinds_in_places`, union `matrix/values_const_union`, enum `matrix/values_kinds_in_places`, class `matrix/values_const_class`, interface `matrix/values_const_interface`, generic parameter `matrix/values_const_generic` | lent value: `lent` stands before the result of `operator fn value` alone, so no constant is lent |
| `=` | i8 `programs/alias_bytes`, i16 `programs/alias_integers`, i32 `programs/alias_c_functions`, int `programs/alias_access`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/alias_integers`, byte `programs/alias_bytes`, f32 `matrix/values_kinds_in_places`, bool `programs/arith_facts`, char `programs/alias_integers`, str `programs/catch_exits`, slice `programs/generic_copies`, fixed array `matrix/types_arrays`, pointer `programs/alias_pointers`, nullable pointer `programs/alias_pointers`, optional value `matrix/types_arrays`, function value `programs/alias_pointers`, tuple `matrix/types_arrays`, struct `programs/walk_generic`, enum `programs/alias_integers`, generic parameter `matrix/classes_generics`, i64 `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, f64 `matrix/values_kinds_in_places`, may-fail function value `matrix/values_kinds_in_places`, packed struct `matrix/values_kinds_in_places`, union `matrix/values_kinds_in_places`, interface `matrix/values_kinds_in_places` | none |
| `+=` | i32 `clib/com/example/failing`, int `programs/generic_copies`, u32 `programs/bitfields`, u64 `clib/com/example/shapes`, byte `matrix/values_compound_kinds`, f32 `matrix/values_float_kinds`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, f64 `matrix/values_float_kinds` | none |
| `-=` | int `programs/walk_forms`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds`, f32 `matrix/values_float_kinds`, f64 `matrix/values_float_kinds` | none |
| `*=` | int `programs/for_patterns`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds`, f32 `matrix/values_float_kinds`, f64 `matrix/values_float_kinds` | none |
| `/=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds`, f32 `matrix/values_float_kinds`, f64 `matrix/values_float_kinds` | none |
| `%=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `&=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `\|=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `^=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `<<=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `>>=` | i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, int `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `+%=` | int `programs/arith_facts`, byte `programs/compound_wrapping`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds` | none |
| `-%=` | int `programs/compound_wrapping`, byte `programs/compound_wrapping`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i32 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds` | none |
| `*%=` | i32 `programs/compound_wrapping`, int `programs/compound_wrapping`, i8 `matrix/values_compound_kinds`, i16 `matrix/values_compound_kinds`, i64 `matrix/values_compound_kinds`, u8 `matrix/values_compound_kinds`, u16 `matrix/values_compound_kinds`, u32 `matrix/values_compound_kinds`, u64 `matrix/values_compound_kinds`, uint `matrix/values_compound_kinds`, byte `matrix/values_compound_kinds` | none |
| `+` | i8 `matrix/values_arith_kinds`, i16 `matrix/values_arith_kinds`, i32 `programs/alias_c_functions`, int `programs/alias_class_pointers`, u16 `matrix/values_arith_kinds`, u32 `programs/alias_view_passed`, u64 `matrix/values_arith_kinds`, byte `programs/effects_edges`, f32 `programs/classes`, pointer `programs/alias_c_functions`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds`, f64 `matrix/values_float_kinds`, str `matrix/values_add_on_str` | none |
| `-` | i8 `programs/bitfields`, i16 `matrix/values_arith_kinds`, i32 `programs/llvm_division`, int `programs/arith_facts`, u64 `matrix/values_arith_kinds`, byte `matrix/values_arith_kinds`, f32 `programs/float_math`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, u16 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds`, f64 `matrix/values_float_kinds` | none |
| `+%` | i8 `programs/scalar_ops`, i16 `programs/scalar_ops`, int `programs/arith_facts`, u16 `programs/scalar_ops`, byte `programs/wrapping`, i32 `matrix/values_arith_kinds`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, u64 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds` | none |
| `-%` | i8 `programs/wrapping`, i32 `programs/scalar_ops`, int `programs/wrapping`, u64 `programs/scalar_ops`, byte `programs/wrapping`, i16 `matrix/values_arith_kinds`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, u16 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds` | none |
| `*` | i8 `matrix/values_arith_kinds`, i16 `matrix/values_arith_kinds`, i32 `programs/alias_c_functions`, int `programs/alias_unions`, u16 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, u64 `matrix/values_arith_kinds`, byte `matrix/values_arith_kinds`, f32 `programs/classes`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds`, f64 `matrix/values_float_kinds` | none |
| `/` | i8 `programs/scalar_ops`, i16 `programs/narrow_ops`, i32 `programs/llvm_division`, int `programs/closures`, u16 `programs/scalar_ops`, u32 `programs/narrow_ops`, u64 `programs/llvm_division`, byte `programs/llvm_division`, f32 `programs/format_strings`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds`, f64 `matrix/values_float_kinds` | none |
| `%` | i8 `programs/scalar_ops`, i16 `programs/narrow_ops`, i32 `programs/llvm_division`, int `programs/closures`, u64 `programs/llvm_division`, byte `programs/scalar_ops`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, u16 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds` | none |
| `*%` | i8 `programs/scalar_ops`, i32 `programs/wrapping`, int `programs/wrapping`, u16 `programs/wrapping`, i16 `matrix/values_arith_kinds`, i64 `matrix/values_arith_kinds`, u8 `matrix/values_arith_kinds`, u32 `matrix/values_arith_kinds`, u64 `matrix/values_arith_kinds`, uint `matrix/values_arith_kinds`, byte `matrix/values_arith_kinds` | none |
| `<<` | i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i32 `programs/llvm_division`, int `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds` | none |
| `>>` | i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i32 `matrix/values_bits_kinds`, int `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds` | none |
| binary `&` | i32 `programs/compare_bits`, int `programs/narrow_ops`, u32 `programs/utf8`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, bool `matrix/values_and_on_bool`, enum `matrix/values_and_on_enum` | none |
| binary `\|` | i32 `programs/compare_bits`, int `programs/narrow_ops`, u32 `programs/union_name`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, bool `matrix/values_or_on_bool`, enum `matrix/values_or_on_enum` | none |
| binary `^` | i16 `programs/narrow_ops`, i32 `programs/compare_bits`, int `programs/narrow_ops`, u64 `matrix/values_bits_kinds`, i8 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, bool `matrix/values_xor_on_bool`, enum `matrix/values_xor_on_enum` | none |
| `==` | i32 `programs/twice`, int `programs/arith_facts`, u32 `programs/eq_hash_agree`, u64 `programs/effects_edges`, byte `programs/strings`, f32 `dump/constraints`, bool `programs/alias_pointers`, char `programs/hash_generic`, str `programs/const_text_compare`, pointer `programs/alias_pointers`, nullable pointer `programs/alias_pointers`, optional value `matrix/ownership_alloc_and_free_kinds`, tuple `programs/eq_hash_agree`, struct `modules/hashing/com/example/keys`, enum `matrix/modules_doc_comments`, class `matrix/classes_identity`, fixed array `programs/eq_arrays`, function value `programs/callbacks`, generic parameter `programs/eq_arrays`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, f64 `matrix/values_float_kinds`, slice `matrix/values_equal_on_slice` | none |
| `!=` | i8 `programs/llvm_division`, i16 `programs/scalar_ops`, i32 `programs/compare_bits`, int `programs/closures`, u16 `programs/scalar_ops`, u32 `programs/scalar_ops`, u64 `programs/llvm_division`, byte `programs/args`, f32 `programs/construct_args`, bool `programs/alias_access`, char `matrix/values_other_operators`, str `programs/const_text_compare`, pointer `matrix/classes_conversions`, nullable pointer `programs/alias_access`, optional value `programs/argument_order`, tuple `programs/eq_parts`, enum `matrix/values_other_operators`, class `std/collection_fields`, fixed array `programs/eq_arrays`, generic parameter `modules/generic_hooks/com/example/row`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, f64 `matrix/values_float_kinds`, struct `matrix/values_other_operators`, slice `matrix/values_not_equal_on_slice`, function value `matrix/values_other_operators` | none |
| `<` | i16 `programs/narrow_ops`, i32 `programs/alias_c_functions`, int `matrix/classes_all_operators`, u32 `programs/utf8`, u64 `programs/scalar_ops`, byte `programs/narrow_ops`, f32 `programs/construct_args`, str `programs/const_text_compare`, generic parameter `programs/generic_copies`, i8 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, f64 `matrix/values_float_kinds`, char `matrix/values_other_operators`, pointer `matrix/values_less_on_pointer`, struct `matrix/values_less_on_struct`, class `matrix/values_less_on_class` | none |
| `<=` | i32 `matrix/values_bits_kinds`, int `programs/effects_edges`, u64 `programs/scalar_ops`, f32 `programs/construct_args`, str `programs/str_hooks`, generic parameter `dump/constraints`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds`, f64 `matrix/values_float_kinds`, char `matrix/values_other_operators`, pointer `matrix/values_less_equal_on_pointer`, struct `matrix/values_less_equal_on_struct`, class `matrix/values_less_equal_on_class` | none |
| `>` | i32 `programs/alias_c_functions`, int `programs/arith_facts`, u32 `programs/out_place_forms`, u64 `programs/scalar_ops`, byte `programs/scalar_ops`, f32 `programs/object_model`, str `programs/const_text_compare`, generic parameter `dump/constraints`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, f64 `matrix/values_float_kinds`, char `matrix/values_other_operators`, pointer `matrix/values_greater_on_pointer`, struct `matrix/values_greater_on_struct`, class `matrix/values_greater_on_class` | none |
| `>=` | i16 `programs/narrow_ops`, i32 `clib/com/example/failing`, int `programs/fn_may_fail`, byte `matrix/classes_hooks_make_a_case_blind_key`, str `programs/str_hooks`, generic parameter `dump/constraints`, i8 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, f32 `matrix/values_float_kinds`, f64 `matrix/values_float_kinds`, char `matrix/values_other_operators`, pointer `matrix/values_greater_equal_on_pointer`, struct `matrix/values_greater_equal_on_struct`, class `matrix/values_greater_equal_on_class` | none |
| unary `-` | i8 `programs/alias_bytes`, i16 `programs/alias_integers`, i32 `programs/alias_c_functions`, int `programs/alias_integers`, f32 `programs/construct_args`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_negate_u8`, u16 `matrix/values_negate_u16`, u32 `matrix/values_negate_u32`, u64 `matrix/values_negate_u64`, byte `matrix/values_negate_byte`, f64 `matrix/values_float_kinds` | none |
| unary `!` | bool `programs/compare_bits` | none |
| unary `~` | int `programs/compare_bits`, i8 `matrix/values_bits_kinds`, i16 `matrix/values_bits_kinds`, i32 `matrix/values_bits_kinds`, i64 `matrix/values_bits_kinds`, u8 `matrix/values_bits_kinds`, u16 `matrix/values_bits_kinds`, u32 `matrix/values_bits_kinds`, u64 `matrix/values_bits_kinds`, uint `matrix/values_bits_kinds`, byte `matrix/values_bits_kinds` | none |
| `as` | i8 `programs/arith_facts`, i16 `programs/alias_integers`, i32 `programs/alias_integers`, int `matrix/classes_calls`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/by_unsigned`, byte `programs/arith_facts`, f32 `programs/classes`, bool `programs/alias_pointers`, char `programs/alias_integers`, pointer `programs/alias_access`, nullable pointer `programs/alias_c_functions`, enum `programs/alias_integers`, i64 `matrix/values_conversion_kinds`, u8 `matrix/values_conversion_kinds`, uint `matrix/values_conversion_kinds`, f64 `matrix/values_conversion_kinds`, str `matrix/values_as_from_str`, slice `matrix/values_as_from_slice` | none |
| index `e[i]` | i16 `programs/structs`, i32 `programs/alias_c_functions`, int `programs/alias_arrays`, u16 `dump/tbaa`, u64 `programs/alias_integers`, byte `programs/alias_bytes`, f32 `matrix/values_kinds_in_literals`, bool `matrix/types_arrays`, str `programs/args`, slice `programs/alias_arrays`, fixed array `programs/alias_arrays`, pointer `programs/alias_integers`, nullable pointer `matrix/ownership_alloc_and_delete_kinds`, optional value `matrix/types_arrays`, tuple `matrix/types_arrays`, struct `programs/eq_hash_agree`, enum `matrix/values_alloc_of_many_defaults`, class `programs/array_local`, generic parameter `matrix/classes_generics`, i8 `matrix/values_kinds_in_literals`, i64 `matrix/values_kinds_in_literals`, u8 `matrix/values_kinds_in_literals`, u32 `matrix/values_kinds_in_literals`, uint `matrix/values_kinds_in_literals`, f64 `matrix/values_kinds_in_literals`, char `matrix/values_kinds_in_literals`, may-fail function value `matrix/values_kinds_in_literals`, function value `matrix/values_kinds_in_literals`, packed struct `matrix/values_kinds_in_literals`, union `matrix/values_kinds_in_literals`, interface `matrix/values_kinds_in_literals` | none |
| slice `e[lo..hi]` | slice `programs/alias_arrays` | none |
| field `e.x` | i8 `programs/alias_bytes`, i16 `programs/atomic_widths`, i32 `programs/alias_view_passed`, int `programs/alias_access`, u16 `programs/bitfields`, u32 `programs/bitfields`, u64 `programs/atomic_widths`, byte `programs/alias_bytes`, f32 `matrix/values_kinds_in_places`, bool `programs/arith_facts`, char `programs/hash_builtin`, str `programs/alias_access`, slice `programs/alias_pointers`, fixed array `programs/alias_arrays`, pointer `programs/alias_access`, nullable pointer `programs/alias_access`, optional value `programs/hash_builtin`, lent value `programs/for_patterns`, may-fail function value `programs/fn_may_fail`, function value `programs/alias_pointers`, tuple `programs/eq_hash_agree`, struct `programs/bitfields`, union `matrix/values_const_union`, enum `programs/alias_integers`, class `programs/alias_class_pointers`, interface `programs/inherits_header`, generic parameter `programs/eq_default`, i64 `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, f64 `matrix/values_kinds_in_places`, packed struct `matrix/values_kinds_in_places` | none |
| call | i8 `programs/by_ends`, i16 `programs/alias_integers`, i32 `programs/alias_access`, int `programs/alias_access`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/alias_c_functions`, byte `programs/by_ends`, f32 `programs/classes`, bool `programs/alias_pointers`, char `programs/hash_generic`, str `programs/args`, slice `programs/alias_arrays`, fixed array `matrix/types_arrays`, pointer `programs/alias_access`, nullable pointer `programs/alias_access`, optional value `programs/argument_order`, may-fail function value `programs/catch_exits`, function value `programs/alias_access`, tuple `matrix/errors_failing_function_gives_a_tuple_taken_apart`, struct `programs/arith_facts`, enum `programs/arith_facts`, generic parameter `programs/generic_copies`, i64 `matrix/values_kinds_in_places`, u8 `matrix/values_kinds_in_places`, uint `matrix/values_kinds_in_places`, f64 `matrix/values_kinds_in_places`, packed struct `matrix/values_kinds_in_places`, union `matrix/values_kinds_in_places`, interface `matrix/values_kinds_in_places` | none |
| anonymous function `fn(x) { }` | function value `programs/closures`, may-fail function value `programs/closures` | none |

The step `values` of the test run filled both tables on 2026-10-12. How to
read a cell it wrote:

- `matrix/values_literals`, `matrix/values_text_literals`,
  `matrix/values_arithmetic`, `matrix/values_bits_and_assignments`,
  `matrix/values_aggregates_arrays`,
  `matrix/values_aggregates_records_and_reads` and
  `matrix/values_bindings_and_calls` hold the constructs in every place
  their rows name them for. A function
  `<place>_<construct>` holds one construct in one place, and a line of
  output starts with the construct and the place. Seven programs hold
  the forty rows, since Q9 of "Answers of 2026-10-24" split the
  aggregates in two. Every program is an executable the suite builds three times,
  and macOS checks each new one in turn. "Repository layout" in
  `docs/decisions.md` keeps a suite under its limit by shared builds. One
  program for all the rows would compile for minutes: antic 0.2.0 writes
  the LLVM text of 150 such functions in 21 s and of 72 in 2.4 s.
- `anti-test/com/example/values` is the module of the test
  `anti_test_values`, and `modules/values/com/example/values` the library
  of the test `modules_values`. They hold the `tests` block and the
  library module, as the two tests of the flow area do.
- `matrix/values_at_module_level` holds each construct that a constant
  takes. A slice, a slice literal and a call are no constant
  expressions, and each cell names its refusal.
- `matrix/values_arith_kinds`, `matrix/values_bits_kinds` and
  `matrix/values_compound_kinds` hold the operators on every integer type.
  A line names the operator, the type and the operands. It holds the value
  the checker folds in a constant and the value the program computes from
  operands it cannot know before it runs. `checked` stands where a dev
  build stops the case at run time, and `none` where the checker refuses
  the constant. R029 of "Rules of 2026-10-13" refuses a constant `+`, `-` or
  `*` that leaves the range of its type, so those lines hold `none`.
- `matrix/values_float_kinds` and `matrix/values_conversion_kinds` hold
  the floats and `as` between the numbers in the same form.
- `matrix/values_kinds_in_literals` and `matrix/values_kinds_in_places`
  hold each kind of value in an array literal, an array repeat, a slice
  literal and a tuple, and in a `let`, a `const`, an assignment, a field
  and a call. A function `<construct>_on_<kind>` holds one pair. The array
  literal holds the index of each kind as well, and the field the struct
  literal.
- `matrix/values_other_operators` holds the comparisons on the kinds that
  are no numbers.
- `matrix/values_kind_pairs` holds a value of a type parameter, an
  optional value and a failing call.
- A cell that the rules refuse names a refusal, a source with an `.err`
  file of one message.
- An id after a source, as `T012`, names the finding of
  `docs/audit/tests-findings.md` that the test shows.

The expected output of a generated program comes from a model of the rule
in the generator, never from a run. `i64` and `int` are one type, as are
`u8` and `byte`, and each spelling has its lines.
`c_int` and the other names of C of v1 are `c.int` and its like since
`L-12` and `P-9`. The row of the character literal named `byte` twice, so the kinds of the
area count one less than before.

The tests of the step beside the cells, where two rules of the checker or
of lowering meet:

| Test | What it holds | Finding |
|---|---|---|
| `values_float_kinds` | `+ - * /`, unary `-` and the comparisons on `f32` and `f64` with a NaN, the infinities and both zeros, folded and computed, and the rounding of an `f64` to an `f32` | |
| `values_conversion_kinds` | a float to every integer type, an integer to a float with its rounding, and every pair of integer types | |
| `values_constant_as_past_u8`, `values_constant_as_below_zero_to_u32`, `values_constant_as_past_i8_from_u8`, `values_constant_as_below_i16`, `values_constant_as_at_the_ends` | R026 of "Rules of 2026-10-13": `as` of a constant that the target type cannot hold is refused, and the least and the largest value of each type convert | |
| `values_constant_sum_past_its_type`, `values_constant_difference_below_zero_of_u8`, `values_constant_product_past_i8`, `values_constant_arithmetic_at_the_ends` | R029: a constant `+`, `-` or `*` that leaves the range of its type is refused, in an unsigned constant as well, and the wrapping operators leave it | |
| `values_constant_minus_of_the_least`, `values_constant_least_remainder_by_minus_one` | R031: unary `-` of a constant that is the least value, and its remainder by -1, are refused | |
| `values_constant_shift_left_by_negative` | R032: a constant shift by a count below zero is refused | |
| `values_index_below_zero`, `values_index_of_a_constant_below_zero`, `values_index_below_zero_through_a_pointer`, `types_array_field_index_below_zero`, `types_array_of_size_of_length_index_below_zero` | R030: a constant index below zero on a fixed array is refused, on a local, with a named constant, through a pointer, on a field and on an array whose length the target decides | |
| `values_const_len_of_str` | R033: `.len` of a constant `str` is a constant expression, as a value and as the length of an array | |
| `types_length_with_a_size_negated_twice` | R046: the length `-(-size_of(H))` prints with the parentheses of its unary minus | |
| `classes_field_length_from_size_of` | R043: a field of a class takes a length computed from `size_of`, and a literal names the field | |
| `classes_default_of_a_length_from_size_of` | R043: the default of a field of a class over a length computed from `size_of`, as a repeated number, a repeated array, an array of repeated arrays, a repeated struct and a struct that holds one. `modules_default_lengths` of `tests/modules/` holds it for a class of a library | |
| `classes_default_repeats_over_the_size_of_a_type_parameter` | R045: a default `[v; size_of(T)]` over the type parameter of the class, in two copies, with the size as the value and nested both ways. `modules_generic_defaults` of `tests/modules/` holds it for a generic class of a library | |
| `classes_default_indexes_a_repeated_array_of_a_size_of_length` | an element of a repeated array of a length from `size_of` is no constant expression, so the default that reads one is refused | |
| `classes_default_names_the_size_of_a_type_parameter` | the default of a field that names the size of the type parameter of its class, in two copies | |
| `classes_default_is_a_copy_of_the_parameter` | the default of a field of a generic class that is a literal of another generic with the parameter as its argument | T126 |
| `check_overflow_divide_least`, `check_overflow_remainder_least_i8`, `check_overflow_divide_least_compound`, `check_overflow_negate_least`, `check_overflow_negate_least_i8` of `tests/traps/` | R031: the least value divided by -1, its remainder and unary `-` of it stop a dev build | |
| `values_constant_surrogate_as_char`, `values_constant_past_the_last_char`, `values_constant_as_char_at_the_ends` | R027: a constant conversion to `char` of a surrogate or of a value past `0x10FFFF` is refused, and the values beside them convert | |
| `values_fold_least_int_from_float` | the least `int` as a float converts to `int` in a constant | T009 |
| `values_fold_int_to_f32` | an `int` that needs one rounding to an `f32` and gets two in a constant | T008 |
| `values_as_other_kinds` | `as` on a `bool`, a `char` and an enum | |
| `values_as_negative_enum` | a negative value of an enum converted to a wider integer and to a float | T011 |
| `values_as_enum_in_constant` | a number converted to an enum in a constant | T010 |
| `values_const_optional`, `values_const_optional_in_struct` | a constant of an optional type, alone and as a part | T012 |
| `values_array_repeat_widens` | `[v; n]` where the element is a `?T` or a pointer to an interface | T013 |
| `values_const_fn`, `values_const_may_fail_fn` | the refusal of a function in a constant | T014 |
| `values_class_constant`, `values_class_constant_as_default` | a constant of a class in a constant expression and as the default of a field | T018, T019 |
| `values_types_and_constants` | tuples as values, constants that name constants and what a narrow type folds to, each place a literal takes its type from, and `size_of` of each form of type | |
| `values_text_kinds` | the literals of text and bytes, and `f"..."` on each kind it writes | |
| `values_format_value`, `values_format_across_a_library_file` | a `Format` as a parameter: written, written twice, written later, passed on, made of a `str`, made in a library file and in a generic, and that a print allocates nothing | |
| `values_format_texts` | the text of every type, width, precision and kind in an `f"..."`, with NaN, the infinities and characters of more than one byte | |
| `values_format_as_a_result` and the seventeen beside it | the places where a `Format` cannot stand and the values it does not write | |
| `values_other_operators` | the comparisons on the kinds that are no numbers, with `>`, `<=` and `>=` from an `operator fn lt` | |
| `values_kind_pairs` | a value of a type parameter in the constructs that take one, the operators on a proved optional, and two failing calls whose values one operator takes | |
| `values_optional_unchecked` | an operator on an optional no test has proved | |
| `values_literal_above_<type>`, `values_literal_below_<type>` | an integer literal past a limit of its type | |
| `values_const_divides_by_zero` and the other `values_const_<error>` refusals | the errors of a constant expression, with the operation and the values in the message | |

The dev-mode checks stand in `tests/traps/`, since a program that a dev
build stops has another output than its release build. `check_<name>` runs
each in a build that keeps the check and in one that drops it:
`overflow_add_i8`, `overflow_sub_i16`, `overflow_mul_i8`,
`overflow_compound`, `overflow_generic`, `narrow_unsigned`, `narrow_u64`,
`narrow_to_byte`, `divide_byte`, `remainder_i8`, `divide_compound`,
`shift_wide_byte`, `shift_right_wide_i16`, `shift_compound` and
`slice_range`. The cases with a defined result and no check run in the
matrix: the least value divided by -1, unary `-` of the least value
and an unsigned `+` past its limit.

The triples among them, each a rule that reads three things at once:

- An operator, a width below that of a register and the dev-mode check:
  `check_overflow_add_i8`, `check_overflow_mul_i8` and
  `check_shift_wide_byte`.
- An operator, a copy of a generic function and the dev-mode check:
  `check_overflow_generic`.
- A literal, an optional type and the width of its value: the line
  `optional` of `values_types_and_constants`.
- A compound assignment, a narrowed optional and a narrow type: the part
  `optional` of `values_kind_pairs`.
- A conversion, a constant and the width of the float:
  `values_fold_int_to_f32`.
- An enum, a signed underlying type and a conversion:
  `values_as_negative_enum`.
- An array repeat, the element type of its context and a value that
  widens: `values_array_repeat_widens`.
- A constant, a class and the length of an array: `values_class_constant`.
- A failing call and a second one after it: the part
  `may_fail` of `values_kind_pairs`.

An integer literal above the greatest `u64` does not lex. `fmt_canonical`
keeps a source that does not lex out of `tests/matrix/`, so that literal
has no test here.

### Types

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| named or built-in type | `let` `programs/alias_bytes`, parameter `programs/alias_access`, result `programs/alias_access`, field `programs/alias_access`, `as` `programs/alias_access`, `alloc` `programs/alias_integers`, `size_of` `programs/alias_view_passed`, `const` `matrix/classes_generic_classes`, slice literal `matrix/ownership_own_fields_in_contexts`, call `programs/generic_copies`, library module `modules/access/com/example/ledger`, base of an enum `programs/alias_integers`, literal `programs/eq_default`, `inherits` `programs/generic_copies`, constraint `std/collection_list` | none |
| `*T` | `let` `programs/class_downcast`, parameter `programs/alias_access`, result `programs/alias_access`, field `programs/alias_pointers`, `as` `programs/alias_access`, `alloc` `programs/generic_copies`, slice literal `programs/generic_copies`, call `std/collection`, library module `modules/access/com/example/ledger`, literal `programs/generic_copies`, `size_of` `matrix/types_forms`, `const` `matrix/types_const_of_a_pointer` | none |
| `?*T` | `let` `programs/handler_yields_none`, parameter `programs/alias_access`, result `programs/alias_access`, field `matrix/classes_calls`, `as` `programs/alias_c_functions`, `alloc` `matrix/ownership_alloc_and_delete_kinds`, `size_of` `programs/optional_values`, library module `modules/chain/com/example/animal`, `const` `matrix/types_forms`, slice literal `matrix/types_forms`, call `matrix/types_forms` | none |
| `?T` | `let` `programs/argument_order`, parameter `programs/optional_values`, result `programs/argument_order`, field `programs/optional_values`, `alloc` `matrix/ownership_alloc_and_free_kinds`, `size_of` `matrix/values_types_and_constants`, slice literal `matrix/values_kinds_in_literals`, library module `modules/generics/com/example/gen`, `as` `matrix/types_as_to_an_optional`, `const` `matrix/values_const_optional` T012, call `matrix/types_forms` | none |
| `[]T` | `let` `programs/optional_values`, parameter `programs/alias_arrays`, result `programs/eq_kinds`, field `programs/alias_pointers`, `alloc` `programs/alias_pointers`, slice literal `matrix/types_forms`, call `errors/copies_many`, library module `modules/closures/com/example/walk`, `as` `matrix/types_as_to_a_slice`, `size_of` `matrix/types_forms`, `const` `matrix/values_const_slice` | none |
| `[N]T` | `let` `programs/alias_pointers`, parameter `programs/alias_arrays`, result `matrix/errors_yield_kinds`, field `programs/alias_arrays`, `as` `programs/alias_arrays`, `alloc` `programs/loops`, `size_of` `matrix/values_types_and_constants`, `const` `programs/const_data`, library module `modules/generic_hooks/com/example/row`, slice literal `matrix/types_forms`, call `matrix/types_forms` | none |
| `fn(A) -> R` | `let` `programs/callbacks`, parameter `programs/alias_c_functions`, result `programs/closures`, field `programs/alias_pointers`, `as` `programs/alias_pointers`, call `programs/generic_fn_args`, library module `modules/closures/com/example/walk`, literal `programs/generic_fn_args`, `alloc` `matrix/types_forms`, `size_of` `matrix/types_forms`, `const` `matrix/values_const_fn` T014, slice literal `matrix/types_forms` | none |
| tuple type `(A, B)` | `let` `programs/for_patterns`, parameter `programs/for_patterns`, result `matrix/errors_failing_function_gives_a_tuple_taken_apart`, field `programs/for_patterns`, `alloc` `matrix/ownership_alloc_and_free_kinds`, `size_of` `matrix/values_types_and_constants`, call `matrix/classes_generic_kinds`, library module `modules/generics/com/example/gen`, `as` `matrix/types_as_to_a_tuple`, `const` `matrix/types_forms`, slice literal `matrix/types_forms` | none |
| type arguments `Name<A>` | `let` `matrix/types_forms`, parameter `matrix/classes_generic_function_given_its_own_class_in_its_body`, result `programs/generic_copies`, field `programs/generic_hooks`, `as` `modules/generics/client`, `size_of` `matrix/types_generic_ring_with_method_calls`, call `programs/generic_copies`, library module `modules/access/com/example/ledger`, literal `programs/eq_default`, `inherits` `programs/generic_copies`, constraint `std/collection_list`, `alloc` `matrix/types_forms`, `const` `matrix/types_forms`, slice literal `matrix/types_forms` | none |
| `struct` | module level `programs/alias_access`, generic `programs/eq_default`, library module `modules/blocks/com/example/geo` | none |
| default of a field of a struct | module level `matrix/types_struct_field_defaults`, generic `matrix/types_struct_generic_functions`, library module `matrix/types_struct_body_across_a_library_file_lib` | none |
| function of a struct body | module level `matrix/types_struct_functions`, generic `matrix/types_struct_generic_functions`, library module `matrix/types_struct_body_across_a_library_file_lib` | none |
| function of an enum body | module level `matrix/types_enum_functions`, generic `matrix/types_enum_functions`, library module `matrix/types_enum_functions_across_a_library_file_lib` | none |
| `packed struct` | module level `abi/abi_structs`, library module `clib/com/example/shapes` | none |
| `align(n)` on a type | `programs/inherits_header` | none |
| `union` | module level `programs/alias_unions`, library module `clib/com/example/geo` | none |
| `enum` | module level `programs/alias_integers`, library module `modules/classlib/com/example/shapes` | none |
| `enum` with a base type | `programs/alias_integers` | none |
| `enum` value with a number | `programs/alias_integers` | none |
| type parameter `<T>` | `programs/generic_copies` | none |
| constraint on a parameter `<T: C>` | `programs/generic_copies` | none |
| bitfield `x: u8 : 3` | `programs/bitfields` | none |
| default of a field | `programs/alias_class_pointers` | none |
| default of a parameter | `programs/class_literal_defaults` | none |

The step `types` filled the table above and wrote the tests of the types
themselves. `tests/matrix/` holds its sources under the names `types_*`.

- `matrix/types_forms` holds each form of type in the places the table
  names. A line of its output names the form and the place.
- `matrix/types_packed_and_aligned` holds `packed` and `align(N)` on a
  struct, a union and a generic struct. A packed struct
  puts a field of every kind at an odd offset, and each is read, written,
  passed and addressed there. An aligned type is checked by its size and
  by the address of a local, an element, a field and memory of `alloc`.
- `matrix/types_bitfields_and_unions` holds bitfields of each width and
  sign in a struct, a packed struct and a union. It holds a union of every
  kind of field as well, read through another field.
- `matrix/types_enums` holds enums over every base, with and without
  values.
- `matrix/types_arrays` holds a fixed array of each kind of element. It is
  read and written with a constant index and with one the program
  computes, as decision 24 names both. The arrays of packed structs, of
  unions and of enums stand in the programs of those types.
- `modules/types/com/example/types` is the library of the test
  `modules_types`. `client` reads, writes and measures each type across
  the module boundary, and both modules print the same sizes.
- `abi/probe_types` is the pair of the test `abi_probe_types`. A C source
  and an Anti source print the size, the alignment and the bytes of a
  field for the same types, so the layout of `size_of` is the C layout of
  the host. `abi/probe` held structs, unions and bitfields before.
- The 276 sources with an `.err` file are refusals of one message each. They hold what `as`
  and `const` refuse, the words `packed` and `align` where they do not
  stand, the types and widths of a bitfield, the values and bases of an
  enum, and every pattern that the checker refuses.
- An `align(N)` below the alignment of the fields is an error of the back
  end that names the target. So is a bitfield whose unit is larger than
  its struct. `errors/layout` and `errors/layout_unit` hold them for
  linux-x86_64, and a matrix refusal has no option for a target.

Where two rules meet, and where three do:

- A packed struct and a failing call: the call writes its result into a
  field at offset 1, in `types_packed_and_aligned`.
- A packed struct, an element by address and a compound assignment: the line
  `elements by address` of `types_packed_and_aligned`.
- A bitfield and a failing call, a closure, an element by address,
  `==` and the hash: the part `other_rules` of
  `types_bitfields_and_unions`.
- The rule of types that R052 keeps: `types_enum_without_values` holds an
  enum without values.
- `--front-end` and a generic that names ever deeper copies of itself, by
  R068: `error_copies_deep_front_end`.
- A generic whose copy names one with a pair of its argument, by `G-8`: the
  refusals `generics_doubled_copy_*`. `generics_recursive_copies_that_end`
  holds the correct ones.
- A generic call and an argument of another shape, by R065: the four
  refusals `types_generic_call_with_*`.
  `types_generic_call_that_no_argument_gives` keeps the older message.
- `as` and an enum, by R055: `types_as_from_a_float_to_an_enum`,
  `types_as_from_a_float_literal_to_an_enum` and
  `types_as_from_an_enum_to_another_enum` are refused, and the line
  `to an enum` of `types_enums` converts through an integer.
- `as` and a `?` apart from it, by R058:
  `types_as_with_a_question_mark_before_its_type` and
  `types_as_with_a_question_mark_before_a_number_type`. `fmt/loose` holds
  what `anti fmt` writes for both.
- `as` to the type of the value, by R059: `types_as_to_a_tuple`,
  `types_as_to_the_type_of_the_value` and
  `types_as_to_the_class_of_a_value`.
- `alloc [n]T` and a type aligned above 16, by R050: the addresses of a
  struct, a class, a union, an array, a tuple and a `?T` in
  `types_alloc_of_a_type_aligned_above_16`.
- A bitfield and a constant past its width, by R048: the six refusals
  `types_bitfield_*_past_its_width` and
  `types_bitfield_assigned_a_constant_below_its_range`, and the ends that
  fit in `types_bitfield_constants_at_the_ends`. The checks of a dev
  build are the five `check_bitfield_*` tests of `tests/traps/`.
- A bitfield and the wrapping forms, by R049:
  `types_bitfield_wraps_at_its_width`.
- An enum, two names of one number and a `switch`: the line `switch on one
  number twice` of `types_enums`, and the refusal
  `types_switch_on_one_number_twice`.
- A declaration, a constant expression and a call:
  `types_enum_value_from_a_call` and the three refusals beside it, T020.
- An array of arrays, a row assigned and an index the program computes: the
  part `arrays_of_arrays` of `types_arrays`.

Three more refusals show T016, a constant index past the end of an array
in a field, in an inner array and in a write.

### Ownership

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `alloc` of a literal | function `programs/alias_access`, method `programs/catch_exits`, loop body `matrix/threads_statements_of_a_worker`, catch handler `matrix/ownership_alloc_in_contexts`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/ownership`, generic body `matrix/types_generic_stack_with_a_node_for_text_and_struct`, library module `modules/chain/com/example/dog`, module level `matrix/ownership_alloc_of_a_literal_at_module_level`, switch arm `matrix/ownership_alloc_in_contexts`, `if let` `matrix/ownership_alloc_in_contexts`, `defer` `matrix/ownership_alloc_in_contexts`, closure `matrix/ownership_alloc_in_contexts` | none |
| `alloc [n]T` | function `programs/alias_integers`, method `programs/generic_copies`, generic body `programs/generic_copies`, library module `modules/generics/com/example/gen`, module level `matrix/ownership_alloc_of_many_at_module_level`, loop body `matrix/ownership_alloc_in_contexts`, switch arm `matrix/ownership_alloc_in_contexts`, `if let` `matrix/ownership_alloc_in_contexts`, `defer` `matrix/ownership_alloc_in_contexts`, catch handler `matrix/ownership_alloc_in_contexts`, closure `matrix/ownership_alloc_in_contexts`, worker `matrix/ownership_alloc_in_contexts`, `tests` block `anti-test/com/example/ownership` | none |
| `alloc` of a class with arguments | function `programs/construct_args`, module level `matrix/ownership_alloc_with_arguments_at_module_level`, method `matrix/ownership_alloc_in_contexts`, loop body `matrix/ownership_alloc_in_contexts`, switch arm `matrix/ownership_alloc_in_contexts`, `if let` `matrix/ownership_alloc_in_contexts`, `defer` `matrix/ownership_alloc_in_contexts`, catch handler `matrix/ownership_alloc_in_contexts`, closure `matrix/ownership_alloc_in_contexts`, worker `matrix/ownership_alloc_in_contexts`, `tests` block `anti-test/com/example/ownership`, generic body `matrix/ownership_alloc_in_contexts`, library module `modules/ownership/com/example/ownership` | none |
| `delete` | function `programs/alias_class_pointers`, loop body `std/collection`, `defer` `programs/may_fail_table`, catch handler `matrix/ownership_alloc_in_contexts`, worker `matrix/threads_statements_of_a_worker`, `tests` block `anti-test/com/example/ownership`, method `matrix/ownership_alloc_in_contexts`, switch arm `matrix/ownership_alloc_in_contexts`, `if let` `matrix/ownership_alloc_in_contexts`, closure `matrix/ownership_alloc_in_contexts`, generic body `matrix/ownership_alloc_in_contexts`, library module `modules/ownership/com/example/ownership` | none |
| address `&x` | function `programs/alias_access`, method `matrix/classes_calls`, loop body `programs/arith_facts`, switch arm `programs/nested_locals`, `if let` `matrix/ownership_pointers_in_contexts`, `defer` `programs/nested_locals`, catch handler `matrix/classes_calls`, closure `matrix/classes_generics`, worker `matrix/checks_escaping_local_passes_in_contexts`, generic body `matrix/checks_escaping_local_passes_in_contexts`, library module `modules/defaults/com/example/greeter`, module level `matrix/ownership_address_at_module_level`, `tests` block `anti-test/com/example/ownership` | none |
| read through `*p` | function `programs/alias_access`, method `matrix/classes_identity`, loop body `matrix/threads_statements_of_a_worker`, closure `matrix/ownership_pointers_in_contexts`, worker `matrix/threads_statements_of_a_worker`, generic body `matrix/ownership_pointers_in_contexts`, library module `modules/generics/com/example/gen`, switch arm `matrix/ownership_pointers_in_contexts`, `if let` `matrix/ownership_pointers_in_contexts`, `defer` `matrix/ownership_pointers_in_contexts`, catch handler `matrix/ownership_pointers_in_contexts`, `tests` block `anti-test/com/example/ownership` | module level: a constant holds no pointer but `none`, since `&` of a constant and `alloc` are no constant expressions, so `*p` has nothing to read there |
| `none` | module level `matrix/modules_variable_in_contexts`, function `programs/alias_access`, method `matrix/ownership_pointers_in_contexts`, loop body `matrix/ownership_pointers_in_contexts`, switch arm `matrix/ownership_pointers_in_contexts`, catch handler `programs/handler_yields_none`, worker `matrix/ownership_pointers_in_contexts`, generic body `matrix/types_generic_stack_with_a_node_for_text_and_struct`, library module `modules/generics/com/example/gen`, `if let` `matrix/ownership_pointers_in_contexts`, `defer` `matrix/ownership_pointers_in_contexts`, closure `matrix/ownership_pointers_in_contexts`, `tests` block `anti-test/com/example/ownership` | none |
| `??` | function `programs/closures`, loop body `matrix/ownership_pointers_in_contexts`, worker `matrix/ownership_pointers_in_contexts`, module level `matrix/ownership_none_or_of_a_value_at_module_level` and `matrix/ownership_none_or_of_none_at_module_level` T028, method `matrix/ownership_pointers_in_contexts`, switch arm `matrix/ownership_pointers_in_contexts`, `if let` `matrix/ownership_pointers_in_contexts`, `defer` `matrix/ownership_pointers_in_contexts`, catch handler `matrix/ownership_pointers_in_contexts`, closure `matrix/ownership_pointers_in_contexts`, `tests` block `anti-test/com/example/ownership`, generic body `matrix/ownership_pointers_in_contexts`, library module `modules/ownership/com/example/ownership` | none |
| `keep` parameter | pointer `matrix/ownership_keep_marks`, method, generic and interface of a library `matrix/ownership_keep_across_a_library_file`, refused before a function `matrix/closures_keep_before_a_parameter_of_function_type` and in a function type `matrix/closures_keep_before_a_function_in_a_function_type` | none |
| `own` field | `matrix/ownership_own_fields_and_parameters` | none |

The kinds of ownership:

| Construct | Kinds held | Kinds open |
|---|---|---|
| `alloc` of a literal | pointer `programs/alias_access` | none |
| `alloc [n]T` | slice `matrix/ownership_alloc_and_delete_kinds`, pointer `matrix/ownership_alloc_and_delete_kinds` | none |
| `delete` | pointer `programs/alias_class_pointers`, nullable pointer `matrix/ownership_delete_kinds`, slice `matrix/ownership_delete_kinds`, str `matrix/ownership_delete_kinds`, struct `matrix/ownership_delete_kinds`, interface `matrix/ownership_delete_kinds` | none |
| address `&x` | pointer `programs/alias_access` | none |
| read through `*p` | i8 `programs/alias_bytes`, i16 `programs/alias_integers`, i32 `programs/alias_c_functions`, int `programs/alias_access`, u16 `programs/alias_integers`, u32 `programs/alias_integers`, u64 `programs/alias_integers`, byte `programs/alias_bytes`, f32 `programs/alias_view_local`, char `programs/alias_integers`, str `programs/alias_pointers`, slice `programs/alias_pointers`, fixed array `programs/alias_arrays`, pointer `programs/alias_access`, nullable pointer `programs/alias_pointers`, lent value `programs/for_loop`, enum `programs/alias_integers`, class `matrix/classes_identity`, generic parameter `programs/generic_copies`, i64 `matrix/ownership_read_kinds`, u8 `matrix/ownership_read_kinds`, uint `matrix/ownership_read_kinds`, f64 `matrix/ownership_read_kinds`, bool `matrix/ownership_read_kinds`, optional value `matrix/ownership_read_kinds`, may-fail function value `matrix/ownership_read_kinds`, function value `matrix/ownership_read_kinds`, tuple `matrix/ownership_read_kinds`, struct `matrix/ownership_read_kinds`, packed struct `matrix/ownership_read_kinds`, union `matrix/ownership_read_kinds`, interface `matrix/ownership_read_kinds` | none |
| `??` | int `programs/optional_values`, str `programs/optional_values`, pointer `programs/none_operators`, nullable pointer `programs/closures`, optional value `programs/optional_values`, function value `programs/closures`, tuple `matrix/ownership_none_or_kinds`, class `std/map`, i8 `matrix/ownership_none_or_kinds`, i16 `matrix/ownership_none_or_kinds`, i32 `matrix/ownership_none_or_kinds`, i64 `matrix/ownership_none_or_kinds`, u8 `matrix/ownership_none_or_kinds`, u16 `matrix/ownership_none_or_kinds`, u32 `matrix/ownership_none_or_kinds`, u64 `matrix/ownership_none_or_kinds`, uint `matrix/ownership_none_or_kinds`, byte `matrix/ownership_none_or_kinds`, f32 `matrix/ownership_none_or_kinds`, f64 `matrix/ownership_none_or_kinds`, bool `matrix/ownership_none_or_kinds`, char `matrix/ownership_none_or_kinds`, slice `matrix/ownership_none_or_kinds`, fixed array `matrix/ownership_none_or_kinds`, may-fail function value `matrix/ownership_none_or_kinds`, struct `matrix/ownership_none_or_kinds`, packed struct `matrix/ownership_none_or_kinds`, union `matrix/ownership_none_or_kinds`, enum `matrix/ownership_none_or_kinds`, interface `matrix/ownership_none_or_kinds`, generic parameter `matrix/ownership_pointers_in_contexts` | none |

The step `ownership` filled the two tables above and wrote the tests of the
places a value goes. `tests/matrix/` holds its sources under the names
`ownership_*`.

- `matrix/ownership_alloc_in_contexts` holds `alloc` of a literal,
  `alloc [n]T`, `alloc` of a class with arguments and `delete` in
  each place, and `matrix/ownership_pointers_in_contexts` holds `&x`, `*p`,
  `none` and `??` there. A line of
  their output names the construct and the place.
- `anti-test/com/example/ownership` is the module of the test
  `anti_test_ownership`. It holds the `tests` block.
- `modules/ownership/com/example/ownership` is the library of the test
  `modules_ownership`. It holds each construct in a plain function and in a
  generic one. `client` makes and deletes an object of a class of
  the library.
- `matrix/ownership_read_kinds`, `matrix/ownership_none_or_kinds` and
  `matrix/ownership_alloc_and_delete_kinds` hold the kinds.
  `matrix/ownership_take_is_refused` holds the refusal of `take(x.f)`, and
  `matrix/ownership_own_is_no_mark_of_a_local`,
  `matrix/ownership_own_on_a_parameter` and
  `matrix/ownership_own_on_a_field_of_a_struct` those of `own` outside a
  field of a class [M-8].
- `matrix/ownership_class_values_in_contexts` holds the four places that
  make a class value, in each context, with the order of the teardowns
  [M-2] [M-4].
- The refusals of a class value anywhere else: `matrix/ownership_let_copies_*`,
  `_assignment_copies_*`, `_read_through_a_pointer_copies_*`,
  `_return_of_a_field_copies_*`, `_field_of_a_literal_copies_*`,
  `_element_of_a_literal_copies_*` and `_element_assignment_copies_*`, each
  with a class that has an `own` field, and
  `_class_literal_written_through_a_pointer`.
- The refusals of a type that would hold a class value:
  `matrix/ownership_class_value_in_a_struct`, `_in_a_union`, `_in_a_tuple`,
  `_in_an_optional`, `_as_a_type_argument` and
  `matrix/ownership_array_of_class_values_in_a_struct`.
- `matrix/ownership_own_fields_and_parameters` holds fields of `own`
  pointers and `own` slices with their teardown order.
- `matrix/ownership_destruct_of_a_base_reaches_its_own_functions` holds the
  calls in the `destruct` of a base, with a base in a library file, and the
  tests `trap_abstract_call_*` the call of an abstract function there.
- `matrix/ownership_part_stored_in_a_parameter`, `_in_a_block_around`,
  `_above_a_cycle` and `_by_an_operator` refuse a call whose function stores a
  part that holds a local, by the facts of `M-14`.
  `matrix/ownership_number_written_by_the_storing_function` and
  `matrix/ownership_number_written_by_the_caller` refuse it with a write to a number
  beside the store. `matrix/ownership_number_written_that_takes_a_part_back`,
  `matrix/ownership_bytes_written_over_a_stored_part`,
  `matrix/ownership_number_behind_a_lent_address` and
  `matrix/ownership_view_given_by_a_library` hold the numbers that take a part back.
  `matrix/ownership_parts_that_a_function_borrows`,
  `matrix/ownership_parts_that_are_taken_back` and
  `matrix/ownership_part_taken_back_by_another_name` hold the correct programs
  beside them.
- `matrix/ownership_element_of_an_iterator_passed_on` and `_in_each_form` refuse a loop
  over an iterator whose elements hold a local that the body stores, by the facts of
  `M-14`. `error_modules_element_of_an_iterator_of_a_library` does so across a library
  file. `matrix/ownership_elements_of_iterators_that_pass` holds the correct loops, where
  a later turn, the body, the iterator or the end takes the store back. In some of them
  the element leads to the iterator, and `modules_stores` has one of a library.
- `matrix/types_tuple_that_leads_to_its_own_type` holds the types that lead to
  themselves through a tuple, one of them from another module.
- `matrix/ownership_teardown_order` holds the order of the teardown over three
  classes [M-7], and `matrix/ownership_construct_fails_with_own_fields_set` that
  of a `construct` that fails after it set `own` and inline fields.
- `matrix/ownership_object_read_after_its_teardown`,
  `_object_read_by_the_destruct_of_a_base`,
  `_object_read_by_the_destruct_of_an_inline_part`,
  `_object_read_by_an_earlier_defer`, `_number_read_by_an_earlier_defer` and
  `_place_given_to_a_function_by_an_earlier_defer` refuse a reference to a later
  local that the end of the block reads.
  `matrix/ownership_places_that_nothing_reads_too_late` holds the forms that
  pass [M-7] [M-12].
- `matrix/ownership_function_of_a_holder_of_a_local`,
  `matrix/ownership_holder_above_its_local` and
  `matrix/ownership_parameter_that_holds_a_local` hold the way out that the refusal of
  a holder names, T1580. `matrix/ownership_objects_of_alloc_behind_a_holder`
  takes that way [M-11] [M-12].
- `matrix/ownership_field_that_holds_a_lent_pointer` and
  `matrix/ownership_value_that_holds_a_lent_text` refuse a parameter without
  `keep` in a part of an argument that the function called stores.
  `errors/modules_lent_pointer_stored_by_a_library` refuses it across a library
  file. `matrix/ownership_pointer_inside_an_argument` holds the forms that pass
  [M-13] [M-14] [M-16].
- `matrix/ownership_own_deletes_its_elements` holds `own` on a `str`, a slice,
  a `List`, a `Map` and a `Set`, with each kind of element and in a generic
  class. `matrix/ownership_own_in_the_base_of_a_library_file` holds it across a
  library file, `matrix/types_json_reads_over_a_construct` a read over it, and
  `matrix/ownership_own_refusals` every other type [M-8].
- `matrix/threads_part_of_a_locked_value_leaves` refuses each way out of the
  function that `with` runs, and `matrix/threads_values_copied_out_of_a_lock`
  holds what may leave [M-14].
- `matrix/threads_locals_under_a_lock` keeps parts in locals of that function,
  and `matrix/threads_part_through_a_local_leaves` refuses each way out through
  one [M-14].
- `matrix/threads_part_kept_by_a_function_leaves` refuses a part at a `keep`
  parameter of a `construct`, a method and a function, and at the `push` of a
  class below `List` [M-14].
- `matrix/threads_object_of_alloc_handed_out` refuses a part in an object of
  `alloc` that another place may hold [M-14].
- `matrix/threads_part_through_a_function_literal_leaves` refuses a part that a
  second function literal gets from the call it stands in [M-14].
- `matrix/threads_guards_read_out_of_a_lock` hands out a pointer to a `Channel`,
  a `Locked` and an `Atomic`, and
  `matrix/threads_guard_inside_a_locked_value_leaves` refuses the address of a
  `Channel` that is a part [M-14] [K-1].
- `matrix/generics_taken_out_of_a_lock` and
  `matrix/generics_pointer_taken_out_of_a_lock` judge the type arguments of a
  generic that hands its `T` out, and `errors/modules_generic_out_of_a_lock`
  does so across a library file [G-7] [M-14].
- `matrix/values_byte_literal_written` refuses a write to a byte of a literal,
  and `matrix/values_bytes_written_in_memory` holds the writes beside it [L-9].
- `matrix/ownership_literal_in_an_own_text` refuses a literal text in each
  `own` place, and `matrix/ownership_literal_text_that_owns_nothing` holds the
  empty text, a copy and the places that own nothing [M-10].
- `matrix/ownership_literal_in_own_bytes` refuses the bytes of a literal in an
  `own []byte` [M-10].
- `matrix/ownership_teardown_at_every_exit` holds each way out of a block,
  and `matrix/ownership_read_through_a_new_object` the refusal of `*` of a
  new object.
- `matrix/ownership_own_field_emptied_by_hand` and
  `matrix/ownership_own_field_emptied_in_contexts` read an `own` field into a
  local and write `none` into it, since `=` frees nothing [M-9].
- `matrix/ownership_slices_and_views` holds slices and views by `as`. Three
  trap tests of `tests/traps/` hold the bounds of decision 24.
- `matrix/ownership_class_values_of_alloc_of_many` and
  `matrix/ownership_repeat_of_a_class_with_a_teardown` hold the array of
  class values on the heap and in a `let` [M-3].

Where two rules meet, and where three do:

- `alloc [n]T`, a slice of class values and an `own` field:
  `matrix/ownership_own_slice_of_class_values_from_alloc`.
- A `defer`, a `delete` in a function it calls and a local of its block:
  `matrix/ownership_local_of_a_defer_deleted_by_a_call`.
- A `defer` and a class value on the fail path:
  `matrix/ownership_teardown_at_every_exit`.
- A generic of a library module and an `Atomic`: the test
  `modules_generic_atomic`, T029.
- `if let`, `let ... else` and the result of `as?`:
  `matrix/ownership_downcast_in_an_if_let` and `_in_a_let_else`, T036.
- `alloc [n]T`, a count that fails and the optimizer of a release build:
  `traps/alloc_past_the_address_space`, T033 and T034.

### Errors

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `may fail` function | module level `programs/catch_exits`, class body `programs/construct_args`, generic `programs/generic_may_fail`, library module `modules/chain/com/example/animal`, `tests` block the refusal `errors/tests_may_fail` | none |
| `fail` | function `programs/catch_exits`, method `programs/construct_args`, loop body `matrix/errors_defer_with_a_flag_on_each_exit`, catch handler `programs/catch_exits`, closure `programs/closures`, generic body `programs/generic_may_fail`, library module `modules/chain/com/example/animal`, switch arm `matrix/errors_fail`, `if let` `matrix/errors_fail`, `defer` `matrix/flow_fail_in_defer` T001 T001, worker `matrix/errors_fail`, `tests` block `anti-test/com/example/errors` | none |
| `try` on a call | function `programs/closures`, method `programs/construct_base`, loop body `matrix/errors_defer_with_a_flag_on_each_exit`, generic body `programs/generic_may_fail`, library module `modules/failing/com/example/counter`, switch arm `matrix/errors_try`, `if let` `matrix/errors_try`, `defer` `matrix/flow_try_in_defer` T001 T001, catch handler `matrix/errors_try`, closure `matrix/errors_try`, worker `matrix/errors_try`, `tests` block `anti-test/com/example/errors` | none |
| `catch e { }` on a call | function `programs/catch_exits`, method `errors/allow_levels`, loop body `programs/catch_exits`, worker `matrix/errors_catch_named`, `tests` block `errors/allow_levels`, switch arm `matrix/errors_catch_named`, `if let` `matrix/errors_catch_named`, `defer` `matrix/errors_catch_named`, catch handler `matrix/errors_catch_named`, closure `matrix/errors_catch_named`, generic body `matrix/errors_catch_named`, library module `modules/errors/com/example/errors` | none |
| `catch { }` without a name | function `programs/catch_exits`, loop body `programs/catch_exits`, method `matrix/errors_catch_unnamed`, switch arm `matrix/errors_catch_unnamed`, `if let` `matrix/errors_catch_unnamed`, `defer` `matrix/errors_catch_unnamed`, catch handler `matrix/errors_catch_unnamed`, closure `matrix/errors_catch_unnamed`, worker `matrix/errors_catch_unnamed`, `tests` block `anti-test/com/example/errors`, generic body `matrix/errors_catch_unnamed`, library module `modules/errors/com/example/errors` | none |
| `catch fatal` | function `programs/construct_args`, method `matrix/errors_catch_fatal`, loop body `matrix/errors_catch_fatal`, switch arm `programs/nested_locals`, `defer` `programs/nested_locals`, catch handler `programs/nested_locals`, worker `matrix/errors_catch_fatal`, `if let` `matrix/errors_catch_fatal`, closure `matrix/errors_catch_fatal`, `tests` block `anti-test/com/example/errors`, generic body `matrix/errors_catch_fatal`, library module `modules/errors/com/example/errors` | none |
| `yield` | function `programs/catch_exits`, catch handler `programs/catch_exits`, method `matrix/errors_yield`, loop body `matrix/errors_yield`, switch arm `matrix/errors_yield`, `if let` `matrix/errors_yield`, `defer` `matrix/errors_yield`, closure `matrix/errors_yield`, worker `matrix/errors_yield`, `tests` block `anti-test/com/example/errors`, generic body `matrix/errors_yield`, library module `modules/errors/com/example/errors` | none |
| `-> never` | `programs/never_paths` | none |
| `allow(name, "reason")` | `errors/allow_levels` | none |
| `fail` with a text | `programs/closures` | none |

The kinds of errors:

| Construct | Kinds held | Kinds open |
|---|---|---|
| `fail` | str `programs/closures`, pointer `programs/catch_exits`, nullable pointer the refusal `matrix/errors_fail_of_a_pointer_that_may_be_none` | none |
| `yield` | int `programs/catch_exits`, str `programs/failing_call_returned`, slice `std/fs`, pointer `programs/none_operators`, nullable pointer `programs/handler_yields_none`, optional value `programs/optional_values`, tuple `programs/generic_may_fail`, struct `matrix/errors_handler_yields_a_struct_value`, class `programs/construct_args`, i8 `matrix/errors_yield_kinds`, i16 `matrix/errors_yield_kinds`, i32 `matrix/errors_yield_kinds`, i64 `matrix/errors_yield_kinds`, u8 `matrix/errors_yield_kinds`, u16 `matrix/errors_yield_kinds`, u32 `matrix/errors_yield_kinds`, u64 `matrix/errors_yield_kinds`, uint `matrix/errors_yield_kinds`, byte `matrix/errors_yield_kinds`, f32 `matrix/errors_yield_kinds`, f64 `matrix/errors_yield_kinds`, bool `matrix/errors_yield_kinds`, char `matrix/errors_yield_kinds`, fixed array `matrix/errors_yield_kinds`, may-fail function value `matrix/errors_yield_kinds`, function value `matrix/errors_yield_kinds`, packed struct `matrix/errors_yield_kinds`, union `matrix/errors_yield_kinds`, enum `matrix/errors_yield_kinds`, interface `matrix/errors_yield_kinds`, generic parameter `matrix/errors_generic_numbers` | none |

The step `errors` filled the two tables above on 2026-10-12.
`tests/matrix/` holds its sources under the names `errors_*`.

- `matrix/errors_<construct>` holds the construct in every place of its
  row, one function `in_<context>` and one line of output per place and
  input, as `matrix/flow_<construct>` does. `matrix/errors_fail`
  is written by hand, since each place needs a
  function that may fail.
- `anti-test/com/example/errors` is the module of the test
  `anti_test_errors`. It holds the `tests` block. A test takes no `may
  fail`, so a `fail` and a `try` on a call of the block stand in an
   anonymous function of a test.
- `modules/errors/com/example/errors` is the library of the test
  `modules_errors`. It holds each construct in a plain function and in a
  generic one. `client` handles the errors of the library and tests the
  class of one with `as?`.
- `matrix/errors_yield_without_a_value_where_the_call_is_a_statement` holds
  `yield;` and the end of the handler of a call whose value nothing takes.
  `matrix/errors_yield_without_a_value_across_a_library_file` holds the same in
  generics of a library file.
- `matrix/errors_yield_kinds` takes each kind through a function that may
  fail and through the `yield` of its handler. `matrix/errors_optional_kinds`
  takes each kind as the `T` of a `?T` that a failing function gives, with
  a handler, a handler that yields `none`, `if let` and `let ... else`.
  `matrix/errors_generic_numbers` and `matrix/errors_generic_values` pass
  each kind as the type argument of a generic function that may fail.
- One cell holds a refusal. A function of a `tests` block takes no
  `may fail`.

The constructs of the area that have no row of their own:

- A handler that can reach its end, by decision 20: nine refusals
  `matrix/errors_handler_*`, T044. `matrix/errors_handler_exits` holds the
  ways a handler of a value may end.
- `try` on an optional, by decision 21: five refusals
  `matrix/errors_try_on_an_optional_*`, T045 and T046.
- The error a handler binds: six refusals `matrix/errors_caught_error_*`
  where `=`, `yield` and a literal store it, T047, and two where a `let`
  binds it.
- `-> never`: `matrix/errors_never` holds a call of such a function in
  eleven places, and four refusals hold the function types and the
  anonymous function.
- `catch fatal` that ends the program: four programs
  `matrix/errors_fatal_*`. They hold it on a call, on an error without a
  code and in a worker.
- The origin of an error: `matrix/errors_origins`, and the test
  `modules_generic_origin` for a generic of a library, T043.
- 21 refusals hold messages of the area that antic gives. Some hold a
  handler and a `try` on a call that cannot fail. Some hold a failing call
  without a handler, in a handler and in an anonymous function. The others
  hold `fail` and `try` where the function cannot fail, and the function
  types that do not convert.

Where two rules meet, and where three do:

- A generic function, `may fail` and a `?T` whose type argument may be
  `none`: `matrix/errors_generic_optional_of_a_nullable_pointer` and
  `_of_an_optional_value`, T049, and
  `matrix/errors_generic_failing_gives_an_optional_of_an_optional`.
- A generic function, a library file and the origin of a `fail`:
  `modules_generic_origin`, T043.
- A function that may fail, a `?T` result and each kind of value:
  `matrix/errors_optional_kinds`.
- A `?T`, a `??T` and a conversion: `matrix/errors_optional_of_an_optional`,
  T048.
- A handler, a `let ... else` and one binding: `handler_then_else` of
  `matrix/errors_optional_results`, and `matrix/errors_let_else_after_a_handler`
  for both in one `let`, T520.
- A handler, the handler of a statement inside it and `yield`:
  `matrix/errors_yield_in_a_statement_handler_of_a_handler`.
- A handler, a handler inside it and a failing call in that handler:
  `matrix/errors_nested_handlers`, which counts the errors alive.
- `fail` and `defer` and the order they run in:
  `matrix/errors_values_before_the_defers`.
- A `construct` that may fail, `alloc` and `try`:
  `matrix/errors_try_before_an_alloc`, T050.
- A `construct` that may fail, a base and an `own` field:
  `matrix/errors_derived_construct_fails_after_its_base`, by R025 of
  "Rules of 2026-10-13".
- A `construct` that fails at each step, the fields it set and the
  `destruct` of its base: `matrix/errors_construct_fails_in_reverse_order`.
- A `construct` that fails and a base without arguments:
  `matrix/errors_construct_fails_under_bases_without_arguments`.
- A `construct` that fails above a base whose call it left out:
  `matrix/errors_construct_fails_above_a_base_it_left_out`.
- An atomic, `try` as an operand and a `defer`: `matrix/errors_atomics`.
- A function type, `may fail` written twice and a call through a value:
  `matrix/errors_function_types`.

### Threads

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `worker fn` | module level `matrix/threads_statements_of_a_worker`, library module `modules/threads/com/example/threads` | generic: a `worker fn` takes no type parameters, by `G-11` |
| `Atomic<T>` as a field | `matrix/threads_atomic_places` | none |

The step `threads` filled the table above on 2026-10-12.
`tests/matrix/` holds its sources under the names `threads_*`.

- `matrix/threads_atomic_places` and `matrix/threads_atomic_arithmetic` hold
  their constructs in eleven places each, one function `in_<context>` and one
  line of output per place and input, as `matrix/flow_<construct>` does. The
  place "worker" is a worker that the program calls.
- `anti-test/com/example/threads` is the module of the test
  `anti_test_threads`. It holds the `tests` block.
- `modules/threads/com/example/threads` is the library of the test
  `modules_threads`. It holds each construct in a plain function and in a
  generic one. The client calls four workers of the library. A direct import
  brings two of the names, and `threads.keep` and `threads.count` name the
  module.
- `matrix/threads_atomic_kinds` runs the operations on each integer an
  `Atomic` holds, and `matrix/threads_atomic_of_no_integer` refuses the
  others. `matrix/threads_worker_kinds` sends each kind that may be sent
  through `thread.start` and `thread.parallel`.

The constructs of the area that have no row of their own:

- A worker as a value: `matrix/threads_worker_as_a_value`.
- More than one thread: `matrix/threads_compare_swap_loop_keeps_the_largest_value`,
  `matrix/threads_pool` and `matrix/threads_shared`. Each starts its workers through
  `anti.thread`.
- The checks of `anti.thread` in a dev build and in a release build, a stale
  `Job` among them: the cases of `tests/runners/run_thread_checks.cmake`.
- The pool, the channels and the lock orders of the runtime: the cases of
  `tests/unit/test_threads.c`, `tests/unit/test_channels.c` and
  `tests/unit/test_lock.c`, which `unit_threads`, `unit_channels` and
  `unit_lock` run. `once` of the last holds T063.
- JSON: `matrix/types_json_every_kind_of_field` holds each kind of a field, and
  `matrix/types_json_collections` the collections, `Atomic` and `Locked`.
  `matrix/types_json_in_a_library` holds a library file and generics.
  `matrix/types_json_reads_over_a_construct` holds the order of `J-5`.
  `matrix/types_json_text_without_a_needed_field` holds a field without a
  default, T822, and `matrix/types_json_form_of_its_own` holds `json.Custom`.
  `matrix/types_json_class_below_a_list` holds one below a type of the library.
- `matrix/types_json_refused_texts` holds damaged and hostile texts, and
  `unit_json_read` every cut and every changed byte of its texts.
- `std/json_float` holds the digits of a float in JSON, `std/json_c_types` the
  types of C, and `std/faults_json` a read that runs out of memory.
- `matrix/types_json_over_a_field_without_a_default` holds step 5 of `J-5`, a
  `construct` that fills such a field and a class below it with one of its own.
  `matrix/types_json_texts_two_levels_below_own` holds where the texts of an inner slice
  stand, and `matrix/types_json_char_zero` U+0000.
- `matrix/types_json_borrowed_interface` holds a `?*I` without `own`,
  `matrix/types_json_locked_under_its_lock` the lock of a write, and
  `matrix/types_json_form_of_an_abstract_base` a form that a class inherits.
- `matrix/types_json_place_is_private` refuses the class behind the two functions.
- `matrix/types_json_handle` holds a handle, which is `null` in a text.
- `matrix/types_json_read_by_a_class_that_json_makes` holds two `json.read`, one
  in the `construct` of the class that the other makes, which only a text names.
- The refusals `matrix/types_json_refuses_*` hold `J-4`, one type each.
- `matrix/types_collections_alone` uses the collections without JSON. The tests
  `json_unused_*` hold that its program carries no reader, writer or shape.
- Handles: `matrix/types_handles` holds them over a library file, in a generic,
  a field, an array and a module variable. `handles_stale` runs the cases of
  `tests/traps/handles.anti`, and `unit_handles` those of
  `tests/unit/test_handle.c`, four threads among them.
- The words of the locks and of the thread constructs of v1 as names:
  `matrix/threads_words_of_the_old_locks_are_names` and
  `matrix/threads_words_of_the_old_constructs_are_names`. The refusals
  `matrix/threads_*_is_refused` hold the forms that are gone, one each.
- The refusals of the area that no other line names hold the forms of `worker`
  and what `Atomic`, `Locked` and `Channel` do not take.

Where two rules meet, and where three do:

- A generic class, an `Atomic` and its type argument:
  `matrix/threads_atomic_of_a_type_parameter`, T059.
- An `Atomic` of a captured local and a closure:
  `matrix/threads_atomic_captures`.

The rules of threads of "Rules of 2026-10-13":

- R086, a worker named `m.f`: the client of `modules_threads`.
- R089, an atomic `add` that wraps: `programs/atomic_widths`.

### Classes

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `class` | module level `programs/alias_class_pointers`, generic `matrix/classes_generics`, library module `modules/access/com/example/ledger` | none |
| `abstract class` | module level `programs/alias_class_pointers`, generic `programs/generic_copies`, library module `modules/direct/com/example/shapes` | none |
| `inherits` | `programs/alias_class_pointers` | none |
| function with `self` | class body `programs/alias_class_pointers`, generic `matrix/classes_generics`, library module `modules/access/com/example/ledger` | none |
| static function of a class | class body `programs/catch_exits`, generic `programs/generic_static`, library module `modules/access/com/example/ledger` | none |
| `abstract fn` | class body `programs/alias_class_pointers`, generic `programs/generic_copies`, library module `modules/direct/com/example/shapes` | none |
| `concrete fn` | class body `programs/alias_class_pointers`, generic `programs/generic_copies`, library module `modules/chain/com/example/dog` | none |
| `operator fn` | class body `matrix/classes_all_operators`, generic `programs/generic_hooks`, library module `modules/generic_hooks/com/example/row`, module level `matrix/classes_all_operators` | none |
| `construct` | class body `programs/construct`, generic `matrix/classes_generics`, library module `modules/chain/com/example/animal` | none |
| `destruct` | class body `matrix/classes_construct_order`, generic `programs/generic_copies`, library module `modules/chain/com/example/animal` | none |
| constant of a class | class body `matrix/classes_constant_by_its_bare_name`, generic `matrix/classes_constant_of_a_generic_class` T072, library module `modules/class_members/com/example/counter` T076 | none |
| `interface` | module level `matrix/classes_tables`, generic `matrix/classes_generic_classes`, library module `modules/classes/com/example/classes` | none |
| `implements` | class `programs/alias_class_pointers`, struct `matrix/classes_interface_pointers`, library module `modules/classes/com/example/classes` | none |
| `pub` member | `programs/alias_class_pointers` | none |
| private member | `programs/private_calls` | none |
| `self.super.f()` | `programs/construct_base` | none |

The step `classes` filled the table above on 2026-10-12. `tests/matrix/`
holds its sources under the names `classes_*`. The rows of the table are
items. The constructs of the area that stand in a function have no row.
The programs below hold them in the places of "The contexts".

- `matrix/classes_calls`, `classes_objects`, `classes_conversions`,
  `classes_statics`, `classes_operators`, `classes_generics` and
  `classes_root` hold their constructs in eleven places each, one
  function `in_<context>` and one line of output per place and input, as
  `matrix/flow_<construct>` does. The first three hold the calls through
  the tables with `self.super.f()` and a second call, the ways an
  object is made and torn down, and `as?` and `==` on pointers
  of a chain. The other four hold the static functions and two module
  variables, the
  operators with the default `==` and the hash, the generics, and the
  functions of the root.
- A worker deletes no object and names no module variable. The place
  "worker" of `classes_objects` therefore holds the values alone, and that
  of `classes_statics` a value that its caller hands it.
- `anti-test/com/example/classes` is the module of the test
  `anti_test_classes`. It holds the `tests` block. The block holds
  functions alone, so no row of the table has a cell there.
- `modules/classes/com/example/classes` is the library of the test
  `modules_classes`. It holds each construct in a plain function and in a
  generic one. The client inherits a class of it and implements an
  interface of it. A constant of a class in a generic
  function of a library stands in `modules_generic_atomic` and
  `modules_generic_class_constant`, T029.
- A construct that gives a value is refused in a constant: five refusals
  `matrix/classes_*_in_a_constant` and
  `matrix/classes_call_as_the_default_of_a_field`, T028.
- `matrix/values_default_eq_and_hash_of_field_kinds` takes a field of each
  kind of a struct through the default `==` and hash. `matrix/classes_generic_kinds`
  takes each of 29 kinds through a copy of a generic class, function,
  struct and interface. Neither has a row in a kinds table.
- `matrix/values_equal_of_an_optional_and_a_value` takes a `?T` beside a `T`
  of 19 kinds, and `matrix/values_equal_of_an_optional_in_each_place` takes
  the operands in each place. `matrix/values_equal_of_an_optional_in_a_library`
  reads the comparison from a library file.

The rules of the area, each in a program of its own:

- The tables: `matrix/classes_tables` holds one function for two
  interfaces, an interface of a base and the nearest function of a chain.
- `construct` and `destruct`: `matrix/classes_construct_order` holds the
  order along a chain, an inline field, an owned object, an array, an
  assignment and a `construct` that fails.
- The identity of a class without `eq`: `matrix/classes_identity`, and a
  class with both hooks: `matrix/classes_hooks_make_a_case_blind_key`.
- The levels of a member: `matrix/classes_visibility`,
  `matrix/classes_private_members_seen_in_their_module`, the refusals
  `error_modules_member_private_*` and T075.
- No singleton and no `mutable` field, by answer 8 of the first set of
  2026-12-02: `matrix/classes_singleton_is_refused` and
  `matrix/classes_mutable_field_is_refused`.
- An abstract class where a complete value stands: thirteen refusals
  `matrix/classes_abstract_class_*`, seven of them T078.
- Every operator of the table on a struct and on a class:
  `matrix/classes_all_operators`.
- A generic class with a generic base, a generic interface, a function
  that takes a function value, an operator, the default `==`, `construct`
  and `destruct`: `matrix/classes_generic_classes`, and twelve refusals of
  the forms of a generic.

Where two rules meet, and where three do:

- A generic class, a constant and the type argument:
  `matrix/classes_constant_of_a_generic_class`, T072.
- A pointer to an interface, a pointer to the object or to its base and
  `==`: `matrix/classes_identity_of_an_interface_pointer`, T083.
- An index of a type parameter and a literal:
  `matrix/types_generic_index_with_a_literal_of_its_parameter`, T074.
- A generic function, a library file and a constant of a class:
  `modules_generic_class_constant`, T029.
- A class of another module, `pub` and a static member:
  `modules_class_members`, T076.
- Two interfaces, a chain and one function of a name:
  `matrix/classes_tables`.
- A `construct` that fails, a chain and the `destruct` of each level:
  `matrix/classes_construct_order`.
- A type parameter, a literal and the back end:
  `matrix/classes_literal_of_a_type_parameter`, T080.

### Modules

| Construct | Held, with the first source that holds it | Open |
|---|---|---|
| `import a.b` | `programs/argument_order` | none |
| `import a.b.{x, y}` | `std/collection` | none |
| `fn` at module level | module level `programs/alias_access`, generic `programs/generic_copies`, `tests` block `programs/test_blocks`, library module `modules/access/com/example/ledger` | none |
| `const` at module level | module level `programs/checker_context`, library module `modules/com/example/scale` | none |
| `let` at module level, a module variable | module level `matrix/modules_variable_in_contexts`, generic `matrix/modules_variable_in_contexts`, library module `modules/generic_variable/com/example/tally` | none |
| `pub` item | module level `programs/inherits_header`, generic `modules/access/com/example/ledger`, library module `modules/access/com/example/ledger` | none |
| `export` item | module level `abi/abi_structs`, struct body `clib/com/example/names`, library module `clib/com/example/geo`, generic `errors/generics` | none |
| `extern fn` | module level `programs/alias_access`, library module `modules/chain/com/example/animal` | none |
| variadic `extern fn` | `programs/alias_access` | none |
| module doc comment `//!` | `programs/alias_access` | none |
| doc comment `///` | `programs/alias_access` | none |
| `import a.b as c` | `doc/src/com/example/foreign` | none |
| `link framework` | `anti-build/clock/src/com/example/cf` | none |
| `tests` block | `programs/test_blocks` | none |
| clause at the top of the file | `matrix/modules_file_clauses` | none |

The step `modules` filled the table above on 2026-10-12. `tests/matrix/`
holds its sources of one file under the names `modules_*`. What crosses
a library file stands in `tests/modules/`. The refusals at that boundary
stand in `tests/errors/` under the names `modules_*`. C stands in
`tests/abi/` and `tests/clib/`. The
rows of the table are items and lines of a module, and the programs below
hold what stands in a function.

- `matrix/modules_variable_in_contexts` holds a module variable in nine
  places, one function `in_<context>` each, with its address, a pointer
  variable and two variables of a function type.
  `modules_variable_across_a_library_file` holds the public and the
  private variable of a library, the second changed by copies of a generic,
  and `modules/generic_variable` holds the copies of a third module.
  `modules_variable_kinds` holds a variable of each kind of value in its
  module and across a library file. The refusals `matrix/modules_variable_*`
  and `error_modules_worker_names_*` hold the rules of `P-5` and `K-3`.
- `matrix/modules_qualified_names`, `modules_extern_calls` and
  `modules_export_calls` hold their constructs in eleven places each, one
  function `in_<context>` and one line of output per place and input, as
  `matrix/flow_<construct>` does. The first holds a function by the name of
  its module, by an alias and by a direct import, with a class and a type
  of a module. The second holds the calls of an `extern fn`, a variadic one
  and one held as a function value. The third holds the exported items of
  a module used by the module itself.
- `matrix/modules_constant_named_with_its_module_in_contexts` holds a
  constant of another module named with its module, passed to a function
  of its type, as `pink.lerp(graphics.LIME, 1.0)`, and followed by a
  field and the hook `hash`, in the same eleven places.
  `modules_constant_named_with_its_module_at_module_level` holds the field
  in a constant and in the defaults of a field and of a parameter, where a
  call is no constant expression. T210 of
  `docs/audit/tests-findings.md` refused the call.
- A worker builds no `text.Builder` in these programs. The place "worker"
  of `modules_qualified_names` therefore holds the three functions alone.
- The standard library in dev and release: `matrix/modules_std_plain`,
  `modules_std_aliases` and `modules_std_direct`. They import the 15
  modules under `anti.` that link no raylib and the five under
  `anti.collection.`, by path, under an alias and with a direct import.
  Each reaches an item of seven of the modules.
- `matrix/modules_file_clauses` holds the clause of the whole file, one
  before the imports and one among them, and five
  refusals `matrix/modules_file_*` hold its forms.
- `matrix/modules_count_read` holds `len()` of three collections, and
  `modules_variadic_arguments` every type a variadic argument takes, and
  `modules_variadic_argument_of_a_c_long` the two of R128.
  `modules_doc_comments` holds the two comments of documentation before
  every kind of item, and `//#` beside them as an ordinary comment.
- A `tests` block holds functions alone. No row of the table therefore has
  a cell there. A build of the matrix reads the library file of
  `<name>_lib.anti` alone, and no program of this table has one.

Across a library file, each as `<name>_modules_release` and `_dev`:

- `modules_qualified_constants`: a constant of a library named with its
  module or an alias of it, in the client and in a second library. A
  call, a field, a field and a call, `hash` and a method of a `str`
  follow it.
- `modules_items`: every kind of item a module makes public, reached by
  the name of the module, by an alias and by a direct import.
  `modules_items_stripped` runs it with a library file written with
  `--strip-docs`.
- `modules_levels`: every kind of public item of a library, from another
  module. A class below a class of the library reaches its public members.
- `modules_kinds`: one function per kind of value, which takes the kind
  and gives it back. The scalars are the eleven integers, twelve C types,
  the floats, `bool`, `char` and `str`. The parts are a slice, an
  array, a pointer, a nullable pointer, an optional value and a tuple. The
  functions are a function value, a closure, and a result and a function
  value that may fail. The types are a struct, a packed struct, a
  union, an enum and an interface. The classes are a
  class by pointer, and one that holds an `Atomic`. The rest is a type
  parameter, an error and `never`.
- `modules_field_defaults`: the default of a field of a class of a
  library, one field per kind of value a default takes.
  `modules_optional_default` holds the optional value, T085.
- `modules_diamond`: two libraries import a third and the program imports
  the two. It holds one descriptor per class, two
  module variables and one copy of a generic per type argument. Three modules
  declare a struct and a class of one name.
- `modules_generic_private`: generics of a library whose bodies reach
  the private items of their module, in copies the client compiles. The
  items are a function, a constant, a struct, an enum, a class, a generic,
  an `extern fn`, an operator and a second function.
- `modules_exports`: the items that `export` marks, reached from Anti.
- `modules_constants`: the constants of a library where a constant
  expression stands. The places are the length of an array, a constant,
  the value of an enum, the width of a bitfield and the N of `align(N)`.
  The default of a parameter and of a field and the arm of a `switch` are
  the others.

The refusals at the boundary, `error_modules_*`, one message each:

- A private item, fourteen kinds. They are a constant, a function, a
  generic function and an `extern fn`. A struct as a literal and as a
  type, a generic struct, a union and an enum follow. A class as a literal
  and as a base, an interface after `implements` and in a constraint, and
  a name of a direct import complete them. A private module variable makes the
  fifteenth, and the interface is T087.
- The members of a class of a library: six refusals
  `error_modules_member_*`. They hold a private field and function, in a
  literal and from a class below, and a private static function.
- `error_modules_direct_import_clash`, `_module_of_a_dependency`,
  `_constant_assigned`, `_function_as_a_type`, `_type_called`,
  `_export_symbol_twice`, `_missing_dependency` and `_import_cycle`, T088.
- `error_modules_library_with_main` and `_library_kind` hold what the
  driver refuses of `--lib`.

In one file, the refusals of `tests/matrix/`:

- Thirty for the forms of an `import`, of a name of a module and of a
  direct import, `matrix/modules_import_*`, `modules_module_*` and
  `modules_direct_import_*`.
- The visibility words: `matrix/modules_pub_*`, the refused levels
  `protected` and `internal` in `classes_protected_on_a_module_item`,
  `modules_internal_field` and four more, and ten `modules_export_*` for
  what `export` does not mark.
- An exported signature per kind of value C cannot hold: fifteen
  `matrix/modules_export_function_takes_*` and two `_gives_*`. Fifteen
  more hold a field of an exported struct and union, a function of an
  exported struct and an exported constant.
- An `extern fn`: its forms, its pointers and its function pointers in
  eighteen `matrix/modules_extern_function_*`, four of them T089. Six
  `matrix/modules_variadic_argument_*` hold the types of a variadic
  argument.
- The `link` line: `modules_link_*`.

C in both directions:

- `program_abi_ctypes`, with `_dev` and `_memory_checks`: each of `c.char`
  to `c.wchar`, `c.float` and `c.double` to a function of C and back. A
  type crosses alone, at its limits, among fourteen arguments and in a
  struct by value. It crosses through a pointer, through a callback and as
  a variadic argument as well. C then calls fourteen functions the program
  exports.
- `clib_ctypes` and `clib_ctypes_shared`: one C program calls a library
  that takes and gives every C type, built with `--lib static` and with
  `--lib shared`.

Where two rules meet, and where three do:

- A class of a library, a field of type `?T` and its default:
  `modules_optional_default`, T085.
- A generic of a library, a private item of its module and a copy the
  client compiles: `modules_generic_private`.
- Two libraries, a generic of a third and one type argument:
  `modules_diamond`.
- An `extern fn`, a function pointer and a closure:
  `matrix/modules_extern_function_takes_a_closure`, `_takes_a_literal` and
  `_takes_a_parameter`.
- An exported struct, a function of its body and a type C cannot hold:
  `matrix/modules_export_struct_function_takes_a_str`.

### Checks

The compile-time checks of "Compile-time checks of 2026-10-20" in
`docs/decisions.md` are a row each. C3 is a sweep and no check, and its row
holds the `else` of a `let` that reaches its end, a form that stands in
every context. A cell of the first table names the refusal of the check in
that context. Each refusal holds the one message of its check. A refusal in
a `tests` block is a case of `tests/errors/` that passes `--front-end
--tests`. Nine contexts apply: the eight of the first table and
the `tests` block. The other five contexts of "The contexts" hold no form
a check names apart from these.

| Check | Held, with the source that holds its refusal | Open |
|---|---|---|
| E1, `escaping-local` | loop body `matrix/checks_escaping_local_in_a_loop_body`, switch arm `matrix/checks_escaping_local_in_a_switch_arm`, `defer` `matrix/checks_escaping_local_in_a_defer`, catch handler `matrix/checks_escaping_local_in_a_catch_handler`, closure `matrix/checks_escaping_local_in_a_closure`, generic body `matrix/checks_escaping_local_in_a_generic_body`, method `matrix/checks_escaping_local_in_a_method`, `tests` block `errors/checks_escaping_local_in_a_tests_block` | worker: `K-3` refuses the module variable the form stores into |
| C3, the paths: the `else` of a `let` | loop body `matrix/checks_paths_let_else_in_a_loop_body`, switch arm `matrix/checks_paths_let_else_in_a_switch_arm`, `defer` `matrix/checks_paths_let_else_in_a_defer`, catch handler `matrix/checks_paths_let_else_in_a_catch_handler`, closure `matrix/checks_paths_let_else_in_a_closure`, worker `matrix/checks_paths_let_else_in_a_worker`, generic body `matrix/checks_paths_let_else_in_a_generic_body`, method `matrix/checks_paths_let_else_in_a_method`, `tests` block `errors/checks_paths_let_else_in_a_tests_block` | none |

A cell of the second table names a program that holds, in each context,
the forms the check lets through. Each runs in dev mode, in release mode
and with `--memory-checks`, and the three print the same lines. The module
`anti-test/com/example/checks` holds one test per check in a `tests` block,
which `anti_test_checks` runs.

| Check | Held, with the program that holds what it lets through | Open |
|---|---|---|
| E1, `escaping-local` | `matrix/checks_escaping_local_passes_in_contexts` in the eight contexts, `tests` block `anti-test/com/example/checks` | worker: `K-3` refuses the module variable the form stores into |
| C3, the paths: the `else` of a `let` | `matrix/checks_paths_let_else_passes_in_contexts` in the eight contexts, `tests` block `anti-test/com/example/checks` | none |

### The rules of decisions 19 to 27

"Language rules" under "Decisions of 2026-10-11" in `docs/decisions.md`
holds nine rules that the test run tests. No expected output under `tests/`
held a refusal of any of them on 2026-10-12, so every cell was open. Where
antic 0.2.0 does otherwise, the test becomes an expected failure by decision
30. A matrix step writes its tests into the last column.

| Decision | Area | The refusal or the check | State |
|---|---|---|---|
| 19 | flow, errors | `return`, `break`, `continue`, `fail` and `try`, each inside a `defer` | T001, the refusals `matrix/flow_*_in_defer` and `_out_of_defer` that "Flow" names |
| 20 | errors | a `catch` handler of a value that can reach its end | T044, the nine refusals `matrix/errors_handler_reaches_its_end_*`, `matrix/errors_handler_of_*_reaches_its_end` and `matrix/errors_handler_without_a_name_reaches_its_end`, and the program `matrix/errors_handler_exits` for the ways a handler may end |
| 21 | errors | `try` on an optional, with a message that names `let ... else` and `??` | T045 for a call that the checker takes and T046 for the message of the others, the five refusals `matrix/errors_try_on_an_optional_*` |
| 22 | ownership | `return` of a field that is a class value | T037, `matrix/ownership_return_of_a_field_copies_a_class_with_an_own_field`, and `matrix/ownership_return_through_a_pointer_copies` and `matrix/ownership_return_of_an_element_copies` for `*p` and an element |
| 24 | values, types | a constant index past the end of a fixed array | T016, the refusal `matrix/values_index_past_end`, and `matrix/types_array_field_index_past_end`, `matrix/types_array_inner_index_past_end` and `matrix/types_array_write_past_end` for a field, an inner array and a write |
| 24 | values, ownership | `xs[lo..hi]` past the length, trapped in dev mode | T017, the test `check_slice_range` of `traps/slice_range`, and `check_slice_of_slice_range`, `check_slice_range_reversed` and `check_slice_range_negative` for a slice of a slice, a low bound above the high one and one below zero |
| 25 | modules | a write of the number of elements of a collection outside its module | T090. v2 has no `count`, and the program `matrix/modules_count_read` reads the number through `len()` |
| 26 | modules | a `str` in the signature of an `extern fn` | T089, the five refusals `matrix/modules_extern_function_takes_a_str`, `_gives_a_str`, `_callback_takes_a_str`, `_takes_a_pointer_to_a_str` and `matrix/modules_variadic_extern_function_takes_a_str` |
| 27 | classes | a class with an `abstract fn` that is not `abstract` | T064, the refusal `matrix/classes_open_functions_without_abstract` |
| 27 | classes | a direct call of `destruct` | the refusal `matrix/ownership_destruct_called_directly`, and T068, the refusal `matrix/classes_super_destruct_called_directly` for `self.super.destruct()` |
| 27 | classes | `mutable` on a field of a plain class | T065. v2 drops `mutable` with the singletons, and `matrix/classes_mutable_field_is_refused` holds its refusal |
| 27 | classes | an atomic `f64` | T059. v2 holds an atomic in `thread.Atomic`, and `matrix/threads_atomic_of_no_integer` refuses an `f64` there |
| 27 | classes | `==` on pointers of two unrelated classes | T066, the refusals `matrix/classes_equal_pointers_of_unrelated_classes` and `matrix/classes_unequal_pointers_of_unrelated_classes` |
| 27 | values | `<` on an enum, which stays refused | the refusal `matrix/values_less_on_enum` |
| 27 | values | `+=` on a type with `operator fn add`, which is not derived | the refusals `matrix/values_compound_on_operator_add` and `matrix/values_compound_on_generic` |

antic has a message for the direct call of `destruct` already, and the
step `ownership` wrote the refusal that expects it.

## The contexts of the definition of done

The table "Definition of done" of `docs/v2-spec.md` names five contexts a
feature of v2.0 must work in. The matrix holds each of them as follows:

- Dev and release: every program of the matrix runs as `_dev`, `_release`
  and `_memory_checks` and compares one expected file, so it holds this
  context by itself.
- Across a library file: `<name>_lib.anti` beside the program
  `<name>.anti` is the library module `matrix.<name>_lib`, which the
  program imports. `run_program.cmake` compiles it with `-I tests` to
  `<work>/matrix/<name>_lib.antl` before the program, and with `--dev` to
  its dev object as well. The release and memory-checks runs link the
  library file, and the dev run links the dev object. The library has no
  expected file of its own. `matrix_files` refuses a library that has one,
  and a library beside no program.
- C header: `<name>_lib.h` beside that library is its header.
  `matrix_<name>_header` runs `tests/runners/run_matrix_header.cmake`,
  which writes the header with `antic --lib static`, compares it byte for
  byte and compiles a C file that includes it under the warnings of
  `tools/warnings.cmake`.
- In a generic and JSON: a program that holds the feature inside a generic
  or saves and loads it with `anti.json`. Neither needs a runner of its
  own.

`harness_library_file` holds the two runners and no feature of the table.

A test names the cells it holds with a line of its source, anywhere in a
`.anti` file under `tests/`:

```text
// done: T-1 libfile generic dev_release
```

The rule id is the first one of the column "Rules" of the row, so `T-1`
names the numbers and `S-20` the iteration hooks. The words after it are
contexts: `libfile`, `generic`, `dev_release`, `header` and `json`, after
the columns of the table. A file outside the matrix names a cell that its
own runner holds, as a client of `tests/modules/` names `libfile` or a
module of `tests/anti-test/` the cells of `tests` blocks.

A cell that starts with "n/a" requires nothing and gives its reason, as
"n/a: no data". Every other cell requires a test. A cell that starts with
what works requires a test of that part, as "fixed array fields. n/a for
slices: `P-10` refuses them" does. Its later "n/a" names the part it leaves
out and gives the reason after a colon. A reason holds a word other than
"n/a".

Two limits hold for every test, and the guard checks a part of each:

- A test that is a known failure holds no cell. The guard refuses a
  `// done:` line in a file of the matrix that has a test in
  `tests/known-failures.txt`, on whatever host the defect shows. For a
  test outside the matrix the author keeps the rule.
- `dev_release` needs a run in dev mode and one in release mode. A program
  of `tests/programs/` runs in release mode alone by default. It names
  `dev_release` only when a list of `tests/CMakeLists.txt` gives it the dev
  mode as well. The guard refuses the context in `tests/errors/`, which
  holds refusals.

`done_covered` runs `tests/runners/run_done_covered.cmake`. It reads the
table and the `// done:` lines, and `tests/done-open.txt` lists the
required cells that no test names yet, one `<rule id> <context>` per line.
On 2026-12-02 the table has 36 rows and 135 required cells, and the list
holds all of them. A line leaves the list in the commit that adds its
test. The guard fails when:

- A required cell has no test and no line.
- A line names a cell that a test names.
- A line names no required cell of the table, or stands twice.
- A test names a feature, a context or a cell the table does not require.
- A program of the matrix names `libfile` without its library, `header`
  without the header of its library, or a refusal names `libfile`,
  `header` or `dev_release`. A library of the matrix names no cell.
- A file of the matrix with a known failure names a cell, or a refusal of
  `tests/errors/` names `dev_release`.
- The table has other columns, or a row has no rule id or the first rule
  id of another row.
- A cell starts with "n/a" and gives no reason after `n/a: `, or a later
  "n/a" gives none after `n/a for <part>: `.

`done_covered_runner` builds a small tree for each of these cases and runs
the runner on it.

A change of `docs/v2-spec.md` alone selects no test in `./c test changed`.
The commit that changes it runs the guard as well, with
`ctest --test-dir build/host -R '^done_covered$'`.

## The two guards

Two tests hold what the matrix cannot: the messages and the options.

`diagnostics_covered` runs `tests/runners/run_diagnostics_covered.cmake`:

- It reads every message that `src/antic/` gives through `diagnostics_add`
  and `diagnostics_warn`. Seven functions hand a text on to those two, and
  the table `TEXTS_ANTIC` of the runner names them.
- It reads every text that `src/anti/` writes to stderr with `fprintf`,
  `fputs` and `vfprintf`, and through the three functions of `TEXTS_ANTI`.
- A message is its format. A conditional gives one message per branch, and
  a macro between the pieces of a literal is replaced by its text.
- The format turns into a pattern, in which a conversion matches any text
  of one line.
- The expected outputs are the `.err`, `.expected`, `.pattern` and
  `.warnings` files under `tests/`, the CMake files and the C files of
  `tests/unit/`.
- A message of antic must stand whole in one: after `error: `, `warning: `
  or a `"`, and before the end of the line, a ` [name]` or a `"`.
- A message of anti that ends its line must end there in the output.
- A format of anti with fewer than two words beside `anti:` hands a text on
  and is no message.

`options_covered` runs `tests/runners/run_options_covered.cmake`:

- It reads every `strcmp(arg, "-...")` of `src/antic/main.c` as an option.
- It reads `src/anti/main.c` function by function. `strcmp(argv[1], ...)`
  names a command or an option of anti itself, `strcmp(argv[2], ...)` a
  sub-command and every other comparison with `-...` an option. The function
  names the command, as `doc_command` and `build_options` do.
- It asks ctest for the command line of every registered test. A unit of
  antic is passed when a line holds the path of antic and the option.
- A unit of anti is passed when a line holds the path of anti, the command
  and the option in that order.
- A runner under `tests/` passes a unit of antic when it holds `${ANTIC}`
  and the option.
- It passes a unit of anti when one of its commands holds the command of
  anti and then the option, and the runner holds `${ANTI}`.
- An option also counts in a runner that gives anti that one command alone.
- It counts in a function of a runner that adds it to its `${ARGN}`, when a
  call of the function holds the command.

Each guard reads a list of what is open, `tests/diagnostics-open.txt` and
`tests/options-open.txt`, and fails in four cases:

- A message or an option is neither covered nor listed.
- A line names one that a test covers, so the line must go.
- A line names nothing of the sources.
- A line stands twice.

The diagnostics guard fails in a fifth case: the text of a call is a variable,
in a function the runner does not know. A new function that hands a format on
therefore cannot hide its callers.

`diagnostics_covered_runner` and `options_covered_runner` build a small tree
for each of these cases and run the runner on it.

What the guards do not see:

- The messages that the driver of antic prints with `fprintf`, such as
  `antic: unknown option`. The four functions do not give them.
- A message that reaches a test in part. A runner that looks for
  `is no archive` does not hold `anti: %s is no archive`.
- A message cut at 159 bytes, the room of `struct diagnostic`.
- An option that only a variable of a runner holds.
- The values of an option, such as `static` and `shared` of `--lib`.
- An option that anti passes to antic by itself, such as `--dependency`.
  A test must pass it to antic to count.

## What no test reaches

`./c coverage` measures what the suite reaches. The guards that the
coverage steps found reached by no input, and that Eddie kept, stand in
`docs/notes/unreached-guards.md` with the reason for each.

## Counts

On 2026-10-12, at antic 0.2.0:

- 100 keywords, 64 symbols and 27
  contextual words.
- 10 item kinds, 22 statement kinds, 38 expression kinds and 10 type kinds
  in `src/antic/ast.h`.
- 206 rows in the matrix. 2313 cells are held and 25 are
  open. Of the kinds, 1484 are held and 8 are open. The review of
  2026-10-13 counted the cells of every table again. It found 58 held cells
  in the area classes, where the table of the areas said 59. It filled the
  one open cell of the area flow: a `return` of a value in a `tests` block
  stands in an anonymous function of a test. The step `flow` filled
  its area after the count of 840 held cells and 578 held kinds. The step
  `values` filled its area after the count of 1157 held cells and 622 held
  kinds. The step `types` filled its area after the count of 1613 held
  cells. Its 20 open cells cannot exist, and each states why. The step
  `ownership` filled its area after the count of 1676 held cells and 1237
  held kinds. Its one open cell cannot exist, and it states why. The step
  `errors` filled its area after the count of 1845 held cells and 1317
  held kinds. The step `threads` filled its area after the count of 1969
  held cells and 1347 held kinds. Its 4 open cells and its 7 open kinds
  cannot exist, and each states why. The step `classes` filled its area
  after the count of 2300 held cells, and no cell of it stays open. The
  step `modules` filled its area after the count of 2312 held cells, and
  no cell of it stays open.
- No open cell for the rules of decisions 19 to 27.
- 748 messages: 581 expected by a test and 167 open. antic gives 598 with
  29 open, and anti 150 with 138 open.
- 134 options and commands: 126 passed by a test and 8 open.

On 2026-10-13, after the last step of the test run:

- 748 messages: 731 expected by a test and 17 open. antic gives 598 with 6
  open, and anti 150 with 11 open. Each open line states why it stays.
- 134 options and commands: 134 passed by a test and none open.

On 2026-10-24 the step of the checks in their contexts added the area
checks: 16 rows, whose 176 cells are held and none open. Three of them are
held by a known failure, T194 and T196.
- `matrix/values_index_on_a_pointer` holds the refusals of an index, a part and
  a sum of a pointer. `matrix/values_addresses_of_places` holds the places that
  `&` takes and the slice of a pointer [S-6].
- `matrix/types_as_of_numbers_and_views`, `matrix/types_view_of_an_object` and
  `matrix/types_conversion_without_as` hold `as` between numbers, from `bool`
  and between pointers [T-13].
- `matrix/flow_for_copies_and_addresses` and
  `matrix/flow_for_variable_address` hold the read-only variable of a `for`
  [S-19].
- `matrix/values_constants_that_dev_mode_would_stop` holds a constant for each
  check of dev mode that antic refuses [B-4].
