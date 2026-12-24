---
title: "C interop"
description: "extern fn, the C types, the ABI of a call, anti bind, link, and libraries for C with --lib."
summary: "`extern fn` and the C types, the ABI of a call, `anti bind`, `link`, and libraries for C with `--lib`, each with how antic builds it and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-24T09:00:00+01:00
draft: true
weight: 170
tags: [compilers, programming-languages]
keywords: [foreign function interface, extern, C ABI, bindings, link, static library, shared library]
---

Much of what a program needs exists as a library in C: the functions of the operating system, a database, a reader of image files. This chapter shows how a program in Anti calls such a library, and how a program in C calls code that you wrote in Anti.

Each section opens with "In short": what the feature is for, a small example and its cost. Read those six parts first if you are learning the language. The parts after them hold every rule, what the compiler makes of the feature and its exact cost.

| You want to | Section |
|---|---|
| call a function of a C library | [extern fn and C types](#extern-fn-and-c-types) |
| let C call a function of yours | [The ABI of a call](#the-abi-of-a-call) |
| use a library with many functions | [anti bind](#anti-bind) |
| use a framework of macOS | [link](#link) |
| add C files to your project | [C code of your own project](#c-code-of-your-own-project) |
| deliver a library to users of C | [Libraries for C](#libraries-for-c) |

Three words return in the whole chapter. A **symbol** is the name by which the linker finds a function in a library. A **header** is the C file that declares what a library holds. The **ABI** is the agreement on where each argument of a call stands. That is a register, a place for one number inside the processor, or a place in memory.

Three rules hold in the whole chapter. Every Anti function uses the C convention of its target, and every struct has C layout, so a value crosses in the form it has. The one exception is a float that is a NaN, which gets fixed bits before C reads it. A call in either direction is one call instruction. Nothing checks C code: a pointer that C gives may be null, and it may lead to memory that C has freed.

## extern fn and C types

### In short

`extern fn` declares a function that exists in C. You write its name, its parameters and its result, and then call it as any other function. The module `anti.c` names the types of C, such as `c.int`, since the `int` of C has 32 bits and that of Anti 64. Every pointer is a `?*T`, so the program tests a pointer from C before it reads it.

```anti
//! name: borrowed
import anti.c;
import anti.io;
import anti.text;

extern fn hypot(x: c.double, y: c.double) -> c.double;
extern fn strrchr(s: ?*byte, letter: c.int) -> ?*byte;

fn main() -> int
{
	io.println(f"the diagonal is {hypot(3.0, 4.0)}");
	let dot = strrchr("holiday.photo.jpg".ptr, '.' as u32 as c.int);
	if let p = dot {
		io.println(f"the last part is {text.from_c(p)}");
	} else {
		io.println("no dot");
	}
	return 0;
}
```

```text output
the diagonal is 5
the last part is .jpg
```

`hypot` and `strrchr` stand in the C library, which every program links. C takes a letter as a number, a `c.int`. A `char` becomes one in two steps: `as u32` gives its number, and `as c.int` the type that C wants. A C string is the address of bytes that end in a zero byte. A text literal has that zero byte, so its `.ptr` is a C string. `text.from_c` makes a `str` from one. A text that the program computes goes to C through `text.to_c`, which makes a copy that the program deletes.

Nothing compares your line with the header of C. A wrong type compiles, links and passes a wrong value, so read the documentation of the function while you write it.

Write `extern fn` by hand for a few functions. For a whole library, let `anti bind` write them.

Cost: one call instruction, as from C to C, and nothing is allocated. A float that comes from a calculation, a parameter or another call takes two instructions more. They give a NaN, the float that is no number, the one bit pattern that Anti uses for it.

### What you know

Java reaches C through JNI or the foreign function API, with a stub and a conversion of each argument. C++ declares a C function inside `extern "C"` and calls it directly. C includes the header, and the linker binds the name.

### The feature

`extern fn` declares a function that C defines. It has a name, parameters and a result, and it ends in `;` with no body. `...` after the last parameter declares a variadic function. The name is the symbol of C as it stands, with no module in it. `pub extern fn` lets other modules call it.

```anti
import anti.c;

extern fn strlen(s: ?*byte) -> c.size_t;
extern fn snprintf(out: ?*byte, room: c.size_t, format: ?*byte, ...) -> c.int;
```

The C types name the types of C on the target. Eleven of the fourteen are other names of a sized type of Anti. The other three are types of their own, since their width follows the target.

| Anti | C | The same type as | Bytes |
|---|---|---|---:|
| `c.char` | `char`, read as signed | `i8` | 1 |
| `c.uchar` | `unsigned char` | `u8` and `byte` | 1 |
| `c.short`, `c.ushort` | `short`, `unsigned short` | `i16`, `u16` | 2 |
| `c.int`, `c.uint` | `int`, `unsigned int` | `i32`, `u32` | 4 |
| `c.longlong`, `c.ulonglong` | `long long`, `unsigned long long` | `int`, `u64` | 8 |
| `c.size_t` | `size_t` | `u64` | 8 |
| `c.float`, `c.double` | `float`, `double` | `f32`, `f64` | 4, 8 |
| `c.long`, `c.ulong` | `long`, `unsigned long` | none | 8, and 4 on Windows |
| `c.wchar` | `wchar_t` | none | 4, and 2 on Windows |

The rules of a declaration and of a call:

- Every pointer of an `extern fn` is written `?*T`, in a parameter and in the result. C gives no promise that a pointer is not null. A result is tested before it is read, as [chapter 7]({{% relref "07-optionals" %}}) describes.
- `?*byte` stands for `void *` and for `char *`.
- A call converts no type. An `int` does not pass where a `c.int` stands, and `n as c.int` is the conversion.
- A variadic argument has type `i32`, `u32`, `int`, `u64`, `c.long`, `c.ulong`, `f64` or a pointer. An `f32` is refused, since C promotes it to `f64`.
- A struct passes by value as the C struct of the same layout, which [chapter 8]({{% relref "08-structs-enums" %}}) describes.
- A parameter of function type is a C function pointer. It takes a named function, or a function value that a field, a local or a pointer holds. An anonymous function is refused, and so is a function parameter, since C receives one pointer and no context.
- A text literal ends in a zero byte, so `"hello".ptr` is a C string. `text.from_c(p)` of `anti.text` gives the `str` of a C string.
- A text that the program computes goes through `text.to_c(s)`, a copy on the heap that ends in a zero byte. C takes its `.ptr`, and the program deletes it after the call.
- `may fail` and `export` are refused on an `extern fn`, and so is a type that C does not have: a `str`, a slice, a `char`, a tuple, a `?T` that is no pointer, an array by value, and a struct that holds one of them.
- A parameter of an `extern fn` takes no default value, and a function type that may fail is refused, since a C function pointer cannot fail.
- A pointer parameter without `keep` says that C reads the memory during the call alone. `keep` says that C stores the pointer, and the address of a local is refused there. A function pointer takes no `keep`.
- One C function has one signature in a program. A second `extern fn` of the same name in the module is `` `abs` is already declared ``, and one with another signature in another module stops the build with `` antic: app.anti declares `extern fn abs` with another signature than a library of the program ``.

A C library may leave a function to its user. Its header declares `int app_init(void);`, and `sdk_run` of the library calls it. `anti bind` writes both as declarations:

```anti
pub extern fn app_init() -> i32;
pub extern fn sdk_run() -> i32;
```

The program defines `app_init` with `export fn` and calls `sdk_run`:

```anti
import anti.c;

extern fn sdk_run() -> i32;

export fn app_init() -> c.int
{
	return 7;
}

fn start() -> int
{
	return sdk_run() as int;
}
```

The declaration and the definition are one function, so a call through the `extern fn` runs `app_init` of the program. Their signatures agree as C passes them, as `i32` and `c.int` do. Another signature stops every build with a message that names the two modules and what differs. C passes `u8` as `bool` and `i32` as `u32`, so the compiler does not find a wrong pair of these.

A function of your own may have the name of a C function that nothing in the program uses, as `exp2` or `floor`. Each call of the name then runs your function. LLVM replaces no call of another C function by it, as it does with `pow(2.0, x)` and the `exp2` of C.

The C functions that the standard library calls are taken. `anti.fs` calls `fclose`, so a program that imports it gets `` `export fn fclose` has the name of a C function that module `anti.fs` uses ``. The names of raylib are taken in a program that imports `anti.raylib`.

The runtime calls C as well, and so does the code that LLVM writes. Those names are taken in every module, whatever it imports: `` `export fn strlen` has the name of a C function that the runtime uses ``. The names of all six targets count, so `Sleep` of Windows is taken in a program for macOS too. `lib/c-names.txt` of the package lists them. Each build checks the module and its imports. `antic -c` finds no list where it has no package, and the library file it writes is then refused by the build that imports it.

raylib, miniaudio and PCRE2 call C too. Their names are taken in a program that links the library, and free in every other one. An import of `anti.raylib` links raylib and miniaudio, and so does one of `anti.graphics` or `anti.audio`, which import it. An import of `anti.regex` or a pattern literal links PCRE2. Plain words are among the names: `read`, `write`, `open`, `close`, `time`, `log`, `exp`, `sin` and `remove` of raylib, and `toupper` and `isalpha` of PCRE2. The message names the module that brings the library: `` `export fn read` has the name of a C function that raylib uses, and module `anti.raylib` links it ``. A library file with an `export fn read` builds, and the program that imports it beside `anti.raylib` is refused. `anti build` links every module of the project, and the exported functions of a module are in the program although nothing imports it. The program is then refused as well where it reaches `anti.raylib`. It is also refused where another module that nothing imports reaches it and has an exported function or a pattern. The other modules of the project compile either way.

Give such a function another name, `export fn read_block`. A public function of an exported type seldom meets such a name, since `read` of the type `Block` is `Block_read` in C.

The symbol comes from the C library of the target, which every program links. It may also come from an object or an archive on the command line of antic, `antic main.anti helper.o libshapes.a`, from the table `[c]` of `anti.toml`, or from a library that a `link` line names.

```anti
//! name: cee
import anti.c;
import anti.io;
import anti.text;

extern fn strlen(s: ?*byte) -> c.size_t;
extern fn abs(n: c.int) -> c.int;
extern fn snprintf(out: ?*byte, room: c.size_t, format: ?*byte, ...) -> c.int;
extern fn qsort(base: ?*byte, count: c.size_t, size: c.size_t, order: fn(?*byte, ?*byte) -> c.int);
extern fn getenv(name: ?*byte) -> ?*byte;

fn by_value(a: ?*byte, b: ?*byte) -> c.int
{
	let x = a as ?*i32 else { return 0; };
	let y = b as ?*i32 else { return 0; };
	if *x < *y {
		return -1;
	}
	if *x > *y {
		return 1;
	}
	return 0;
}

fn main() -> int
{
	let n = strlen("hello".ptr);
	let d = abs(-7);
	let room: [32]byte = [0; 32];
	let wrote = snprintf(&room[0], 32, "%d and %s".ptr, 42 as c.int, "text".ptr);
	let numbers: [5]i32 = [5, 3, 9, 1, 4];
	qsort(&numbers[0] as ?*byte, 5, 4, by_value);
	let missing = getenv("ANTI_GUIDE_UNSET".ptr) == none;
	let made = text.from_c(&room[0]);
	io.println(f"strlen {n}, abs {d}, snprintf wrote {wrote}: {made}");
	io.println(f"sorted {numbers[0]} {numbers[1]} {numbers[2]} {numbers[3]} {numbers[4]}, unset variable is none: {missing}");
	io.println(f"sizes: c.char {size_of(c.char)}, c.short {size_of(c.short)}, c.int {size_of(c.int)}, c.longlong {size_of(c.longlong)}, c.size_t {size_of(c.size_t)}, c.float {size_of(c.float)}, c.double {size_of(c.double)}");
	return 0;
}
```

```text output
strlen 5, abs 7, snprintf wrote 11: 42 and text
sorted 1 3 4 5 9, unset variable is none: true
sizes: c.char 1, c.short 2, c.int 4, c.longlong 8, c.size_t 8, c.float 4, c.double 8
```

`qsort` calls `by_value` back from C. The function is an ordinary Anti function, and C calls it through its address.

A part of a text has no zero byte after it, so `to_c` copies it for the call.

```anti
//! name: toc
import anti.c;
import anti.io;
import anti.text;

extern fn strtol(s: ?*byte, end: ?*?*byte, base: c.int) -> c.long;

fn hex(s: str) -> int
{
	let digits = text.to_c(s);
	defer delete(digits);
	return strtol(digits.ptr, none, 16) as int;
}

fn main() -> int
{
	let line = "color=ff80;";
	io.println(f"{hex(line[6..10])}");
	return 0;
}
```

```text output
65408
```

The checker refuses the following.

```anti refused
//! error: every pointer of the parameter `path` of `extern fn open` is `?*T`
import anti.c;

extern fn open(path: *byte) -> c.int;
```

```anti refused
//! error: `may fail` belongs to an Anti function, and an `extern fn` writes `-> ?*Error` by hand
import anti.c;

extern fn parse(s: ?*byte) -> c.int may fail;
```

```anti refused
//! error: an `extern fn` cannot be exported
import anti.c;

export extern fn tick() -> c.int;
```

```anti refused
//! error: an `extern fn` declares what C declares, and C has no default values
import anti.c;

extern fn abs(n: c.int = 3) -> c.int;
```

```anti refused
//! error: `abs` is already declared
import anti.c;

extern fn abs(n: c.int) -> c.int;
extern fn abs(n: c.long) -> c.long;
```

```anti refused
//! error: expected `i32`, found `int`
import anti.c;

extern fn abs(n: c.int) -> c.int;

fn size(n: int) -> c.int
{
	return abs(n);
}
```

```anti refused
//! error: expected `?*byte`, found `str`
import anti.c;

extern fn strlen(s: ?*byte) -> c.size_t;

fn size() -> c.size_t
{
	return strlen("abc");
}
```

```anti refused
//! error: a variadic argument has type i32, u32, int, u64, c.long, c.ulong, f64 or a pointer, found `str`
import anti.c;

extern fn printf(format: ?*byte, ...) -> c.int;

fn show() -> c.int
{
	return printf("%s".ptr, "text");
}
```

```anti refused
//! error: the value may be `none`, check it or use `?*T`
extern fn getenv(name: ?*byte) -> ?*byte;

fn first() -> byte
{
	return *getenv("HOME".ptr);
}
```

```anti refused
//! error: a C function pointer takes a named function alone
import anti.c;

extern fn qsort(base: ?*byte, count: c.size_t, size: c.size_t, order: fn(?*byte, ?*byte) -> c.int);

fn count(a: *[4]i32)
{
	let n = 0;
	qsort(a as ?*byte, 4, 4, fn(x, y) {
		n += 1;
		return 0;
	});
}
```

```anti refused
//! error: expected `int`, found `c.long`
import anti.c;

fn widen(a: c.long) -> int
{
	return a;
}
```

A `c.long` converts with `as`, since it is 4 bytes on one target and 8 on another.

### How antic builds it

An `extern fn` is a `declare` line of the LLVM module, and a call of it is one `call`. The compiler writes no stub and no wrapper. A float from a calculation, a parameter or another call takes two more instructions, which the lines below show. The three functions below call C and do nothing else.

```anti
//! name: tocee
import anti.c;

extern fn strlen(s: ?*byte) -> c.size_t;
extern fn printf(format: ?*byte, ...) -> c.int;
extern fn qsort(base: ?*byte, count: c.size_t, size: c.size_t, order: fn(?*byte, ?*byte) -> c.int);

export fn length(s: ?*byte) -> c.size_t
{
	return strlen(s);
}

export fn report(n: c.int, ratio: f64) -> c.int
{
	return printf("%d of %f\n".ptr, n, ratio);
}

fn by_value(a: ?*byte, b: ?*byte) -> c.int
{
	let x = a as ?*i32 else { return 0; };
	let y = b as ?*i32 else { return 0; };
	return *x - *y;
}

export fn sort4(numbers: ?*i32)
{
	qsort(numbers as ?*byte, 4, 4, by_value);
}
```

```llvm excerpt=tocee target=linux-x86_64 mode=release
define dso_local noundef i64 @length(ptr
b0:
  %v1 = tail call i64 @strlen(ptr nonnull dereferenceable(1) %p0)
  ret i64 %v1
...
  %v3 = fcmp uno double %p1, 0.000000e+00
  %v4 = select i1 %v3, double +qnan, double %p1
  %v5 = tail call i32 (ptr, ...) @printf(ptr nonnull dereferenceable(1) @tocee.
...
  tail call void @qsort(ptr %p0, i64 4, i64 4, ptr nonnull @tocee.by_value)
...
declare noundef i64 @strlen(ptr noundef captures(none))
```

- `length` is one call of `strlen` and a return. The call is a tail call, so the machine code is a jump.
- LLVM knows `strlen` by its name and marks its argument as a pointer to at least one byte. An `extern fn` of the C library gets the attributes LLVM keeps for that name.
- The call of `printf` carries its type `i32 (ptr, ...)`, which marks the variadic call.
- C reads the bits of a float it takes, so `ratio` takes the canonical NaN first. `fcmp uno` finds a NaN, and the `select` puts the canonical one in its place.
- The last argument of `qsort` is the address of `tocee.by_value`. A function passes to C as one pointer.
- The `declare` line is all that the module holds of `strlen`.

The machine code of `report` shows the one rule of a variadic call on x86-64.

```asm excerpt=tocee target=linux-x86_64 mode=release
<report>:
vcmpunordsd %xmm0, %xmm0, %xmm1
vblendvpd %xmm1, (%rip), %xmm0, %xmm0
movl %edi, %esi
leaq (%rip), %rdi
movb $0x1, %al
jmp
```

- `n` arrives in `edi` and moves to `esi`, the second integer argument of `printf`. The `leaq` puts the address of the format into `rdi`.
- `ratio` arrives in `xmm0` and stays there. `vcmpunordsd` and `vblendvpd` give a NaN the canonical bits before C reads it.
- `movb $0x1, %al` is the count of vector registers a variadic call uses, which System V asks for.
- The `jmp` is the tail call of `printf`.

On linux-arm64 the same function moves `w0` to `w1`, loads the format into `x0` and branches to `printf`, with `ratio` in `d0`. On macos-arm64 it stores `n` and `ratio` on the stack before the call, since Apple's convention passes every variadic argument there.

A dev build stores the argument in a slot of the frame and loads it again around the same call. It adds no check to a call of C.

Where it lives: `src/antic/sema_export.c` checks the declaration, and `declare_function` of `src/antic/lower.c` names the function. `declaration` of `src/antic/llvm_emit.c` writes the `declare` and `llvm_emit_call` of `src/antic/llvm_emit_call.c` the call, and `src/antic/abi.c` classifies the arguments for each target.

### What it costs

The costs are the same in dev and in release.

| Cost | Count |
|---|---|
| A call of an `extern fn` | one `call`, or one `jmp` in tail position, and no stub |
| A float argument | one compare and one select, which give a NaN its canonical bits. None for a constant, a float read from memory or one made from an integer |
| A float result | the same, where the program stores it or hands it on |
| Bytes of a C type | `size_of` of the table above: 1, 2, 4 and 8 |
| Heap allocations | none |
| Calls into the runtime | none |
| Atomic operations and locks | none |
| Checks inserted | none, in either mode. The test of a `?*T` result is code the program writes |
| Copies of code | none. One `declare` per function and module |

The other ways to reach code that C compiled:

- An `extern fn` written by hand suits a few functions of the C library, as `strlen` or `qsort`. Nothing checks it against a header.
- `anti bind` writes the declarations of a whole header. It suits a library of more than a few functions, and an inline function needs its shim.

`text.from_c(p)` is one call of `anti_rt_text_from_c`, which runs `strlen` and copies no byte. The `str` it gives is a view of the C string.

### Pitfalls

For a Java programmer:

- No exception crosses the boundary and nothing checks the arguments. A wrong pointer is a crash in C.
- A `str` is no C string. `s.ptr` of a literal ends in a zero byte. `s.ptr` of a part of a text runs on into the rest of the text.

For a C programmer:

- `c.char` is `i8`, a signed byte, on every target. `char` of C is unsigned on Linux arm64.
- `int` of Anti is 64 bits. `c.int` is the `int` of C, and the two do not mix without `as`.
- `c.long` is 4 bytes on Windows and 8 elsewhere. Code that stores one in an `int` converts with `as`.
- The declaration is not checked against the header. A wrong parameter type links and passes the wrong register.

For a C++ programmer:

- antic links objects of C. An object of C++ that uses the C++ library is not supported, and `new`, exceptions and virtual functions use it.
- No `extern "C"` block exists. Each function is declared on its own line, and `anti bind` writes the lines from a header.
- A closure never passes to C. C code that takes a callback and a `void *` context receives a named function and a pointer to the state.
- `extern fn puts(s: str)` is refused. A `str` is two words, the pointer and the length, and C takes one pointer.

## The ABI of a call

### In short

`export` before a function lets C call it by its plain name. `export` before a struct puts it into the header that C includes. The word stands before what C is to see, and everything else stays private to the library.

```anti
//! name: postage
import anti.c;

export struct Parcel
{
	grams: c.int,
	abroad: bool,
}

/// The postage in cents.
export fn postage(p: Parcel) -> c.int
{
	let cents: c.int = 420;
	if p.grams > 2000 {
		cents = 750;
	}
	if p.abroad {
		cents *= 2;
	}
	return cents;
}
```

A program in C includes the header that antic writes and calls the function.

```c
#include <stdio.h>
#include "postage.h"

int main(void)
{
    Parcel gift = {2500, true};

    printf("%d cents\n", postage(gift));
    return 0;
}
```

```text
1500 cents
```

`Parcel` has the same fields at the same places in both languages, so C passes one and Anti reads it. A `str`, a slice, a tuple and an object of a class have no form in C, and the compiler refuses them in an exported signature. Pass a text as a pointer and a length, or as a C string.

You may export a function that is `may fail`. C then receives a pointer to the error, which is null when all went well.

Cost: one call instruction. A float that the function has calculated takes two more when it is returned. A struct of up to 16 bytes passes in registers. On windows-x86_64 one of more than 8 bytes passes as a pointer to a copy. For a larger struct, pass its address.

### What you know

A C compiler passes the first arguments in registers and the rest on the stack, by the convention of the platform. A C++ compiler mangles the name of a function with its parameter types, and `extern "C"` turns that off. Java has no native calling convention a program can see.

### The feature

`export` gives an item of a module its place in C. It stands before `fn`, `struct`, `union`, `enum` and `const`, and it implies `pub`. A class, an interface, a generic and an `operator fn` take no `export`.

| Item | What C sees |
|---|---|
| `export fn dot(a: Vec2, b: Vec2) -> c.int` | the symbol `dot`, with no module in its name, and a prototype in the header |
| `export struct Vec2 { x: c.int, y: c.int }` | a `typedef struct Vec2` with the same fields |
| `export union Bits { whole: u32, parts: [4]u8 }` | a `typedef union Bits` |
| `export enum Color { Red, Green }` | an `enum Color` with the values `Color_Red` and `Color_Green`. A field or a parameter of it has the type the enum is stored in: `int32_t`, or `uint8_t` for an `enum Mode: u8` |
| `export const LIMIT: c.int = 8;` | a `#define`, or a `static const` for a `str` |

A function without `export` has the symbol `module.name`, with the dot, which no C program can write. Two modules of one program may not export the same name, and an exported name is none that `<stdbool.h>`, `<stddef.h>` or `<stdint.h>` defines, as `SIZE_MAX`, since the header includes the three. A name that antic defines for C itself is refused as well: `anti_licenses`, `anti_main`, `anti_Error` and every name that starts with `anti_rt_`, `anti_lang_` or `anti_opt_`. A word of C or C++, such as `double`, is refused as the name of an `export fn`. The words are those of C up to C23 and of C++ up to C++20, so `typeof` and `requires` are among them. As the name of a type, a field or a parameter such a word takes a trailing `_` in the header, and so does a type `module`, which C++20 reads as the start of a module. A function in the body of an exported type is `<Type>_<name>` in C, and that whole name follows the rule of an `export fn`: the function `local` of a struct `thread` is refused, since `thread_local` is a word of C.

The signature of an `export fn` and the fields of an `export struct` hold types that C can write.

| Allowed | Refused |
|---|---|
| the sized integers, `int`, `f32`, `f64`, `bool`, an `export enum` | `char` |
| the C types | `str` and every slice |
| a pointer to an allowed type, and `?*byte` for `void *` | an array by value as a parameter |
| an `export struct` or `export union`, by value or by pointer | a struct that is not exported |
| a function pointer of an allowed signature | a closure |
| a fixed array as a field of a struct | a generic function |
| a `?T` of an allowed type, as `struct anti_opt_int` for a `?int` and `struct anti_opt_5Point` for a `?Point` | a tuple |

A callback of an `export fn` gets no context of its own, since its type is one C function pointer. The function takes the state as a parameter beside it, `context: ?*byte`, and hands it to each call of the callback.

A `str` or a slice crosses as two parameters, the pointer and the length, which the function puts together with `[]T { ptr: p, len: n }`. `text.from_c` views a C string that ends in a zero byte.

The next function takes a row of numbers from C. Its first line builds the slice, and the rest is ordinary Anti.

```anti
//! name: lengths
import anti.c;
import anti.io;

export fn longest(numbers: ?*c.int, count: int) -> c.int
{
	let row = []c.int { ptr: numbers, len: count };
	let best: c.int = 0;
	for n in row {
		if n > best {
			best = n;
		}
	}
	return best;
}

fn main() -> int
{
	let track: [4]c.int = [212, 187, 305, 240];
	io.println(f"{longest(&track[0], 4)} seconds, and {longest(none, 0)} for no track");
	return 0;
}
```

```text output
305 seconds, and 0 for no track
```

`main` stands in the place of a C caller here. C calls it as `longest(track, 4)`. The compiler cannot know whether the count is right, so a wrong one reads past the end, as it would in C.

An `export fn` may be `may fail`. C then sees the form every failing function has. The result is a pointer to the error, null on success. The value goes through a pointer that is the last parameter. The header writes it as `struct anti_Error *checked(int32_t n, int32_t * /* non-null */ out)`.

A pointer parameter that is written `*T` promises that it is not null, and the header marks it `/* non-null */`. A pointer that C may leave null is written `?*T`, and the function tests it.

```anti
//! name: geometry
import anti.c;
import anti.lang;

extern fn qsort(base: ?*byte, count: c.size_t, size: c.size_t, order: fn(?*byte, ?*byte) -> c.int);

export struct Vec2
{
	x: c.int,
	y: c.int,
}

export struct Box
{
	low: Vec2,
	high: Vec2,
	depth: f64,
}

export const LIMIT: c.int = 8;

export fn dot(a: Vec2, b: Vec2) -> c.int
{
	return a.x * b.x + a.y * b.y;
}

export fn width(b: Box) -> c.int
{
	return b.high.x - b.low.x;
}

export fn parse(text: ?*byte, out: ?*c.int) -> c.int
{
	let p = text else {
		return -1;
	};
	let to = out else {
		return -1;
	};
	*to = (*p - 48) as c.int;
	return 0;
}

export fn checked(n: c.int) -> c.int may fail
{
	if n < 0 {
		fail "negative";
	}
	return n * 2;
}

export fn error_message(e: ?*lang.Error) -> ?*byte
{
	let failed = e else {
		return none;
	};
	return failed.message.ptr;
}

export fn end_error(e: ?*lang.Error)
{
	delete(e);
}

fn by_value(a: ?*byte, b: ?*byte) -> c.int
{
	let x = a as ?*i32 else { return 0; };
	let y = b as ?*i32 else { return 0; };
	return *x - *y;
}

export fn sort4(numbers: ?*i32)
{
	qsort(numbers as ?*byte, 4, 4, by_value);
}
```

C never reads the layout of an error. The library exports a function for each thing C does with one: `error_message` lends its text and `end_error` deletes it.

The checker refuses the following.

```anti refused
//! error: the parameter `name` of export fn `greet` has type `str`, which C cannot represent
import anti.c;

export fn greet(name: str) -> c.int
{
	return 0;
}
```

```anti refused
//! error: the parameter `a` of export fn `first` has type `[]int`, which C cannot represent
export fn first(a: []int) -> int
{
	return a[0];
}
```

```anti refused
//! error: the parameter `a` of export fn `total` has type `[4]int`, which C cannot represent
export fn total(a: [4]int) -> int
{
	return a[0];
}
```

```anti refused
//! error: the parameter `c` of export fn `code` has type `char`, which C cannot represent
export fn code(c: char) -> int
{
	return 0;
}
```

```anti refused
//! error: the parameter `p` of export fn `px` has type `P`, and `P` is not exported
struct P
{
	x: int,
}

export fn px(p: P) -> int
{
	return p.x;
}
```

### How antic builds it

An `export fn` is the same function as any other, under another name and with another linkage. The convention of [chapter 5]({{% relref "05-functions" %}}) is the C convention, so a C caller and an Anti caller put the arguments in the same places.

```llvm excerpt=geometry target=linux-x86_64 mode=release
define dso_local noundef i32 @dot(i64 %p0.0, i64 %p1.0)
...
define dso_local noundef i32 @width(ptr nofree readonly byval([24 x i8]) align 8 captures(none) %p0)
...
define dso_local noundef ptr @checked(i32 noundef %p0, ptr nofree noundef nonnull writeonly captures(none) dereferenceable(4) %p1)
...
define internal noundef i32 @geometry.by_value(ptr
```

- `dso_local` and the plain name `dot` are the export. `by_value` has no `export`, so it is `internal` and carries its module in its name.
- A `Vec2` is 8 bytes, and System V passes a struct of up to 16 bytes in registers. Each `Vec2` arrives as one `i64`.
- A `Box` is 24 bytes and passes in memory. `byval([24 x i8])` says that the caller copied it onto the stack.
- `checked` returns a pointer, the error, and takes a second parameter, the address the `c.int` result goes to.

The machine code of `dot` is what a C compiler writes for the same function.

```asm excerpt=geometry target=linux-x86_64 mode=release
<dot>:
movq %rsi, %rax
movl %edi, %ecx
shrq $0x20, %rdi
movq %rsi, %rdx
shrq $0x20, %rdx
imull %ecx, %eax
imull %edi, %edx
addl %edx, %eax
retq
```

- `a` arrives in `rdi` and `b` in `rsi`, each with `x` in its low half and `y` in its high half.
- The two shifts by 32 bring each `y` down, and the two multiplies and the add are the product.
- The result leaves in `eax`. The function has no prologue, no check and no call.

On arm64 the two structs arrive in `x0` and `x1` the same way. The Microsoft convention passes a struct of 8 bytes in one register as well, and a `Box` by a pointer to a copy.

A call from C needs no exported name. `sort4` hands `qsort` the address of `by_value`, and `qsort` calls it for each pair of elements. The machine code of both:

```asm excerpt=geometry target=linux-x86_64 mode=release
<geometry.by_value>:
xorl %eax, %eax
testq %rdi, %rdi
je
testq %rsi, %rsi
je
movl (%rdi), %eax
subl (%rsi), %eax
retq
...
<sort4>:
leaq (%rip), %rcx
movl $0x4, %esi
movl $0x4, %edx
jmp
```

- C passes the two pointers in `rdi` and `rsi`, the first two integer registers, and `by_value` reads them there. Anti and C agree on the registers, so `qsort` needs no stub.
- The two tests against zero are the `else` of the two conversions. A null pointer from C jumps to the `retq`, with the 0 of the `xorl` in `eax`.
- The two loads and the `subl` are `*x - *y`, and the result leaves in `eax`, where `qsort` reads it.
- `by_value` calls nothing, so it keeps no frame pointer.
- `sort4` loads the address of `by_value` into `rcx`, the fourth argument, sets the count and the size to 4, and jumps to `qsort`.

The C program below calls the library that "Libraries for C" builds from the module `geometry`.

```c
#include <stdio.h>
#include "geometry.h"

int main(void)
{
    Vec2 a = {3, 4};
    Vec2 b = {2, 5};
    int32_t doubled = 0;
    int32_t numbers[4] = {4, 2, 3, 1};
    struct anti_Error *failed;

    printf("dot %d\n", dot(a, b));
    failed = checked(21, &doubled);
    printf("checked(21): %s, out %d\n", failed ? "error" : "NULL", doubled);
    failed = checked(-1, &doubled);
    if (failed) {
        printf("checked(-1): %s\n", (const char *)error_message(failed));
        end_error(failed);
    }
    sort4(numbers);
    printf("sorted %d %d %d %d\n", numbers[0], numbers[1], numbers[2],
           numbers[3]);
    return 0;
}
```

It prints this, built on macos-arm64 with the pinned clang against `libgeometry.a`:

```text
dot 26
checked(21): NULL, out 42
checked(-1): negative
sorted 1 2 3 4
```

Where it lives: `src/antic/sema_export.c` and `src/antic/sema_declare.c` hold the signature rule. `llvm_emit_linkage` of `src/antic/llvm_emit_call.c` writes `dso_local` or `internal`, `target_c_symbol` of `src/antic/target.c` the C name, and `src/antic/abi.c` the places of the arguments. `src/antic/header.c` writes the prototypes.

### What it costs

| Cost | Count |
|---|---|
| A call from C into an `export fn` | one `call` |
| Conversion of the arguments | none |
| A float that the function returns | the compare and the select of a float argument, and none in the same three cases |
| `size_of(Vec2)`, `size_of(Box)` | 8, 24, the sizes C computes |
| Heap allocations | none |
| Calls into the runtime | none for the call itself |
| A `may fail` function that fails | two blocks on the heap, the error and its message, as [chapter 6]({{% relref "06-errors" %}}) counts |
| Checks of dev mode inside the function | none, since a library for C is built in release mode |
| Atomic operations and locks | none |
| Copies of code | one function per `export fn`. The compiler may inline it into Anti callers and keeps the symbol |

A struct of up to 16 bytes crosses in registers, and the caller copies a larger one in memory. On windows-x86_64 a struct of 1, 2, 4 or 8 bytes takes a register, and any other crosses as a pointer to a copy. On arm64 a struct of three or four `f64` alone takes vector registers. A C interface that passes large structs passes them by pointer, `*Box`, which costs one register. A `may fail` function adds one out pointer and a test of the result in C. It costs two blocks of the heap, and only on the path that fails.

### Pitfalls

For a Java programmer:

- A failing `export fn` returns its error as a pointer. C has to test the result of every call, and nothing unwinds.
- The error is an object on the heap with a text of its own. C hands it back to a function such as `end_error`, and `free` of it loses the text.

For a C programmer:

- `int` in a signature is `int64_t` in the header. `c.int` is the type for an `int` of C.
- A `*T` parameter is not tested for null. C that passes null to one reads or writes address 0.
- A `bool` is one byte, as `bool` of `<stdbool.h>`.

For a C++ programmer:

- No name is mangled by its types, so two exported functions cannot share a name.
- A struct passes by value as its bytes. No constructor and no destructor of C++ runs at the boundary.
- The header is `extern "C"` under C++ and writes `alignas` for an aligned struct.

## anti bind

### In short

`anti bind` reads a C header and writes the `extern fn` lines, the structs and the constants for you. You run it once for a library and keep the file that it writes with your source. The example binds a library with one function, whose header is `tide.h`:

```c
#define TIDE_HOURS 12

typedef struct Tide {
    int hour;
    double metres;
} Tide;

/* The higher one of two tides. */
Tide tide_higher(Tide a, Tide b);
```

```sh
anti bind --clang tide.h --module com.example.tide -o src/com/example
```

The command writes the module `src/com/example/tide.anti` with these lines:

```anti
import anti.c;

pub const TIDE_HOURS: c.int = 12;

pub struct Tide
{
	hour: c.int,
	metres: c.double,
}

pub extern fn tide_higher(a: Tide, b: Tide) -> Tide;
```

The program `src/com/example/tides.anti` imports it as any other module.

```text
import anti.io;
import com.example.tide;

fn main() -> int
{
	let early = tide.Tide { hour: 3, metres: 1.8 };
	let late = tide.Tide { hour: 3 + tide.TIDE_HOURS, metres: 2.1 };
	let high = tide.tide_higher(early, late);
	io.println(f"{high.metres} m at {high.hour}");
	return 0;
}
```

A binding declares the library and does not hold it. The object of the library, here `tide.o` from a C compiler, stands on the command line of antic. The first command compiles the binding, and the second the program.

```sh
antic -I src -c src/com/example/tide.anti
antic -I src src/com/example/tides.anti tide.o -o tides
./tides
```

```text
2.1 m at 15
```

`anti bind --clang` needs a clang on your machine, which no package of Anti brings. A few functions are written faster by hand, with `extern fn`.

Cost: none. A binding is declarations, and a call through it is the call of an `extern fn`.

### What you know

A Java binding to C is generated by `jextract` or written by hand as JNI. C++ includes the C header as it is. Other languages parse the header with a library of clang and write declarations in their own syntax.

### The feature

`anti bind` writes a binding module, a file of Anti source that declares what a C header declares. It runs once, and the module is committed as source.

| Form | Input |
|---|---|
| `anti bind --clang <header>...` | C headers, read by clang in order into one module |
| `anti bind <api.json>` | a description in the JSON format of raylib's parser |

| Option | Effect |
|---|---|
| `-o <dir>` | the directory of the files it writes |
| `--module <path>` | the module path of the binding. The default is `anti.<name of the header>` |
| `--target <t>` | read the header for that target. The host is the default |
| `-I <dir>`, `-D <name>[=<value>]` | pass an include directory and a macro to clang |

`--clang` runs a clang of the user's machine, the first `clang` on `PATH`. No package ships one. `anti bind` accepts the major version of the clang that built Anti and names it in its message otherwise.

A header maps as follows.

| C | Anti |
|---|---|
| a function | `pub extern fn`, every pointer `?*T` |
| a variadic function | `pub extern fn` with `...` |
| a `static inline` function | `pub extern fn`, and a C function of that name in the shim |
| a struct, a union | `pub struct`, `pub union` with the same fields |
| a bitfield of a struct | a bitfield of the same width, `a: c.uint : 3` |
| an enum | `pub enum` with the same values |
| a `#define` of a constant expression | `pub const`, typed as C types the expression |
| a `typedef` | the type it names |
| a function pointer type | `?fn(...)` of the same signature |
| `const`, `volatile`, `restrict` | dropped |
| `int64_t`, `uint8_t` and the other names of `<stdint.h>` | `i64`, `u8` and the like, on every host |

The values of an enum without a name become constants, `pub const LOOSE: c.int = 3;`. An array parameter becomes a `?*T`, as it is a pointer in C.

Three kinds of macro are skipped, each with a warning: one with parameters, one without a value, and one whose text is no constant expression. A variable is skipped with a warning too. So is a function with a type that Anti lacks, such as `long double`.

A name that is a word of Anti takes a trailing `_` in the binding, so `struct class` becomes `pub struct class_`. A function of such a name is left out with a warning, since its name is its symbol, and so is a macro. A header that declares a name that is no C identifier, as `a$b`, is refused.

The header below is the input of the example.

```c
#ifndef SHAPES_H
#define SHAPES_H

#include <stdint.h>
#include <stddef.h>

#define SHAPES_VERSION 3
#define SHAPES_NAME "shapes"

typedef enum ShapeKind { SHAPE_CIRCLE = 1, SHAPE_BOX = 2 } ShapeKind;

/* A point of the plane. */
typedef struct Point {
    float x;
    float y;
} Point;

typedef struct Shape {
    ShapeKind kind;
    Point at;
    double size;
    const char *label;
    uint8_t rgba[4];
} Shape;

typedef int (*ShapeVisitor)(const Shape *shape, void *context);

/* The area of a shape. */
double shape_area(const Shape *shape);
Point shape_center(Shape shape);
int shapes_visit(const Shape *shapes, size_t count, ShapeVisitor visit, void *context);
void shapes_log(const char *format, ...);
static inline float point_length_squared(Point p) { return p.x * p.x + p.y * p.y; }

#endif
```

```sh
anti bind --clang shapes.h -o out
```

```text
anti: shapes.h: warning: the macro `SHAPES_H` has no value and is skipped
bind: anti.shapes from shapes.h, 5 functions and a shim, 1 warning
```

The command writes two files into `out`: `shapes.anti` and `shim_shapes.c`. This is the body of `shapes.anti`.

```anti
import anti.c;

pub const SHAPES_VERSION: c.int = 3;

pub const SHAPES_NAME: str = "shapes";

pub enum ShapeKind
{
	SHAPE_CIRCLE = 1,
	SHAPE_BOX = 2,
}

pub struct Point
{
	x: c.float,
	y: c.float,
}

pub struct Shape
{
	kind: ShapeKind,
	at: Point,
	size: c.double,
	label: ?*byte,
	rgba: [4]u8,
}

pub extern fn shape_area(shape: ?*Shape) -> c.double;

pub extern fn shape_center(shape: Shape) -> Point;

pub extern fn shapes_visit(shapes: ?*Shape, count: c.size_t, visit: ?fn(?*Shape, ?*byte) -> c.int, context: ?*byte) -> c.int;

pub extern fn shapes_log(format: ?*byte, ...);

pub extern fn point_length_squared(p: Point) -> c.float;
```

`--clang` reads the header against the sysroot of the target in the package, so a tree without a package passes `--runtime` with the runtime archive. The typedef `ShapeVisitor` is gone, and its function type stands where the header used the name. The comments of the header are not carried over.

An inline function has no symbol in any library, so a call of it could not link. The shim gives it one. `shim_shapes.c` is a C file that the user compiles with the library:

```c
#define point_length_squared anti_inline_point_length_squared
#include "shapes.h"
#undef point_length_squared

float point_length_squared(Point a0)
{
    return anti_inline_point_length_squared(a0);
}
```

### How antic builds it

`anti bind` is part of the `anti` tool and no part of the compiler. It runs clang twice with the same options. `-E -dD` gives the macros and the `#pragma pack` lines, and `-fsyntax-only -Xclang -ast-dump=json` gives the declarations as JSON. The options aim clang at the target and at the headers of its sysroot in the package. A binding therefore reads the same headers on every host.

Both input forms fill one model of records, enums, functions and constants. The model holds C types by their spelling and no size. One writer turns it into the module and the shim. A JSON description and a header of one API therefore give the same binding.

The binding module is compiled as every module is. A call of a bound function is the call of an `extern fn` of the first section:

```anti
//! name: bound
import anti.c;

pub struct Point
{
	x: c.float,
	y: c.float,
}

pub extern fn point_length_squared(p: Point) -> c.float;

export fn far(x: f32, y: f32) -> bool
{
	return point_length_squared(Point { x: x, y: y }) > 100.0;
}
```

```llvm excerpt=bound target=linux-x86_64 mode=release
define dso_local noundef zeroext range(i8 0, 2) i8 @far(float noundef %p0, float noundef %p1)
...
  %2 = fcmp uno <2 x float> %1, zeroinitializer
  %3 = select <2 x i1> %2, <2 x float> splat (float +qnan), <2 x float> %1
  %v12 = tail call float @point_length_squared(<2 x float> %3)
...
declare noundef float @point_length_squared(<2 x float>)
```

- A `Point` of two `float` fields is 8 bytes of class SSE, so System V passes it in one vector register. antic writes that as `<2 x float>`.
- The call goes to the function of the shim. The inline body of the header stays in C, behind one call.
- The fields stand in the memory of the struct, so a NaN in either takes the canonical bits before C reads it. `opt` makes one vector `select` of the two stores.

Where it lives: `src/anti/bind.c` holds the command, `bindclang.c` reads a header, `bindapi.c` a description, `bindtype.c` parses a C type, `bindexpr.c` evaluates a constant, and `bindwrite.c` writes the module and the shim.

### What it costs

A binding is declarations. It adds no code to a program, in dev or in release.

| Cost | Count |
|---|---|
| A bound function | one `declare` in each module that calls it, and one `call` per call. A float argument costs what it costs for any `extern fn` |
| A bound inline function | one more call, into the shim, since its body is C |
| A bound struct | its C layout. `size_of` in Anti equals `sizeof` in C |
| A bound constant | a constant of the module, folded where it is used |
| Heap allocations, calls into the runtime, atomic operations, locks, checks | none |
| Running `anti bind` | two runs of clang. It is a step of development and no step of a build |

`anti bind --clang` reads the header as clang reads it, `#if` blocks and typedefs included. `anti bind <api.json>` takes a description that a project such as raylib publishes, and needs no clang. Declarations written by hand are the choice for a few functions.

### Pitfalls

For a Java programmer:

- The binding is source and not a jar. It is committed, and a new header version means a new run of `anti bind`.
- A bound function gives pointers that may be `none`. The binding cannot know which C function never returns null.

For a C programmer:

- A macro with parameters is not bound. A function in the shim, or Anti code, takes its place.
- The shim is C. A project that binds an inline function compiles `shim_<name>.c` with a C compiler and links the object.
- `const char *` becomes `?*byte`. The binding does not say whether C keeps the pointer.

For a C++ programmer:

- `anti bind` reads C headers. A C++ header with classes or templates is not bound.
- An anonymous struct member of C11 becomes a field named `anon0`, with a warning.
- The module is written once per target when the header has `#if` on the platform. `--target` picks the target.

## link

### In short

macOS offers its services in frameworks, such as `CoreFoundation` for dates and `CoreAudio` for sound. A `link framework` line in a module says that the module needs one. The project that imports the module then links it, and no build file has to name it.

```anti
//! name: clock
link framework "CoreFoundation";

extern fn CFAbsoluteTimeGetCurrent() -> f64;

/// The seconds since the start of the year 2001.
pub fn seconds() -> f64
{
	return CFAbsoluteTimeGetCurrent();
}
```

The line stands in the module with the `extern fn` lines of that framework. Any program of the project may then call `clock.seconds()`. Build such a program with `anti build`, `anti run` or `anti test`, which read the line. The compiler `antic` by itself does not.

The Mac that builds the program needs the Command Line Tools of Apple, since the package of Anti holds no framework.

The line has an effect on macOS alone. The C library needs no line on any system. A Linux or a Windows program names no other library this way.

Cost: the line adds no code. The framework is a part of macOS and not of your program.

### What you know

A C or C++ build names its libraries on the link line, `-lX11` or `-framework CoreAudio`. A Java program names a native library at run time with `System.loadLibrary`. The source of a C program does not say what it links, apart from `#pragma comment(lib)` of one compiler.

### The feature

A `link framework` line at module level names a framework of Apple's SDK that the program links against. It stands in the module that declares the functions of that library, most often a binding.

```anti
link framework "CoreAudio";
```

| Form | Effect |
|---|---|
| `link framework "Name";` | a macOS program links the framework `Name` of Apple's SDK. Other targets ignore the line |

The link reads the framework from Apple's SDK, which no package of Anti holds. On a Mac it comes with the Command Line Tools. On another system, `anti sdk import` unpacks a bundle that `anti sdk export` packed on a Mac, as [chapter 20]({{% relref "20-targets" %}}) describes. Without the SDK the link is refused, and the message names the frameworks.

A program of another system names no library this way. A Windows program links the import libraries of the package. A Linux program that reaches `anti.raylib` links the system libraries that raylib needs, which `antic` adds itself.

`anti build` and `anti test` read the lines of every module the program reaches, library files included, and pass the names to the link. A program that imports a binding links what the binding needs without naming it. `antic` alone reads no `link` line. It takes the names as `--framework <name>`.

The import of `anti.raylib` changes how a Linux program is linked. `anti.graphics` and `anti.audio` import it, so they do the same. A Linux program without it is static: it holds musl, the allocator and the runtime, and it needs no file of the system. A program that reaches `anti.raylib` links dynamically against glibc 2.35, since libX11 and libGL need the C library of the system.

```anti
//! name: display
link framework "CoreGraphics";

extern fn CGMainDisplayID() -> u32;

export fn main_display() -> u32
{
	return CGMainDisplayID();
}
```

The checker refuses the following.

```anti refused
//! error: `link framework` takes the name of a framework as a string
link framework CoreAudio;
```

```anti refused
//! error: the framework `CoreAudio` is linked twice
link framework "CoreAudio";
link framework "CoreAudio";
```

```anti refused
//! error: expected an item
link linux "X11";
```

A name with a path separator or a space is refused as well, and so is an empty name.

### How antic builds it

A `link` line emits no code. The call of a function of the library is the call of an `extern fn`:

```llvm excerpt=display target=macos-arm64 mode=release
define dso_local noundef i32 @main_display()
b0:
  %v0 = tail call i32 @CGMainDisplayID()
...
declare noundef i32 @CGMainDisplayID()
```

- The call passes nothing and receives a `u32`, the number of the main display.
- The module holds a `declare` of the function and no name of its library. The library file of the module records the names of its `link` lines beside its imports.

The names reach the linker. On Linux, lld links the program as a position independent executable against the glibc sysroot of the package. It names the dynamic linker, the system libraries of raylib, libm and libc. It takes the runtime that was built against the headers of glibc 2.35. On macOS, lld receives `-framework Name` and reads the framework from the SDK.

The table holds the two link modes of Linux, built for linux-x86_64 in release mode. The first program imports `anti.raylib` and prints `no click` with `io.println` when `raylib.IsMouseButtonPressed(0)` is false. The second prints `a line` and calls nothing else.

| Program | Bytes | Needed libraries | Interpreter |
|---|---:|---|---|
| with `anti.raylib` | 1,207,776 | `libGL.so.1`, `libX11.so.6`, `libc.so.6`, `libm.so.6` | `/lib64/ld-linux-x86-64.so.2` |
| without | 204,592 | none | none |

The third column is the output of `llvm-readobj --needed-libs` of the pinned tools, and the fourth the `PT_INTERP` header of each program.

Where it lives: `parser.c` and `sema_declare.c` of `src/antic/` read and check the line, `src/anti/units.c` collects the names of every module for the link, and `src/antic/driver_link.c` and `src/antic/linker.c` write the link of both modes.

### What it costs

| Cost | Count |
|---|---|
| A `link` line | no code and no data in the program |
| A call into the library | one `call`, which the dynamic linker binds to the library |
| A Linux program that reaches `anti.raylib` | dynamic against glibc 2.35 or newer. It starts through the dynamic linker of the system |
| A Linux program without one | static, with musl and the allocator inside, about 200,000 bytes in the example |
| Heap allocations, calls into the runtime, atomic operations, locks, checks | none added by the line |

A dynamic Linux program runs on a system whose glibc is 2.35 or newer and that has the named libraries installed. A static one runs on any Linux kernel of its processor.

### Pitfalls

For a Java programmer:

- The library is bound when the program is linked and loaded when it starts. A missing `libX11.so.6` stops the program before `main`.
- No search path is set by the line. The dynamic linker of the system finds the library.

For a C programmer:

- `antic main.anti` ignores a `link` line of `main.anti`. `anti build` passes the names, and so does `--framework` by hand.
- One import of `anti.raylib`, `anti.graphics` or `anti.audio` anywhere in the program changes the C library of the whole program from musl to glibc.
- The sysroot of the package holds the X11 and OpenGL libraries. No line of a module links another shared library of a Linux system.

For a C++ programmer:

- The line names a framework and no version. Apple's SDK on the machine that links decides the version.
- `link framework` is ignored without a message on the other systems, so one binding serves every target.

## C code of your own project

### In short

Your project may hold C files of its own. You name them in `anti.toml` with the compiler that you want, and `anti build` compiles and links them with the rest. Use it for a function that you already have in C.

Make a directory with four files. The manifest is `anti.toml`.

```toml
[package]
name = "com.example.photo"
version = "0.1.0"

[c]
sources = ["c/soften.c"]
compiler = "clang"
flags = ["-O2", "-Wall"]
```

The header `c/soften.h` declares the function.

```c
/* Give each pixel the mean of itself and the next one. */
void soften(unsigned char *row, int count);
```

The source `c/soften.c` defines it.

```c
#include "soften.h"

void soften(unsigned char *row, int count)
{
    for (int i = 0; i + 1 < count; i++) {
        row[i] = (unsigned char)((row[i] + row[i + 1]) / 2);
    }
}
```

The program `src/com/example/photo.anti` declares it once more, for Anti, and calls it.

```text
import anti.c;
import anti.io;

extern fn soften(row: ?*byte, count: c.int);

fn main() -> int
{
	let row: [4]byte = [10, 30, 50, 90];
	soften(&row[0], 4);
	io.println(f"{row[0]} {row[1]} {row[2]} {row[3]}");
	return 0;
}
```

`anti run` prints `20 40 70 90`. After a change of `soften.c` or `soften.h`, the next build compiles the C file again. After no change it starts no compiler.

Anti brings no C compiler. The one that you name must stand on your machine, and a project without `.c` files needs none.

Cost: one run of your compiler for each C file that changed. A call is one call instruction, as for every C function.

### What you know

A makefile or a CMake project names the C files, the compiler and its flags, and reads the dep files that the compiler writes. `[c]` does the same for a project of Anti. In Java, the native part of a program has a build of its own.

### The feature

| Key of `[c]` | Meaning |
|---|---|
| `sources` | the `.c` files. Another suffix is refused |
| `compiler` | a path, or a name that `anti` finds through `PATH` |
| `flags` | the flags, one string each. No shell reads them, so `"-I c"` is one flag with a space in it. The manifest knows no escape, so write a flag with a double quote as `'-DNAME="x"'` |
| `objects` | compiled objects and archives, for code that another build compiles. They need no `compiler` |

Every path starts from the directory of the project. The compiler runs there as well.

```text
<compiler> <flags> -MD -MF <dep file> -c <source> -o <object>
```

- `anti` adds no other flag. For a macOS target it sets the variable `MACOSX_DEPLOYMENT_TARGET` of the compiler to 11.0, the oldest macOS that a program of Anti runs on. A value that you set yourself stays, and `-mmacosx-version-min` in `flags` wins over both.
- Leave out the `-MMD -MP` of a makefile. `anti` asks for the dep file itself and refuses a flag that changes it.
- Write `-g` for the lines of C in a debugger, and `-O2` for fast code. Write `-fPIC` for the shared library of a Linux target.
- `anti build`, `anti run` and `anti test` of a project link the C code, in dev mode and in release mode. `--lib static` and `--lib shared` put it into the library.
- `anti check`, `anti doc` and `anti fmt` compile no C.
- `anti test` with `-I` tests files outside a project, so it takes no C code.

`compiler` and `objects` of `[c]` serve the machine you build on. Another target needs a table of its own. Each key in it replaces the one of `[c]`, and `flags` stay those of `[c]` when it has none.

```toml
[c.linux-x86_64]
compiler = "x86_64-linux-musl-gcc"
```

A compiler that serves both processors of a Mac needs a flag that names the other one. On an Apple silicon Mac this table builds for `macos-x86_64`, and the least macOS stays 11.0.

```toml
[c.macos-x86_64]
compiler = "clang"
flags = ["-O2", "-Wall", "-arch", "x86_64"]
```

Write `--target=x86_64-apple-macos11`, with the version, if you prefer that form.

A target that needs no object while `[c]` names some says `objects = []`. A Linux program of Anti links musl, so its C code needs the headers of musl.

Only the `[c]` of the project that you build counts. A dependency with a `[c]` is refused, so no package starts a program on your machine through it. A library project with a `[c]` does not build into library files, since those hold no C code. Its `--lib static` and `--lib shared` do work.

| Mistake | Message |
|---|---|
| no program `clnag` | ``anti: ./anti.toml: `compiler` of [c] names `clnag`, which is no program that runs`` |
| an error in the C file | the lines of the compiler, and then `anti: the C compiler failed on c/soften.c` |
| a flag `@flags.txt` | `` anti: ./anti.toml: the flag @flags.txt of [c] names a file of flags, and anti would not see a change of it. Write its flags in `flags` `` |
| a flag `-MMD` | ``anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out`` |
| an archive made with the `T` of `ar` | ``anti: ./anti.toml: `lib/libblur.a` of [c] is a thin archive, which holds no object itself. Make it without the `T` of ar`` |
| an object that is not there | ``anti: ./anti.toml: cannot read `lib/blur.o`, an object of [c]`` |
| `--target linux-x86_64` without its table | ``anti: ./anti.toml: [c] has sources, so a build for linux-x86_64 needs a `compiler` in [c.linux-x86_64]`` |

### How antic builds it

Each object stands in `obj/c-files/` of the build directory. The compiler writes a dep file beside it, which names every header that the source read. The next build takes the digest of each of them. It compiles the source again when one differs, and also when the source, the flags, the compiler or `MACOSX_DEPLOYMENT_TARGET` changed.

With `-Iinc1` and `-Iinc2` among the flags, a new `inc1/f.h` takes the place of `inc2/f.h` in `#include <f.h>`. The build looks for such files and compiles the source again. It reads the directories of `-I`, `-iquote`, `-isystem` and `-idirafter`, and those of the including files.

Some compilers write no dep file for some sources. The object is linked then, and a line says that the file is compiled at every build.

`anti` knows the compiler by its path and by the size, the time and the identity of its file. On macOS `/usr/bin/clang` starts the compiler of the selected Xcode, and its own file stays the same. Remove `build/` after you select another Xcode.

The linker takes the objects behind those of Anti. The debug information of C, when you ask for it with `-g`, goes into the symbols archive of a release build as well.

Where it lives: `src/anti/ccode.c`.

### What it costs

| Cost | Count |
|---|---|
| Compile | one run of the compiler per changed source, one after the other |
| A build with no change | the digest of each source and of each header, those of the system included. Each file is read once per build |
| A call | one `call`. No C function is inlined into Anti, since its object holds machine code |

### Pitfalls

For a Java programmer:

- Nothing checks C code. The memory checks of `anti run` do not see a wrong write inside a C function.
- The declaration in Anti repeats the header by hand, and no tool compares the two. `anti bind --clang c/soften.h` writes it for you.

For a C programmer:

- A change of a variable of the environment, such as `CPATH`, compiles nothing again. `MACOSX_DEPLOYMENT_TARGET` is the exception.
- A file that `__has_include` did not find and that appears later compiles nothing again. Nor does a new header in a directory that the compiler knows in another way, such as `-F`, `-fmodules` or its own configuration. A changed file of `-fprofile-use` or of `.incbin` compiles nothing either. Remove `build/` after such a change.
- The entry function is `main` of Anti, so no C file of the project defines `main`.

For a C++ programmer:

- `sources` takes `.c` files alone. Build C++ code with a tool of your own and name its objects in `objects`. The link brings no C++ library.

## Libraries for C

### In short

`antic --lib` turns a module with `export` lines into a library that a C program links, together with its header. The session builds the module `postage` of "The ABI of a call" on macos-arm64.

```sh
antic --lib static postage.anti
```

```text
cc main.c libpostage.a <package>/lib/macos-arm64/armv8.5/anti_rt_license_stub.o <package>/lib/macos-arm64/armv8.5/libanti_rt.a
```

antic writes `libpostage.a` and `postage.h`, and prints the command that builds a C program with them. The header holds the struct, the prototype and the comment of the function:

```c
typedef struct Parcel {
    int32_t grams;
    bool abroad;
} Parcel;

/** The postage in cents. */
int32_t postage(Parcel p);
```

`--lib shared` writes a library that is loaded when the program starts. It is one file with everything inside, so it suits a program that you do not build yourself, and other languages than C. A static library becomes a part of the C program, and its user links the runtime of the package too, as the printed line shows.

C calls no function to start Anti. The library starts by itself, before `main` of the C program or when it is loaded. Say in the comment of each function who frees what it returns, since C cannot see it.

Cost: `libpostage.a` takes 1,560 bytes, and the C program takes in the parts of the runtime that it uses. `libpostage.dylib` takes 50,544 bytes with the runtime inside. A call costs what a call between two C functions costs.

### What you know

A C library is an archive of objects or a shared object, and a header that declares it. A C++ library offers `extern "C"` functions when C is to call it. A Java library reaches C through JNI, with a virtual machine in the process.

### The feature

`antic --lib static` and `antic --lib shared` compile a module and what it imports into a library for C and write its header. `anti build --lib static|shared` does the same for a project. A project without `main` is a library project.

| Option | Effect |
|---|---|
| `--lib static` | an archive: `lib<name>.a`, and `<name>.lib` on Windows |
| `--lib shared` | a shared library: `lib<name>.so`, `lib<name>.dylib`, or `<name>.dll` with its import library |

Both forms write `<name>.h` beside the library. The header holds every `export` item of the module: the enums, the structs and unions, the constants, and a prototype per function. A `pub fn` of an exported struct has a prototype too. A `///` comment of an exported item becomes a `/** */` comment above it. The header is written again by every build.

The form of the library decides how the runtime reaches the C program.

| Form | Where the runtime is | What the C program links |
|---|---|---|
| `--lib static` | outside the archive | the files that antic prints: the archive, the stub of the licence section and `libanti_rt.a` of the package, with `-lpthread -lm` |
| `--lib shared` | inside the shared library, every symbol of it hidden | the shared library |

antic prints the link line of a static library when it has written it. The line names the library where `antic` wrote it, and every other file that the C program needs. After `anti build --lib static`, link the library that stands in `build/<target>/<mode>/`, such as `build/macos-arm64/dev/libgeometry.a`. The other files are those of the printed line. For a library with a pattern they include the two archives of PCRE2. On macOS the line lacks `-lpthread -lm`, which `libSystem` holds. Two static libraries of Anti in one C program share the one `libanti_rt.a`.

A C program calls an exported function without a call that starts anything. A static or a shared library starts its runtime from a constructor. That is a function which the system calls by itself, through an entry of `.init_array` on Linux and of `__mod_init_func` on macOS. The constructor runs when the image that holds it loads. For a static library that is the start of the C program, before its `main`. No exported function checks for a start.

Memory crosses as between two C libraries. A library takes its memory from the `malloc` of the process it runs in: `libgeometry.so` imports `malloc` and `free` as open names. C may therefore `free` memory of `alloc` and heap text that an exported function returned. An error is no such block, since its text stands in a second one, and a function such as `end_error` ends it. The doc comment of an exported function is the place to say who frees what, and the header carries it.

No class crosses, apart from an error, which C holds as an opaque `struct anti_Error *`. A library shows C its data as exported structs, whose public functions the header declares as `<Struct>_<fn>`.

The session below builds the module `geometry` of "The ABI of a call" in both forms for linux-x86_64.

```sh
antic --target linux-x86_64 --lib static geometry.anti
antic --target linux-x86_64 --lib shared geometry.anti
```

The first command prints the link line:

```text
cc main.c libgeometry.a <package>/lib/linux-x86_64/v3/anti_rt_license_stub.o <package>/lib/linux-x86_64/v3/libanti_rt.a -lpthread -lm
```

For a Windows target the line names the libraries alone, as `geometry.lib` and the `anti_rt.lib` of the target. A C compiler of Windows takes them in its own syntax.

| File | Bytes | Contents |
|---|---:|---|
| `libgeometry.a`, static | 22,744 | `geometry.o` and `geometry.package.o` |
| `libgeometry.so` | 48,128 | the module and the runtime in one image |

The header of both is the same:

```c
typedef struct Vec2 {
    int32_t x;
    int32_t y;
} Vec2;

typedef struct Box {
    Vec2 low;
    Vec2 high;
    double depth;
} Box;

#define LIMIT ((int32_t)8)

int32_t dot(Vec2 a, Vec2 b);
int32_t width(Box b);
int32_t parse(uint8_t *text, int32_t *out);
/* May fail: NULL on success, an error otherwise. */
struct anti_Error *checked(int32_t n, int32_t * /* non-null */ out);
uint8_t *error_message(struct anti_Error *e);
void end_error(struct anti_Error *e);
void sort4(int32_t *numbers);
```

The header also declares `struct anti_Error;` before them, without its fields. The lines above stand between an include guard, the includes of `<stdbool.h>`, `<stddef.h>` and `<stdint.h>`, and an `extern "C"` block for C++.

antic refuses a library form it cannot write, with one message each.

| Command line | Message |
|---|---|
| `--lib shared --dev` | `antic: --lib shared builds in release mode, without --dev` |
| `--lib static --dev` | `antic: --lib static builds in release mode, without --dev` |

A module that exports nothing gets the warning `nothing-exported` from `--lib static`. A library is built in release mode, which refuses every warning: ``the module exports nothing, and `--lib static` writes a library for C``. `allow(nothing-exported, "reason")` at the top of the file silences it. `--lib shared` gives no such warning, and writes a library that offers no function of yours.

The name of a shared library follows its platform.

- On Linux, the file is `libgeometry.so` and names no soname.
- On macOS, every library has the install name `@rpath/libgeometry.dylib`, so a program finds it through its rpath.
- On Windows, lld-link runs with `/Brepro`, so two links of one input give equal bytes. Two builds of `geometry.dll` and `geometry.lib` for windows-x86_64 compare equal.

### How antic builds it

A library is compiled as a program is: the module and everything it imports, in one whole-program compile. The exported functions take the place of `main` as the roots that keep code alive.

```llvm excerpt=geometry target=linux-x86_64 mode=release
define dso_local noundef i32 @dot(i64 %p0.0, i64 %p1.0)
...
define internal noundef i32 @geometry.by_value(ptr
...
define dso_local void @sort4(ptr noundef %p0)
b0:
  tail call void @qsort(ptr %p0, i64 4, i64 4, ptr nonnull @geometry.by_value)
```

- The exported functions are `dso_local` definitions under their C names.
- `by_value` is `internal`. It stays in the library because `sort4` passes its address to `qsort`, and no symbol of it leaves the object.

A static library is an archive that `llvm-ar` of the package writes. Its second member, `geometry.package.o`, holds the package header of the library, which `anti license --from-archive` reads.

A shared library is linked by lld with the runtime inside. Only the exported names are visible. The dynamic symbol table of `libgeometry.so` defines nine names: `dot`, `width`, `parse`, `checked`, `error_message`, `end_error`, `sort4`, `anti_rt_backtrace_default` and `anti_licenses`. The first seven are the exported functions of the module. The other 45 dynamic symbols are functions of the C library that the image imports, such as `malloc`, `qsort` and `pthread_mutex_lock`. The image holds an `.init_array` section, whose entry starts the runtime when the library loads.

The header writes a C type for each Anti type.

| Anti | Header |
|---|---|
| `i8` to `u64`, and the C types that are the same types | `int8_t` to `uint64_t` |
| `int`, `u64`, `f64` | `int64_t`, `uint64_t`, `double` |
| `c.long`, `c.ulong`, `c.wchar` | `long`, `unsigned long`, `wchar_t` |
| `bool`, `f32` | `bool`, `float` |
| `?*T`, such as `?*byte` | `T *`, such as `uint8_t *` |
| `*T`, such as `*byte` | `T * /* non-null */`, such as `uint8_t * /* non-null */` |
| a `?T` that is no pointer, such as `?int` | a struct with the value and `bool has`, such as `struct anti_opt_int` |
| a function pointer `q: fn(int) -> int` | `int64_t (*q)(int64_t)` |
| an array field `a: [2]int` | `int64_t a[2]` |
| a bitfield `flag: u32 : 3` | `uint32_t flag : 3` |
| a `packed` struct | `#pragma pack(push, 1)` and `#pragma pack(pop)` around it |
| `align(N)` of a struct or a union that is not packed | `ANTI_ALIGNAS(N)` on its first field, `_Alignas` in C and `alignas` in C++ |
| `align(N)` of a packed type | `ANTI_ALIGNED(N)` on the type, `__attribute__((aligned(n)))` or `__declspec(align(n))` of MSVC, which no `#pragma pack` caps |

Where it lives: `src/antic/header.c` writes the header, `src/antic/driver_library.c` the archive, and `src/antic/linker.c` the link of a shared library. `src/antic/llvm_emit.c` writes the constructor of a library, and `anti_rt_init` of `src/rt/init.c` is the start it runs.

### What it costs

| Cost | Count |
|---|---|
| A call from C | one `call`, as "The ABI of a call" shows |
| The static archive of the example | 22,744 bytes, and the C program links `libanti_rt.a` once |
| The shared library | 48,128 bytes, with the runtime inside |
| Start of the runtime | once per process for a static library, before `main`. Once per shared library for a shared one, when it loads |
| Checks | none. A library is built in release mode in every case, also by `anti build` without `--release` |

The sizes are those for linux-x86_64.

The two forms answer two needs.

- `--lib static` suits a C program that links one or more libraries of Anti. They share one runtime, and the C program names `libanti_rt.a` on its link line.
- `--lib shared` suits a library loaded by programs that are not built with it, or by another language. Each shared library carries a runtime of its own, its threads and its hash seed.

### Pitfalls

For a Java programmer:

- A library for C needs no virtual machine and no start call. The process holds one runtime per shared library of Anti.
- An error that leaves an exported function is a pointer C must not ignore. Anti cannot make C handle it.

For a C programmer:

- A `c.char` parameter is `int8_t` in the header, and `*byte` is `uint8_t *`. A `char *` of C passes with a cast.
- A static library starts its runtime before `main` of the C program, from a constructor of its object. No exported function pays for a start.
- A failure Anti cannot report calls `abort()`. The first lines of the header say so.

For a C++ programmer:

- The header is C. It declares no class of Anti.
- Two shared libraries of Anti in one process hold two runtimes, two pools of threads and two hash seeds.
- A static library carries every symbol of its objects. The names of functions that are not exported hold a dot and cannot collide with C names.
