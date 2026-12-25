---
title: "Values"
description: "The types and literals of Anti, variables and constants, integers that wrap, overflow checks, floats, text and bytes, patterns, tuples and inference."
summary: "Types, literals, variables and constants, integers with `+%` and the overflow checks of dev mode, floats, `str` and `[]byte` with their layout, pattern literals, tuples and type inference, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 30
tags: [compilers, programming-languages]
keywords: [types, literals, integer overflow, wrapping arithmetic, strings, regular expressions, tuples, type inference]
---

Every program works with values: numbers, texts, answers of yes or no. This chapter describes the ones that are built into Anti, how to name them and how to compute with them.

Each section opens with "In short": what the feature is for, a small program and its cost. Read those nine parts and the last section first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost. Come back to them when a program needs them.

| You want to | Section |
|---|---|
| choose a type for a number, or convert one | [Types and literals](#types-and-literals) |
| name a value | [Variables and constants](#variables-and-constants) |
| compare, or combine tests | [Operators](#operators) |
| count, divide or work with bits | [Integers](#integers) |
| compute with fractions | [Floats](#floats) |
| cut, search or build a text | [Text and bytes](#text-and-bytes) |
| find a shape in a text | [Pattern literals](#pattern-literals) |
| give two results from a function | [Tuples](#tuples) |
| know when to write a type | [Type inference](#type-inference) |
| read `*T`, `&x`, `[3]int` and `[]int` | [Pointers, arrays and slices in short](#pointers-arrays-and-slices-in-short) |

Three rules hold in the whole chapter. A type has the same size on every machine. No number converts to another type without `as`. A dev build stops where a signed result does not fit its type, and a release build wraps.

The examples declare small functions. `fn add(a: int, b: int) -> int { return a + b; }` has two parameters and gives an `int`, and [chapter 5]({{% relref "05-functions" %}}) describes functions. [Chapter 8]({{% relref "08-structs-enums" %}}) covers structs and enums, and [chapter 12]({{% relref "12-memory" %}}) covers arrays and slices.

## Types and literals

### In short

Every value has a type, which says what it holds and how many bytes it takes. `int` is a whole number and `f64` a number with a fraction. `bool` is `true` or `false`, and `char` is one character. A number never turns into another type by itself. You write the conversion with `as`.

```anti
//! name: fruit
import anti.io;

fn main() -> int
{
	let apples = 5;
	let price = 1.25;
	let grade = 'A';
	let fresh = true;
	let total = apples as f64 * price;
	io.println(f"{apples} apples of grade {grade} cost {total}, fresh: {fresh}");
	return 0;
}
```

```text output
5 apples of grade A cost 6.25, fresh: true
```

`apples` is an `int` and `price` an `f64`, so the multiplication needs `apples as f64`. Without it the compiler refuses the line and names both types. A number that you write follows the same rule: `1` is a whole number, so write `1.0` for an `f64`.

Cost: a value takes the bytes of its type, 8 for an `int` and 1 for a `bool`. A conversion takes one instruction or a few and allocates nothing.

### What you know

Java has eight primitive types of fixed width, an `int` of 32 bits and a `char` that is one UTF-16 code unit. It widens a number implicitly, as from `int` to `long`. In C and C++ the width of `int` and `long` depends on the platform, and `char` is signed on some and unsigned on others. Both promote a narrow integer to `int` before arithmetic. All three fix the type of a literal with a suffix such as `L`, `u` or `f`.

### The feature

The scalar types have fixed widths, and two of them have a second name.

| Type | Second name | Bits | Values |
|---|---|---|---|
| `i8`, `i16`, `i32`, `i64` | `int` for `i64` | 8 to 64 | signed, two's complement |
| `u8`, `u16`, `u32`, `u64` | `byte` for `u8` | 8 to 64 | unsigned |
| `f32`, `f64` | | 32, 64 | IEEE 754 binary |
| `bool` | | 8 | `true` and `false` |
| `char` | | 32 | one Unicode scalar value |

The compound types are `str`, the array `[N]T`, the slice `[]T` and the pointers `*T` and `?*T`. The optional `?T`, the function type `fn(A) -> R` and the tuple `(A, B)` complete them. The C types `c.int`, `c.long` and the others exist for bindings and stand in [chapter 17]({{% relref "17-c-interop" %}}).

A literal has no suffix. It takes its type from where it stands, and an integer literal without such a context is an `int`, a float literal an `f64`.

| Literal | Forms | Rules |
|---|---|---|
| Integer | `42`, `1_000_000`, `0xFF_FF` | `_` stands between two digits. The prefix `0x` is lower case. No `0b`, no octal, no leading `0` |
| Float | `3.14`, `1.0e9`, `1.5E-3` | digits on both sides of the `.`, so `1.`, `.5` and `1e9` are no literals |
| Character | `'q'`, `'\n'`, `'\u{1F600}'` | exactly one character |
| Boolean | `true`, `false` | |
| Array | `[1, 2, 3]`, `[0; 16]` | `[v; n]` copies `v` into `n` elements, and makes each one in its place where `v` is a class value |

A literal must fit its type. The checker reads `-128` as one value, so it fits an `i8`.

```anti
let count = 42;
let small: i8 = -128;
let mask: u32 = 0xFFFF_0000;
let ratio = 3.14;
let half: f32 = 0.5;
let letter = 'q';
let smile = '\u{1F600}';
let zeros = [0; 16];
let bytes: [3]u8 = [1, 2, 3];
```

No number converts to another type by itself. `x as T` converts, between any two integer types, between an integer and a float and between the two float types. A `bool` converts to an integer and not back. A `char` converts to `u32` and back, and to no other type.

```anti
let narrow: i32 = 70000;
let wide: int = narrow as int;
let real = narrow as f64;
let whole = 2.9 as int;
let code = 'q' as u32;
let back = 113 as u32 as char;
let one = true as int;
```

The two operands of a binary operator have one type. A literal operand takes the type of the other operand.

```anti
let b: u8 = 200;
let c = b + 1;
let d: u8 = c;
```

The checker refuses each of the following.

```anti refused
//! error: `300` does not fit `i8`
let x: i8 = 300;
```

```anti refused
//! error: a float literal needs digits on both sides of `.`
let big = 1e9;
```

```anti refused
//! error: a decimal literal other than 0 does not start with 0
let mode = 0755;
```

```anti refused
//! error: expected `i64`, found `i32`
let x: i32 = 5;
let y: i64 = x;
```

```anti refused
//! error: the operands of `+` have the types `i32` and `int`
let x: i32 = 1;
let y: int = 2;
let z = x + y;
```

```anti refused
//! error: expected `f32`, found an integer literal
let x: f32 = 1;
```

```anti refused
//! error: cannot convert `char` to `int`
let c = 'a';
let n = c as int;
```

```anti refused
//! error: cannot convert `int` to `bool`
let flag = 1 as bool;
```

### How antic builds it

A scalar value has no header and no box. It is its bytes. They stand in a register while an expression uses them and in a slot of the frame for a local. A field or an element stands inline in its struct, array or object. Each scalar type is one type of the IR and one type of LLVM, on every target.

| Anti | IR of antic | LLVM |
|---|---|---|
| `bool` | `i8` | `i8`, with the range 0 to 1 on a result |
| `i8`, `u8` | `i8` | `i8` |
| `i16`, `u16` | `i16` | `i16` |
| `i32`, `u32`, `char` | `i32` | `i32` |
| `i64`, `u64` | `i64` | `i64` |
| `f32` | `f32` | `float` |
| `f64` | `f64` | `double` |
| `*T`, `?*T` | `ptr` | `ptr` |

Signedness stands in the operation and not in the type: `sdiv` or `udiv`, `sext` or `zext`. A literal is an operand of an instruction and has no code of its own.

```anti
//! name: lits
import anti.io;

fn count() -> i32
{
	return 42;
}

fn ratio() -> f32
{
	return 0.5;
}

fn letter() -> char
{
	return 'q';
}

fn flag() -> bool
{
	return true;
}

fn main() -> int
{
	if count() == 42 && ratio() == 0.5 && letter() == 'q' && flag() {
		io.println("all four");
	}
	return 0;
}
```

```text output
all four
```

```llvm excerpt=lits target=linux-x86_64 mode=dev
define hidden noundef i32 @lits.count() #0 {
b0:
  ret i32 42
}
...
define hidden noundef float @lits.ratio() #0 {
b0:
  ret float 0x3FE0000000000000
}
...
define hidden noundef i32 @lits.letter() #0 {
b0:
  ret i32 113
}
...
define hidden noundef zeroext range(i8 0, 2) i8 @lits.flag() #0 {
b0:
  ret i8 1
}
```

`ret i32 42` returns the literal as an immediate value. `0x3FE0000000000000` is 0.5, which the text writes as the bits of a `double` for both float types. `'q'` is the `i32` 113, its code point. `true` is the `i8` 1. `zeroext` says that the caller may read the byte as a full register. `range(i8 0, 2)` says that it is 0 or 1.

`llvm_emit_call.c` writes a narrow integer parameter or result with `signext` or `zeroext`, by the signedness of its type.

Where it lives: `src/antic/lexer.c` reads a literal. `sema_const.c` and `sema_expr.c` of `src/antic/` give it its type and check that it fits. `src/antic/types.c` holds the types and `src/antic/layout.c` their sizes. `lower_cast` of `src/antic/lower_expr.c` lowers `as`.

### What it costs

The program prints `size_of` of each type. The numbers hold on all six targets.

```anti
//! name: sizes
import anti.io;

fn show(name: str, bytes: int)
{
	io.println(f"{name:<10}{bytes:>5}");
}

fn main() -> int
{
	show("bool", size_of(bool));
	show("byte", size_of(byte));
	show("i16", size_of(i16));
	show("i32", size_of(i32));
	show("int", size_of(int));
	show("f32", size_of(f32));
	show("f64", size_of(f64));
	show("char", size_of(char));
	show("*int", size_of(*int));
	show("[4]i16", size_of([4]i16));
	show("[1000]i32", size_of([1000]i32));
	show("[1000]int", size_of([1000]int));
	return 0;
}
```

```text output
bool          1
byte          1
i16           2
i32           4
int           8
f32           4
f64           8
char          4
*int          8
[4]i16        8
[1000]i32  4000
[1000]int  8000
```

| Cost | Dev | Release |
|---|---|---|
| Bytes per value | the table above | the same |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| A literal | an immediate operand | the same |
| A widening `as` | one `sext`, `zext` or `fpext` | the same |
| An `as` between a signed and an unsigned type | a compare with 0 and a branch, beside the range check of a narrowing one. None from an unsigned type to a wider signed one | no check |
| A narrowing `as` between integers | one `trunc`, and a conversion back, a compare and a branch for the range check | one `trunc` |

`size_of` is folded at compile time and costs nothing at run time. The integer section below shows the range check of a narrowing `as`.

The `f"..."` of `show` is written straight to the standard output, with no text on the heap. The programs of the guide print that way, and "Text and bytes" below describes the form.

The width of an integer is a choice of memory. `int` is the type of every length and index: `s.len`, `xs.len` and the variable of `for i in 0..n` are each an `int`. A count or an index kept in an `int` therefore needs no `as`. A narrower type pays where many values stand side by side, as the last two lines of the program show: `[1000]i32` takes half the bytes of `[1000]int`. Each use of a narrow value beside an `int` costs one `as`, and a narrowing `as` carries a range check in dev mode. `byte` holds raw data and `char` one code point. A text is a `str` of UTF-8, one to four bytes per character, where an array of `char` takes four for every one.

### Pitfalls

For a Java programmer:

- `int` is 64 bits. The 32-bit types are `i32` and `f32`.
- `char` is 32 bits and holds a whole code point, never half of a surrogate pair.
- `byte` is unsigned, 0 to 255.
- No widening happens by itself. An `i32` passed where an `int` is expected is an error.
- No suffix exists. `1L` and `1.5f` are errors, and the type comes from the context.

For a C programmer:

- No integer promotion happens. `b + 1` on a `u8` is a `u8` and wraps at 256.
- `char` is no byte. A byte is `byte`, and `'a'` is a `char` that converts to `u32` alone.
- A leading `0` is an error, not octal.
- `1e9`, `1.` and `.5` are errors. The literal is `1.0e9`.
- A `bool` is no integer. `if n` on an `int` is an error, and the test is `if n != 0`.

For a C++ programmer:

- No implicit conversion exists in either direction. A narrowing and a widening one are both written `as`.
- A float literal for an `f32` needs no `f`, and an integer literal is never a float.
- `'ab'` is an error. A character literal holds one character.

## Variables and constants

### In short

`let` makes a variable, which you may change. `const` names a value that is known when the program is compiled and never changes. A variable always has a value from its first line, so no program reads one that was never set.

```anti
//! name: countdown
import anti.io;

const LIVES: int = 3;

fn main() -> int
{
	let lives = LIVES;
	while lives > 0 do {
		io.println(f"{lives} of {LIVES} left");
		lives -= 1;
	}
	return 0;
}
```

```text output
3 of 3 left
2 of 3 left
1 of 3 left
```

Use a `const` for a number that has a meaning, such as a limit or a size, and a `let` for everything that a program works out.

Cost: a variable takes a register, a place inside the processor, or a few bytes of the stack. The stack is the memory of the functions that are running. A number in a `const` takes no memory, since the compiler writes it into each line that uses it.

### What you know

Java refuses to read a local before it is assigned, and `final` makes a local single-assignment. C and C++ leave a local without an initialiser indeterminate. A `const` object of C has storage and an address, and `constexpr` of C++ is a value the compiler computes.

### The feature

`let` declares a local variable and always initialises it. The type is optional when the initialiser gives one.

```anti
let x = 5;
let y: f32 = 1.0;
x = x + 1;
y = 2.0;
```

A local is mutable. Its type never changes, so `x = "five"` after `let x = 5;` is an error. A local lives until the end of its block.

`const` declares a constant. It names its type, and its value is a constant expression: literals, other constants, operators, `as`, `size_of`, `.len` of a constant `str` and `.len` of a fixed array that a variable, a parameter or a field holds. The array a call gives and an element at an index that is no constant give none. A constant expression also holds an enum value, `none`, and a struct, a tuple or an array literal of constant expressions. A function is not one. A constant stands at module level, in a block, or in the body of a struct, an enum or a class. Inside such a body its bare name reaches it, in the fields, their defaults and the functions, and outside it `Name.NAME` does. A local or a parameter of the same name wins over the constant. `pub const` makes one of a module visible to importers.

```anti
class Limits
{
	pub const MAX: int = 64;
}
const STEP: int = 2;
const BYTES: int = STEP * size_of(int);
const NAMES: [2]str = ["on", "off"];
let m = Limits.MAX + BYTES;
```

A module declares variables. `let name: T = value;` at module level is a module variable, private to its module unless it is `pub`, and an importer reads and writes a `pub let` as `m.name`. Its value is a constant expression, or the name of a function where its type is a function type, and the object of the module holds it before `main` runs. A module variable holds no class value, and a variable of a pointer type is `?*T` and starts as `none`. The body of a worker names no module variable, since another thread runs it.

```anti
//! name: calls
pub let calls: int = 0;

fn count() -> int
{
	calls += 1;
	return calls;
}
count();
let n = calls;
```

```anti refused
//! error: a module variable of a pointer type is `?*T`
pub let best: *int = none;
```

A name may be declared again in an inner block, with any type. The inner name hides the outer one until its block ends. A parameter may be hidden the same way in the body of its function.

The program below uses a module constant, a block constant and a hidden name. It marks one function `export fn`, as later examples do. An exported function keeps its plain name and stays in the release module, so a release excerpt can show it. [Chapter 17]({{% relref "17-c-interop" %}}) describes `export fn`.

```anti
//! name: consts
import anti.io;

const LIMIT: int = 64;
const GREETING: str = "tea";

export fn limit() -> int
{
	const HALF: int = LIMIT / 2;
	let n = HALF;
	n += LIMIT;
	return n;
}

fn main() -> int
{
	let n = limit();
	{
		let n = GREETING;
		io.println(n);
	}
	io.println(f"{n}");
	return 0;
}
```

```text output
tea
96
```

The checker refuses each of the following.

```anti refused
//! error: expected `=`
let x: int;
```

```anti refused
//! error: `x` is already declared in this block
let x = 5;
let x = 6;
```

```anti refused
//! error: expected `int`, found `str`
let x = 5;
x = "five";
```

```anti refused
//! error: expected `:`
const A = 5;
```

```anti refused
//! error: a variable is not a constant expression
fn next() -> int
{
	let n = 3;
	const B: int = n + 1;
	return B;
}
```

```anti refused
//! error: a call is not a constant expression
fn f() -> int { return 1; }
const A: int = f();
```

```anti refused
//! error: cannot assign to this expression
const A: int = 5;
A = 6;
```

```anti refused
//! error: a constant has no address
const LIMIT: int = 64;
let p = &LIMIT;
```

### How antic builds it

A local whose address is never taken is a temporary of the IR. In the LLVM text each temporary is an `alloca` in the entry block, a store per assignment and a load per use. A local whose address is taken with `&`, and every struct, array, `str` and tuple, is a `slot` of the IR, an `alloca` of its bytes.

A constant that is a number has no storage. The checker computes its value, and each use is that value as a literal. This is `limit` of the program above in dev mode.

```llvm excerpt=consts target=linux-x86_64 mode=dev
define internal noundef i64 @limit() #0 {
b0:
  %t0 = alloca i64, align 8
  %t1 = alloca i64, align 8
  %t2 = alloca ptr, align 8
  store i64 32, ptr %t0, align 8
  %v0 = call { i64, i1 } @llvm.sadd.with.overflow.i64(i64 32, i64 64)
  %v1 = add nsw i64 32, 64
```

`%t0` is `n`. `store i64 32` is `let n = HALF;` with `HALF` already computed as 32. `LIMIT` is the `64` in the addition. The module holds no global for `LIMIT` or `HALF`. The addition is not folded in dev mode, since it carries the overflow check.

In release mode `opt` turns the three `alloca` into values in registers and folds the function to its result.

```llvm excerpt=consts target=linux-x86_64 mode=release
define internal noundef i64 @limit() #0 {
b0:
  ret i64 96
}
```

A `str` constant is the global of its literal, shared with every equal literal of the module. `GREETING` and a `"tea"` written elsewhere in the module are one global.

Where it lives: `sema_const.c` of `src/antic/` computes a constant expression, and `lower_stmt.c` lowers a `let`. `src/antic/llvm_emit_function.c` writes the `alloca` of each temporary and slot.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| A scalar local | one stack slot of its size, a store per write and a load per read | a register, or nothing when `opt` folds it |
| A scalar constant | 0 bytes. Each use is an immediate operand | the same |
| A `str` or array constant | its bytes once in the read-only data | the same |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks | none for the declaration | none |

Initialising every local costs one store in dev mode. In release mode `opt` removes a store that no read follows.

A value known at compile time belongs in a `const`. It costs no slot, no store and no load in either mode, and a use folds into the instruction that reads it. A `let` of the same value is a slot and a store in dev mode, which a release build folds as well. A `const` of a class body and one of the module cost the same and differ in the name that reaches them. A module variable is a global of the executable, named `calls.calls` in the LLVM text of the block `calls` above. A use of one is a plain load or store in both modes.

```llvm excerpt=calls target=linux-x86_64 mode=dev
  store ptr @calls.calls, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load i64, ptr %v0, align 8
```

The three lines read `calls` in `count`. Dev mode keeps the address of the global in a slot, and a release build uses it directly.

### Pitfalls

For a Java programmer:

- A `let` is never `final`. The one read-only name is a `const`, and its value is known at compile time.
- An inner block may declare a name of an outer block again. Java refuses that for locals.

For a C programmer:

- No local is uninitialised, and no flag turns the initialisation off.
- A `const` is no object and has no address, as an `enum` constant of C. A number takes no storage. A `str` or an array has its bytes in the read-only data.
- A `const` needs its type written.

For a C++ programmer:

- `const` means `constexpr`. A value computed at run time is a `let`.
- `let` is no `auto` for a reference. It always makes a new variable with a copy of the value.
- A function call is no constant expression, so no `constexpr` function exists.

## Operators

### In short

Operators compute with numbers, compare values and combine tests. They bind as in C, so `2 + 3 * 4` is 14. `&&` means and, `||` means or, and `!` means not. A condition is always a `bool`, so a number does not count as true or false.

```anti
//! name: shop
import anti.io;

fn is_open(hour: int, holiday: bool) -> bool
{
	return hour >= 9 && hour < 17 && !holiday;
}

fn main() -> int
{
	io.println(f"at 12: {is_open(12, false)}, at 20: {is_open(20, false)}");
	io.println(f"on a holiday: {is_open(12, true)}");
	return 0;
}
```

```text output
at 12: true, at 20: false
on a holiday: false
```

`&&` stops at the first part that is false. At 20 o'clock the test of `holiday` never runs.

Cost: one instruction for most operators. A test with `&&` or `||` may add a branch, an instruction that jumps when a condition holds.

### What you know

Java, C and C++ share one precedence table, in which `&` binds looser than `==`, so `x & 1 == 0` of C tests `x & (1 == 0)`. Java evaluates the operands and the arguments of a call from left to right. C leaves that order unspecified, and C++ fixed it in C++17 for some operators, as `<<` and `=`, but not for the arguments of a call. All three have `?:`, `++` and `--`, and an assignment is an expression whose value can be used.

### The feature

The binary operators bind in the order of the table, from the loosest to the tightest. Each level groups from left to right, apart from `??`, which groups from the right.

| Binds | Operators |
|---|---|
| loosest | `\|\|` |
| | `&&` |
| | `\|` |
| | `^` |
| | `&` |
| | `== !=` |
| | `< <= > >=` |
| | `??`, from the right |
| | `<< >>` |
| | `+ - +% -%` |
| | `* / % *%` |
| | `as` and `as?` |
| | `- ! ~ & *` before an operand |
| tightest | `.`, a call and an index after an operand |

The order is that of C. `as` binds tighter than every binary operator and looser than a prefix operator, so `-x as u8` is `(-x) as u8`. `1 << 2 + 3` is `1 << 5`. `a ?? b ?? c` is `a ?? (b ?? c)`.

The types keep the traps of the C table out. `&&`, `||` and `!` take a `bool` alone, and `&`, `|`, `^` and `~` an integer alone, so `x & 1 == 0` is refused rather than computed. A comparison gives a `bool`, and a chain such as `a < b < c` compares a `bool` with an `int`, which is refused. A condition is a `bool`, never a number or a pointer.

The operands of an operator and the arguments of a call run from left to right. An assignment computes its place before its value, so in `xs[i()] = v()` the call `i()` runs first. `&&` and `||` run their right operand only when the left one does not decide the result.

An assignment is a statement and gives no value. Anti has no `?:`, no `++` and no `--`. A compound assignment, `+=` and the rest, is a statement as well.

```anti
//! name: order
import anti.io;

fn side(name: str, v: int) -> int
{
	io.println(name);
	return v;
}

fn pair(a: int, b: int) -> int
{
	return a - b;
}

export fn both(a: int, b: int) -> bool
{
	return a > 0 && b > 0;
}

fn main(args: []str) -> int
{
	let n = side("a", 1) + side("b", 2) * side("c", 3);
	let d = pair(side("first", 10), side("second", 4));
	let xs = [0, 0, 0];
	xs[side("place", 1)] = side("value", 5);
	let one = args.len;
	let shift = one << 2 + 3;
	let low = -7 / (one + 1);
	let flag = true as int;
	io.println(f"n {n}, d {d}, xs[1] {xs[1]}, shift {shift}, low {low}, flag {flag}, both {both(one, 0)}");
	return 0;
}
```

```text output
a
b
c
first
second
place
value
n 7, d 6, xs[1] 5, shift 32, low -3, flag 1, both false
```

`side("b", 2) * side("c", 3)` binds first, and still `side("a", 1)` runs before it, since the operands run in the order of the text. `true as int` gives 1, and `false as int` 0.

The checker refuses each of the following.

```anti refused
//! error: the operands of `&` have the types `int` and `bool`
let x = 6;
let y = x & 1 == 0;
```

```anti refused
//! error: the operands of `<` have the types `bool` and `int`
let a = 1;
let b = 2;
let c = 3;
let t = a < b < c;
```

```anti refused
//! error: a condition has type `bool`, found `int`
let n = 3;
if n { }
```

```anti refused
//! error: `&&` needs `bool` operands, found `int`
let a = 5;
let b = a && true;
```

```anti refused
//! error: `&` needs integer operands, found `bool`
let a = true;
let b = a & false;
```

```anti refused
//! error: unary `!` needs a `bool`, found `int`
let a = 1;
let b = !a;
```

```anti refused
//! error: `?:` is no operator of Anti
let x = 1;
let y = x > 0 ? 1 : 2;
```

```anti refused
//! error: expected `)`
let x = 1;
let y = (x = 2);
```

### How antic builds it

An operator on two scalars is one instruction or one intrinsic of LLVM, and the integer and float sections below give each. No operator of this chapter calls a function, apart from `==` and `<` on a `str`, which call the runtime. A `==` of two tuples, arrays or structs makes that call for each `str` in them. An operator of a class is a call, as [chapter 9]({{% relref "09-classes" %}}) describes.

Lowering writes the operands in the order of the text, one temporary each, and then the operation. This is the start of `main` above, after lowering.

```ir excerpt=order target=linux-x86_64 mode=release
fn order.main(%0: agg []str) -> i64 {
...
    %6 = call i64 @order.side(%3, 1)
...
    %10 = call i64 @order.side(%7, 2)
...
    %14 = call i64 @order.side(%11, 3)
    %15 = mulov nsw i64 %10, %14
...
    %17 = addov nsw i64 %6, %15
```

The three calls stand in the order of the text. `mulov` multiplies the results of the second and the third, and `addov` adds the result of the first. The left-out lines build the `str` argument of each call and the overflow checks of `*` and `+`.

`&&` and `||` are branches. The right operand stands in a block of its own, which runs only when the left operand leaves the result open.

```ir excerpt=order target=linux-x86_64 mode=release
fn order.both(%0: i64, %1: i64) -> i8 zeroext range 0, 2 {
b0:
    %2 = sgt i8 %0, 0
    %3 = copy i8 %2
    branch %2, b1, b2
b1:
    %4 = sgt i8 %1, 0
    %3 = copy i8 %4
    jump b2
b2:
    ret i8 %3
}
```

`%3` holds the result. It takes the left comparison, and `b1` replaces it with the right one when the left one is true. The IR is not in SSA form, so `%3` is assigned on both paths. The LLVM text of a dev build keeps the branch. In release mode `opt` sees that the right operand cannot trap and has no effect, and computes both comparisons with no branch.

```llvm excerpt=order target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @both(i64 noundef %p0, i64 noundef %p1) #1 {
b0:
  %v1 = icmp sgt i64 %p0, 0
  %v7 = icmp sgt i64 %p1, 0
  %spec.select = and i1 %v1, %v7
```

`and i1` joins the two comparisons. `opt` removes a branch only where running the right operand early changes nothing. A right operand that may trap, or that has an effect such as a call that writes, keeps its branch.

Where it lives: `parser_precedence` and `binary_links` of `src/antic/parser_expr.c` hold the table. `src/antic/sema_expr.c` checks the types of the operands, and `src/antic/lower_expr.c` writes the operands in order and the branches of `&&` and `||`.

### What it costs

| Operation | Dev | Release |
|---|---|---|
| a comparison of two scalars | one instruction | one instruction |
| `&&`, `\|\|` | one branch per operator | one `and` or `or` when the right operand is free of effects, a branch otherwise |
| `!`, `~` | one instruction | one instruction |
| `b as int` of a `bool` | one `zext` | one `zext` |
| the order of evaluation | none: each operand is computed once, where it stands | none |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0, apart from `==` and `<` on a `str`, also one inside a tuple, an array or a struct | the same |

The order of evaluation adds no instruction: lowering computes each operand once, in the order of the text, as the IR of `order` shows. `==` and `<` on a `str` call `anti_rt_same_bytes` and `anti_rt_compare_bytes` of `src/rt/text.c` with the pointer and the length of both sides. A condition of two cheap tests costs no branch in a release build, as `both` shows.

### Pitfalls

For a Java programmer:

- An assignment gives no value. `while ((line = next()) != none)` has no counterpart, and the loop reads the value in its body.
- `?:` does not exist. A `let` before an `if` that assigns it in each arm takes its place.
- `&` and `|` take no `bool`. The non-short-circuit forms of Java have no counterpart.

For a C programmer:

- `x & 1 == 0` is refused, not computed. The parentheses are written: `(x & 1) == 0`.
- The order of the operands is defined, so `f(i(), j())` runs `i` first on every target.
- `if (p)` and `if (n)` are refused. The tests are `p != none` and `n != 0`.

For a C++ programmer:

- `++` and `--` do not exist. `i += 1` is the statement.
- An operator never converts its operands. `a < b` of an `i32` and an `int` is refused, where C++ promotes.
- The arguments of a call run from left to right, which C++ leaves open.

## Integers

### In short

An integer has a fixed number of bits, so it has a largest value. `+`, `-` and `*` are for ordinary counting. A dev build stops when a signed result does not fit, and tells you where. `+%`, `-%` and `*%` are for arithmetic that is meant to wrap around, as in a hash or a clock.

```anti
//! name: clock
import anti.io;

fn main() -> int
{
	let seconds = 3725;
	let hours = seconds / 3600;
	let minutes = seconds % 3600 / 60;
	io.println(f"{hours} h {minutes} min {seconds % 60} s");
	let last: u8 = 255;
	io.println(f"after {last} comes {last +% 1}");
	return 0;
}
```

```text output
1 h 2 min 5 s
after 255 comes 0
```

`/` of two integers gives a whole number, and `%` gives what is left. A `u8` holds 0 to 255, so one more than 255 wraps to 0.

Take an `int` unless you have a reason for another type. Reasons are a file format, a C library or a large array that has to be small.

Cost: one instruction in a release build for `+`, `-` and `*`. A dev build adds a test and a branch to each signed one. Division takes a few more, since a release build gives 0 for a division by zero.

### What you know

Java wraps every integer operation in two's complement and throws on a division by zero. `Math.addExact` is the checked form. In C and C++ an unsigned operation wraps. A signed overflow, a division by zero and a shift by the width or more are undefined behaviour there. Compilers offer checked builtins such as `__builtin_add_overflow`.

### The feature

Anti has two families of arithmetic operators. Each states what happens when a result leaves the range of its type.

| Operators | On overflow | Types |
|---|---|---|
| `+ - *` | signed: a dev build stops with a message, a release build wraps. Unsigned: wraps in both | every number |
| `+% -% *%` | wraps in every build | integers |

The arithmetic, bit and shift operators have a compound assignment, `+=`, `<<=` and `+%=` among them. It takes numbers alone. For any other type write `a = a + b`. `&&` and `||` have none. Anti has no `++` and no `--`.

The other integer operators are `/` and `%`, the shifts `<<` and `>>`, the bit operators `& | ^ ~` and unary `-`.

- `/` truncates toward zero, and `%` takes the sign of the left operand: `-7 / 2` is `-3` and `-7 % 2` is `-1`.
- `>>` on a signed type keeps the sign, and on an unsigned type shifts zeros in.
- Unary `-` takes a signed integer or a float. On an unsigned type it is an error.

A dev build inserts a check before each operation of the table. A failed check prints a trap to the standard error and aborts: the operation, the values and the place. A release build drops the check and gives the result in the last column, the same on every target.

| Operation | Dev build prints | Release build gives |
|---|---|---|
| signed `+ - *` out of range | `overflow in +: left 9223372036854775807, right 1` | the wrapped result |
| `/` or `%` by zero | `division by zero in /: left 7` | 0 |
| the least value divided by `-1`, or its remainder | `overflow in /: left -9223372036854775808, right -1` | the least value, and 0 for the remainder |
| unary `-` of the least value | `overflow in -: value -9223372036854775808` | the least value |
| shift count below 0 or at or above the width | `shift count out of range for <<: count 65, width 64` | the shift by the count modulo the width |
| `as` to an integer type that cannot hold the value | `value out of range for i16: value 70000` | the low bits |
| `as` to `char` outside the Unicode scalar values | `value out of range for char: value 1114112` | the value, unchecked |

Each message starts with `trap:` and ends with its place, as in `trap: division by zero in /: left 7 at ints.anti:14:9`. The frames of the stack follow it. An unsigned `+`, `-` or `*` wraps and has no check in either mode.

With constant operands the checker refuses every operation of the table. `127 + 1` as an `i8`, `7 / 0`, `1 << 70`, `70000 as i16` and `0xD800 as u32 as char` are compile errors. So are the least value divided by `-1` and unary `-` of the least value. A `const` is held to the range of an unsigned type as well: `const N: u8 = 200 + 100;` is refused, and `200 +% 100` gives 44.

The program runs each case in release mode.

```anti
//! name: ints
import anti.io;

export fn checked(a: int, b: int) -> int
{
	return a + b;
}

export fn wrapping(a: int, b: int) -> int
{
	return a +% b;
}

export fn divide(a: int, b: int) -> int
{
	return a / b;
}

export fn narrow(a: int) -> i16
{
	return a as i16;
}

fn show(name: str, value: int)
{
	io.println(f"{name} = {value}");
}

fn main(args: []str) -> int
{
	let max: int = 9223372036854775807;
	let one = args.len;
	show("max + 1", checked(max, one));
	show("max +% 1", wrapping(max, one));
	show("7 / 0", divide(7, one - 1));
	show("-7 / 2", divide(-7, one + 1));
	show("-7 % 2", -7 % (one + 1));
	show("1 << 65", 1 << (one + 64));
	show("-8 >> 1", -8 >> one);
	show("70001 as i16", narrow(70000 + one) as int);
	let b: u8 = 200;
	show("200 + 100 as u8", (b + 100 * (one as u8)) as int);
	return 0;
}
```

```text output
max + 1 = -9223372036854775808
max +% 1 = -9223372036854775808
7 / 0 = 0
-7 / 2 = -3
-7 % 2 = -1
1 << 65 = 2
-8 >> 1 = -4
70001 as i16 = 4465
200 + 100 as u8 = 44
```

A dev build of the same program stops at the first line of `main` that calls `checked`. The texts of its checks stand in the dev module as constants.

```llvm excerpt=ints target=linux-x86_64 mode=dev
overflow in +\00ints.anti:6:9\00"
...
division by zero in /\00ints.anti:14:9\00"
...
value out of range for i16\00ints.anti:18:9\00"
...
shift count out of range for <<\00ints.anti:33:18\00"
```

The checker refuses each of the following.

```anti refused
//! error: `+%` needs integer operands, found `f64`
let a = 1.5;
let b = a +% a;
```

```anti refused
//! error: unary `-` needs a signed integer or a float, found `u8`
let u: u8 = 5;
let v = -u;
```

```anti refused
//! error: `%` needs integer operands, found `f64`
let a = 1.5;
let b = a % 2.0;
```

```anti refused
//! error: `++` is no operator of Anti, write `+= 1`
let x = 5;
let y = x++;
```

```anti refused
//! error: `127 + 1` does not fit `i8`
let c = 127 as i8 + 1;
```

### How antic builds it

An integer operation is the machine instruction of its width, on values in registers. A dev build follows each checked operation with a test and a branch to a cold block, which calls `anti_rt_check_failed` with the operands and never returns. A program that passes its checks pays the test and the branch: one `jo` after an `addq` on x86_64. A release build removes the cold block before the LLVM text is written, so the instruction stands alone. Its result carries no `nsw`, so LLVM never assumes that a signed result stays in range.

Lowering writes a checked `+` as the IR operation `addov` followed by `branchov`, as [chapter 2]({{% relref "02-how-antic-works" %}}) shows for `*`. The LLVM text writes the pair as the signed `with.overflow` intrinsic of the width and a branch on its bit. This is `checked` in dev mode.

```llvm excerpt=ints target=linux-x86_64 mode=dev
define internal noundef i64 @checked(i64 noundef %p0, i64 noundef %p1) #0 {
...
  %v2 = call { i64, i1 } @llvm.sadd.with.overflow.i64(i64 %v0, i64 %v1)
  %v3 = add nsw i64 %v0, %v1
  %v4 = extractvalue { i64, i1 } %v2, 1
  store i64 %v3, ptr %t2, align 8
  br i1 %v4, label %b1, label %b2, !prof !3
...
  call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed(ptr %v5, i64 27, i32 1, i64 %v6, i64 %v7)
  unreachable
```

The intrinsic gives the sum and the overflow bit. `add nsw` is the sum as a value, and `nsw` holds because the branch leaves on overflow. `!prof !3` marks the failure arm as cold. The call passes the text, its length 27, the kind 1 for an overflow and the two operands. On x86_64 `llc` turns the block into `addq` and `jo`, and on arm64 into `adds` and `b.vs`.

In release mode the check is gone before the LLVM text is written. `checked` and `wrapping` are then the same function. The add carries no `nsw`, so LLVM may not assume that it stays in range.

```llvm excerpt=ints target=linux-x86_64 mode=release
define internal noundef i64 @checked(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %v2 = add i64 %p1, %p0
  ret i64 %v2
}
...
define internal noundef i64 @wrapping(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %v2 = add i64 %p1, %p0
  ret i64 %v2
}
```

A release build keeps the defined results of a division in the code. The dev check is dropped, and the selects stay.

```llvm excerpt=ints target=linux-x86_64 mode=release
define internal noundef i64 @divide(i64 noundef %p0, i64 noundef %p1) #0 {
b0:
  %v2 = icmp eq i64 %p1, 0
  %v3 = icmp eq i64 %p1, -1
...
  %v5 = select i1 %v4, i64 1, i64 %p1
  %v6 = sdiv i64 %p0, %v5
  %v7 = sub i64 0, %p0
  %v8 = select i1 %v3, i64 %v7, i64 %v6
  %v9 = select i1 %v2, i64 0, i64 %v8
  ret i64 %v9
}
```

`%v5` is the divisor, replaced by 1 when it is 0 or -1. `sdiv` therefore never sees a pair that LLVM leaves undefined. `%v8` takes `0 - a` for a divisor of -1, and `%v9` takes 0 for a divisor of 0. On arm64 the function is eight instructions and `ret`, with one `sdiv` and no branch. On x86_64 `llc` adds a branch of its own: a 64-bit `idivq` is slow, so the code tests whether both operands fit in 32 bits and then takes `divl`. A divisor that `opt` can prove to be neither 0 nor -1, such as a constant, leaves the `sdiv` alone.

A shift masks its count, `and i64 %count, 63` before `shl`, which x86_64 and arm64 do in the shift instruction itself. For a type of 32 or 64 bits the machine code therefore holds no `and`. A shift of an 8-bit or a 16-bit type keeps it. A narrowing `as` is one `trunc` in release mode. In dev mode the value is also converted back and compared with the original, which is the range check.

Where it lives: `lower_binary_checks` of `src/antic/lower_check.c` writes the checks of an operator and `lower_narrow_check` of the same file the one of `as`. `optimize_drop_failures` of `src/antic/optimize.c` drops them. `src/antic/arith.c` computes the results of constants, and `src/antic/llvm_emit_function.c` writes the intrinsics. `anti_rt_check_failed` of `src/rt/check.c` prints the message.

### What it costs

| Operation | Dev | Release |
|---|---|---|
| signed `+ -` | the instruction and one branch on the overflow flag | the instruction |
| signed `*` | x86_64: `imulq` and `jo`. arm64: `smulh`, `mul`, `cmp`, `b.ne` | the instruction |
| unsigned `+ - *`, and `+% -% *%` | the instruction | the instruction |
| `/` and `%` | a compare and a branch for the zero check, and on a signed type a second test and branch for the least value divided by -1, then the release code | the division and three selects for a signed `/`, two for an unsigned `/`, and one for `%` |
| `<< >>` | a compare and a branch on the count, then the release code | the shift, and one `and` for a type of 8 or 16 bits |
| narrowing `as` | a conversion back, a compare and a branch | one `trunc` |
| `as` between a signed and an unsigned type | a compare with 0 and a branch, beside the range check of a narrowing one. None from an unsigned type to a wider signed one | no check |

An integer value takes the bytes of its type, 1 to 8. No operation of this section allocates memory or takes a lock. The one call into the runtime is `anti_rt_check_failed` on the failure arm, which a program that passes its checks never runs.

A release build holds none of the checks. Without them a signed overflow wraps without a message, a division by zero gives 0 and a wrong shift count is masked. A program that relied on a check to stop then continues with the defined result.

The operator states the intent, and the counts above follow from it.

| Intent | Form | Cost in release |
|---|---|---|
| ordinary arithmetic, where an overflow is a defect | `+ - *` | one instruction, and the dev build finds the defect |
| arithmetic modulo 2 to the width, as in a hash or a checksum | `+% -% *%` | one instruction, and no dev check stops the program |

`+%` is the form for a computation that is meant to wrap, since `+` stops it in a dev build. `+` is the form for any other, since its release code is the same instruction as that of `+%`, and a dev build checks it.

### Pitfalls

For a Java programmer:

- A signed overflow stops a dev build. Java wraps without a word. `+%` is the Java `+`.
- A division by zero throws no exception. A dev build aborts, and a release build gives 0.
- `>>>` does not exist. An unsigned type with `>>` shifts zeros in.
- `byte` is unsigned, and `b + 1` on a `byte` stays a `byte`.

For a C programmer:

- A signed overflow is defined: a stop in dev mode, a wrap in release mode. The compiler never assumes that it cannot happen.
- A narrow unsigned type is not promoted. `200 + 100` in a `u8` is 44.
- A shift by the width or more and a division by zero are defined in release mode, as the table gives them.
- Unsigned overflow is never checked. A `u64` that goes below 0 wraps in a dev build too.

For a C++ programmer:

- No integer conversion is implicit, so no comparison mixes signed and unsigned.
- A narrowing `as` is checked in dev mode. `static_cast` never is.

## Floats

### In short

A float holds a number with a fraction, such as a price per litre or a position on a screen. It keeps about 16 digits as an `f64` and about 7 as an `f32`. Most fractions of ten have no exact float, so a result may be off in its last digit.

```anti
//! name: fuel
import anti.io;
import anti.math;

fn main() -> int
{
	let litres = 42.5;
	let price = 1.849;
	io.println(f"to pay {litres * price:.2}");
	let sum = 0.1 + 0.2;
	io.println(f"0.1 + 0.2 is {sum}");
	let near = math.abs(sum - 0.3) < 0.000001;
	io.println(f"close enough to 0.3: {near}");
	return 0;
}
```

```text output
to pay 78.58
0.1 + 0.2 is 0.30000000000000004
close enough to 0.3: true
```

`{x:.2}` writes two digits after the point. Without it a float shows the digits it needs, so `8.0` prints as `8`. Compare two computed floats by their distance, as `math.abs` gives it, and not with `==`. Keep an amount of money as an `int` of cents.

Cost: 8 bytes for an `f64` and 4 for an `f32`. Each operator is one instruction, and no build checks it. `0.0 / 0.0` gives a NaN, which means "not a number". A result that you store through a pointer or give to C takes two instructions more. They give a NaN the same form on every machine.

### What you know

`float` and `double` of Java, C and C++ are the IEEE 754 binary types of 32 and 64 bits. C and C++ convert between them and from integers implicitly, and a compiler may contract `a * b + c` into one fused instruction.

### The feature

`f32` and `f64` are the two float types. A float literal without a context is an `f64`.

The operators are `+ - * /`, unary `-` and the six comparisons. `%` takes no float. Arithmetic follows IEEE 754 on every target: a division by zero gives an infinity, `0.0 / 0.0` gives a NaN, and no build checks an operator. A comparison with a NaN is false, except `!=`, which is true.

`as` converts in four directions.

| Conversion | Result |
|---|---|
| integer to float | the nearest float, ties to even |
| float to integer | the value truncated toward zero. Where the type cannot hold it, a dev build stops, and a release build gives the least or the greatest value of the type, and 0 for a NaN |
| `f32` to `f64` | exact |
| `f64` to `f32` | the nearest `f32`, and an infinity for a value past its range. No build checks it |

```anti
//! name: floats
import anti.io;

export fn scale(x: f64, y: f64) -> f64
{
	return x * y + 0.5;
}

export fn below(x: f64, y: f64) -> bool
{
	return x < y;
}

export fn to_int(x: f64) -> int
{
	return x as int;
}

fn main(args: []str) -> int
{
	let one = args.len as f64;
	let zero = one - 1.0;
	let third: f32 = (one as f32) / 3.0;
	io.println(f"f32 1/3 = {third}");
	io.println(f"f64 1/3 = {one / 3.0}");
	io.println(f"0.1 + 0.2 = {0.1 * one + 0.2}");
	io.println(f"1 / 0 = {one / zero}");
	let nan = zero / zero;
	io.println(f"nan == nan is {nan == nan}, nan != nan is {nan != nan}");
	io.println(f"2.9 as int = {to_int(2.9)}, -2.9 as int = {to_int(-2.9)}");
	io.println(f"1.0e30 as int = {to_int(1.0e30)}, nan as int = {to_int(nan)}");
	io.println(f"scale(3, 4) = {scale(3.0, 4.0)}, below = {below(one, 2.0)}");
	return 0;
}
```

```text output
f32 1/3 = 0.33333334
f64 1/3 = 0.3333333333333333
0.1 + 0.2 = 0.30000000000000004
1 / 0 = inf
nan == nan is false, nan != nan is true
2.9 as int = 2, -2.9 as int = -2
1.0e30 as int = 9223372036854775807, nan as int = 0
scale(3, 4) = 12.5, below = true
```

This is the output of a release build. A dev build stops at `1.0e30 as int`: `value out of range for int: value 1e+30`.

The runtime computes the digits of a float from its exact value with integers and never asks the C library. Every target therefore prints the same text.

The checker refuses each of the following.

```anti refused
//! error: expected `f64`, found `f32`
let f: f32 = 1.5;
let g: f64 = f;
```

```anti refused
//! error: expected `int`, found a float literal
let x = 3;
let y = x * 2.5;
```

```anti refused
//! error: the operands of `<` have the types `int` and `f64`
let a = 7;
let b = 2.0;
let c = a < b;
```

```anti refused
//! error: `1.0e40` does not fit `f32`
let f: f32 = 1.0e40;
```

### How antic builds it

A float lives in a floating-point register of the processor: an `xmm` register on x86_64, and a `d` or `s` register on arm64. Each operation is one instruction on it. No mode checks an operator, so it compiles to the same instruction in both modes. A dev build keeps the locals in memory around it, and it checks the range of a float before it becomes an integer.

A float operation is one LLVM instruction: `fadd`, `fsub`, `fmul`, `fdiv` or `fcmp`. The text carries no fast-math flag, so LLVM reorders nothing and fuses no multiply with an add.

```llvm excerpt=floats target=linux-x86_64 mode=release
define internal noundef double @scale(double noundef %p0, double noundef %p1) #1 {
b0:
  %v2 = fmul double %p0, %p1
  %v4 = fadd double %v2, 5.000000e-01
  %v6 = fcmp uno double %v4, 0.000000e+00
  %v7 = select i1 %v6, double +qnan, double %v4
  ret double %v7
}
...
  %v2 = fcmp olt double %p0, %p1
...
  %v1 = tail call i64 @llvm.fptosi.sat.i64.f64(double %p0)
```

`fmul` and `fadd` stay two instructions, `vmulsd` and `vaddsd`, on a processor of level `v3` that has a fused one. The result of `x * y + 0.5` is therefore the same bits on all six targets. `fcmp olt` is the ordered less-than, false for a NaN. The other comparisons are `oeq`, `ole`, `ogt` and `oge`, and `!=` is `une`. `llvm.fptosi.sat` is the saturating conversion to a signed integer, and `llvm.fptoui.sat` the one to an unsigned integer.

`scale` is exported, so C reads the bits of its result. The `fcmp uno` and the `select` give a NaN the canonical bits there, `+qnan` in the text of `opt`, so C sees one NaN on every target. The same test and select stand before a computed float goes to memory that a pointer or a slice reaches, as in `p.x = a * 2.0`. A float in a local that no pointer reaches takes none, and neither does a copy such as `p.y = p.x`.

A dev build compares the value with the limits of the type first, widened to an `f64`, and calls `anti_rt_float_check_failed` where it lies outside. The upper limit is a power of two, since no `f64` holds the greatest `i64` or `u64`.

A conversion to an integer is one instruction on arm64, `fcvtzs`, which saturates by itself. On x86_64 `to_int` is seven instructions: `vcvttsd2si` and two compares with conditional moves for the upper bound and the NaN.

Where it lives: `src/antic/llvm_emit_function.c` writes the float instructions. `lower_cast` of `src/antic/lower_expr.c` lowers `as`. `anti_rt_builder_float` of `src/rt/text.c` writes the digits.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes per value | `f32` 4, `f64` 8 | the same |
| `+ - * /` and a comparison | one instruction | one instruction |
| a computed float stored through a pointer or a slice, or given to C | one compare and one select for the NaN, beside the store | the same |
| Checks | the range of a float converted to an integer | none |
| `as` between `f32` and `f64`, integer to float | one instruction, apart from `u64` to float on x86_64: 5 | the same |
| float to integer | two compares and a branch, then the release code | arm64: 1 instruction to a type of 32 or 64 bits, 4 to `u8`. x86_64: 7 to `i64`, 6 to `i32`, 14 to `u64` |
| Heap allocations | 0 | 0 |

A dev build and a release build compute the same float results, since neither sets a fast-math flag. A dev build stops at a float that its integer type cannot hold.

The width is a choice of precision and memory. `f64` holds 15 to 17 significant decimal digits and is the type of a float literal without a context. `f32` holds 6 to 9 in half the bytes. A scalar operation costs one instruction at either width. `f32` pays in an array and in data for a C library, where twice the values fit the same bytes.

### Pitfalls

For a Java programmer:

- There is no `float`. The type of 64 bits is `f64` and the one of 32 bits `f32`.
- `1` is no float. `let x: f32 = 1;` is an error, and the literal is `1.0`.
- A float converted to an integer saturates in a release build and a NaN gives 0, as in Java. A dev build stops at both.

For a C programmer:

- `f64` is the `double` of C. A struct for a C library uses `f32` or `c.float`.
- No float converts to a wider float or to an integer by itself, and no integer to a float.
- `%` takes no float. The remainder of two floats is `math.fmod` of `anti.math`.
- A float out of range converted to an integer is defined. In C it is undefined behaviour.
- `a * b + c` is never contracted, whatever the processor level.

## Text and bytes

### In short

A `str` is a text. It does not hold the characters itself: it says where they are and how many bytes they take. So passing a text or taking a part of one copies no characters. `f"..."` builds a text from values, and the module `anti.text` searches, cuts and joins. There is no `+` for texts. Write `text.format(f"{a}{b}")` to join two.

```anti
//! name: contact
import anti.io;
import anti.text;

fn main() -> int
{
	let line = "  ann@example.com ";
	let mail = text.trim(line);
	let at = text.find(mail, "@") else { return 1; };
	let name = mail[0..at];
	let host = mail[at + 1..mail.len];
	io.println(f"{name} at {host}, {mail.len} bytes");

	let kept = text.format(f"Dear {name},");
	defer delete(kept);
	io.println(kept);
	return 0;
}
```

```text output
ann at example.com, 15 bytes
Dear ann,
```

`mail`, `name` and `host` all point into the bytes of `line`. `text.format` makes a new text that the program keeps, so the program deletes it.

Both kinds have the type `str`, so look at the function that gave you the text. In `anti.text` these make a new one, which you delete: `format`, `copy`, `join`, `lower`, `upper` and `to_c`. The others that give a text give a view of one that you already have. `split` gives a new slice of views, and you delete the slice.

A `str` counts bytes. A letter such as `é` takes two, and `text.chars` walks the characters.

Cost: a `str` is 16 bytes, whatever its length. An `f"..."` that is printed allocates nothing. `text.format` allocates one block of the heap, the memory that a program asks for while it runs and gives back.

### What you know

A `String` of Java is an immutable object of UTF-16 code units that the collector frees. Its `length()` counts those units. A string of C is a `char *` to bytes that end at a NUL, so its length costs a scan. `std::string` of C++ owns its bytes, knows its size and frees them in its destructor.

### The feature

`str` is a text: a pointer to bytes and their count. You cannot assign through a `str`, and it owns nothing. Do not write through its `ptr` either. The bytes of a literal are read-only, so such a write ends a dev program by a signal and has no defined result in a release build. Copying a `str` copies the pointer and the count, never the bytes. The bytes are UTF-8 by convention, and every literal is valid UTF-8. A file name of the system and a line of the input keep their bytes as they are, valid or not.

| Expression | Type | Result |
|---|---|---|
| `s.len` | `int` | the number of bytes |
| `s.ptr` | `?*byte` | the address of the first byte |
| `s[i]` | `byte` | one byte, with a bounds check in dev mode |
| `s[lo..hi]` | `str` | the text of the bytes from `lo` up to `hi`, sharing the memory, with no NUL after it |
| `a == b`, `a != b` | `bool` | whether the bytes are equal |
| `a < b` and the other three | `bool` | the order of the bytes, which is the order of the code points |

The bounds of `s[lo..hi]` count bytes. A bound inside a character cuts it, so the part is no valid UTF-8. `text.find` gives an index that falls between two characters.

A `char` is one Unicode scalar value in 32 bits. A character literal is a `char`, and `s[i]` is a `byte`. One becomes the other through `u32`, as in `s[i] as u32 as char`.

A `for` walks no `str`. `text.chars(s)` gives its characters and `text.to_bytes(s)` its bytes, and a `for` walks either.

`+` takes no `str`. A text is built with `text.format(f"...")` or with a `Builder` of `anti.text`.

`[]byte` is a slice of bytes with no encoding. [Chapter 12]({{% relref "12-memory" %}}) covers slices.

A text or a slice of bytes is written in one of seven forms.

| Literal | Type | Contents |
|---|---|---|
| `"..."` | `str` | text with escapes |
| `r"..."` | `str` | text with every backslash kept |
| `f"..."` | `anti.lang.Format` | text with `{expr}` values, written where it is used |
| `rf"..."` | `anti.lang.Format` | the same with every backslash kept |
| `b"..."` | `[]byte` | bytes with escapes |
| `br"..."` | `[]byte` | bytes with every backslash kept |
| `x"00 AB CC"` | `[]byte` | bytes written as hex pairs |

`re"..."` is a pattern literal of type `*Regex`, which "Pattern literals" below describes. Every form but `x"..."` takes hash delimiters, `#"a "quoted" word"#`, for a text that holds quotes. A literal may hold a line break, which stands in the text as `\n`. `fr"` is no prefix, and the message names the right one.

```anti refused
//! error: `fr"` is not a prefix, write `rf"`
import anti.io;
let n = 1;
io.println(fr"{n}");
```

The escapes are `\n \r \t \\ \" \' \0`, `\xHH` and `\u{H}` with one to six hex digits. In a `str` and a `char`, `\xHH` stops at `\x7F` and `\0` is refused, so a `str` literal is always valid UTF-8 without a NUL inside. A byte string takes both.

The bytes of `b"..."`, `br"..."` and `x"..."` stand in constant memory, as those of a text do. The compiler refuses a write to them, `b[0] = 88`, where it sees the literal. It does not follow a literal through a parameter. A write there ends a dev build with a bad access, and in a release build its effect is not defined. A program that changes the bytes copies them first.

An `f"..."` writes the value of each `{expr}` into the text, and `{{` and `}}` write a brace. A value is one of these:

| Value | Written as |
|---|---|
| an integer | its decimal digits |
| a float | the fewest digits that read back as the same value, as `0.1` or `1e+20` |
| a `bool`, a `char`, a `str` | `true` or `false`, the character, the text |
| an enum | the name of its value |
| an object, a struct that implements `Text` of `anti.lang`, or a `*T` of either | what its `to_text` writes |

A `List`, a `Map` and a `Set` are objects that write their elements, as `[1, 2]` and `{"a": 1}`. A tuple, an array, a slice, a union, an optional and a struct without `Text` have no text of their own. antic refuses each there, and a pointer to one as well. A format specification follows a colon, as `[align][0][width][.precision][kind]`. It stands on a number or a `str` alone.

| Part | Values | Applies to |
|---|---|---|
| align | `<` left, `>` right, `^` centre | numbers and `str`. A number stands on the right by default and a `str` on the left |
| `0` | fill with zeros after the sign | numbers, with a width and no alignment |
| width | one to nine digits, counted in characters | numbers and `str` |
| precision | the digits after the point | floats |
| kind | `x`, `X`, `b`, `o`: hex, upper-case hex, binary, octal | integers |
| kind | `e`, `f`: with and without an exponent, with 6 digits unless a precision is given. `{x:.2f}` and `{x:.2}` write the same | floats |

An `f"..."` is an argument of a parameter of type `Format` of `anti.lang`, as that of `io.println`. Nothing is written when it is made. The function that takes it writes it to a `Sink`, a place that takes bytes, with `f.write(out)`. It may do so more than once, and each time the values are read again. No text is built, so nothing is allocated and nothing is freed. A `str` stands in the same place as an `f"..."`. `Format` is the type of a parameter alone, so no field and no variable keeps one.

A value of a type of the program writes itself. `anti.lang` declares `interface Text { fn to_text(self, out: *Sink); }`, and a struct that implements it stands in `{}`. A class needs no `implements`, since `Object` gives it a `to_text` that writes the name of the class with its module path. The class replaces it with a `concrete fn`.

```anti
//! name: spots
import anti.io;
import anti.lang;

struct Spot implements lang.Text
{
	x: int,
	y: int,

	pub fn to_text(self, out: *lang.Sink)
	{
		put(out, f"({self.x}, {self.y})");
	}
}

class Plain
{
	pub at: Spot,
}

class Marker
{
	pub at: Spot,

	concrete fn to_text(self, out: *lang.Sink)
	{
		put(out, f"marker at {self.at}");
	}
}

fn put(out: *lang.Sink, f: lang.Format)
{
	f.write(out);
}

fn main() -> int
{
	let s = Spot { x: 1, y: 2 };
	let plain = Plain { at: s };
	let marker = Marker { at: s };
	io.println(f"{s}, {plain}, {marker}");
	return 0;
}
```

```text output
(1, 2), spots.Plain, marker at (1, 2)
```

`put` stands there because an `f"..."` is an argument at a parameter of type `Format` alone, and `out.write` takes bytes. The body of `put` has the literal as its parameter `f` and writes it with `f.write(out)`.

The checker refuses a struct without `implements lang.Text`.

```anti refused
//! error: `Spot` does not meet `Text`
import anti.io;

struct Spot
{
	x: int,
}

fn show(s: Spot)
{
	io.println(f"{s}");
}
```

A program that needs the text itself calls `text.format(f"...")`. The `str` it gives is new memory of the heap, which the program gives back with `delete(s)`.

`anti.text` holds the functions on a `str`. They find, trim and split without a copy of the bytes, make a copy in upper or lower case, and read a number. [The standard library]({{% relref "/standard-library#antitext" %}}) lists them. A program that writes into the bytes of a text takes a copy first, `let own_bytes = text.to_bytes(text.copy(s));`, and gives it back with `delete(own_bytes)`.

```anti
//! name: texts
import anti.io;
import anti.text;

fn same(a: str, b: str) -> bool
{
	return a == b;
}

fn third(s: str) -> byte
{
	return s[2];
}

fn label(n: int) -> str
{
	return text.format(f"n = {n}");
}

fn main(args: []str) -> int
{
	let s = "héllo";
	let chars = 0;
	for c in text.chars(s) {
		chars += 1;
	}
	io.println(f"len {s.len}, chars {chars}");
	io.println(f"s[1] = {s[1]}, third = {third(s)}");
	let part = s[0..3];
	let head = text.trim("  hé ");
	io.println(f"part.len = {part.len}, head = {head}");
	let equal = same(s, "héllo");
	let less = "abc" < "abd";
	let upper = "Z" < "a";
	io.println(f"equal {equal}, less {less}, upper first {upper}");
	let c = 'é';
	io.println(f"char {c} is {c as u32}");
	let raw = b"\xFF\x00a";
	let hex = x"00 AB CC";
	io.println(f"raw.len {raw.len}, raw[0] {raw[0]}, hex[1] {hex[1]}");
	let name = "tea";
	let price = 2.5;
	io.println(f"{name:>6}|{name:<6}|{price:8.2f}|{args.len:04}|{255:x}");
	let n = text.parse_int("42") catch fatal;
	let made = label(n);
	io.println(f"{made}, size_of(str) = {size_of(str)}, size_of(char) = {size_of(char)}");
	delete(made);
	return 0;
}
```

```text output
len 6, chars 5
s[1] = 195, third = 169
part.len = 3, head = hé
equal true, less true, upper first true
char é is 233
raw.len 3, raw[0] 255, hex[1] 171
   tea|tea   |    2.50|0001|ff
n = 42, size_of(str) = 16, size_of(char) = 4
```

`é` is two bytes in UTF-8, 195 and 169, so `"héllo"` has a length of 6 and 5 characters. `"Z" < "a"` holds because the comparison is by bytes and 90 is below 97. `text.parse_int` may fail, and `catch fatal` after the call prints the error and ends the program when it does. [Chapter 6]({{% relref "06-errors" %}}) covers failing functions and their handlers.

The checker refuses each of the following.

```anti refused
//! error: `+` needs numeric operands, found `str`
let a = "abc";
let b = a + "def";
```

```anti refused
//! error: cannot assign to this expression
let s = "abc";
s[0] = 65;
```

```anti refused
//! error: expected `char`, found `byte`
let s = "abc";
let c: char = s[0];
```

```anti refused
//! error: expected `str`, found `[]byte`
let t: str = b"ab";
```

```anti refused
//! error: `\xHH` stops at `\x7F` outside byte strings
let s = "\xFF";
```

```anti refused
//! error: NUL is not allowed here
let s = "a\0b";
```

```anti refused
//! error: a character literal holds one character
let c = 'ab';
```

```anti refused
//! error: unterminated `{` in `f"..."`
import anti.io;
let key = "k";
io.println(f"{key == "k"}");
```

A `"` ends an `f"..."` inside an `{expr}` too. A value that needs a quote is bound to a name first, as `equal` is above, or the literal takes hash delimiters.

```anti refused
//! error: `?*int` does not meet `Text`
import anti.io;
let p: ?*int = none;
io.println(f"{p}");
```

```anti refused
//! error: a `Format` is the type of a parameter alone
import anti.lang;
struct Line { text: lang.Format }
```

An `f"..."` is written at run time, so it is no constant expression.

```anti refused
//! error: `f"..."` is not a constant expression
import anti.text;
const S: str = f"a";
```

### How antic builds it

A `str` is two words that point at bytes stored elsewhere: in the read-only data for a literal, on the heap for a text that `text.format` made, or inside another text for a slice. Copying a `str` copies the two words, and nothing writes through one. An `f"..."` is a function that writes its parts to a sink, and a pointer to the values it reads.

A `str` is a struct of 16 bytes: the pointer at offset 0 and the length at offset 8. A `[]T` has the same layout. The calling conventions of the targets pass it as the table shows.

| Target | A `str` parameter in the LLVM text |
|---|---|
| linux-x86_64, macos-x86_64 | two `i64`, in two registers |
| linux-arm64, macos-arm64, windows-arm64 | one `[2 x i64]`, in two registers |
| windows-x86_64 | a `ptr` to a copy the caller makes |

A string literal is a constant global of the module that holds the bytes and a NUL after them. The NUL is not counted in the length. Two literals with equal bytes are one global. `llc` puts the global into the read-only data: `.rodata` on ELF, `__TEXT,__const` on Mach-O and `.rdata` on COFF.

antic makes a function of the parts of an `f"..."`, in the way it makes one of `fn() { }`. This is the function of the literal of `label`, in dev mode.

```llvm excerpt=texts target=linux-x86_64 mode=dev
define hidden void @texts.label.0(i64 %p0.0, i64 %p0.1, ptr noundef %p1) #0 {
...
  store ptr @texts.1, ptr %t4, align 8
...
  store i64 4, ptr %v7, align 8
...
  call void (i64, i64, i64, i64) @anti.lang.Format.text(i64 %v9, i64 %v11, i64 %v13, i64 %v15)
  %v16 = load ptr, ptr %t3, align 8
  %v17 = load i64, ptr %v16, align 8, !tbaa !16
  store i64 %v17, ptr %t6, align 8
...
  %v22 = load i64, ptr %t6, align 8
  call void (i64, i64, i64, i64, i8, i64, i64, i8) @anti.lang.Format.whole(i64 %v19, i64 %v21, i64 %v22, i64 10, i8 zeroext 0, i64 0, i64 1, i8 zeroext 0)
  ret void
}
```

Line by line:

- `%p0.0` and `%p0.1` are the sink that takes the bytes: a pointer to the interface `Sink`, which is the object and its table. `%p1` is the context, a record in the frame of `label` with the address of `n`.
- `@texts.1` is the global of the text `n = `, and the `store i64 4` is its length. The two stores build the `str` that `Format.text` writes to the sink.
- `%v17` reads `n` through the context, so the text shows the value that `n` has when it is written.
- `Format.whole` writes `n`. Its other arguments are the radix 10 and the parts of the format specification, all at their defaults here.

The `Format` that `label` passes on is the address of `texts.label.0` and the address of the context, two words in its frame. A `str` in the place of an `f"..."` becomes a `Format` as well, with the function `Format.held` and the address of the `str`. A float value is written by `Format.real`, a `bool` by `Format.truth`, a `char` by `Format.letter`, a `str` by `Format.text`, or by `Format.field` when it has a width, and an enum by `Format.name`.

`text.format` writes the `Format` to a `Builder`, which is a sink. The `Builder` holds a pointer to its room, a length and a capacity. `anti_rt_builder_append` of `src/rt/text.c` copies into the room while the bytes and their NUL fit. It otherwise grows the room with `realloc`, to 32 bytes first and then by doubling. `text.format` hands the room over as it is, so the block of a text is 32 bytes or a power of two times that. A text of no bytes takes a block of one byte.

`io.println` writes the `Format` to a `Line` in its own frame, with room for 256 bytes, and hands the full room to the system. A line that fits goes out in one call.

`a == b` on two `str` is a call of `anti_rt_same_bytes`. It compares the lengths first and calls `memcmp` only when they are equal. `a < b` calls `anti_rt_compare_bytes`.

```llvm excerpt=texts target=linux-x86_64 mode=dev
  %v18 = call i32 (ptr, i64, ptr, i64) @anti_rt_same_bytes(ptr %v14, i64 %v15, ptr %v16, i64 %v17)
```

`s[2]` loads the length, compares it with the index in one unsigned comparison and loads the byte. A release build drops the comparison.

Where it lives: `src/antic/lexer.c` reads the literal forms and the pieces of an `f"..."`, and `src/antic/sema_expr.c` makes the function that writes them. `src/std/anti/lang.anti` holds `Format` and `Sink`, `src/std/anti/text.anti` holds `Builder` and the functions on a `str`, and `src/rt/text.c` holds `anti_rt_builder_append`, `anti_rt_builder_take`, `anti_rt_same_bytes` and `anti_rt_compare_bytes`.

### What it costs

| Operation | Dev | Release |
|---|---|---|
| a `str` value | 16 bytes | 16 bytes |
| a `char` value | 4 bytes | 4 bytes |
| a string literal | its bytes and one NUL in the read-only data, once per module | the same |
| copying or passing a `str` | 16 bytes, no allocation | the same |
| `s.len` | one load | one load |
| `s[i]` | a compare, a branch and a load | a load |
| `a == b` | one call of `anti_rt_same_bytes` | the same call, which the LTO link may inline |
| `f"..."` | no heap allocation, two words and one word per variable it reads in the frame, one call per text and per value | the same, with the calls inlined where `opt` knows the function |
| `text.format(f"...")` | one heap block of at least 32 bytes on top | the same block |
| `text.trim`, `text.find`, `text.to_bytes`, `text.from_bytes` | no allocation | no allocation |
| `text.copy`, `text.join`, `text.lower`, `text.upper`, `text.split` | one heap block | the same |

A text of `text.format` that fits in 32 bytes with its NUL takes one allocation. A longer one calls `realloc` again each time an append passes the room, which then doubles until it holds the bytes. The program frees the block, and a text that is never freed is a leak that `--memory-checks` reports. Memory that runs out in a builder ends the program with `anti: out of memory for <n> bytes` on the standard error, so `text.format` never gives a partial text.

The form of a text follows from the counts. A literal and a slice cost no allocation and no copy, so a text that exists already is passed as a `str` or cut with `s[lo..hi]` and `text.trim`. An `f"..."` that is printed or written to a sink costs one call per piece and no allocation. `text.format` pays for a text the program keeps. A loop that builds one long text calls `add` on one `Builder` and takes the text once at the end. It then grows one block by doubling, where a `text.format` per turn would allocate and free a block each turn. Comparing two texts with `==` costs one call and no allocation.

No operation on a `str` takes a lock or an atomic operation. The bounds check of `s[i]` stands in dev mode, as every such check does. In a release build an index past the end reads memory outside the text.

### Pitfalls

For a Java programmer:

- `s.len` counts bytes, not characters. `"héllo".len` is 6.
- `==` compares the text. No `equals` is needed, and no identity comparison of two texts exists.
- `+` does not join texts. The form is `text.format(f"{a}{b}")`.
- A text that `text.format` made is not collected. The program frees it with `delete(s)`.
- `s[i]` is a byte of the UTF-8 form, not a `char`.

For a C programmer:

- A `str` is 16 bytes and carries its length. `strlen` is never needed, and a `str` may hold no NUL at its end.
- A literal and a text that `text.format` made have a NUL after their bytes. A `str` from `s[lo..hi]`, `text.trim` or `text.from_bytes` shares memory and has none of its own, so its `ptr` is no C string. `text.to_c` gives one.
- `'a'` is a `char` of 4 bytes, not an `int` and not a byte.
- A `str` cannot be written through. The bytes of `text.copy(s)` can.

For a C++ programmer:

- A `str` is a `std::string_view`, not a `std::string`. It owns nothing and no destructor runs for it.
- A text that `text.format` made has no owner type. The program frees it once, by hand.
- A `str` has no buffer of its own for a short text. `text.format` of one byte takes a heap block of 32 bytes.

## Pattern literals

### In short

A pattern describes the shape of a text, such as four digits, a dash and two digits. Other languages call it a regular expression. The compiler reads every pattern you write as `re"..."`, so a mistake in one is an error at compile time and never at run time.

```anti
//! name: dates
import anti.io;

fn main() -> int
{
	let line = "paid 2026-12-23, sent 2026-12-28";
	for m in re"(\d{4})-(\d\d)-(\d\d)".find_all(line) {
		let month = m.group(2) ?? "";
		let day = m.group(3) ?? "";
		io.println(f"{m.text}: day {day} of month {month}");
	}
	return 0;
}
```

```text output
2026-12-23: day 23 of month 12
2026-12-28: day 28 of month 12
```

Parentheses make a group, and `group(2)` gives the text of the second one. A group may have taken no part in the match, so the result is a `?str`.

Use `text.find` or `==` for a fixed text and a pattern for a shape.

Cost: a search takes two blocks of the heap and frees them again. Reading a group searches the match once more. The first pattern of a program adds 340 to 390 KB to its file by the target, for the library that searches.

### What you know

Java compiles a regular expression with `Pattern.compile` at run time, and a malformed one throws `PatternSyntaxException` when that line runs. `String.matches` requires the whole text to match. C has `regcomp` and `regexec` of POSIX, whose compiled pattern the program frees with `regfree`. C++ has `std::regex`, compiled at run time from the ECMAScript grammar by default. In all three a pattern is a string until the program runs.

### The feature

`re"..."` is a pattern literal. It is raw, so a backslash stands for itself, and `re#"..."#` takes quotes inside. Its type is `*Regex`, a pointer to a class of the library. A literal, `Regex` and `Match` need no import. The engine is PCRE2.

antic compiles every literal while it checks the module. A malformed one is refused at the byte PCRE2 names, so no program runs with a pattern that does not compile. The program compiles each literal once before `main`, and the pointer is good until the program exits. No program deletes it.

A `*Regex` has four functions. Each finds a match anywhere in the text, and none needs the pattern to cover the whole text.

| Call | Result |
|---|---|
| `r.find(s)` | the first match, a `?Match`, or `none` |
| `r.find_all(s)` | an iterator over the matches, from left to right |
| `r.split(s)` | a heap `[]str` of the parts between the matches |
| `r.replace(out, s, template)` | nothing. It writes `s` into the sink `out` with each match replaced |

Matches never overlap, and after an empty match the search goes on one character later. A template names groups with `$1`, `${1}` and `${name}`, and `$$` writes one `$`. A group that the pattern lacks or that took no part writes nothing.

A `Match` has the fields `text`, `start` and `end`, the last two as byte offsets into the searched text. `m.group(n)` gives a group by its number and `m.group(name)` one by its name, each as a `?str`. Group 0 is the whole match. A group that does not exist or took no part gives `none`. antic does not check a name or a number against the literal.

A `Match` owns nothing. It points at the searched text and at the pattern, and every `str` it gives points into the searched text. Both outlive the match: the program deletes a text or a pattern of `regex.compile` after the last use of its matches. A literal lives until the program exits, so with one only the text matters.

A search never fails. PCRE2 tries every way to split a text between two nested repeats such as `(a+)+`, so a text that fails to match costs time exponential in its length. The match limit of PCRE2 ends such a search after 10 million steps, and the search gives no match, with no message. `find` then gives `none`, `find_all` and `split` stop there, and `replace` writes the rest of the text as it is. A group that calls itself without moving on, as `(?R)` in place, gives no match either. The search ends in the same way at a call such as `(?1)` when the `(*ACCEPT)` of that group stands in a lookaround, or when the call takes the groups of such a group back, as `(?1(1))`. A possessive quantifier, `a++`, and an atomic group, `(?>...)`, keep PCRE2 from going back into what they matched.

PCRE2 may give a wrong match for `(*ACCEPT)` or `(*THEN)` in a pattern with a positive lookaround, `(?=...)` or `(?<=...)`, or miss one. It takes the verb for one of the lookaround, also after the lookaround has finished. `re"a+(?=)(*THEN)ab"` matches `aaab`, and without `(?=)` it does not. A literal with such a pair is the warning `pattern-verb`, which a release build refuses.

```anti refused
//! error: PCRE2 may give a wrong match for `(*THEN)` beside the lookaround `(?=`, test the pattern [pattern-verb]
let found = re"a+(?=)(*THEN)ab".find("aaab");
```

Both verbs get the warning beside the scan of a substring, `(*scs:(1)...)`, too. A `(*THEN)` also gets it beside a call of a group, beside a repeated group together with a `|`, as in `(?:-(*THEN)(?:ab|a))+b`, and after a `.*` at the start. When the pattern calls a group, an `(*ACCEPT)` gets it beside every lookaround, also one that is negative or a condition, and beside a call that takes groups back, `(?1(1))`. Many of these patterns match right.

Write the pattern without the verb where you can. Otherwise test it with the texts that matter, and say so in an `allow`:

```anti
import anti.io;

fn main() -> int
{
	allow(pattern-verb, "tested with a word, a number and both")
	let r = re"(?=\w)(?:\d+(*THEN)px|\d+em)";
	for s in ["12px", "12em", "em"] {
		io.println(f"{s} {r.find(s) != none}");
	}
	return 0;
}
```

```text output
12px true
12em true
em false
```

`regex.compile` compiles its text while the program runs and gives no warning. Test a text with one of the two verbs in the same way.

A text may hold bytes that are no UTF-8, as a line of a file in another encoding does. A bad byte matches nothing, not even `.` or `[^a]`. The text before and after it is searched, and no match spans it. `replace` copies it as it stands. A walk over a long text with bad bytes may be slow for a pattern that starts with `.*` or `(?m)^`, or holds `\A`, `\G`, `\z`, `\Z` or a `(*`, since each search checks the text again.

`regex.compile(text)` of `anti.regex` compiles a pattern at run time. It gives a `*Regex` that the program deletes, or fails with `regex.BadPattern`, whose message names the byte.

`\d`, `\w` and `\s` mean their ASCII sets, and a pattern that starts with `(*UCP)` gives them their Unicode meaning. The flags are the inline flags of PCRE2, as `(?i)`.

antic and `regex.compile` refuse the settings `(*ANY)` and `(*ANYCRLF)` at the start of a pattern. With them PCRE2 may read outside a text that holds bad UTF-8. `\R` matches every line end that `(*ANY)` knows, and `(?:\r\n|\n|\r)` the three of `(*ANYCRLF)`. The settings `(*LF)`, `(*CR)`, `(*CRLF)`, `(*NUL)` and `(*BSR_ANYCRLF)` stay, and with the last one `\R` knows the same three line ends alone.

`(?m)^` and `(?m)$` take only LF for a line end. `(?<=\A|\R)` before a pattern and `(?=\R|\z)` after it hold at every line end, and neither takes the line end into the match. The second one alone, with no character before it, also holds between a CR and its LF.

```anti
import anti.io;

fn main() -> int
{
	let lines = "ab\r\nb\n\nb\rb\u{2028}ba";
	for m in re"(?<=\A|\R)b".find_all(lines) {
		io.println(f"starts a line: {m.start}");
	}
	for m in re"b(?=\R|\z)".find_all(lines) {
		io.println(f"ends a line: {m.start}");
	}
	return 0;
}
```

```text output
starts a line: 4
starts a line: 7
starts a line: 9
starts a line: 13
ends a line: 1
ends a line: 4
ends a line: 7
ends a line: 9
```

```anti
//! name: pats
import anti.io;
import anti.regex;

fn main() -> int
{
	let line = "on 2026-09-23, 7, 8";
	if let d = re"(?<year>\d{4})-(?<month>\d\d)".find(line) {
		let year = d.group("year") ?? "";
		let month = d.group(2) ?? "";
		io.println(f"{year} / {month}, all {d.text}, bytes {d.start} to {d.end}");
	}
	let n = 0;
	for m in re"\d+".find_all(line) {
		n += 1;
	}
	io.println(f"numbers {n}");
	let parts = re",\s*".split(line);
	defer delete(parts);
	io.println(f"parts {parts.len}, last {parts[parts.len - 1]}");
	let date = re"(?<y>\d{4})-(?<m>\d\d)-(?<d>\d\d)";
	date.replace(io.out(), "2026-09-23\n", "${d}/${m}/${y}");
	let r = regex.compile(r"\d+") catch fatal;
	defer delete(r);
	if let hit = r.find(line) {
		io.println(f"compiled {hit.text}");
	}
	let bad = regex.compile("a(b") catch e {
		io.println(e.message);
		return 0;
	};
	delete(bad);
	return 1;
}
```

```text output
2026 / 09, all 2026-09, bytes 3 to 10
numbers 5
parts 3, last 8
23/09/2026
compiled 2026
the pattern misses a closing parenthesis at byte 3
```

The parts of `split` are views of `line`, so `delete(parts)` gives back the slice alone.

`io.read_line` gives a line that the program deletes. The function below deletes each one after the walk over its matches, when no match points into it. A text of a match that lives on is copied first with `text.copy`.

```anti
import anti.io;

fn digits_of_input() -> int may fail
{
	let count = 0;
	let line = try io.read_line();
	while line != none do {
		for m in re"\d+".find_all(line) {
			count += m.text.len;
		}
		delete(line);
		line = try io.read_line();
	}
	return count;
}
```

The checker refuses each of the following.

```anti refused
//! error: the pattern misses a closing parenthesis at byte 3
let m = re"(ab".find("a");
```

```anti refused
//! error: `delete` takes memory from `alloc`
delete(re"a+");
```

```anti refused
//! error: a pattern literal is not a constant expression
const R: *Regex = re"a+";
```

`group` takes the address of its match, so antic counts the text it gives as a reference to that match. A function returns no group of its own local.

```anti refused
//! error: `m.group(...)` may hold `&m`, which a call was given
fn year(line: str) -> ?str
{
	let m = re"(\d{4})-".find(line) else { return none; };
	return m.group(1);
}
```

It returns a copy that its caller deletes, or `m.text` where the whole match is wanted. That field is a view of the searched text and no reference to the match.

```anti
import anti.text;

fn year(line: str) -> ?str
{
	let m = re"(\d{4})-".find(line) else { return none; };
	let y = m.group(1) else { return none; };
	return text.copy(y);
}

fn number(line: str) -> ?str
{
	let m = re"\d+".find(line) else { return none; };
	return m.text;
}
```

### How antic builds it

`Regex` is a class of `anti.regex` with one field, the pattern that PCRE2 compiled. A literal is a global of its module that holds the pointer to its object, one per distinct pattern. A constructor of the module compiles every literal before `main` runs, so a use reads the global and never compiles. A `Match` is a struct that records the search that found it, and it owns no memory. A group other than the whole match is found by running the search again.

The program below searches with a literal.

```anti
//! name: tested
import anti.io;

fn main() -> int
{
	if re"\d+".find("on 2026") != none {
		io.println("digits");
	}
	return 0;
}
```

```text output
digits
```

This is its constructor in release mode, and the start of `main`.

```llvm excerpt=tested target=linux-x86_64 mode=release
define internal noundef i64 @tested.main()
...
  %v1 = load ptr, ptr @tested.pattern.0.0, align 8
...
  %v4.i.i = load ptr, ptr %v2.i.i, align 8, !tbaa !44
  store ptr %v4.i.i, ptr %a1.i, align 8
...
  %v32.i.i = call i32 @anti_rt_regex_next(ptr nonnull dereferenceable(48) %a1.i, ptr nonnull %s1.i.i)
  %v34.i.i = icmp eq i32 %v32.i.i, 0
...
define internal void @"tested.patterns.start$3awritten"()
b0:
  %v2.i = tail call ptr @anti_rt_regex_literal(ptr nonnull @tested.0, i64 3)
...
  %v8.i = tail call dereferenceable_or_null(16) ptr @malloc(i64 16)
...
  store ptr %v2.i, ptr %v1.i.i, align 8, !tbaa !44
  tail call void @anti_rt_regex_kept(ptr nonnull %v8.i)
  store ptr %v8.i, ptr @tested.pattern.0.0, align 8
```

Line by line:

- `load ... @tested.pattern.0.0` reads the pointer to the `Regex` from the global of the literal.
- `%v4.i.i` is the pattern of PCRE2 in the object. It goes into `%a1.i`, the 48 bytes of the `Matches` that `find` walks one step. `opt` inlined `find`, `find_all` and `next`.
- `anti_rt_regex_next` searches and writes the `Match` into `%s1.i.i`. It gives 0 for no match, which is the `none` of the `?Match`.
- `@"tested.patterns.start$3awritten"` is the constructor, which `@llvm.global_ctors` of the module names. `anti_rt_regex_literal` compiles the 3 bytes of `\d+` at `@tested.0`.
- `malloc` takes the 16 bytes of the object, whose second word is the record of the pattern. `anti_rt_regex_kept` keeps it out of the leak report, and the last line stores the pointer in the global.

`Match` holds its text, the two offsets, the pattern, the searched text, the start of the search, its options and the end of the valid text there, `struct anti_match` of `src/rt/regex.h`. It stays a value of fixed size that a function returns and copies freely. A `?Match` adds the flag byte and its padding. `m.group("year")` calls the function `group_named` and `m.group(1)` calls `group`. The runtime runs the search of the match again with room for every group and takes the group from it.

Where it lives: `src/antic/pattern.c` compiles a literal in the checker with PCRE2, and `src/antic/sema_pattern.c` checks it. `imply_regex` of `src/antic/parser.c` adds the import. `lower_pattern` and `lower_patterns_start` of `src/antic/lower_pattern.c` write the globals and the constructor. `src/std/anti/regex.anti` holds the classes and the structs, and `src/rt/regex.c` and `src/rt/patterns.c` hold the runtime over PCRE2.

### What it costs

| Cost | Count |
|---|---|
| `size_of(Regex)` | 16 bytes |
| `size_of(Match)`, `size_of(?Match)` | 80 and 88 bytes |
| a literal at the start of the program | one compile by PCRE2 and three blocks of the heap, kept for the life of the program: the object, the record of the pattern with its text, and the code |
| the first search of a text with bad UTF-8 | one more compile by PCRE2 and one block, kept with the pattern. A walk over such a text costs about what one over valid text does. For a pattern that starts with `.*` or `(?m)^`, or holds `\A`, `\G`, `\z`, `\Z` or a `(*`, each search checks the rest of the text, so a walk costs the square of its length |
| a search with `(?>...)`, `?+`, `{n,m}+`, `(?R)`, `(*scs:...)`, `(*sr:...)`, `\R`, `\p` or `\P` in the pattern, or `\S` with `\h` or `\v` | up to about three times as long. antic turns off a speed-up of PCRE2 that would lose matches there |
| a literal at a use | one load of its global |
| a search, a step of `find_all` | one call into the runtime and PCRE2, and two blocks of the heap that the search frees before it returns: the match data of PCRE2 and its frames, at least 20 KiB |
| reading a group other than 0 | one more search, with the same two blocks |
| `split` | two walks of the matches, the first to count them, and one block for the parts, which the program frees |
| `replace` | one walk of the matches, whose searches share the two blocks. The sink decides what it stores |
| `regex.compile` | one compile by PCRE2 and three blocks, which `delete` frees, and one block that the call frees |
| a check of dev mode | none. A dev and a release build make the same calls |
| locks and atomic operations | none in a search |
| the executable | PCRE2 links when a program uses a pattern: 593,568 bytes against 204,400 for the program above with a comparison in place of the search, release for linux-x86_64 |

A match takes no lock and reads no global apart from the pattern, so threads search with one `Regex` at once. PCRE2 runs without its JIT and matches by backtracking, with its frames in the second block of a search.

The choice follows from the counts. A fixed text is cheaper as a `str` than as a pattern: `==`, `text.find`, `text.equal` and `switch` on a `str` cost no PCRE2, no heap block and no 389,168 bytes in the file. A pattern pays where the text has a shape. Then a literal is the better form wherever the pattern is known when the program is written: it is checked, and its compile happens once at the start. `regex.compile` serves a pattern that the user gives. Each group read is a search of its own, so a group that a loop uses is read into a local once, before the loop.

### Pitfalls

For a Java programmer:

- The pattern stands first, `re"a+".find(s)`, and a `str` has no function that takes one.
- `find` finds a match anywhere, as `Matcher.find` does. A test of the whole text anchors the pattern, `re"\A\d+\z"`. `$` holds before a newline at the end too.
- A malformed literal is a compile error. `regex.compile` is the run-time form, and its failure is an error value, not an exception.
- A misspelled group name gives `none` at run time, where `Matcher.group` throws.

For a C programmer:

- The syntax is that of PCRE2, not POSIX. `\d` and `(?<name>...)` work, and `[[:digit:]]` stands beside them.
- A literal is compiled once by the program and never freed. A pattern of `regex.compile` is freed with `delete`.
- A `str` of a match points into the searched text. Freeing that text leaves the match pointing at freed memory. The match points at its pattern too, so a compiled pattern outlives its matches.

For a C++ programmer:

- The grammar is that of PCRE2, not ECMAScript, and the engine backtracks. Nested repeats over the same text make it slow, and a search that reaches the match limit gives no match.
- A `Match` owns no memory and holds no positions of its groups. Each group read runs the search again.
- `re"..."` is raw, so `re"\d"` is the `R"(\d)"` of C++.

## Tuples

### In short

A tuple groups two values or more without a name for the group. It is the short way for a function to give two results. `let (a, b) = ...` takes it apart.

```anti
//! name: packing
import anti.io;

fn pack(eggs: int, box: int) -> (int, int)
{
	return (eggs / box, eggs % box);
}

fn main() -> int
{
	let (boxes, loose) = pack(20, 6);
	io.println(f"{boxes} boxes and {loose} loose eggs");
	return 0;
}
```

```text output
3 boxes and 2 loose eggs
```

Use a struct when the parts need names, or when the group goes through more than a function or two. `score.points` says more than `score.1`.

Cost: the bytes of its parts, as in a struct. A small tuple comes back in two registers, and none allocates.

### What you know

Java has no tuple, and a method that returns two values returns an object, such as a record. C returns a struct declared for the purpose, or writes through pointer parameters. C++ has `std::pair` and `std::tuple` with `std::get<0>` and structured bindings.

### The feature

A tuple type is two or more types in parentheses, `(int, str)`. A tuple value is two or more expressions in parentheses, `(1, "one")`. `t.0` and `t.1` name its elements, which can be read and assigned. A tuple is a value: an assignment or a call copies every element.

`let (a, b) = e;` takes a tuple apart into new variables, one per element. `for i, x in items` gives the index and the element of each turn. `for (k, v) in items` takes apart the tuple that each element of `items` is. Nothing else takes a tuple apart. A pattern inside a pattern is refused, as `let (a, (b, c)) = e;`, and so is an assignment to `(a, b)`.

Two tuples of one type compare with `==` when every element has `==`. A tuple has no `<`. A tuple may be an element of a tuple, a field, an array element, a constant and the key of a map.

```anti
//! name: pairs
import anti.io;

fn min_max(a: int, b: int) -> (int, int)
{
	if a < b {
		return (a, b);
	}
	return (b, a);
}

fn main() -> int
{
	let t = (1, "one");
	io.println(f"t.0 = {t.0}, t.1 = {t.1}");
	t.0 = 2;
	let (lo, hi) = min_max(9, 4);
	io.println(f"lo {lo}, hi {hi}, t.0 {t.0}");
	let nested: (int, (bool, str)) = (1, (true, "x"));
	io.println(f"nested.1.1 = {nested.1.1}");
	let same = (lo, hi) == (4, 9);
	io.println(f"equal {same}");
	let items = [10, 20, 30];
	for i, v in items {
		io.println(f"{i}: {v}");
	}
	let named = [(1, "one"), (2, "two")];
	for (k, v) in named {
		io.println(f"{k}={v}");
	}
	io.println(f"(i8, i8) {size_of((i8, i8))}, (i8, int) {size_of((i8, int))}, (int, str) {size_of((int, str))}");
	io.println(f"(i8, int, i8) {size_of((i8, int, i8))}, (int, i8, i8) {size_of((int, i8, i8))}");
	return 0;
}
```

```text output
t.0 = 1, t.1 = one
lo 4, hi 9, t.0 2
nested.1.1 = x
equal true
0: 10
1: 20
2: 30
1=one
2=two
(i8, i8) 2, (i8, int) 16, (int, str) 24
(i8, int, i8) 24, (int, i8, i8) 16
```

The checker refuses each of the following.

```anti refused
//! error: `(int, str)` has 2 elements, and `2` is none of them
let t = (1, "one");
let u = t.2;
```

```anti refused
//! error: `(int, str)` has 2 elements, and the destructuring names 3
let t = (1, "one");
let (a, b, c) = t;
```

```anti refused
//! error: a tuple has two or more elements
let t: (int) = (1);
```

```anti refused
//! error: `<` needs numeric, `char` or `str` operands, found `(int, int)`
let t = (1, 2);
let u = (1, 3);
let less = t < u;
```

### How antic builds it

A tuple is an anonymous struct with the layout C gives a struct of the same members. The elements stand in order, each at the next offset that its alignment allows. The size is a multiple of the largest alignment. `(i8, int)` is therefore 16 bytes: one byte, seven of padding and eight.

Two tuple types with the same element types are one type. A tuple has no form in C, so an `export fn` takes none and gives none. An exported struct with named fields crosses instead.

The calling convention treats a tuple as that struct. On the System V targets a tuple of up to 16 bytes travels in two registers.

```llvm excerpt=pairs target=linux-x86_64 mode=release keep=functions
define hidden { i64, i64 } @pairs.min_max(i64 noundef %p0, i64 noundef %p1) local_unnamed_addr #1 {
b0:
  %p0.p1 = tail call i64 @llvm.smin.i64(i64 %p0, i64 %p1)
  %p1.p0 = tail call i64 @llvm.smax.i64(i64 %p0, i64 %p1)
  %v16.pn = insertvalue { i64, i64 } poison, i64 %p0.p1, 0
  %common.ret.op = insertvalue { i64, i64 } %v16.pn, i64 %p1.p0, 1
  ret { i64, i64 } %common.ret.op
}
```

The result type `{ i64, i64 }` is the pair of registers. `opt` has turned the `if` into `smin` and `smax`, and the two `insertvalue` lines put the smaller value first.

```asm excerpt=pairs target=linux-x86_64 mode=release keep=functions
<pairs.min_max>:
movq %rsi, %rdx
cmpq %rsi, %rdi
movq %rsi, %rax
cmovlq %rdi, %rax
cmovgq %rdi, %rdx
retq
```

The first element comes back in `rax` and the second in `rdx`. The function has no frame, no memory access and no branch.

A tuple above 16 bytes, such as `(int, str)`, is returned through a pointer that the caller passes. A function marked `may fail` returns its error in the register and writes its tuple through one out pointer, which [chapter 6]({{% relref "06-errors" %}}) describes.

In dev mode a tuple local is a slot of the frame, and `t.0` is a load at the offset of the element.

Where it lives: `src/antic/types.c` makes one type per distinct tuple, and `src/antic/layout.c` lays it out. `src/antic/abi.c` classifies it for each convention. `src/antic/sema_stmt.c` checks a destructuring.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes | the C struct of the elements, padding included | the same |
| Building one | one store per element | registers, when `opt` keeps it out of memory |
| `t.0` | one load | one register |
| `let (a, b) = e;` | one load and one store per element | none beyond the values |
| Passing and returning | up to 16 bytes in two registers on System V and AAPCS64, larger through a pointer. On windows-x86_64 a tuple of 1, 2, 4 or 8 bytes in one register, any other through a pointer | the same |
| Heap allocations | 0 | 0 |
| Calls into the runtime | 0 | 0 |
| Checks | none | none |

The order of the elements decides the padding. The last line of the program above prints 24 bytes for `(i8, int, i8)` and 16 for `(int, i8, i8)`.

A tuple and a struct of the same members have one layout and one cost, so the choice between them is one of names. A tuple suits a result that the caller takes apart at once, as `min_max` gives. A struct suits a value that travels further, since its fields have names, it takes an `operator fn lt` for `<`, and a C header names it as written. Returning two values in a tuple of up to 16 bytes costs two registers. Returning them through a pointer parameter costs a store and a load of each.

### Pitfalls

For a Java programmer:

- A tuple is a value, not an object. It has no identity, cannot be `null`, and an assignment copies it.
- Returning one allocates nothing.

For a C programmer:

- The layout is that of a C struct, so the order of the elements changes the size.
- `(x)` is a parenthesised expression, and a tuple has at least two elements.
- The comma is no operator. `(a, b)` is a pair, never `b` alone.

For a C++ programmer:

- An element is `t.0`, not `std::get<0>(t)`.
- `let (a, b) = e;` copies the elements. It binds no reference into the tuple.
- A tuple has no `<`. Sorting by two keys needs a struct with `operator fn lt`.

## Type inference

### In short

You seldom write the type of a variable. The compiler takes it from the value, and it stays the type of that variable. You write a type where you want another one than the value gives, and at every parameter and result of a named function.

```anti
//! name: guessed
import anti.io;

fn main() -> int
{
	let count = 3;
	let prices = [2.5, 4.0, 1.5];
	let small: u8 = 200;
	let total = 0.0;
	for p in prices {
		total += p;
	}
	io.println(f"{count} prices, together {total}");
	io.println(f"bytes: count {size_of(int)}, small {size_of(u8)}, prices {size_of([3]f64)}");
	io.println(f"small wraps to {small + 100}");
	return 0;
}
```

```text output
3 prices, together 8
bytes: count 8, small 1, prices 24
small wraps to 44
```

`count` is an `int` and `prices` an array of three `f64`. `small` would be an `int` without its type, and then `small + 100` would be 300.

Cost: none. The program is the same as with every type written out.

### What you know

`var` of Java and `auto` of C++ take the type of a local from its initialiser. C++ also deduces template arguments from the arguments of a call. C had no inference before `auto` of C23.

### The feature

Anti infers a type in the places that follow.

A `let` without a type takes the type of its initialiser.

```anti
let n = 5;
let ratio = 0.5;
let name = "tea";
let pair = (n, name);
let bytes = [1, 2, 3];
```

A literal takes its type from where it stands, wherever that place has a known type. Such a place is a typed variable or constant, a field, an argument or a result. The other operand of an operator and an element of a typed array give one too. Without such a context an integer literal is an `int` and a float literal an `f64`.

```anti
fn half(x: f32) -> f32 { return x / 2.0; }
let a: u8 = 200;
let b = a + 55;
let c = half(3.0);
let d: [3]i16 = [1, 2, 3];
```

A call of a generic function takes its type arguments from its arguments. A number literal comes after the others, so it takes the type they fix. [Chapter 10]({{% relref "10-generics" %}}) covers generics.

```anti
fn is_less<T: lt>(a: T, b: T) -> bool { return a < b; }
let small: u8 = 3;
let x = is_less(3, 4);
let y = is_less(small, 4) || is_less(4, small);
let z = is_less<u8>(3, 4);
```

The first call compares two `int`. The next two fix `T` as `u8` by `small`, and the literal `4` then becomes a `u8` before it as after it. The last names the type argument.

A literal of a generic struct takes its type arguments from its field values, where neither the literal nor its context writes them. Each value whose field names a parameter is checked alone, with no type expected, and binds the parameter. `Pair { a: 1.5, b: 2.5 }` is a `Pair<f64>`. Two values that bind one parameter to two types are refused, and so is a literal whose fields settle nothing, as `none` does not. [Chapter 10]({{% relref "10-generics" %}}) covers generic structs.

```anti
struct Pair<T>
{
	a: T,
	b: T,
}
let p = Pair { a: 1.5, b: 2.5 };
let q = Pair { a: 3, b: 4 as u8 };
let r: Pair<u8> = Pair { a: 3, b: 4 };
```

A number literal takes the type the other fields fix, so in `q` the literal `3` is a `u8` as well. The context of `r` gives the type, and the literals then take it.

An anonymous function takes the types of its parameters and its result from the parameter it is passed to. [Chapter 5]({{% relref "05-functions#anonymous-functions-and-closures" %}}) describes it. The names that a `for`, an `if let`, a `let (a, b)` or a `catch e` binds have no written type either, and take the one of their value.

Nothing else is inferred. A named function always names the types of its parameters and its result. An inferred type never depends on a later use of the variable, and it never changes.

The checker refuses each of the following.

```anti refused
//! error: `none` needs a type that may be `none` from its context
let n = none;
```

```anti refused
//! error: expected `int`, found a float literal
let a = [1, 2.0];
```

```anti refused
//! error: expected `int`, found `u8`
fn is_less<T: lt>(a: T, b: T) -> bool { return a < b; }
let small: u8 = 3;
let wide = 4;
let n = is_less(wide, small);
```

```anti refused
//! error: expected `i16`, found `int`
let xs = [1, 2, 3];
let n: i16 = xs.len;
```

```anti refused
//! error: expected `int`, found a float literal
struct Pair<T>
{
	a: T,
	b: T,
}
let q = Pair { a: 1, b: 2.5 };
```

```anti refused
//! error: `Box` is generic, and nothing gives its type arguments here
struct Box<T>
{
	v: ?*T,
}
let q = Box { v: none };
```

In the third block `wide` comes first and is an `int`, so `T` is `int` and `small` does not fit.

### How antic builds it

The checker fixes the type of every expression and writes it into the tree. `--dump-types` shows the result. This is `inferred` of the program below.

```anti
//! name: infer
export fn inferred(n: int) -> int
{
	let twice = n * 2;
	let big = twice > 100;
	if big {
		return 100;
	}
	return twice;
}

export fn written(n: int) -> int
{
	let twice: int = n * 2;
	let big: bool = twice > 100;
	if big {
		return 100;
	}
	return twice;
}

fn main(args: []str) -> int
{
	return inferred(args.len) - written(args.len);
}
```

```types excerpt=infer target=linux-x86_64 mode=release
export function inferred   fn(int) -> int
...
    let_stmt twice         int
      multiplicative *     int
        ident n            int
        int_lit 2          int
    let_stmt big           bool
      relation >           bool
        ident twice        int
        int_lit 100        int
```

`twice` is an `int` because `n * 2` is one, and the literal `2` is an `int` because `n` is one. `big` is a `bool` because a comparison gives one.

Lowering reads the types from the tree, so the IR and the LLVM module carry no trace of how a type was found. `inferred` and `written` compile to the same code.

```llvm excerpt=infer target=linux-x86_64 mode=release
  %v2 = shl i64 %p0, 1
  %common.ret.op = tail call i64 @llvm.smin.i64(i64 %v2, i64 100)
  ret i64 %common.ret.op
}
...
  %v2 = shl i64 %p0, 1
  %common.ret.op = tail call i64 @llvm.smin.i64(i64 %v2, i64 100)
  ret i64 %common.ret.op
}
```

The first three lines are the body of `inferred` and the last three the body of `written`.

Where it lives: `sema_stmt.c` of `src/antic/` gives a `let` its type. `sema_expr.c` and `sema_const.c` type a literal from its context, and `sema_generic.c` infers the type arguments of a call. `ast_dump_typed` of `src/antic/ast_dump.c` prints the checked tree.

### What it costs

| Cost | Dev | Release |
|---|---|---|
| Bytes, instructions, calls, checks | the same as with the type written | the same as with the type written |

Inference runs in the checker and adds nothing to the program. Writing a type out is therefore a choice of reading, apart from the places where it changes the type: `let b: u8 = 200;` makes a `u8` where `let b = 200;` makes an `int`, and a type argument written on a generic literal or call settles what the values would not.

### Pitfalls

For a Java programmer:

- `let n = 5;` makes a 64-bit `int`, where `var n = 5;` of Java makes 32 bits.
- `let x = 1.0;` makes a 64-bit `f64`.

For a C programmer:

- A literal has no type of its own. Where a `u8` is expected, `300` is refused. `200 + 100` there is a sum of two `u8`, which wraps to 44.
- An untyped integer literal is always `int`, never a narrower type that would fit it.

For a C++ programmer:

- `let` never infers a reference. It declares a new variable.
- A named function has no inferred result type. Its signature is written in full.
- The type arguments of a generic call come from the arguments that have a type, from the left. A literal follows them wherever it stands.

## Pointers, arrays and slices in short

The chapters that follow use pointers, arrays and slices. This section says enough about them to read those chapters.

- A pointer says where a value is. `&x` gives the address of `x`. If `x` is an `int`, the address has the type `*int`. `*p` reads or changes the value at the address `p`.
- An array holds a fixed number of values in a row. After `let a = [250, 120, 340];` the type of `a` is `[3]int`, so the number is part of the type. The first value is `a[0]` and the last one `a[2]`.
- A slice says where a row of values starts and how many there are. Its type is `[]int`, without a number. `a[0..2]` is a slice of the first two values of `a`.

```anti
//! name: prices
import anti.io;

fn total(prices: []int) -> int
{
	let sum = 0;
	for p in prices {
		sum += p;
	}
	return sum;
}

fn add_tax(price: *int)
{
	*price += *price / 10;
}

fn main() -> int
{
	let prices = [250, 120, 340];
	add_tax(&prices[0]);
	io.println(f"first {prices[0]}");
	io.println(f"all {total(prices[0..prices.len])}, first two {total(prices[0..2])}");
	return 0;
}
```

```text output
first 275
all 735, first two 395
```

`add_tax` gets the address of the first price, so it changes the price in the array itself. With a parameter `price: int` it would change a copy.

`total` takes a slice, so it works for any number of prices. An array is not a slice, and `total(prices)` is refused. `prices[0..prices.len]` makes a slice of the whole array, and there is no shorter form. The end is not part of the slice, so `0..2` gives the values at 0 and 1.

A pointer and a slice hold no values of their own. They lead to values that belong to somebody else, and must not be used after those are gone. A struct behind a pointer needs no `*` for its fields: `p.name` reads the field through `p`.

Cost: a pointer is 8 bytes and a slice 16. Making one copies no value. `let b = a;` of an array copies every value.

[Chapter 12]({{% relref "12-memory" %}}) has every rule of pointers, arrays and slices. [Chapter 11]({{% relref "11-ownership" %}}) says who ends the value that a pointer leads to.
