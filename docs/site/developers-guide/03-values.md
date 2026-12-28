---
title: "Values"
description: "Numbers, text, bytes, variables, constants, operators and tuples: how to write them, what the rules are, and what happens when a number gets too large."
summary: "The values that are built into Anti. How to write numbers and text, declare variables and constants, calculate, convert between types, search in a text and group values in a tuple. Each section shows what the compiler makes of the code and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 30
tags: [compilers, programming-languages]
keywords: [types, literals, integer overflow, wrapping arithmetic, strings, regular expressions, tuples, type inference]
---

Every program works with values: numbers, pieces of text, answers of yes or no. This chapter describes the kinds of values that are built into Anti. You learn how to write them, how to give them a name and how to calculate with them.

Most sections start with a part called "In short". It says what the feature is for, shows a small program and tells you what the feature costs. If you are learning the language, first read only those nine parts and the last section. The other parts contain every rule, explain what the compiler makes of your code, and give the exact cost. Come back to them when you need them.

| You want to | Section |
|---|---|
| choose a type for a number, or convert a number to another type | [Types and literals](#types-and-literals) |
| give a value a name | [Variables and constants](#variables-and-constants) |
| compare values, or combine conditions | [Operators](#operators) |
| count, divide or work with bits | [Integers](#integers) |
| calculate with fractions | [Floats](#floats) |
| cut, search or build a text | [Text and bytes](#text-and-bytes) |
| find text of a certain form, such as a date | [Pattern literals](#pattern-literals) |
| return two results from a function | [Tuples](#tuples) |
| know when you have to write a type | [Type inference](#type-inference) |
| understand `*T`, `&x`, `[3]int` and `[]int` | [Pointers, arrays and slices in short](#pointers-arrays-and-slices-in-short) |

Three rules apply in the whole chapter:

- A type has the same size on every computer.
- A number is never converted to another type unless you write `as`.
- The result of a calculation with signed numbers can be too large or too small for its type. A dev build then stops with a message. A release build continues with a wrapped result, which starts again at the other end of the range.

A dev build is the program that you make while you work on it. It contains extra checks. A release build is the finished program, without those checks.

The examples contain small functions. For example, `fn add(a: int, b: int) -> int { return a + b; }` has two parameters and returns an `int`. [Chapter 5]({{% relref "05-functions" %}}) explains functions in full. [Chapter 8]({{% relref "08-structs-enums" %}}) explains structs and enums, and [chapter 12]({{% relref "12-memory" %}}) explains arrays and slices.

## Types and literals

### In short

Every value has a type. The type says what kind of value it is and how many bytes it uses. `int` is a whole number and `f64` is a number with a fraction. `bool` is `true` or `false`, and `char` is one character.

Anti never converts a number to another type for you. When you need another type, you write the conversion with `as`.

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

`apples` is an `int` and `price` is an `f64`. You can only multiply two numbers of the same type, so the program first converts `apples` with `apples as f64`. Without the conversion the compiler gives an error that names both types.

The same rule applies to a number that you write in the code. `1` is a whole number, so write `1.0` when you need an `f64`.

Cost: a value uses the number of bytes of its type, which is 8 for an `int` and 1 for a `bool`. A conversion takes one or a few processor instructions and reserves no memory.

### Compared with Java, C and C++

Java has eight primitive types with a fixed size. Its `int` has 32 bits, and its `char` is one UTF-16 code unit. Java converts a number to a larger type without asking, for example from `int` to `long`.

In C and C++ the size of `int` and `long` depends on the platform. On some platforms `char` is signed and on others it is unsigned. Both languages convert a small integer to `int` before they calculate with it.

In all three languages you add a suffix such as `L`, `u` or `f` to choose the type of a number in the code.

### All the rules

A scalar value is a value without parts, such as a number or a character. The scalar types of Anti have fixed sizes. Two of them have a second name.

| Type | Second name | Bits | Values |
|---|---|---|---|
| `i8`, `i16`, `i32`, `i64` | `int` for `i64` | 8 to 64 | whole numbers, also negative ones, stored as two's complement |
| `u8`, `u16`, `u32`, `u64` | `byte` for `u8` | 8 to 64 | whole numbers from 0 |
| `f32`, `f64` | | 32, 64 | numbers with a fraction, in the binary format of IEEE 754 |
| `bool` | | 8 | `true` and `false` |
| `char` | | 32 | one character, as a Unicode scalar value |

Two's complement is the usual way to store negative numbers in bits. Unicode is a list that gives each character a number, its code point. A Unicode scalar value is a code point that can be a character. Some code points are reserved for other uses, for example 0xD800.

The other types are built from these or point to them:

- `str` is a text.
- `[N]T` is an array and `[]T` is a slice.
- `*T` and `?*T` are pointers.
- `?T` is an optional value, `fn(A) -> R` is the type of a function, and `(A, B)` is a tuple.
- `c.int`, `c.long` and the other C types are for working with C libraries. You find them in [chapter 17]({{% relref "17-c-interop" %}}).

A value that you write directly in the code, such as `42` or `'q'`, is called a literal. A literal has no suffix for its type. The compiler looks at the place where you use the literal and gives it the type that is needed there. If the place does not need a certain type, an integer literal is an `int` and a float literal is an `f64`.

| Literal | Examples | Rules |
|---|---|---|
| Integer | `42`, `1_000_000`, `0xFF_FF` | You can put a `_` between two digits. The prefix `0x` is in lower case. There is no `0b` and no octal form, and a number cannot start with an extra `0` |
| Float | `3.14`, `1.0e9`, `1.5E-3` | There must be digits on both sides of the `.`, so `1.`, `.5` and `1e9` are not allowed |
| Character | `'q'`, `'\n'`, `'\u{1F600}'` | exactly one character |
| Boolean | `true`, `false` | |
| Array | `[1, 2, 3]`, `[0; 16]` | `[v; n]` makes an array of `n` elements and copies `v` into each. If `v` is an object of a class, each element is made in its own place instead |

A literal must fit its type. The compiler reads `-128` as one number, so it fits an `i8`.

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

You convert a number with `x as T`. These conversions are possible:

- between any two integer types
- between an integer and a float
- between the two float types
- from a `bool` to an integer, but not back
- from a `char` to `u32` and from `u32` to a `char`. A `char` converts to no other type.

```anti
let narrow: i32 = 70000;
let wide: int = narrow as int;
let real = narrow as f64;
let whole = 2.9 as int;
let code = 'q' as u32;
let back = 113 as u32 as char;
let one = true as int;
```

An operator with two operands, such as `+`, needs the same type on both sides. If one side is a literal, it gets the type of the other side. In the example below `1` becomes a `u8`, so `c` is a `u8` as well.

```anti
let b: u8 = 200;
let c = b + 1;
let d: u8 = c;
```

The compiler does not accept any of the following.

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

### How the compiler implements it

A scalar value consists only of its own bytes. Nothing is stored beside it, and it is not wrapped in an object.

While your program calculates with a value, the value is in a register. A register is a small storage place inside the processor. A local variable has a place in the stack frame of its function, which is the memory that the function uses while it runs. A field is stored directly inside its struct or object, and an element directly inside its array.

The compiler translates your code in two steps. First it makes its own intermediate representation, called the IR. This is a list of small steps that is close to machine code. Then it writes that list as text for LLVM, the toolkit that makes the machine code. Every scalar type becomes one type in each of the two, and this is the same on every target.

| Anti | IR of antic | LLVM |
|---|---|---|
| `bool` | `i8` | `i8`. A result is marked as being 0 or 1 |
| `i8`, `u8` | `i8` | `i8` |
| `i16`, `u16` | `i16` | `i16` |
| `i32`, `u32`, `char` | `i32` | `i32` |
| `i64`, `u64` | `i64` | `i64` |
| `f32` | `f32` | `float` |
| `f64` | `f64` | `double` |
| `*T`, `?*T` | `ptr` | `ptr` |

As the table shows, `i8` and `u8` become the same LLVM type. The difference between signed and unsigned is in the instruction instead. For example, `sdiv` divides signed numbers and `udiv` divides unsigned ones. `sext` makes a signed number wider and `zext` makes an unsigned number wider.

A literal becomes a part of the instruction that uses it, so it needs no code of its own. The next program has four functions that each return a literal.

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

In this LLVM text, `define` starts a function and `ret` returns a value.

- `ret i32 42` returns the literal 42.
- `0x3FE0000000000000` is 0.5. LLVM text writes the bits of a `double` here, also when the type is `float`.
- `'q'` has become the number 113, which is its Unicode code point.
- `true` has become 1, stored in an `i8`.
- `zeroext` tells the caller that the rest of the register is filled with zeros, so the caller may read the whole register.
- `range(i8 0, 2)` says that the result is 0 or 1.

The file `llvm_emit_call.c` writes `signext` or `zeroext` for each parameter and result that is a small integer. The choice depends on whether the type is signed.

In the source of the compiler: `src/antic/lexer.c` reads a literal. `sema_const.c` and `sema_expr.c` of `src/antic/` give it its type and check that it fits. The types are in `src/antic/types.c` and their sizes in `src/antic/layout.c`. `lower_cast` of `src/antic/lower_expr.c` translates `as` into the IR.

### What it costs

`size_of` gives the number of bytes of a type. This program prints it for a few types. The numbers are the same on all six targets.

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

| Cost | Dev build | Release build |
|---|---|---|
| Bytes for each value | see the output above | the same |
| Memory reserved on the heap | 0 | 0 |
| Calls to the runtime | 0 | 0 |
| A literal | is part of the instruction that uses it | the same |
| `as` to a wider type | one `sext`, `zext` or `fpext` | the same |
| `as` between a signed and an unsigned type | one comparison with 0 and one branch. If the new type is also narrower, the range check is added to this. An unsigned type to a wider signed type needs neither | no check |
| `as` to a narrower integer type | one `trunc`, then a conversion back, a comparison and a branch to check the range | one `trunc` |

The heap in this table is the memory that a program asks for while it runs. The runtime is the small library that is part of every Anti program. A branch is an instruction that jumps to another place in the code if a condition is true. `sext`, `zext` and `fpext` make a value wider, and `trunc` cuts off the upper bits.

The compiler replaces `size_of` by the number, so it takes no time when the program runs. The section about integers below shows the range check of an `as` to a narrower type.

The text `f"..."` in the function `show` is written directly to the standard output. No text is stored on the heap for it. All programs in this manual print in this way, and "Text and bytes" below explains it.

When you choose the size of an integer, you mostly choose how much memory you use. `int` is the type of every length and every index: `s.len`, `xs.len`, and the `i` of `for i in 0..n`. If you use `int` for your own counts and indexes, you need no `as`.

A smaller type is useful when you store many values next to each other. The last two lines of the output show this: `[1000]i32` uses half the memory of `[1000]int`. The disadvantage is that you need an `as` each time you use such a value together with an `int`. An `as` to the smaller type also has a range check in a dev build.

Use `byte` for raw data and `char` for one character. For a text, use `str`. It stores the text as UTF-8, with one to four bytes for each character. An array of `char` uses four bytes for each of them.

### What to watch out for

For a Java programmer:

- `int` has 64 bits. The types of 32 bits are called `i32` and `f32`.
- `char` has 32 bits and always contains a whole character, never half of a surrogate pair.
- `byte` is unsigned, so its values are 0 to 255.
- Anti does not convert to a larger type for you. If you pass an `i32` where an `int` is needed, you get an error.
- There are no suffixes. `1L` and `1.5f` are errors, because the type depends on the place where you use the number.

For a C programmer:

- A small integer is not converted to `int` first. If `b` is a `u8`, then `b + 1` is a `u8` too, and it wraps at 256.
- A `char` is not a byte. The type for a byte is `byte`. `'a'` is a `char`, and you can only convert it to `u32`.
- A number that starts with `0` is an error, not an octal number.
- `1e9`, `1.` and `.5` are errors. Write `1.0e9`.
- A `bool` is not an integer. If `n` is an `int`, `if n` is an error, so write `if n != 0`.

For a C++ programmer:

- There are no implicit conversions between numbers. You write `as` for a conversion to a larger type and for one to a smaller type.
- A float literal needs no `f` to become an `f32`. An integer literal never becomes a float.
- `'ab'` is an error, because a character literal contains one character.

## Variables and constants

### In short

`let` declares a variable, and you can change its value later. `const` gives a name to a value that is known when the program is compiled. That value never changes.

You must give a variable a value when you declare it. A program can therefore never read a variable that has no value yet.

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

`LIVES` is the constant with the number to start from. `lives` is a variable that starts with the same number and becomes one lower in each turn of the loop.

Use a `const` for a fixed number with a meaning, such as a limit or a size. Use a `let` for everything that the program calculates.

Cost: a variable is stored in a register, which is a storage place inside the processor, or in a few bytes of the stack. The stack is the memory of the functions that are running. A number in a `const` uses no memory, because the compiler puts the number into each line that uses it.

### Compared with Java, C and C++

Java does not let you read a local variable before you assign it. With `final` you can assign it only once.

In C and C++ a local variable without a first value contains whatever was in that memory. In C a `const` object is still stored in memory and has an address. In C++ a `constexpr` is a value that the compiler calculates.

### All the rules

`let` declares a local variable and always gives it a first value. You can leave out the type if the compiler can see it from that value.

```anti
let x = 5;
let y: f32 = 1.0;
x = x + 1;
y = 2.0;
```

You can assign a new value to a local variable, but its type never changes. After `let x = 5;` the line `x = "five"` is an error. The variable exists until the end of its block.

`const` declares a constant. You always write its type. Its value must be a constant expression, which is an expression that the compiler can calculate. It can contain:

- literals, other constants, operators, `as` and `size_of`
- an enum value and `none`
- a struct, a tuple or an array literal whose parts are constant expressions
- `.len` of a constant `str`
- `.len` of a fixed array in a variable, a parameter or a field. An array that a call returns does not count. An array that you take from another array only counts if the index is a constant.

A function is not a constant expression.

You can declare a constant in a module, in a block, or in the body of a struct, an enum or a class. Inside such a body you use only the name of the constant. This works in the fields, in their default values and in the functions. Outside the body you write `Name.NAME`. A local variable or a parameter can have the same name as the constant. The name then means the variable or the parameter. With `pub const` in a module, other modules that import it can use the constant too.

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

A module can also have variables. You declare one with `let name: T = value;` outside every function.

- Only its own module can use the variable, unless you write `pub`. Another module reads and writes a `pub let` as `m.name`, where `m` is the module.
- The value must be a constant expression. If the type is a function type, it can also be the name of a function. The value is already part of the compiled file, so the variable has it before `main` starts.
- The variable cannot contain an object of a class.
- If the variable is a pointer, its type is `?*T` and it starts as `none`.
- A `worker` function cannot use a module variable, because a worker runs on another thread.

In this example, `count` changes the module variable `calls`.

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

A module variable that is a pointer needs the `?` in its type. Without it you get an error:

```anti refused
//! error: a module variable of a pointer type is `?*T`
pub let best: *int = none;
```

Inside an inner block you can declare a name again, also with another type. The new variable hides the outer one until the inner block ends. In the same way, a variable in the body of a function can hide a parameter.

The program below uses a constant of the module, a constant in a block and a name that hides another. One function is marked `export fn`, and you will see this in later examples too. An exported function keeps its plain name, and it is still there after a release build. That is why the examples can show what the compiler made of it. [Chapter 17]({{% relref "17-c-interop" %}}) explains `export fn`.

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

The inner `n` is the text `tea`. After the inner block, `n` is the number 96 again.

The compiler does not accept any of the following.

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

### How the compiler implements it

How a local variable is stored depends on its use.

- If the code never takes its address with `&`, a variable of a scalar type becomes a temporary of the IR. In the LLVM text each temporary is an `alloca` at the start of the function. An `alloca` reserves a place on the stack. Each assignment becomes a `store` into that place and each use becomes a `load` from it.
- If the code takes its address, the variable becomes a `slot` of the IR. A struct, an array, a `str` and a tuple always become a slot. A slot is an `alloca` with the size of the value.

A constant that is a number is not stored at all. The compiler calculates its value and writes the number in every place that uses it. This is the function `limit` of the program above in a dev build.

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

`%t0` is the variable `n`. `store i64 32` is the line `let n = HALF;`, and the compiler has already calculated that `HALF` is 32. The `64` in the addition is `LIMIT`. Nothing in the module stores `LIMIT` or `HALF`.

The dev build still does the addition when the program runs, because the addition includes a check for a result that is too large.

In a release build the program `opt`, the optimizer of LLVM, improves the code. It moves the three `alloca` into registers and then calculates the result of the whole function.

```llvm excerpt=consts target=linux-x86_64 mode=release
define internal noundef i64 @limit() #0 {
b0:
  ret i64 96
}
```

A constant of type `str` refers to the stored bytes of its text. Equal texts in a module are stored once. If you write `"tea"` somewhere else in the module, it uses the same bytes as `GREETING`.

In the source of the compiler: `sema_const.c` of `src/antic/` calculates a constant expression, and `lower_stmt.c` translates a `let` into the IR. `src/antic/llvm_emit_function.c` writes the `alloca` of each temporary and slot.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| A local variable of a scalar type | a place on the stack with the size of the type, one store for each write and one load for each read | a register, or nothing when `opt` can calculate the result |
| A constant of a scalar type | 0 bytes. The value is part of each instruction that uses it | the same |
| A constant `str` or array | its bytes, stored once in the read-only data of the program | the same |
| Memory reserved on the heap | 0 | 0 |
| Calls to the runtime | 0 | 0 |
| Checks | none for the declaration | none |

The first value of a local variable takes one store in a dev build. In a release build `opt` removes the store if nothing reads that value.

Use a `const` for a value that is known when you compile. In both kinds of build it needs no place on the stack, no store and no load. The value is part of the instruction that uses it. A `let` with the same value takes a place and a store in a dev build. A release build removes them. A `const` in the body of a class costs the same as one in the module. The only difference is how you write its name.

A module variable is stored in the executable itself. In the LLVM text, the variable `calls` of the example above is named `calls.calls`: the module and the variable. Using it is an ordinary load or store in both kinds of build.

```llvm excerpt=calls target=linux-x86_64 mode=dev
  store ptr @calls.calls, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load i64, ptr %v0, align 8
```

These three lines read `calls` in the function `count`. The dev build first puts the address of the variable into a place on the stack. It then loads the address and reads the value. A release build uses the address directly.

### What to watch out for

For a Java programmer:

- A `let` is never `final`. Only a `const` cannot change, and its value must be known when you compile.
- You can declare a name again in an inner block. Java does not allow this for local variables.

For a C programmer:

- A local variable always has a first value, and no compiler option changes this.
- A `const` is not an object in memory and has no address. It is like an `enum` constant in C. A number uses no memory. The bytes of a `str` or an array are in the read-only data.
- You must write the type of a `const`.

For a C++ programmer:

- `const` means what `constexpr` means in C++. For a value that is calculated at run time, use `let`.
- `let` never makes a reference, as `auto&` does. It always makes a new variable with a copy of the value.
- A function call is not a constant expression, so there are no `constexpr` functions.

## Operators

### In short

You use operators to calculate with numbers, to compare values and to combine conditions. The order in which they are applied is that of C, so `2 + 3 * 4` is 14. `&&` means "and", `||` means "or", and `!` means "not". A condition must be a `bool`. A number does not count as true or false.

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

`&&` does not look at the second part if the first part is already false. At 20 o'clock `hour < 17` is false, so the program never looks at `holiday`.

Cost: most operators take one processor instruction. A condition with `&&` or `||` may add a branch, which is an instruction that jumps to another place in the code if a condition is true.

### Compared with Java, C and C++

Java, C and C++ apply their operators in the same order. In that order `==` comes before `&`. In C, `x & 1 == 0` therefore tests `x & (1 == 0)`, which surprises many people.

Java calculates the operands of an operator and the arguments of a call from left to right. C does not say in which order this happens. C++ has a fixed order since C++17 for some operators, such as `<<` and `=`, but not for the arguments of a call.

All three languages have `?:`, `++` and `--`. In all three an assignment is an expression, so you can use its value.

### All the rules

The table shows which operators are applied first when an expression contains more than one. The operators at the bottom are applied first and those at the top last. Operators on the same line are applied from left to right. The exception is `??`, which is applied from right to left.

| Applied | Operators |
|---|---|
| last | `\|\|` |
| | `&&` |
| | `\|` |
| | `^` |
| | `&` |
| | `== !=` |
| | `< <= > >=` |
| | `??`, from right to left |
| | `<< >>` |
| | `+ - +% -%` |
| | `* / % *%` |
| | `as` and `as?` |
| | `- ! ~ & *` in front of an operand |
| first | `.`, a call and an index, after an operand |

Some of these operators are explained elsewhere. `+%`, `-%` and `*%` are in the section about integers below. `&` and `*` in front of an operand are for pointers, which the last section of this chapter introduces. `??` is in [chapter 7]({{% relref "07-optionals" %}}) and `as?` in [chapter 9]({{% relref "09-classes" %}}).

This is the order of C. Three examples show what it means:

- `-x as u8` is `(-x) as u8`. `as` comes before every operator with two operands, but after an operator in front of an operand.
- `1 << 2 + 3` is `1 << 5`.
- `a ?? b ?? c` is `a ?? (b ?? c)`.

The rules for types prevent the mistakes that this order causes in C:

- `&&`, `||` and `!` only work with a `bool`. `&`, `|`, `^` and `~` only work with integers. The compiler therefore gives an error for `x & 1 == 0`.
- A comparison returns a `bool`. A chain such as `a < b < c` would compare a `bool` with an `int`, so it is an error.
- A condition is a `bool`, never a number or a pointer.

The operands of an operator and the arguments of a call are calculated from left to right. In an assignment, the program first works out where the value must go and then calculates the value. In `xs[i()] = v()`, the call `i()` therefore runs first. The right side of `&&` or `||` is only calculated if the left side does not already decide the result.

An assignment is a statement, so it has no value that you can use. The same is true for `+=` and the other compound assignments. Anti has no `?:`, no `++` and no `--`.

The next program prints a line each time an operand is calculated, so you can see the order.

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

The multiplication `side("b", 2) * side("c", 3)` is done before the addition. Still, `side("a", 1)` runs first, because the operands are calculated in the order in which you write them. In the assignment to `xs`, the program prints `place` before `value`. The last line also shows that `true as int` is 1. `false as int` is 0.

The compiler does not accept any of the following.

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

### How the compiler implements it

An operator on two scalar values becomes one instruction of LLVM. For some operators it is an intrinsic, which is a built-in function of LLVM that becomes one or a few machine instructions. The sections about integers and floats below show which one belongs to each operator.

There is one case in this chapter where an operator calls a function. `==` and `<` on a `str` call the runtime, the small library in every Anti program. If you compare two tuples, arrays or structs with `==`, this call is made for each `str` in them. An operator that you define for a class is a call too, as [chapter 9]({{% relref "09-classes" %}}) explains.

The compiler first writes the steps that calculate the operands, in the order of your code. After them it writes the operation itself. The next excerpt shows the start of `main` above in the IR, the compiler's own list of small steps. Names such as `%6` are temporary values.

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

`agg` marks a parameter that consists of more than one value, such as a slice. The three calls are in the same order as in the program. `mulov` multiplies the results of the second and the third call. `addov` then adds the result of the first call. The lines that are left out prepare the `str` argument of each call and check the results of `*` and `+` for overflow.

`&&` and `||` become branches. The code for the right operand is in a block of its own. That block only runs if the left operand does not decide the result.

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

`sgt` compares two signed numbers with `>`. `%3` contains the result. It first gets the result of `a > 0`. If that is true, the program goes to `b1`, which replaces `%3` with the result of `b > 0`. Otherwise it goes directly to `b2`, which returns `%3`.

The value `%3` is assigned in two places here. In LLVM code a value may only be assigned once, which is called SSA form. The IR of antic does not have that rule.

A dev build keeps the branch in its LLVM text. In a release build the optimizer `opt` sees that `b > 0` cannot stop the program and changes nothing. It then calculates both comparisons and needs no branch.

```llvm excerpt=order target=linux-x86_64 mode=release
define internal noundef zeroext range(i8 0, 2) i8 @both(i64 noundef %p0, i64 noundef %p1) #1 {
b0:
  %v1 = icmp sgt i64 %p0, 0
  %v7 = icmp sgt i64 %p1, 0
  %spec.select = and i1 %v1, %v7
```

`and i1` combines the results of the two comparisons. `opt` only does this if it makes no difference that the right operand is calculated too early. If the right operand can stop the program or has an effect, such as a call that prints something, the branch stays.

In the source of the compiler: `parser_precedence` and `binary_links` of `src/antic/parser_expr.c` contain the order of the operators. `src/antic/sema_expr.c` checks the types of the operands. `src/antic/lower_expr.c` writes the operands in order, and the branches of `&&` and `||`.

### What it costs

| Operation | Dev build | Release build |
|---|---|---|
| comparing two scalar values | one instruction | one instruction |
| `&&`, `\|\|` | one branch for each operator | one `and` or `or` if the right operand has no effects, otherwise a branch |
| `!`, `~` | one instruction | one instruction |
| `b as int` of a `bool` | one `zext`, which makes the value wider | one `zext` |
| the fixed order of the operands | nothing: each operand is calculated once, at its own place in the code | nothing |
| Memory reserved on the heap | 0 | 0 |
| Calls to the runtime | 0, except for `==` and `<` on a `str`, also when the `str` is in a tuple, an array or a struct | the same |

The fixed order adds no instructions. As the IR of `order` shows, the compiler writes each operand once, in the order of your code.

`==` on a `str` calls the function `anti_rt_same_bytes`, and `<` calls `anti_rt_compare_bytes`. Both are in `src/rt/text.c`. They get the pointer and the length of both texts.

If both sides of a condition are cheap tests, a release build needs no branch for it. The function `both` shows this.

### What to watch out for

For a Java programmer:

- An assignment has no value, so you cannot write `while ((line = next()) != none)`. Read the value in the body of the loop instead.
- There is no `?:`. Declare the variable with `let` before an `if`, and assign it in each part of the `if`.
- `&` and `|` do not work with a `bool`. Java has them as versions of `&&` and `||` that always calculate both sides, and Anti has no such versions.

For a C programmer:

- `x & 1 == 0` is an error. Write the parentheses: `(x & 1) == 0`.
- The order of the operands is fixed, so `f(i(), j())` runs `i` first on every target.
- `if (p)` and `if (n)` are errors. Write `p != none` and `n != 0`.

For a C++ programmer:

- There is no `++` and no `--`. Write the statement `i += 1`.
- An operator never converts its operands. C++ makes the smaller number larger in `a < b`. In Anti this is an error if one is an `i32` and the other an `int`.
- The arguments of a call are calculated from left to right. C++ does not fix that order.

## Integers

### In short

An integer has a fixed number of bits, so there is a largest value that it can contain. Use `+`, `-` and `*` for ordinary calculations. If the result of a signed calculation does not fit, a dev build stops and tells you where.

Sometimes you want a number to start again at the other end of its range, for example in a clock. This is called wrapping. For it you use `+%`, `-%` and `*%`. A hash, which is a number calculated from data, needs it too.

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

`/` of two integers gives a whole number, and `%` gives the remainder. A `u8` can contain the numbers 0 to 255. One more than 255 does not fit, so `last +% 1` starts again at 0.

Use an `int` unless you have a reason to choose another type. Such reasons are a file format, a C library, or a large array that must be small in memory.

Cost: in a release build, `+`, `-` and `*` take one instruction each. A dev build adds a test and a branch to each signed one. A division takes a few more instructions, because a release build returns 0 when you divide by zero.

### Compared with Java, C and C++

In Java every integer operation wraps in two's complement, and a division by zero throws an exception. `Math.addExact` adds with a check.

In C and C++ a calculation with unsigned numbers wraps. For a signed overflow, a division by zero and a shift by too many bits, the behaviour is undefined. That means that anything can happen. Compilers offer functions with a check, such as `__builtin_add_overflow`.

### All the rules

An overflow is a result that does not fit in the type. Anti has two groups of operators for calculating, and they differ in what happens then.

| Operators | On overflow | Types |
|---|---|---|
| `+ - *` | signed: a dev build stops with a message, a release build wraps. Unsigned: both builds wrap | every number type |
| `+% -% *%` | every build wraps | integers |

The other operators for integers are `/` and `%`, the shifts `<<` and `>>`, the bit operators `& | ^ ~` and `-` in front of a number.

- `/` rounds toward zero, so `-7 / 2` is `-3`. The result of `%` has the sign of the left operand, so `-7 % 2` is `-1`.
- `>>` on a signed type keeps the sign. On an unsigned type it fills the free bits with zeros.
- `-` in front of a value works for a signed integer or a float. For an unsigned type it is an error.

The operators that calculate, work with bits or shift also have a compound assignment, such as `+=`, `<<=` and `+%=`. It only works with numbers. For any other type, write `a = a + b`. `&&` and `||` have no compound assignment. Anti has no `++` and no `--`.

Some operations have no useful result, such as a division by zero. A dev build checks for them before each operation in the table below. If a check fails, the program prints a message to the standard error output and is aborted. The message contains the operation, the values and the place in the source. This is called a trap.

A release build does not check. It gives the result in the last column, which is the same on every target.

| Operation | A dev build prints | A release build gives |
|---|---|---|
| signed `+ - *` with a result that does not fit | `overflow in +: left 9223372036854775807, right 1` | the wrapped result |
| `/` or `%` by zero | `division by zero in /: left 7` | 0 |
| the lowest value divided by `-1`, or the remainder of that | `overflow in /: left -9223372036854775808, right -1` | the lowest value for `/`, and 0 for `%` |
| `-` in front of the lowest value | `overflow in -: value -9223372036854775808` | the lowest value |
| a shift by less than 0 bits, or by as many bits as the type has or more | `shift count out of range for <<: count 65, width 64` | a shift by the count modulo the number of bits, so a count of 65 becomes 1 for a type of 64 bits |
| `as` to an integer type that cannot contain the value | `value out of range for i16: value 70000` | the low bits of the value |
| `as` to `char` of a number that is not a Unicode scalar value | `value out of range for char: value 1114112` | the number itself, unchecked |

Each message starts with `trap:` and ends with the place in the source. A full message is `trap: division by zero in /: left 7 at ints.anti:14:9`. After it comes the stack trace, which is the list of functions that were running. `+`, `-` and `*` on unsigned numbers wrap and are not checked in any build.

If the operands are constants, the compiler finds the mistake itself. Every case in the table is then a compiler error. Examples are `127 + 1` as an `i8`, `7 / 0`, `1 << 70`, `70000 as i16` and `0xD800 as u32 as char`. The lowest value divided by `-1` and `-` in front of the lowest value are errors as well.

The value of a `const` must also fit if its type is unsigned. The compiler does not accept `const N: u8 = 200 + 100;`, but `200 +% 100` is allowed and gives 44.

The next program shows each case. The output is from a release build.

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

The program uses `args.len` for the number 1. The compiler does not know that value, so it cannot calculate the results or report the mistakes itself.

Three lines of the output need an explanation:

- `1 << 65` is 2 in a release build. An `int` has 64 bits, and 65 modulo 64 is 1. So the number is shifted by 1 bit instead of 65.
- `70001 as i16` is 4465 in a release build. An `i16` keeps only the lowest 16 bits of the number. This is the same as 70001 modulo 65536.
- `200 + 100 as u8` is 44 in both builds, because a `+` on unsigned numbers always wraps. A `u8` starts again at 0 after 255, and 300 - 256 is 44.

A dev build of this program stops at the first line of `main` that calls `checked`. The shift by 65 and `70001 as i16` would also stop a dev build, because the shift count is out of range and 70001 does not fit an `i16`.

The texts of its messages are stored in the program as constants:

```llvm excerpt=ints target=linux-x86_64 mode=dev
overflow in +\00ints.anti:6:9\00"
...
division by zero in /\00ints.anti:14:9\00"
...
value out of range for i16\00ints.anti:18:9\00"
...
shift count out of range for <<\00ints.anti:33:18\00"
```

The compiler does not accept any of the following.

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

### How the compiler implements it

An integer operation becomes the machine instruction for that number of bits, and it works on values in registers.

In a dev build each checked operation is followed by a test and a branch. The branch leads to a block of code that only runs when the check fails. It calls `anti_rt_check_failed` with the operands, and that function never returns. If all checks pass, a program only spends time on the test and the branch. On x86_64 this is one `jo` after an `addq`.

A release build removes the block for the failed check before the LLVM text is written, so only the instruction itself is left. LLVM has a mark `nsw`, which promises that a signed result always fits. A release build does not write that mark, so LLVM never assumes it.

In the IR a checked `+` is the operation `addov` followed by `branchov`. [Chapter 2]({{% relref "02-how-antic-works" %}}) shows the same for `*`. In the LLVM text, the two become a call of an intrinsic and a branch. The name of the intrinsic ends in `with.overflow` and the number of bits. This is `checked` in a dev build.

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

Line by line:

- The intrinsic returns two values: the sum, and one bit that is set if there was an overflow.
- `add nsw` calculates the sum again as a plain value. The mark `nsw` is right here, because the program leaves this path when there is an overflow.
- `extractvalue` takes the overflow bit out, and `br` branches on it. `!prof !3` tells LLVM that the failure almost never happens.
- The call of `anti_rt_check_failed` passes the text of the message, its length 27, the number 1 that stands for an overflow, and the two operands.

The program `llc` of LLVM makes the machine code. On x86_64 it turns this into `addq` and `jo`, and on arm64 into `adds` and `b.vs`.

In a release build the check is gone before the LLVM text is written. `checked` and `wrapping` are then the same function. The `add` has no `nsw`, so LLVM may not assume that the result fits.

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

A division must also give a fixed result in a release build when the divisor is 0 or -1. The dev check is removed, but the instructions for these results stay.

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

`icmp eq` compares two values, and `select` chooses one of two values.

- `%v5` is the divisor, or 1 if the divisor is 0 or -1. The instruction `sdiv` therefore never gets values for which LLVM leaves the result undefined.
- `%v8` is `0 - a` if the divisor is -1.
- `%v9` is 0 if the divisor is 0, and otherwise `%v8`. This is the result of the function.

On arm64 the function has eight instructions and a `ret`, with one `sdiv` and no branch. On x86_64 `llc` adds a branch of its own, because the 64-bit division `idivq` is slow. The code tests whether both operands fit in 32 bits, and then uses the faster `divl`. If `opt` can prove that the divisor is not 0 or -1, only the `sdiv` is left. A divisor that is written as the number 10 is an example.

A shift first limits its count with `and i64 %count, 63` before the `shl`. The shift instructions of x86_64 and arm64 already do this themselves. For a type of 32 or 64 bits the machine code therefore contains no `and`. For a type of 8 or 16 bits it does.

An `as` to a narrower type is one `trunc` in a release build, which cuts off the upper bits. A dev build also converts the result back and compares it with the original value. This is the range check.

In the source of the compiler: `lower_binary_checks` of `src/antic/lower_check.c` writes the checks of an operator, and `lower_narrow_check` of the same file writes the check of `as`. `optimize_drop_failures` of `src/antic/optimize.c` removes them for a release build. `src/antic/arith.c` calculates the results of constants, and `src/antic/llvm_emit_function.c` writes the intrinsics. `anti_rt_check_failed` of `src/rt/check.c` prints the message.

### What it costs

| Operation | Dev build | Release build |
|---|---|---|
| signed `+ -` | the instruction and one branch on the overflow flag of the processor | the instruction |
| signed `*` | x86_64: `imulq` and `jo`. arm64: `smulh`, `mul`, `cmp`, `b.ne` | the instruction |
| unsigned `+ - *`, and `+% -% *%` | the instruction | the instruction |
| `/` and `%` | a comparison and a branch to check for zero, then the release code. A signed type has a second test and branch for the lowest value divided by -1 | the division and three `select` for a signed `/`, two for an unsigned `/`, and one for `%` |
| `<< >>` | a comparison and a branch to check the count, then the release code | the shift, and one `and` for a type of 8 or 16 bits |
| `as` to a narrower type | a conversion back, a comparison and a branch | one `trunc` |
| `as` between a signed and an unsigned type | one comparison with 0 and one branch. If the new type is also narrower, the range check is added to this. An unsigned type to a wider signed type needs neither | no check |

An integer uses the bytes of its type, from 1 to 8. No operation in this section reserves memory or uses a lock. The only call to the runtime is `anti_rt_check_failed`, and it only runs when a check fails.

A release build contains none of the checks. A signed overflow then wraps without a message, a division by zero gives 0, and a wrong shift count is limited. If your program needs a check to stop it, a release build does not stop. It continues with the results of the table above.

So choose the operator that says what you mean:

| What you mean | Operators | Cost in a release build |
|---|---|---|
| an ordinary calculation, where an overflow is a mistake | `+ - *` | one instruction, and a dev build finds the mistake |
| a calculation that must wrap, as in a hash or a checksum | `+% -% *%` | one instruction, and no check of a dev build stops the program |

Use `+%` for a calculation that must wrap, because a dev build would stop at `+`. Use `+` for everything else. In a release build it is the same instruction as `+%`, and in a dev build it is checked.

### What to watch out for

For a Java programmer:

- A signed overflow stops a dev build. In Java it wraps without a message. The `+` of Java is the `+%` of Anti.
- A division by zero does not throw an exception. A dev build is aborted, and a release build gives 0.
- There is no `>>>`. Use an unsigned type with `>>` to fill the free bits with zeros.
- `byte` is unsigned. If `b` is a `byte`, `b + 1` is a `byte` too.

For a C programmer:

- A signed overflow is defined: a dev build stops and a release build wraps. The compiler never assumes that it cannot happen.
- A small unsigned type is not converted to `int` first. `200 + 100` in a `u8` is 44.
- A shift by too many bits and a division by zero have a fixed result in a release build. You find it in the table above.
- An unsigned overflow is never checked. A `u64` that goes below 0 wraps in a dev build too.

For a C++ programmer:

- Integers are never converted implicitly, so you cannot compare a signed number with an unsigned one.
- A dev build checks an `as` to a narrower type. C++ never checks a `static_cast`.

## Floats

### In short

A float is a number with a fraction, such as a price per litre or a position on a screen. An `f64` keeps about 16 digits and an `f32` about 7. Most decimal fractions, such as 0.1, cannot be stored exactly as a float. A result can therefore be slightly wrong in its last digit.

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

`{litres * price:.2}` prints two digits after the point. Without `:.2` a float is printed with as many digits as it needs, so `8.0` is printed as `8`.

The second line of the output shows the small error. For this reason, do not compare two calculated floats with `==`. Look at the distance between them instead, as the program does with `math.abs`. For money, use an `int` and count in cents.

Cost: an `f64` uses 8 bytes and an `f32` uses 4. Each operator is one instruction, and no build checks it. `0.0 / 0.0` gives NaN, which means "not a number". If you store a calculated result through a pointer or pass it to C, two instructions are added. They give NaN the same bits on every computer.

### Compared with Java, C and C++

`float` and `double` in Java, C and C++ are the binary types of 32 and 64 bits from the standard IEEE 754. C and C++ convert between them, and from integers, without asking. A C or C++ compiler may also combine `a * b + c` into one instruction, which can change the last digit.

### All the rules

Anti has two float types, `f32` and `f64`. A float literal is an `f64` if the place where you use it does not need another type.

The operators are `+ - * /`, `-` in front of a value, and the six comparisons. `%` does not work with floats. Calculations follow IEEE 754 on every target:

- A division by zero gives infinity, and `0.0 / 0.0` gives NaN. No build checks an operator.
- A comparison with NaN is false. Only `!=` is true.

You convert to and from floats with `as`. There are four cases.

| Conversion | Result |
|---|---|
| integer to float | the nearest float. If two are equally near, the one with an even last bit |
| float to integer | the value without its fraction. If it does not fit the type, a dev build stops. A release build gives the lowest or the highest value of the type, and 0 for NaN |
| `f32` to `f64` | the same value, exactly |
| `f64` to `f32` | the nearest `f32`, or infinity if the value is too large. No build checks this |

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

This is the output of a release build. A dev build stops at `1.0e30 as int` with the message `value out of range for int: value 1e+30`.

The first two lines of the output show how many digits each type keeps. `nan == nan` is false, because every comparison with NaN except `!=` is false.

The runtime calculates the digits of a float itself, from its exact value and with integers. It does not use the C library for this. The printed text is therefore the same on every target.

The compiler does not accept any of the following.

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

### How the compiler implements it

The processor has separate registers for floats. They are called `xmm` on x86_64, and `d` or `s` on arm64. Each operator is one instruction on such a register. No build checks an operator, so a dev build and a release build use the same instruction. A dev build also keeps the local variables in memory, and it checks the range of a float before it becomes an integer.

In the LLVM text, each operation is one instruction: `fadd`, `fsub`, `fmul`, `fdiv` or `fcmp`. LLVM has "fast-math" options that let it change the order of calculations to save time. antic never uses them. LLVM therefore keeps the order, and does not combine a multiplication and an addition into one instruction.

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

This is a part of the code of `scale`, `below` and `to_int`.

- `fmul` and `fadd` are the multiplication and the addition of `x * y + 0.5`. They stay two instructions, `vmulsd` and `vaddsd`, also on a processor of level `v3`, which has one instruction for both. The result therefore has the same bits on all six targets.
- `fcmp uno` tests whether the result is NaN. If it is, `select` replaces it with `+qnan`, the one form of NaN that Anti uses.
- `fcmp olt` is the `<` of `below`. It is false for NaN. The other comparisons are `oeq`, `ole`, `ogt` and `oge`, and `!=` is `une`.
- `llvm.fptosi.sat` converts to a signed integer. For a value that does not fit it gives the lowest or the highest integer. `llvm.fptoui.sat` does the same for an unsigned integer.

`scale` needs the test for NaN because it is exported. C code can call it and look at the bits of its result, and these must be the same on every target. The compiler writes the same test before it stores a calculated float in memory that a pointer or a slice can reach, as in `p.x = a * 2.0`. It does not write the test for a float in a local variable that no pointer reaches. A copy such as `p.y = p.x` needs no test either.

Before a dev build converts a float to an integer, it makes the value an `f64` and compares it with the limits of the integer type. If the value is outside the limits, it calls `anti_rt_float_check_failed`. The upper limit in this test is a power of two, because no `f64` can contain the highest `i64` or `u64` exactly.

On arm64 the conversion to an integer is one instruction, `fcvtzs`. That instruction already gives the lowest or the highest value for a number that does not fit. On x86_64 `to_int` takes seven instructions. They are `vcvttsd2si` and two comparisons with conditional moves, for the upper limit and for NaN.

In the source of the compiler: `src/antic/llvm_emit_function.c` writes the float instructions. `lower_cast` of `src/antic/lower_expr.c` translates `as` into the IR. `anti_rt_builder_float` of `src/rt/text.c` writes the digits.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Bytes for each value | `f32` 4, `f64` 8 | the same |
| `+ - * /` and a comparison | one instruction | one instruction |
| storing a calculated float through a pointer or a slice, or passing it to C | one comparison and one `select` for NaN, beside the store | the same |
| Checks | the range of a float that is converted to an integer | none |
| `as` between `f32` and `f64`, and integer to float | one instruction. `u64` to float on x86_64 takes 5 | the same |
| float to integer | two comparisons and a branch, then the release code | arm64: 1 instruction to a type of 32 or 64 bits, 4 to `u8`. x86_64: 7 to `i64`, 6 to `i32`, 14 to `u64` |
| Memory reserved on the heap | 0 | 0 |

A dev build and a release build calculate the same float results, because neither uses a fast-math option. The one difference is that a dev build stops at a float that does not fit the integer type.

When you choose between the two types, you choose between precision and memory. `f64` keeps 15 to 17 decimal digits, and it is the type of a float literal if nothing else is needed. `f32` keeps 6 to 9 digits and uses half the memory. An operation on a single value takes one instruction for either type. Use `f32` for a large array, because twice as many values fit in the same memory. Use it also for data of a C library that needs it.

### What to watch out for

For a Java programmer:

- There is no type `float`. The type of 64 bits is `f64` and the type of 32 bits is `f32`.
- `1` is not a float. `let x: f32 = 1;` is an error, so write `1.0`.
- In a release build, a float that does not fit the integer type gives the lowest or highest value, and NaN gives 0. This is the same in Java. A dev build stops in both cases.

For a C programmer:

- `f64` is the `double` of C. In a struct for a C library, use `f32` or `c.float` for a `float`.
- A float is never converted to a wider float or to an integer for you, and an integer is never converted to a float.
- `%` does not work with floats. For the remainder of two floats, use `math.fmod` of `anti.math`.
- The result of converting a float that does not fit the integer type is defined. In C it is undefined behaviour.
- `a * b + c` is never combined into one instruction, whatever level of processor you build for.

## Text and bytes

### In short

A `str` is a text. The characters are stored somewhere else in memory. The `str` only says where they are and how many bytes they use. When you pass a text to a function, or take a part of one, no characters are copied.

`f"..."` builds a text with values in it. The module `anti.text` has functions to search, cut and join texts. You cannot join two texts with `+`. Write `text.format(f"{a}{b}")` instead.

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

`text.trim` removes the white space at both ends. `mail`, `name` and `host` are all parts of `line`: they point to its bytes, and nothing is copied. `text.format` is different. It makes a new text in memory, so the program must delete that text when it no longer needs it. The line `defer delete(kept)` does this at the end of `main`.

Both kinds of text have the type `str`, so you cannot see the difference in the type. Look at the function that returned the text:

- These functions of `anti.text` make a new text, which you delete: `format`, `copy`, `join`, `lower`, `upper` and `to_c`.
- The other functions that return a text give you a view, which is a part of a text that already exists. You do not delete a view.
- `split` returns a new slice of views. You delete the slice, but not the parts in it.

The length of a `str` is counted in bytes. A letter such as `é` uses two bytes. To go through the characters one by one, use `text.chars`.

Cost: a `str` is 16 bytes, however long the text is. Printing an `f"..."` reserves no memory. `text.format` reserves one block on the heap. The heap is the memory that a program asks for while it runs and later frees.

### Compared with Java, C and C++

In Java a `String` is an object that cannot change. It consists of UTF-16 code units, `length()` counts these units, and the garbage collector frees the object.

In C a string is a `char *` to bytes that end with a NUL, a byte with the value 0. To find the length, a C program must search for that byte.

In C++ a `std::string` owns its bytes and knows its size. It frees the bytes when it is destroyed.

### All the rules

A `str` consists of a pointer to bytes and the number of bytes. It does not own the bytes, so it does not free them. When you copy a `str`, you copy the pointer and the number, never the bytes.

You cannot change a text through a `str`. Do not do it through its `ptr` either. The bytes of a literal are read-only. If you write to them, a dev build is ended by a signal of the operating system. In a release build the result is not defined.

By convention the bytes are UTF-8, and a literal is always valid UTF-8. A file name from the system or a line of input keeps its bytes as they are. It may therefore contain bytes that are not valid.

| Expression | Type | Result |
|---|---|---|
| `s.len` | `int` | the number of bytes |
| `s.ptr` | `?*byte` | the address of the first byte |
| `s[i]` | `byte` | one byte. A dev build checks that `i` is inside the text |
| `s[lo..hi]` | `str` | the part from byte `lo` up to, but not including, byte `hi`. It uses the same memory, and has no NUL after it |
| `a == b`, `a != b` | `bool` | whether the bytes are equal |
| `a < b` and the other three | `bool` | the order of the bytes, which is also the order of the code points |

`lo` and `hi` in `s[lo..hi]` count bytes. If one of them is in the middle of a character, the character is cut and the part is not valid UTF-8. An index from `text.find` is always between two characters.

A `char` is one Unicode scalar value in 32 bits. Remember the difference: `'q'` is a `char`, but `s[i]` is a `byte`. You convert one to the other through `u32`, as in `s[i] as u32 as char`.

You cannot use a `str` directly in a `for`. Use `text.chars(s)` for its characters or `text.to_bytes(s)` for its bytes.

`+` does not work with a `str`. Build a text with `text.format(f"...")`, or with a `Builder` of `anti.text`.

A `[]byte` is a slice of bytes. It says nothing about what the bytes mean. [Chapter 12]({{% relref "12-memory" %}}) explains slices.

There are seven ways to write a text or a slice of bytes. An escape in this table is a code that starts with a backslash, such as `\n` for a new line.

| Literal | Type | Contents |
|---|---|---|
| `"..."` | `str` | text with escapes |
| `r"..."` | `str` | text in which a backslash is an ordinary character |
| `f"..."` | `anti.lang.Format` | text with values as `{expr}`. It is written at the moment when it is used |
| `rf"..."` | `anti.lang.Format` | the same, with a backslash as an ordinary character |
| `b"..."` | `[]byte` | bytes with escapes |
| `br"..."` | `[]byte` | bytes in which a backslash is an ordinary character |
| `x"00 AB CC"` | `[]byte` | bytes written as pairs of hex digits |

There is also `re"..."`, a pattern of type `*Regex`. "Pattern literals" below explains it.

If a text contains quotes, you can put hashes around it: `#"a "quoted" word"#`. If the literal has a prefix, the first hash comes after the prefix, as in `f#"..."#`. This works for every form except `x"..."`. A literal may continue on the next line, and the line break is then part of the text as `\n`. The prefix `fr"` does not exist, and the error message tells you which one to use.

```anti refused
//! error: `fr"` is not a prefix, write `rf"`
import anti.io;
let n = 1;
io.println(fr"{n}");
```

The escapes are `\n \r \t \\ \" \' \0`, `\xHH`, and `\u{H}` with one to six hex digits. In a `str` and a `char`, `\xHH` can be at most `\x7F` and `\0` is not allowed. So a `str` literal is always valid UTF-8 and never has a NUL inside. In a byte string you can use both freely.

The bytes of `b"..."`, `br"..."` and `x"..."` are read-only, like those of a text. If the compiler can see that you write to such a literal, as in `b[0] = 88`, it gives an error. It cannot see this if you pass the literal to a function that writes to its parameter. A dev build then ends with a bad access, and in a release build the effect is not defined. If you want to change the bytes, copy them first.

In an `f"..."`, each `{expr}` is replaced by its value. Write `{{` and `}}` if you need a brace in the text. You can use these values:

| Value | How it is written |
|---|---|
| an integer | its decimal digits |
| a float | the fewest digits from which the same value can be read back, such as `0.1` or `1e+20` |
| a `bool`, a `char`, a `str` | `true` or `false`, the character, the text |
| an enum | the name of its value |
| an object, a struct that implements `Text` of `anti.lang`, or a `*T` to one of these | the text that its `to_text` writes |

A `List`, a `Map` and a `Set` are objects. They write their elements, for example as `[1, 2]` and `{"a": 1}`. A tuple, an array, a slice, a union, an optional and a struct without `Text` cannot be written. The compiler gives an error for each of these, and also for a pointer to one.

After a colon you can say how a value must be formatted. This part has the form `[align][0][width][.precision][kind]`, and you can leave out each part. It only works for a number or a `str`.

| Part | Values | Works for |
|---|---|---|
| align | `<` left, `>` right, `^` centre | numbers and `str`. Without it, a number is on the right and a `str` on the left |
| `0` | fill with zeros after the sign | numbers, with a width and without an alignment |
| width | the minimum number of characters, written with one to nine digits | numbers and `str` |
| precision | the number of digits after the point | floats |
| kind | `x`, `X`, `b`, `o`: hex, hex in upper case, binary, octal | integers |
| kind | `e`, `f`: with and without an exponent, with 6 digits unless you give a precision. `{x:.2f}` and `{x:.2}` write the same | floats |

You can only use an `f"..."` as an argument for a parameter of the type `Format` of `anti.lang`. `io.println` has such a parameter. A `str` is accepted there too.

Making an `f"..."` does not write anything yet. The function that receives it writes it with `f.write(out)`. Here `out` is a `Sink`, which is any object that you can send bytes to. The function may write it more than once, and the values are then read again each time. The complete text is never built in memory, so nothing is reserved and nothing has to be freed. Only a parameter can have the type `Format`. You cannot store one in a field or a variable.

You can also use values of your own types in an `f"..."`. For this, `anti.lang` declares `interface Text { fn to_text(self, out: *Sink); }`.

- A struct needs `implements lang.Text` and a function `to_text`.
- A class does not need `implements`. Every class already has a `to_text` from `Object`, which writes the name of the class with its module path. You replace it with a `concrete fn`.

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

`Spot` writes its two numbers. `Plain` has no `to_text` of its own, so you see its name. `Marker` has replaced `to_text`.

The small function `put` is needed because an `f"..."` can only be passed to a parameter of type `Format`, and `out.write` takes bytes. Inside `put`, the literal is the parameter `f`, and `f.write(out)` writes it.

The compiler does not accept a struct without `implements lang.Text`.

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

If you need the text itself as a `str`, call `text.format(f"...")`. It reserves memory on the heap for the text, and you free it with `delete(s)`.

The module `anti.text` contains the functions for a `str`. They find, trim and split without copying the bytes, make a copy in upper or lower case, and read a number from a text. [The standard library]({{% relref "/standard-library#antitext" %}}) lists them all. If you want to change the bytes of a text, make a copy first with `let own_bytes = text.to_bytes(text.copy(s));`. Free it with `delete(own_bytes)`.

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

What you see in the output:

- `é` is two bytes in UTF-8: 195 and 169. So `"héllo"` has a length of 6 but only 5 characters.
- `s[0..3]` is the text `hé`, which is 3 bytes long.
- `"Z" < "a"` is true, because texts are compared byte by byte. `Z` is 90 and `a` is 97.
- `{name:>6}` and `{name:<6}` put `tea` on the right and on the left in 6 characters. `{price:8.2f}` uses 8 characters with 2 digits after the point. `{255:x}` writes 255 in hex.
- `text.parse_int` reads a number from a text and may fail. With `catch fatal` after the call, the program prints the error and ends if that happens. [Chapter 6]({{% relref "06-errors" %}}) explains functions that can fail, and how you handle their errors.

The compiler does not accept any of the following.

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

The last error has a reason that is easy to miss: a `"` also ends the `f"..."` when it is inside an `{expr}`. If you need a quote there, give the value a name first, as the program above does with `equal`. You can also put hashes around the literal: `f#"{key == "k"}"#`.

An optional value cannot be written, because it may be `none`:

```anti refused
//! error: `?*int` does not meet `Text`
import anti.io;
let p: ?*int = none;
io.println(f"{p}");
```

A field cannot have the type `Format`:

```anti refused
//! error: a `Format` is the type of a parameter alone
import anti.lang;
struct Line { text: lang.Format }
```

An `f"..."` is written when the program runs. It is therefore not a constant expression.

```anti refused
//! error: `f"..."` is not a constant expression
import anti.text;
const S: str = f"a";
```

### How the compiler implements it

A `str` is two values of 8 bytes that say where the bytes are. For a literal, the bytes are in the read-only data of the program. For a text from `text.format` they are on the heap. For a part such as `s[0..3]` they are inside another text. Copying a `str` copies the two values, and nothing is ever written through them.

An `f"..."` becomes a function that writes the parts of the text to a sink, and a pointer to the values that it reads.

In memory a `str` is a struct of 16 bytes, with the pointer at offset 0 and the length at offset 8. A `[]T` has the same layout. How a `str` is passed to a function depends on the calling convention of the target. That is the agreement on which registers contain the parameters.

| Target | A `str` parameter in the LLVM text |
|---|---|
| linux-x86_64, macos-x86_64 | two `i64`, in two registers |
| linux-arm64, macos-arm64, windows-arm64 | one `[2 x i64]`, in two registers |
| windows-x86_64 | a `ptr` to a copy that the caller makes |

The bytes of a string literal are stored in the module as a constant, with a NUL after them. The length does not count the NUL. If two literals have the same bytes, they are stored once. `llc`, the program that makes the machine code, puts them in the read-only data of the file. This part is called `.rodata` in an ELF file, `__TEXT,__const` in Mach-O and `.rdata` in COFF. These are the file formats of Linux, macOS and Windows.

The compiler makes a function from an `f"..."` in the same way as from an anonymous function `fn() { }`. This is the function for the literal in `label`, in a dev build.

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

- `%p0.0` and `%p0.1` are the sink that receives the bytes. It is a pointer to the interface `Sink`, which consists of the object and a table of its functions. `%p1` is the context. This is a small record on the stack of `label` that contains the address of `n`.
- `@texts.1` is the stored text `n = `, and `store i64 4` stores its length. These two stores make the `str` that `Format.text` writes to the sink.
- `%v17` reads `n` through the context. The text therefore shows the value that `n` has at the moment of writing.
- `Format.whole` writes `n`. Its other arguments are the number base 10 and the parts of the format after the colon, which all have their default values here.

`label` passes a `Format` to `text.format`. It consists of two addresses on the stack of `label`: the address of the function `texts.label.0` and the address of the context. If you pass a `str` in the place of an `f"..."`, the compiler makes a `Format` from the function `Format.held` and the address of the `str`.

Each kind of value has its own function. `Format.real` writes a float, `Format.truth` a `bool`, `Format.letter` a `char`, and `Format.name` an enum. A `str` is written by `Format.text`, or by `Format.field` if it has a width.

`text.format` writes the `Format` to a `Builder`, which is also a sink. A `Builder` contains a pointer to a block of memory, the length of the text so far, and the size of the block. `anti_rt_builder_append` of `src/rt/text.c` copies new bytes into the block as long as they fit, together with a NUL. When they do not fit, it makes the block larger with `realloc`. The first block has 32 bytes, and after that the size doubles each time. `text.format` returns the block as it is. So the block of a text has 32 bytes, 64, 128, or another power of two times 32. Only an empty text gets a block of one byte.

`io.println` writes the `Format` to a `Line` on its own stack, which has space for 256 bytes. When the space is full, it passes the bytes to the operating system. A line that fits is written with one call to the system.

`a == b` for two texts is a call of `anti_rt_same_bytes`. It compares the lengths first, and only calls `memcmp` to compare the bytes if the lengths are equal. `a < b` calls `anti_rt_compare_bytes`.

```llvm excerpt=texts target=linux-x86_64 mode=dev
  %v18 = call i32 (ptr, i64, ptr, i64) @anti_rt_same_bytes(ptr %v14, i64 %v15, ptr %v16, i64 %v17)
```

For `s[2]`, a dev build loads the length and compares it with the index. One unsigned comparison is enough for this, also for a negative index. Then it loads the byte. A release build leaves out the comparison.

In the source of the compiler: `src/antic/lexer.c` reads the forms of the literals and the parts of an `f"..."`. `src/antic/sema_expr.c` makes the function that writes them. `Format` and `Sink` are in `src/std/anti/lang.anti`. `Builder` and the functions for a `str` are in `src/std/anti/text.anti`. `src/rt/text.c` contains `anti_rt_builder_append`, `anti_rt_builder_take`, `anti_rt_same_bytes` and `anti_rt_compare_bytes`.

### What it costs

| Operation | Dev build | Release build |
|---|---|---|
| a `str` | 16 bytes | 16 bytes |
| a `char` | 4 bytes | 4 bytes |
| a string literal | its bytes and one NUL in the read-only data, once for each module | the same |
| copying or passing a `str` | 16 bytes are copied, no memory is reserved | the same |
| `s.len` | one load | one load |
| `s[i]` | a comparison, a branch and a load | a load |
| `a == b` | one call of `anti_rt_same_bytes` | the same call. The linker joins all compiled parts into one program. It may then put the code of the function in place of the call, which is called LTO |
| `f"..."` | nothing on the heap. On the stack 16 bytes, and 8 bytes for each variable that it reads. One call for each piece of text and each value | the same. `opt` puts the code of the called function in place of the call if it knows the function |
| `text.format(f"...")` | the same, and one block of at least 32 bytes on the heap | the same block |
| `text.trim`, `text.find`, `text.to_bytes`, `text.from_bytes` | no memory is reserved | no memory is reserved |
| `text.copy`, `text.join`, `text.lower`, `text.upper`, `text.split` | one block on the heap | the same |

`text.format` reserves memory once if the text and its NUL fit in 32 bytes. For a longer text it calls `realloc` each time new bytes do not fit, and the block doubles until they do.

The program must free the block. If it does not, `--memory-checks` reports the text as a leak, which is memory that was never freed. If there is no memory left while a text is built, the program ends. It prints `anti: out of memory for <n> bytes` to the standard error output. `text.format` therefore never returns half a text.

These costs tell you how to work with text:

- If the text already exists, pass it as a `str`, or take a part with `s[lo..hi]` or `text.trim`. This copies no text and reserves no memory.
- To print a text or write it to a sink, use an `f"..."`. It takes one call for each part and reserves no memory.
- Use `text.format` only for a text that the program must keep.
- To build one long text in a loop, make one `Builder`, call `add` on it in each turn, and take the text once at the end. The `Builder` then has one block that doubles when needed. With `text.format` in the loop, the program would reserve and free a block in each turn.
- Comparing two texts with `==` takes one call and reserves no memory.

No operation on a `str` uses a lock or an atomic operation, which are ways to share data between threads. Only a dev build checks the index in `s[i]`. In a release build, an index past the end reads memory outside the text.

### What to watch out for

For a Java programmer:

- `s.len` counts bytes, not characters. `"héllo".len` is 6.
- `==` compares the contents of the texts. You do not need `equals`. You cannot test whether two texts are the same object.
- `+` does not join texts. Write `text.format(f"{a}{b}")`.
- There is no garbage collector for a text from `text.format`. Free it with `delete(s)`.
- `s[i]` is a byte of the UTF-8 text, not a `char`.

For a C programmer:

- A `str` is 16 bytes and contains its length, so you never need `strlen`. There may be no NUL at the end of a `str`.
- A literal and a text from `text.format` have a NUL after their bytes. A `str` from `s[lo..hi]`, `text.trim` or `text.from_bytes` uses bytes that are stored elsewhere and has no NUL of its own. Its `ptr` is therefore not a C string. `text.to_c` makes one.
- `'a'` is a `char` of 4 bytes, not an `int` and not a byte.
- You cannot write through a `str`. You can write to the bytes of `text.copy(s)`.

For a C++ programmer:

- A `str` is like a `std::string_view`, not like a `std::string`. It owns nothing, and no destructor runs for it.
- A text from `text.format` has no owner that frees it. You free it once, yourself.
- A `str` cannot store a short text inside itself, as many versions of `std::string` do. `text.format` of one byte reserves 32 bytes on the heap.

## Pattern literals

### In short

A pattern describes what a piece of text looks like, for example four digits, a dash and two digits. Other languages call this a regular expression. You write a pattern as `re"..."`. The compiler checks the pattern. If it contains a mistake, you get a compiler error, and not an error when the program runs.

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

In the pattern, `\d` is a digit and `\d{4}` is four digits. `find_all` goes through every place where the pattern matches the text. Such a place is called a match.

Parentheses make a group, which is a part of the match that you can read separately. `m.group(2)` gives the text of the second group. A group can be missing from a match, so the result is a `?str`. This is a text that can also be `none`, which means "nothing here". With `?? ""` the program gets an empty text in that case. [Chapter 7]({{% relref "07-optionals" %}}) explains this.

Use a pattern when you know what the text looks like but not exactly what it is. To find a fixed text, use `text.find` or `==`.

Cost: a search reserves two blocks on the heap and frees them again. Reading a group does the search for that match once more. A program that uses patterns contains the library that searches. This makes the file 340 to 390 KB larger, depending on the target.

### Compared with Java, C and C++

In Java you compile a regular expression with `Pattern.compile` when the program runs. If the pattern has a mistake, that line throws `PatternSyntaxException`. `String.matches` needs the whole text to match.

C has `regcomp` and `regexec` from POSIX. The program frees the compiled pattern with `regfree`. C++ has `std::regex`, which is also compiled at run time and uses the ECMAScript syntax unless you choose another.

In all three languages a pattern is only a string until the program runs.

### All the rules

`re"..."` is a pattern literal. A backslash in it is an ordinary character, so you do not have to double it. If the pattern contains quotes, write `re#"..."#`. The type of a pattern is `*Regex`, a pointer to an object of a class in the library. You need no import for a literal, for `Regex` or for `Match`. The library that searches is PCRE2.

The compiler compiles every literal while it checks your module. If there is a mistake, you get an error that names the byte where PCRE2 found it. A program with a wrong pattern literal therefore never runs. When the program starts, it compiles each literal once, before `main`. You can use the pointer until the program ends, and you never delete it.

A `*Regex` has four functions. Each of them finds a match anywhere in the text. The pattern does not have to match the whole text.

| Call | Result |
|---|---|
| `r.find(s)` | a `?Match`: the first match, or `none` |
| `r.find_all(s)` | an iterator that goes through the matches from left to right |
| `r.split(s)` | a `[]str` on the heap with the parts between the matches |
| `r.replace(out, s, template)` | nothing. It writes `s` to the sink `out`, with each match replaced |

Two matches never overlap. A pattern can also match an empty piece of text. The search then continues one character later.

The template of `replace` is the text that replaces a match. In it, `$1`, `${1}` and `${name}` stand for the text of a group, and `$$` writes one `$`. If the pattern does not have the group, or the group was not part of the match, nothing is written for it.

A `Match` has the fields `text`, `start` and `end`. The last two are positions in the searched text, counted in bytes. `m.group(n)` gives a group by its number and `m.group(name)` gives one by its name. Group 0 is the whole match. The result is a `?str`, which is `none` if the group does not exist or was not part of the match. The compiler does not check the name or the number.

A `Match` does not own any memory. It points to the searched text and to the pattern, and each `str` that you get from it is a part of the searched text. Both must therefore exist as long as you use the match. If you delete the text, or a pattern from `regex.compile`, do it after the last use of the matches. A literal exists until the program ends, so with a literal you only have to think of the text.

A search never reports an error, but with some patterns it can take a long time. With two repeats inside each other, such as `(a+)+`, PCRE2 tries every way to divide the text between them. If the text does not match, the time is exponential in its length: one more character can double it.

PCRE2 therefore stops a search after 10 million steps. This is called the match limit. The search then gives no match, and there is no message. `find` returns `none`, `find_all` and `split` stop there, and `replace` writes the rest of the text unchanged.

You can prevent much of this work. Write `a++` instead of `a+`, which is called a possessive quantifier, or put a part of the pattern in an atomic group `(?>...)`. After PCRE2 has matched such a part, it does not go back to try other ways to match it. If the rest of the pattern needs one of those characters, there is then no match. For example, `a++ab` never matches.

The rest of this part is about rare patterns: groups that call each other, and instructions such as `(*ACCEPT)` and `(*THEN)`. If you do not use them, continue at the paragraph that starts with "The text that you search". Come back if the compiler gives you the warning `pattern-verb`.

A lookaround is a part of a pattern that looks at the text before or after a place, without making that text part of the match. For example, `a(?=b)` matches an `a` only if a `b` follows it. `(?=...)` and `(?<=...)` are positive: the text must be there. `(?!...)` and `(?<!...)` are negative: the text must not be there.

A pattern can also call a group. `(?1)` uses the pattern of group 1 again at that place, and `(?R)` uses the whole pattern. Two cases of this give no match, also without a message:

- a group that calls itself without moving forward in the text, as `(?R)` does when nothing comes before it
- a call inside a lookaround, if the called group contains `\K`, which moves the start of the match to the place where it is written

A group that repeats zero times, `{0}`, only exists to be called. If one of its alternatives starts with `^`, `\A` or `\G`, PCRE2 may take that for the start of the whole pattern. For example, `(a|^b){0}c` does not find the `c` in `xca`. Write the alternatives in a group of their own, as in `((?:a|^b)){0}c`.

`(*ACCEPT)` and `(*THEN)` are called verbs, which are instructions to PCRE2 inside a pattern. `(*ACCEPT)` ends the match at that place with success. In a lookaround or a called group it only ends that part. `(*THEN)` tells PCRE2 what to do if the rest of the pattern does not match: go to the next alternative after a `|`. Without a `|`, PCRE2 gives up at this starting position and tries the next one.

Three other verbs stop PCRE2 from going back to the text before them. They differ in what happens if the rest of the pattern does not match. `(*PRUNE)` tries the next starting position, and `(*SKIP)` tries the place where it stands. `(*COMMIT)` ends the search without a match.

`(*ACCEPT)` and `(*THEN)` can go wrong together with a positive lookaround. PCRE2 may then find a wrong match or miss one, because it treats the verb as a part of the lookaround. This can happen even when the lookaround is already finished. For example, `re"a+(?=)(*THEN)ab"` matches `aaab`, but the same pattern without `(?=)` does not. No match is the correct result here, because `a+` takes every `a` and `(*THEN)` does not let it give one back.

If a literal contains such a combination, the compiler gives the warning `pattern-verb`. A release build does not accept code with this warning, unless you allow it as shown below.

```anti refused
//! error: PCRE2 may give a wrong match for `(*THEN)` beside the lookaround `(?=`, test the pattern [pattern-verb]
let found = re"a+(?=)(*THEN)ab".find("aaab");
```

The word "beside" in the message means that both are in the same pattern. You get the warning in more cases. The message names the two parts, so you only need this list to understand why:

- for `(*ACCEPT)` and `(*THEN)`, beside `(*scs:(1)...)`, which searches again in the text of a group
- for `(*THEN)`, `(*PRUNE)`, `(*SKIP)` and `(*COMMIT)`, beside a call of a group, such as `(?1)`
- for `(*THEN)`, beside a repeated group if the pattern also contains a `|`, as in `(?:-(*THEN)(?:ab|a))+b`

Many of these patterns work well, but the compiler cannot tell which ones. That is why you must test them. If you can, write the pattern without the verb. Otherwise test it with the texts that your program must handle, and write in an `allow` that you did:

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

`regex.compile` compiles a pattern while the program runs, so it gives no warning. If such a pattern contains one of these verbs, test it in the same way.

The text that you search may contain bytes that are not UTF-8, for example a line from a file with another encoding. Such a byte matches nothing, not even `.` or `[^a]`. The text before and after it is searched as usual, but no match goes across it. `replace` copies the byte unchanged.

This also has an effect on speed. In a long text with such bytes, going through all matches can be slow for some patterns. These are patterns that contain `\A`, `\G`, `\z`, `\Z` or a `(*`. For them, each search checks the text again.

Use `regex.compile(text)` of `anti.regex` if the pattern is only known when the program runs, for example because the user types it. It returns a `*Regex` that you must delete. If the pattern has a mistake, it fails with `regex.BadPattern`. The message of that error names the byte.

`\d`, `\w` and `\s` only match ASCII characters. If the pattern starts with `(*UCP)`, they match the characters that Unicode gives for them. You write flags inside the pattern as in PCRE2, for example `(?i)` to ignore the difference between upper and lower case.

A pattern can start with a setting that says which characters end a line. The compiler and `regex.compile` do not accept two of these settings, `(*ANY)` and `(*ANYCRLF)`. With them PCRE2 may miss the start of a line in a text that contains invalid UTF-8. You can write the line ends in the pattern instead. `\r` is the character CR and `\n` is the character LF. Some files end each line with both, and others with only an LF.

- `\R` matches every line end that `(*ANY)` knows.
- `(?:\r\n|\n|\r)` matches the three line ends of `(*ANYCRLF)`.

The settings `(*LF)`, `(*CR)`, `(*CRLF)`, `(*NUL)` and `(*BSR_ANYCRLF)` are allowed. After `(*BSR_ANYCRLF)`, `\R` only matches the three line ends of `(*ANYCRLF)`.

`(?m)^` and `(?m)$` match at the start and the end of a line, but they only see an LF as a line end. For most texts that is enough. To find every kind of line end, write `(?<=\A|\R)` before the pattern and `(?=\R|\z)` after it. Neither of them makes the line end part of the match. If you use the second one without a character before it, it also matches between a CR and its LF. The next example uses both.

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

The text `lines` contains five line ends of four kinds. The first loop finds each `b` at the start of a line, and the second finds each `b` at the end of one.

The next program uses all the functions of a pattern.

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

`(?<year>\d{4})` is a group with the name `year`. The program reads it with `d.group("year")` and reads the second group by its number. `date.replace` writes the date in another order, with the names of the groups in the template. `io.out()` is the sink that writes to the standard output. The pattern `a(b` has a mistake, so `regex.compile` fails and the program prints the message.

The parts that `split` returns are views of `line`. So `delete(parts)` only frees the slice, not the text.

`io.read_line` returns a line that the program must delete. The next function deletes each line after the loop over its matches. At that moment no match is in use any more. If you want to keep the text of a match longer, copy it first with `text.copy`.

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

The compiler does not accept any of the following.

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

`group` receives the address of the match. The compiler therefore treats the text that it returns as a reference to that match. So a function cannot return a group of a match that is a local variable.

```anti refused
//! error: `m.group(...)` may hold `&m`, which a call was given
fn year(line: str) -> ?str
{
	let m = re"(\d{4})-".find(line) else { return none; };
	return m.group(1);
}
```

There are two ways to solve this. You can return a copy of the group, which the caller must delete. If you need the whole match and not one group, you can also return `m.text`. That field is a part of the searched text and does not refer to the match.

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

### How the compiler implements it

`Regex` is a class of `anti.regex` with one field: the pattern that PCRE2 has compiled. For each different pattern literal, the module has a global variable with a pointer to its `Regex` object. A constructor of the module compiles all literals. In LLVM a constructor is a function that runs before `main`. Using a literal therefore only reads the global variable.

A `Match` is a struct that remembers the search that found it. It owns no memory. If you ask for a group other than the whole match, the search is done again.

This program searches with a literal.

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

The excerpt shows the start of `main` and the constructor, in a release build.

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

- `load ... @tested.pattern.0.0` reads the pointer to the `Regex` from the global variable of the literal.
- `%v4.i.i` is the compiled pattern of PCRE2, read from the object. It is stored in `%a1.i`. These are the 48 bytes of a `Matches`, the iterator that `find` uses for one step. `opt` has put the code of `find`, `find_all` and `next` directly into `main`.
- `anti_rt_regex_next` does the search and writes the `Match` into `%s1.i.i`. It returns 0 if there is no match. This becomes the `none` of the `?Match`.
- `@"tested.patterns.start$3awritten"` is the constructor. `@llvm.global_ctors` of the module contains its name, so it runs before `main`. `anti_rt_regex_literal` compiles the 3 bytes of `\d+` that are stored at `@tested.0`.
- `malloc` reserves the 16 bytes of the object. The second half of the object points to the record of the pattern. `anti_rt_regex_kept` marks the object, so that it is not reported as a leak. The last line stores the pointer in the global variable.

A `Match` contains its text, its two positions, the pattern and the searched text. It also contains where the search started, its options, and the end of the valid text there. You find it as `struct anti_match` in `src/rt/regex.h`. It has a fixed size, so a function can return it and copy it. A `?Match` has one byte more to say whether there is a match, and some unused bytes after that.

`m.group("year")` calls the function `group_named`, and `m.group(1)` calls `group`. The runtime then does the search of the match again, this time with space for every group, and reads the group from the result.

In the source of the compiler: `src/antic/pattern.c` compiles a literal with PCRE2 to check it, and `src/antic/sema_pattern.c` checks its use. `imply_regex` of `src/antic/parser.c` adds the import. `lower_pattern` and `lower_patterns_start` of `src/antic/lower_pattern.c` write the global variables and the constructor. The classes and structs are in `src/std/anti/regex.anti`. The part of the runtime that calls PCRE2 is in `src/rt/regex.c` and `src/rt/patterns.c`.

### What it costs

| Cost | Amount |
|---|---|
| `size_of(Regex)` | 16 bytes |
| `size_of(Match)`, `size_of(?Match)` | 80 and 88 bytes |
| a literal, when the program starts | PCRE2 compiles it once. It uses three blocks on the heap until the program ends: the object, the record of the pattern with its text, and the compiled code |
| the first search in a text with invalid UTF-8 | PCRE2 compiles the pattern once more, and one block is kept with the pattern |
| going through the matches of a text with invalid UTF-8 | about the same as for a valid text. The exceptions are patterns that start with `.*` or `(?m)^`, or contain `\A`, `\G`, `\z`, `\Z` or a `(*`. For them each search checks the rest of the text, so the work grows with the square of the length |
| a search with `(?>...)`, `?+`, `{n,m}+`, `(?R)`, `(*scs:...)`, `(*sr:...)`, `\R`, `\p` or `\P` in the pattern, or `\S` together with `\h` or `\v` | up to about three times as long. PCRE2 has a trick to go faster that would lose matches here, so antic turns it off |
| using a literal | one load of its global variable |
| a search, or one step of `find_all` | one call to the runtime and PCRE2. It uses two blocks on the heap and frees them before it returns. They are the match data of PCRE2 and the memory for going back, at least 20 KiB |
| reading a group other than 0 | one more search, with the same two blocks |
| `split` | goes through the matches twice, the first time to count them. It reserves one block for the parts, which the program frees |
| `replace` | goes through the matches once, and all searches share the two blocks. The sink decides what is stored |
| `regex.compile` | PCRE2 compiles the pattern once. It uses three blocks that `delete` frees, and one block that the call itself frees |
| a check in a dev build | none. A dev build and a release build make the same calls |
| locks and atomic operations | none in a search |
| the size of the executable | PCRE2 is only added if a program uses a pattern. For linux-x86_64, a release build of the program above is 591,760 bytes. It is 204,784 bytes with a comparison in place of the search |

A search uses no lock, and the only shared data that it reads is the pattern. Several threads can therefore search with the same `Regex` at the same time. PCRE2 can also translate patterns to machine code while the program runs, which is called JIT. Anti does not use this. It searches by backtracking: PCRE2 tries one way to match and goes back to try another if it fails. The second block of a search contains the memory for this.

When to use what:

- For a fixed text, use `==`, `text.find`, `text.equal` or a `switch` on a `str`. They need no PCRE2 and no block on the heap, and they do not add 386,976 bytes to the file.
- Use a pattern if you know what the text looks like but not what it is.
- Use a literal if you know the pattern when you write the program. The compiler checks it, and it is compiled once at the start.
- Use `regex.compile` for a pattern that the user gives.
- Each time you read a group, the search is done again. If you need a group in a loop, store it in a local variable before the loop.

### What to watch out for

For a Java programmer:

- The pattern comes first: `re"a+".find(s)`. A `str` has no function that takes a pattern.
- `find` finds a match anywhere in the text, like `Matcher.find`. To test the whole text, write `re"\A\d+\z"`. Do not use `$` for the end, because it also matches before a newline at the end.
- A mistake in a literal is a compiler error. For a pattern that you compile at run time with `regex.compile`, a mistake is an error value and not an exception.
- If you misspell the name of a group, you get `none` when the program runs. `Matcher.group` throws an exception.

For a C programmer:

- The syntax is that of PCRE2, not of POSIX. You can use `\d` and `(?<name>...)`, and also `[[:digit:]]`.
- The program compiles a literal once and never frees it. A pattern from `regex.compile` is freed with `delete`.
- The `str` of a match points into the searched text. If you free that text, the match points to freed memory. A match also points to its pattern, so delete a compiled pattern after its matches.

For a C++ programmer:

- The syntax is that of PCRE2, not of ECMAScript, and the search uses backtracking. Repeats inside each other over the same text are slow. A search that reaches the match limit gives no match.
- A `Match` owns no memory and does not store the positions of its groups. Each time you read a group, the search is done again.
- In `re"..."` a backslash is an ordinary character. So `re"\d"` is the `R"(\d)"` of C++.

## Tuples

### In short

A tuple puts two or more values together, without a name for the group. It is a short way to return two results from a function. With `let (a, b) = ...` you store each part in a variable of its own.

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

`pack` returns two numbers: how many boxes are full, and how many eggs are left. `main` stores them in `boxes` and `loose`.

Use a struct when the parts need names, or when you pass the group through more than one or two functions. `score.points` is easier to understand than `score.1`.

Cost: a tuple uses the bytes of its parts, like a struct. A function returns a small tuple in two registers, the storage places inside the processor. No tuple reserves memory on the heap.

### Compared with Java, C and C++

Java has no tuples. A method that returns two values returns an object, such as a record. In C you declare a struct for it, or you pass pointers to which the function writes. C++ has `std::pair` and `std::tuple`, which you read with `std::get<0>` or structured bindings.

### All the rules

You write the type of a tuple as two or more types in parentheses, such as `(int, str)`. You write the value as two or more expressions in parentheses, such as `(1, "one")`. The parts are called elements. `t.0` is the first element and `t.1` the second, and you can read them and assign to them. If you assign a tuple to another variable or pass it to a function, every element is copied.

There are three ways to take a tuple apart:

- `let (a, b) = e;` declares a new variable for each element.
- `for (k, v) in items` does the same in each turn of a loop, if the elements of `items` are tuples.
- `for i, x in items` gives you the index and the element in each turn, if `items` is an array or a slice.

There is no other way. You cannot put one pattern inside another, as in `let (a, (b, c)) = e;`, and you cannot assign to `(a, b)`.

You can compare two tuples of the same type with `==` if every element can be compared with `==`. There is no `<` for tuples. You can use a tuple in another tuple, in a field, in an array, as a constant and as the key of a map.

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

`min_max` returns the two numbers in order, and `main` stores them in `lo` and `hi`. `nested` is a tuple inside a tuple, so `nested.1.1` is the second element of the second element. The last two lines show the size of a few tuples in bytes. "How the compiler implements it" below explains these sizes.

The compiler does not accept any of the following.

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

### How the compiler implements it

In memory a tuple is a struct without a name. It has the same layout that C gives to a struct with the same members. The elements are stored in order.

Each type has an alignment: its address must be a multiple of a certain number, which is 8 for an `int`. If an element cannot start directly after the one before it, some bytes stay unused. These bytes are called padding. The size of the whole tuple is a multiple of its largest alignment. `(i8, int)` is therefore 16 bytes: one byte for the `i8`, seven bytes of padding and eight bytes for the `int`.

Two tuple types with the same element types are the same type. C has no tuples, so an `export fn` cannot have one as a parameter or a result. Use an exported struct with named fields there.

A tuple is passed to a function and returned from it like the struct. On Linux and macOS for x86_64, which follow the System V convention, a tuple of up to 16 bytes is passed in two registers. This is `min_max` in a release build.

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

The result type `{ i64, i64 }` is the pair of registers. `opt` has replaced the `if` by `smin` and `smax`, which choose the smaller and the larger number. The two `insertvalue` lines build the result, with the smaller number first. `poison` is the start value, in which no element is filled in yet.

```asm excerpt=pairs target=linux-x86_64 mode=release keep=functions
<pairs.min_max>:
movq %rsi, %rdx
cmpq %rsi, %rdi
movq %rsi, %rax
cmovlq %rdi, %rax
cmovgq %rdi, %rdx
retq
```

In the machine code, the first element is returned in `rax` and the second in `rdx`. The function stores nothing in memory, and it has no branch.

A tuple of more than 16 bytes, such as `(int, str)`, is returned through a pointer. The caller passes the address of the place for the result. A function that is marked `may fail` returns its error in the register and writes the tuple through a pointer. [Chapter 6]({{% relref "06-errors" %}}) explains this.

In a dev build a tuple in a local variable has a place in the stack frame. `t.0` is a load from the offset of that element.

In the source of the compiler: `src/antic/types.c` makes one type for each different tuple, and `src/antic/layout.c` calculates its layout. `src/antic/abi.c` decides for each calling convention how it is passed. `src/antic/sema_stmt.c` checks a `let (a, b)`.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Bytes | the size of the C struct with these elements, with its padding | the same |
| Making a tuple | one store for each element | registers, if `opt` can keep it out of memory |
| `t.0` | one load | one register |
| `let (a, b) = e;` | one load and one store for each element | nothing more than the values |
| Passing and returning | On System V and AAPCS64, the convention of arm64: up to 16 bytes in two registers, a larger one through a pointer. On windows-x86_64: 1, 2, 4 or 8 bytes in one register, any other size through a pointer | the same |
| Memory reserved on the heap | 0 | 0 |
| Calls to the runtime | 0 | 0 |
| Checks | none | none |

The order of the elements changes the amount of padding. The last line of output of the program above shows this: `(i8, int, i8)` uses 24 bytes and `(int, i8, i8)` uses 16.

A tuple and a struct with the same members have the same layout and the same cost. So choose by what is easier to read:

- Use a tuple for a result that the caller takes apart immediately, as with `min_max`.
- Use a struct for a value that is used in more places. Its fields have names, you can give it an `operator fn lt` for `<`, and a C header shows it as you wrote it.

If you return two values in a tuple of up to 16 bytes, this takes two registers. If you return them through pointer parameters, each value takes a store and a load.

### What to watch out for

For a Java programmer:

- A tuple is a value, not an object. It cannot be `null`, you cannot ask whether two tuples are the same object, and an assignment copies it.
- Returning a tuple reserves no memory.

For a C programmer:

- The layout is that of a C struct, so the order of the elements changes the size.
- `(x)` is an expression in parentheses. A tuple has at least two elements.
- The comma is not an operator. `(a, b)` is always a pair, never only `b`.

For a C++ programmer:

- You write `t.0`, not `std::get<0>(t)`.
- `let (a, b) = e;` copies the elements. It does not make references to the parts of the tuple.
- A tuple has no `<`. If you want to sort by two values, use a struct with an `operator fn lt`.

## Type inference

### In short

You almost never have to write the type of a variable. The compiler takes the type from the first value, and the variable keeps that type. This is called type inference.

You write a type for a variable when you want another type than the value would give. In a few places you must always write it:

- the parameters and the result of a function with a name
- a constant, and a variable of a module
- a field of a struct or a class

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

`count` is an `int`, and `prices` is an array of three `f64`. `small` has a written type, `u8`. Without it, `small` would be an `int` and `small + 100` would be 300. A `u8` can contain at most 255, so the result wraps to 44.

Cost: none. You get the same program as when you write every type.

### Compared with Java, C and C++

In Java, `var` takes the type of a local variable from its first value, and `auto` does this in C++. C++ also works out the type arguments of a template from the arguments of a call. C had nothing like this before the `auto` of C23.

### All the rules

The compiler works out a type in the places below.

A `let` without a type gets the type of its first value.

```anti
let n = 5;
let ratio = 0.5;
let name = "tea";
let pair = (n, name);
let bytes = [1, 2, 3];
```

A literal gets the type that is needed at the place where you use it. Such a place can be a variable or constant with a written type, a field, an argument or a result. It can also be the other side of an operator, or an element of an array with a known type. If none of these gives a type, an integer literal is an `int` and a float literal is an `f64`.

```anti
fn half(x: f32) -> f32 { return x / 2.0; }
let a: u8 = 200;
let b = a + 55;
let c = half(3.0);
let d: [3]i16 = [1, 2, 3];
```

A generic function works with many types. When you call one, the compiler works out the type arguments from the arguments of the call. It looks at a number literal last, so the literal gets the type that the other arguments need. [Chapter 10]({{% relref "10-generics" %}}) explains generics.

```anti
fn is_less<T: lt>(a: T, b: T) -> bool { return a < b; }
let small: u8 = 3;
let x = is_less(3, 4);
let y = is_less(small, 4) || is_less(4, small);
let z = is_less<u8>(3, 4);
```

The first call compares two `int`. In the next line, `small` makes `T` a `u8`, so the literal `4` becomes a `u8` as well. It does not matter whether the literal comes before or after `small`. The last call writes the type argument itself.

The same works for a value of a generic struct. You can leave out the type arguments, also if the place where you use the value does not give them. The compiler then looks at the values of the fields that use the type parameter. It works out the type of each of these values separately. So `Pair { a: 1.5, b: 2.5 }` is a `Pair<f64>`.

It is an error if two values give different types for the same parameter. It is also an error if no value gives a type, for example because the only value is `none`. [Chapter 10]({{% relref "10-generics" %}}) explains generic structs.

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

A number literal also gets its type from the other fields. In `q`, the field `b` is a `u8`, so the literal `3` becomes a `u8` too. For `r`, the type is written in front of the `=`, and both literals get their type from it.

An anonymous function gets the types of its parameters and its result from the parameter that it is passed to. [Chapter 5]({{% relref "05-functions#anonymous-functions-and-closures" %}}) explains this. You also write no type for the names in a `for`, an `if let`, a `let (a, b)` or a `catch e`. They get the type of their value.

The compiler works out nothing else. A function with a name always has written types for its parameters and its result. The type of a variable never depends on how you use the variable later, and it never changes.

The compiler does not accept any of the following.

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

In the third example, `wide` is the first argument and it is an `int`. So `T` is `int`, and `small` does not fit.

### How the compiler implements it

The part of the compiler that checks your code is called the checker. It works out the type of every expression and stores it in the syntax tree, which is the compiler's own form of your source code. The option `--dump-types` prints this tree. The excerpt below shows the function `inferred` of this program.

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

`twice` is an `int` because `n * 2` is an `int`. The literal `2` is an `int` because `n` is one. `big` is a `bool` because the result of a comparison is a `bool`.

The later steps of the compiler read the types from the tree. They cannot see whether you wrote a type or the compiler worked it out. `inferred` and `written` therefore become the same code.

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

The first three lines are the body of `inferred` and the last three are the body of `written`.

In the source of the compiler: `sema_stmt.c` of `src/antic/` gives a `let` its type. `sema_expr.c` and `sema_const.c` give a literal its type, and `sema_generic.c` works out the type arguments of a call. `ast_dump_typed` of `src/antic/ast_dump.c` prints the tree with its types.

### What it costs

| Cost | Dev build | Release build |
|---|---|---|
| Bytes, instructions, calls, checks | the same as when you write the type | the same as when you write the type |

The types are worked out while the program is compiled, so this adds nothing to the program itself. Write a type if it makes the code easier to read. In some places a written type also changes the type. `let b: u8 = 200;` makes a `u8`, but `let b = 200;` makes an `int`. For a generic function or struct, a written type argument decides what the values do not.

### What to watch out for

For a Java programmer:

- `let n = 5;` makes an `int` of 64 bits. In Java, `var n = 5;` makes one of 32 bits.
- `let x = 1.0;` makes an `f64`, which has 64 bits.

For a C programmer:

- A literal has no type of its own. If a `u8` is needed, `300` is an error. `200 + 100` is then a sum of two `u8`, which wraps to 44.
- If nothing else gives a type, an integer literal is always an `int`. It never becomes a smaller type because the number would fit.

For a C++ programmer:

- `let` never makes a reference. It declares a new variable.
- You always write the result type of a function with a name.
- The type arguments of a generic call come from the arguments that have a type, starting from the left. A literal follows them, wherever it is in the call.

## Pointers, arrays and slices in short

The next chapters use pointers, arrays and slices. This section tells you enough about them to read those chapters.

- A pointer contains the address of a value, which is its place in memory. `&x` gives the address of `x`. If `x` is an `int`, this address has the type `*int`. If `p` is a pointer, you read or change the value at that address with `*p`.
- An array contains a fixed number of values in a row. After `let a = [250, 120, 340];` the type of `a` is `[3]int`, so the number of values is part of the type. The first value is `a[0]` and the last one is `a[2]`.
- A slice contains the address of the first value in a row, and how many values there are. Its type is `[]int`, without a number. `a[0..2]` is a slice of the first two values of `a`.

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

`add_tax` gets the address of the first price, so it changes the price in the array itself: 250 becomes 275. With a parameter `price: int`, it would only change a copy.

`total` has a slice as its parameter, so it works for any number of prices. An array is not a slice, so `total(prices)` is an error. `prices[0..prices.len]` makes a slice of the whole array, and there is no shorter way to write it. The number after `..` is not included, so `0..2` gives the values at 0 and 1.

A pointer or a slice does not contain the values themselves. The values belong to something else, such as a local variable. Do not use the pointer or the slice after those values are gone.

If `p` is a pointer to a struct, you do not need a `*` to read a field. You write `p.name`.

Cost: a pointer is 8 bytes and a slice is 16. Making one does not copy any value. If `a` is an array, `let b = a;` copies every value.

[Chapter 12]({{% relref "12-memory" %}}) contains every rule for pointers, arrays and slices. [Chapter 11]({{% relref "11-ownership" %}}) explains when the value that a pointer refers to is destroyed.
