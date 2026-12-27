---
title: "C interop"
description: "How to call a C library from Anti, how to add your own C files to a project, and how to make a library in Anti that a C program can use."
summary: "How Anti and C work together: declaring C functions with `extern fn`, letting C call your functions with `export`, reading a C header with `anti bind`, linking frameworks of macOS, compiling your own C files, and making a library for C with `--lib`. Each section explains how antic builds the feature and what it costs."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 170
tags: [compilers, programming-languages]
keywords: [foreign function interface, extern, C ABI, bindings, link, static library, shared library]
---

Many useful libraries are written in C: the functions of the operating system, a database, a library that reads image files. This chapter shows how your Anti program can call such a library. It also shows the other direction, where a C program calls code that you wrote in Anti.

Each section starts with a part called "In short". It says what the feature is for, shows a small example and tells you the cost. If you are learning the language, read those six parts first. The other parts contain all the rules, explain what the compiler makes of the feature, and list the exact cost.

| You want to | Read this section |
|---|---|
| call a function of a C library | [extern fn and C types](#extern-fn-and-c-types) |
| let C call one of your functions | [Letting C call your functions](#letting-c-call-your-functions) |
| use a library with many functions | [anti bind](#anti-bind) |
| use a framework of macOS | [link](#frameworks-of-macos) |
| add C files to your project | [C code in your own project](#c-code-in-your-own-project) |
| make a library for C programmers | [Libraries for C](#libraries-for-c) |

You need four terms for this chapter.

- The **linker** is the tool that joins your compiled code with the libraries it uses and writes one executable.
- A **symbol** is the name under which the linker finds a function in a library.
- A **header** is a C file that declares the functions and types of a library.
- The **ABI** is an agreement about function calls. It says where the caller puts each argument, so that the called function can find it. An argument goes either into a register, which is a storage place for one number inside the processor, or into memory.

Three facts are true for the whole chapter:

- Values can go from Anti to C and back without a conversion. Every Anti function follows the ABI of C on the target, which is the system that you build for. Every struct has the same layout in memory as in C. There is one exception. A floating point number can be a NaN, the special value for "not a number". Anti gives a NaN one fixed bit pattern before C reads it.
- A call takes one call instruction, from Anti to C and from C to Anti.
- Anti cannot check C code. A pointer that you get from C may be null. It may also point to memory that C has already freed.

## extern fn and C types

### In short

With `extern fn` you declare a function that is written in C. You write its name, its parameters and its result, and then you call it like any other function.

The types of C have their own names in Anti, such as `c.int`. You find them in the module `anti.c`. They are needed because a C type and an Anti type with the same name can differ. An `int` in C has 32 bits, but an `int` in Anti has 64.

Every pointer in such a declaration is written `?*T`, because C may give you a null pointer. The compiler therefore makes you check a pointer from C before you read what it points to.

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

The functions `hypot` and `strrchr` are part of the C library. Every Anti program is linked with that library, so you can call them without any setup.

`strrchr` finds the last place where a letter occurs in a text. In C the letter is a number, so the parameter has the type `c.int`. You convert a `char` to that type in two steps: `as u32` gives the number of the letter, and `as c.int` turns it into the type that C wants.

C has no `str`. In C, a text is the address of its first byte, and a zero byte marks the end. This is called a C string. A text literal in Anti also has a zero byte after it, so `"holiday.photo.jpg".ptr` is a valid C string. In the other direction, `text.from_c` makes a `str` from a C string.

A text that your program puts together at run time may have no zero byte at the end. Pass such a text to `text.to_c` first. It makes a copy with a zero byte, and you delete that copy when you no longer need it.

The compiler does not compare your declaration with the C header. If you write a wrong type, the program still compiles and links, but it passes a wrong value. So read the documentation of the C function when you write the declaration.

Write `extern fn` by hand when you need a few functions. For a whole library, let `anti bind` write the declarations.

Cost: one call instruction, the same as when C calls C. No memory is reserved. Two more instructions are needed for a floating point number that comes from a calculation, a parameter or another call. They check for a NaN and give it the one bit pattern that Anti uses.

### Compared with Java, C and C++

Java calls C through JNI or through the foreign function API. Both need a stub, which is a small extra function between the two languages, and they convert each argument. C++ declares a C function inside `extern "C"` and calls it directly. A C program includes the header, and the linker connects the name to the function.

### All the rules

`extern fn` declares a function that is defined in C. You write a name, the parameters and the result, and end with `;` in place of a body. Write `...` after the last parameter for a variadic function, which is a function that accepts any number of extra arguments. The name must be the exact symbol of the C function. Anti does not add the name of the module to it. With `pub extern fn`, other modules can call the function too.

```anti
import anti.c;

extern fn strlen(s: ?*byte) -> c.size_t;
extern fn snprintf(out: ?*byte, room: c.size_t, format: ?*byte, ...) -> c.int;
```

The module `anti.c` has fourteen types. Each one matches a type of C on the target, the system you build for. Eleven of them are only a second name for an Anti type with a fixed size. The other three are separate types, because their size is different on some targets.

| Anti | C | Same type as | Bytes |
|---|---|---|---:|
| `c.char` | `char`, treated as signed | `i8` | 1 |
| `c.uchar` | `unsigned char` | `u8` and `byte` | 1 |
| `c.short`, `c.ushort` | `short`, `unsigned short` | `i16`, `u16` | 2 |
| `c.int`, `c.uint` | `int`, `unsigned int` | `i32`, `u32` | 4 |
| `c.longlong`, `c.ulonglong` | `long long`, `unsigned long long` | `int`, `u64` | 8 |
| `c.size_t` | `size_t` | `u64` | 8 |
| `c.float`, `c.double` | `float`, `double` | `f32`, `f64` | 4, 8 |
| `c.long`, `c.ulong` | `long`, `unsigned long` | separate types | 8, but 4 on Windows |
| `c.wchar` | `wchar_t` | a separate type | 4, but 2 on Windows |

These rules are about pointers:

- Write every pointer in an `extern fn` as `?*T`, both in the parameters and in the result. C does not promise that a pointer is not null. You must check a result before you read it, as [chapter 7]({{% relref "07-optionals" %}}) explains.
- Use `?*byte` for both `void *` and `char *`.
- A pointer parameter without `keep` tells the compiler that C uses the memory only during the call. Write `keep` if C stores the pointer for later. You then cannot pass the address of a local variable, because that variable may be gone when C uses the pointer. A function pointer cannot be marked with `keep`.

These rules are about the types of parameters and results:

- A call does not convert types for you. You cannot pass an `int` to a `c.int` parameter. Write `n as c.int`.
- You can pass a struct by value. C receives a C struct with the same layout, which [chapter 8]({{% relref "08-structs-enums" %}}) describes.
- You cannot use a type that C does not have. These types are not allowed: a `str`, a slice, a `char`, a tuple, a `?T` that is not a pointer, and an array by value. A struct that contains one of them is not allowed either.
- An extra argument of a variadic function must have the type `i32`, `u32`, `int`, `u64`, `c.long`, `c.ulong` or `f64`, or be a pointer. An `f32` is not allowed, because C turns it into an `f64` in such a call.
- A parameter with a function type is a function pointer in C. You can pass a named function, or a function value that is stored in a field, in a local variable or behind a pointer. You cannot pass an anonymous function, and you cannot pass on a function that your own function received as a parameter. Both can need extra data, called the context, and C receives only one pointer.

These rules are about text:

- A text literal ends in a zero byte, so `"hello".ptr` is a C string. `text.from_c(p)` from the module `anti.text` gives you the `str` of a C string.
- For a text that the program computes, call `text.to_c(s)`. It makes a copy on the heap, the memory that you reserve while the program runs. The copy ends in a zero byte. Pass its `.ptr` to C, and delete the copy after the call.

These rules are about the declaration itself:

- `may fail` and `export` are not allowed on an `extern fn`.
- A function type that may fail is not allowed in a parameter, because a C function pointer has no way to fail.
- A parameter cannot have a default value.
- A C function can have only one signature in a program. If a module declares the same name twice, you get the error `` `abs` is already declared ``. If another module declares it with a different signature, the build stops with `` antic: app.anti declares `extern fn abs` with another signature than a library of the program ``.

Some C libraries expect you to write one of their functions. For example, a library declares `int app_init(void);` in its header, and its function `sdk_run` calls `app_init`. `anti bind` writes both as declarations:

```anti
pub extern fn app_init() -> i32;
pub extern fn sdk_run() -> i32;
```

Your program defines `app_init` with `export fn`, and calls `sdk_run`:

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

The declaration and your definition are the same function. If you call `app_init` through the `extern fn`, your own `app_init` runs.

The two signatures must be the same for C. `i32` and `c.int` are, for example. If the signatures differ, every build stops, and the message names the two modules and the difference. The compiler cannot find every mistake of this kind. C passes a `u8` in the same way as a `bool`, and an `i32` in the same way as a `u32`, so it accepts a wrong pair of these.

You can give your own function the name of a C function, such as `exp2` or `floor`, if nothing in the program uses that C function. Each call of the name then runs your function. No other call does. This is worth knowing because LLVM, the library that generates the machine code, normally replaces some C calls by others. For example, it can turn `pow(2.0, x)` into a call of the C function `exp2`. It does not do this when the program has its own `exp2`.

Some names are not available for an `export fn`, because other code in your program needs the C function with that name. If that code called your function in its place, the program would no longer work. The compiler therefore gives an error. The solution is always the same: give your function another name, such as `export fn read_block`.

Public functions of an exported type seldom have this problem, because their name in C includes the type. The function `read` of the type `Block` is called `Block_read` in C.

The names come in three groups. You can skip the description of these groups until you get such an error.

The first group is the C functions that a module of the standard library calls. For example, `anti.fs` calls `fclose`. If your program imports `anti.fs` and defines its own `fclose`, you get this error: `` `export fn fclose` has the name of a C function that module `anti.fs` uses ``. In the same way, a program that imports `anti.raylib` cannot use the names of the functions in raylib.

The second group is the C functions that every program needs. The runtime calls them, or LLVM adds calls of them to your code. The runtime is the C code that is part of every Anti program. You cannot use these names in any module, whatever it imports. The message is, for example, `` `export fn strlen` has the name of a C function that the runtime uses ``. The names of all six targets count, so you cannot use `Sleep` of Windows in a program for macOS either.

The file `lib/c-names.txt` in the Anti package lists these names. Every build checks the module and its imports against the list. The command `antic -c`, which compiles one module to a library file for other Anti programs, cannot find the list if it runs without a package. It then writes the library file without an error. You get the error later, in the build that imports the file.

The third group is the C functions that raylib, miniaudio and PCRE2 call. You cannot use these names in a program that is linked with the library. You can use them in every other program.

- If you import `anti.raylib`, `anti.graphics` or `anti.audio`, the program is linked with raylib and miniaudio.
- If you import `anti.regex` or write a pattern literal, the program is linked with PCRE2.

This group contains ordinary words. raylib uses `read`, `write`, `open`, `close`, `time`, `log`, `exp`, `sin` and `remove`. PCRE2 uses `toupper` and `isalpha`. The message says which module brings the library: `` `export fn read` has the name of a C function that raylib uses, and module `anti.raylib` links it ``.

With this third group, the error can appear in the program and not in the module that defines the function. A library file with an `export fn read` builds without an error. A program that imports it together with `anti.raylib` is not accepted.

In a project, the error can also come from a module that nothing imports. `anti build` links every module of the project, and the exported functions of a module are always part of the program. So the program is not accepted in two cases:

- One module has an `export fn read`, and the program uses `anti.raylib`.
- One module has an `export fn read`, and another module that nothing imports uses `anti.raylib`. This second module counts only if it has an exported function or a pattern.

The other modules of the project still compile in both cases.

The linker must find the C function somewhere. There are four places it can come from:

- the C library of the target, which every program is linked with
- an object file or an archive on the command line of antic, such as `antic main.anti helper.o libshapes.a`. An object file is the compiled code of one source file, and an archive is a file that contains many of them.
- the table `[c]` in `anti.toml`
- a library that a `link` line names

The next program calls five functions of the C library.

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

`strlen` and `abs` are ordinary calls. `snprintf` is variadic: it writes a number and a text into the array `room`, and returns how many bytes it wrote. `text.from_c` then makes a `str` of the bytes in `room`.

`qsort` sorts the five numbers. To compare two of them, it calls `by_value` in your program. That is an ordinary Anti function, and C calls it through its address. `getenv` returns a null pointer for a variable that is not set, which is `none` in Anti. The last line prints the sizes of seven C types.

The next program passes a part of a text to C. Such a part has no zero byte after it, so `text.to_c` first makes a copy that has one.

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

`line[6..10]` is the text `ff80`. `strtol` reads it as a hexadecimal number, which is 65408. The `defer` line deletes the copy when `hex` returns.

The compiler gives an error for each of the following mistakes. The first line of each example shows the message.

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

In the last example you must write `a as int`, because a `c.long` has 4 bytes on one target and 8 on another.

### How the compiler implements it

antic translates your code to LLVM IR first. That is a language between source code and machine code, and LLVM makes the machine code from it. An `extern fn` becomes a `declare` line in the IR, which says that the function exists somewhere else. A call of it becomes one `call`. The compiler adds no extra function around it. Only a floating point number from a calculation, a parameter or another call needs two more instructions, which you see below.

Each of the three exported functions below calls one C function and does nothing else.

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

This is a part of the IR of a release build. A name that starts with `%` is a value, and `%p0` is the first parameter.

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

- `length` contains one call of `strlen` and returns the result. The word `tail` marks a call that is the last thing a function does. The machine code can then jump to `strlen` and does not have to come back.
- LLVM knows the function `strlen` by its name. It adds what it knows about it, such as `dereferenceable(1)`: the argument points to at least one byte. It does this for every C library function that it knows.
- The call of `printf` contains the type `i32 (ptr, ...)`. The dots mark the call as variadic.
- `ratio` is `%p1`. C will read the bits of this number, so a NaN must get its fixed bit pattern first. `fcmp uno` checks whether the number is a NaN. `select` then takes either the fixed NaN, written `+qnan`, or the number itself.
- The last argument of `qsort` is `@tocee.by_value`, the address of the Anti function. A function is passed to C as one pointer.
- The `declare` line at the end is everything that the module contains about `strlen`.

This is the machine code of `report` for an x86-64 processor. It shows a special rule for variadic calls on this processor. Names such as `%edi` and `%xmm0` are registers.

```asm excerpt=tocee target=linux-x86_64 mode=release
<report>:
vcmpunordsd %xmm0, %xmm0, %xmm1
vblendvpd %xmm1, (%rip), %xmm0, %xmm0
movl %edi, %esi
leaq (%rip), %rdi
movb $0x1, %al
jmp
```

- `n` arrives in the register `edi`. It is the second argument of `printf`, so it moves to `esi`. The `leaq` instruction puts the address of the format text into `rdi`, for the first argument.
- `ratio` arrives in `xmm0` and stays there. `vcmpunordsd` and `vblendvpd` give a NaN its fixed bit pattern before C reads it.
- `movb $0x1, %al` tells `printf` how many vector registers the call uses. A vector register, such as `xmm0`, holds floating point numbers. System V, the calling convention of Linux and macOS on this processor, requires this number for a variadic call.
- The `jmp` goes to `printf`. This is the tail call.

On linux-arm64 the same function moves `w0` to `w1`, loads the address of the format into `x0` and jumps to `printf`. The value of `ratio` is in `d0`. On macos-arm64 it stores `n` and `ratio` on the stack before the call. The stack is the memory for the local data of functions, and Apple's calling convention passes every variadic argument there.

A dev build does one thing more. It stores the argument on the stack and loads it again around the same call. It adds no check to a call of C.

In the source of the compiler: `src/antic/sema_export.c` checks the declaration, and `declare_function` in `src/antic/lower.c` gives the function its name. `declaration` in `src/antic/llvm_emit.c` writes the `declare` line, and `llvm_emit_call` in `src/antic/llvm_emit_call.c` writes the call. `src/antic/abi.c` decides for each target where the arguments go.

### What it costs

The cost is the same in a dev build and in a release build.

| What | Cost |
|---|---|
| A call of an `extern fn` | one `call`, or one `jmp` if it is the last thing the function does. No extra function in between |
| An argument that is a floating point number | one comparison and one selection, to give a NaN its fixed bits. Nothing for a constant, for a number read from memory, or for one made from an integer |
| A result that is a floating point number | the same, if the program stores it or passes it on |
| The size of a C type | see the table above: 1, 2, 4 or 8 bytes, which is also what `size_of` returns |
| Memory reserved on the heap | none |
| Calls into the runtime | none |
| Atomic operations and locks | none |
| Checks that the compiler adds | none, in both builds. You write the check of a `?*T` result yourself |
| Copies of code | none. One `declare` line for each function in each module |

There are two ways to declare C functions:

- Write `extern fn` by hand if you need a few functions of the C library, such as `strlen` or `qsort`. Nothing compares your declaration with the header.
- Use `anti bind` for a library with more than a few functions. It writes the declarations of a whole header. You also need it for an inline function, which can only be called through an extra C file called the shim. The section [anti bind](#anti-bind) explains this.

`text.from_c(p)` makes one call to `anti_rt_text_from_c` in the runtime. That function runs `strlen` to find the length. It copies no bytes, so the `str` you get refers to the memory of the C string itself.

### What to watch out for

If you know Java:

- C has no exceptions, and nothing checks the arguments of a call. If you pass a wrong pointer, the program crashes inside C.
- A `str` is not a C string. The `s.ptr` of a literal ends in a zero byte. The `s.ptr` of a part of a text does not, so C reads on into the rest of the text.

If you know C:

- `c.char` is `i8`, a signed byte, on every target. In C on Linux arm64, `char` is unsigned.
- An `int` in Anti has 64 bits. The `int` of C is `c.int`. You need `as` to convert one to the other.
- `c.long` has 4 bytes on Windows and 8 on the other systems. Convert it with `as` when you store one in an `int`.
- Your declaration is not checked against the header. If the type of a parameter is wrong, the program still links, and the value goes into the wrong register.

If you know C++:

- antic can link object files of C. It does not support C++ code that needs the C++ library. Code that uses `new`, exceptions or virtual functions needs it.
- There is no `extern "C"` block. You declare each function on its own line, or let `anti bind` write the lines from a header.
- You cannot pass a closure to C. Many C functions take a callback together with a `void *` for its data. Pass a named function and a pointer to the data.
- `extern fn puts(s: str)` is not allowed. A `str` consists of two values, a pointer and a length, but C expects one pointer.

## Letting C call your functions

### In short

Write `export` before a function if you want C to call it. C then finds the function under its plain name. Write `export` before a struct to put the struct into the header that the C program includes. Everything without `export` stays private to the library.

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

antic writes the header `postage.h` for the module `postage`. A C program includes it and calls the function.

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

The parcel weighs more than 2000 grams, so the postage is 750. It goes abroad, so the price is doubled to 1500.

The struct `Parcel` has the same fields at the same places in memory in both languages. C can therefore pass a `Parcel`, and Anti can read it. This does not work for a `str`, a slice, a tuple or an object of a class, because C has nothing that matches them. The compiler gives an error if you use one in the signature of an exported function. Pass a text as a pointer and a length, or as a C string.

You can export a function that is marked `may fail`. C then receives a pointer to the error. The pointer is null if nothing went wrong.

Cost: one call instruction. If the function returns a floating point number that it calculated, two more instructions are needed. A struct of up to 16 bytes is passed in registers. On windows-x86_64 this works differently, and a struct of more than 8 bytes is passed as a pointer to a copy. If your struct is larger, pass its address.

### Compared with Java, C and C++

A C compiler puts the first arguments in registers and the rest on the stack. The calling convention of the platform says exactly where. A C++ compiler also adds the types of the parameters to the name of a function, which is called name mangling. `extern "C"` turns that off. In Java, a program does not see how a native call passes its arguments.

### All the rules

`export` makes a part of your module visible to C. You can write it before `fn`, `struct`, `union`, `enum` and `const`. An exported item is also `pub`, so you do not write both. You cannot export a class, an interface, a generic or an `operator fn`.

| In Anti | In C |
|---|---|
| `export fn dot(a: Vec2, b: Vec2) -> c.int` | a function with the symbol `dot`, without the name of the module, and its declaration in the header |
| `export struct Vec2 { x: c.int, y: c.int }` | a `typedef struct Vec2` with the same fields |
| `export union Bits { whole: u32, parts: [4]u8 }` | a `typedef union Bits` |
| `export enum Color { Red, Green }` | an `enum Color` with the values `Color_Red` and `Color_Green`. A field or a parameter of this type gets the number type that stores the enum: `int32_t`, or `uint8_t` for an `enum Mode: u8` |
| `export const LIMIT: c.int = 8;` | a `#define`, or a `static const` for a `str` |

The symbol of a function without `export` is `module.name`. A C program cannot call it, because a name in C cannot contain a dot.

Some names cannot be exported, because they would clash with other names in C:

- Two modules of one program cannot export the same name.
- You cannot use a name that `<stdbool.h>`, `<stddef.h>` or `<stdint.h>` defines, such as `SIZE_MAX`. The header that antic writes includes these three files.
- You cannot use a name that antic defines for C itself. These are `anti_licenses`, `anti_main`, `anti_Error` and every name that starts with `anti_rt_`, `anti_lang_` or `anti_opt_`.
- An `export fn` cannot have a reserved word of C or C++ as its name, such as `double`. This covers C up to C23 and C++ up to C++20, so `typeof` and `requires` are included.
- A function in the body of an exported type is called `<Type>_<name>` in C. This whole name must follow the rule for an `export fn`. For example, the function `local` of a struct `thread` is not allowed, because `thread_local` is a reserved word of C.

A type, a field or a parameter may have a reserved word as its name. The header then adds a `_` at the end. It does the same for a type with the name `module`, because C++20 would read that word as the start of a module.

The parameters and the result of an `export fn` must have types that C can write. The same is true for the fields of an `export struct`.

| Allowed | Not allowed |
|---|---|
| the integers with a fixed size, `int`, `f32`, `f64`, `bool`, an `export enum` | `char` |
| the C types | `str` and every slice |
| a pointer to an allowed type, and `?*byte` for `void *` | an array by value as a parameter |
| an `export struct` or `export union`, by value or by pointer | a struct that is not exported |
| a function pointer with an allowed signature | a closure |
| an array with a fixed length as a field of a struct | a generic function |
| a `?T` of an allowed type. It is `struct anti_opt_int` for a `?int` and `struct anti_opt_5Point` for a `?Point` | a tuple |

If an `export fn` accepts a callback, the callback is one C function pointer and has no data of its own. Add a second parameter for that data, `context: ?*byte`. Your function passes it to every call of the callback.

To pass a text or a slice, use two parameters: a pointer and a length. Inside the function you make a slice of them with `[]T { ptr: p, len: n }`. If C passes a C string that ends in a zero byte, use `text.from_c`.

The next function receives a row of numbers from C. Its first line makes the slice `row`. The rest is ordinary Anti code.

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

In this example, `main` does what a C program would do. In C the call is `longest(track, 4)`. The second call passes no numbers, so the result is 0. The compiler cannot check that the count is right. If it is too large, the function reads past the end of the array, as it would in C.

An `export fn` can also be marked `may fail`. For C, the function then returns a pointer to the error, which is null when the call succeeded. The normal result needs another way out. C passes the address of a variable as the last parameter, and the function stores the result there. In the header it looks like this: `struct anti_Error *checked(int32_t n, int32_t * /* non-null */ out)`.

There are two ways to write a pointer parameter:

- `*T` means that C must never pass null. The header shows this with the comment `/* non-null */`.
- `?*T` means that C may pass null. Your function must check the pointer.

The next module contains an example of most of these rules. The rest of this section uses it.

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

`dot` and `width` receive structs by value. `parse` accepts two pointers that may be null, and checks both. `checked` can fail.

C does not know which fields an error has. The library therefore exports a function for everything that C needs to do with one. `error_message` returns the text of the error, which still belongs to the error. `end_error` deletes the error.

The compiler gives an error for each of the following mistakes.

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

### How the compiler implements it

An `export fn` is compiled like any other function. Only its name and its visibility for the linker are different. Every Anti function uses the calling convention of C, as [chapter 5]({{% relref "05-functions" %}}) explains. So a caller in C and a caller in Anti put the arguments in the same places.

These lines are from the LLVM IR of the module `geometry`.

```llvm excerpt=geometry target=linux-x86_64 mode=release
define dso_local noundef i32 @dot(i64 %p0.0, i64 %p1.0)
...
define dso_local noundef i32 @width(ptr nofree readonly byval([24 x i8]) align 8 captures(none) %p0)
...
define dso_local noundef ptr @checked(i32 noundef %p0, ptr nofree noundef nonnull writeonly captures(none) dereferenceable(4) %p1)
...
define internal noundef i32 @geometry.by_value(ptr
```

- `dot` has its plain name, and C can call it. The word `dso_local` says that the function is in this program or library itself. `by_value` is not exported. It is therefore `internal`, so no other object file can see it, and its name starts with the name of the module.
- A `Vec2` has 8 bytes. System V, the calling convention of Linux on x86-64, passes a struct of up to 16 bytes in registers. Each `Vec2` therefore arrives as one 64-bit number, an `i64`.
- A `Box` has 24 bytes, so it is passed in memory. `byval([24 x i8])` says that the caller has put a copy of it on the stack.
- `checked` returns a `ptr`, which is the pointer to the error. Its second parameter is the address where the function stores the `c.int` result.

The machine code of `dot` is the same as what a C compiler writes for such a function.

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

- `a` arrives in the register `rdi` and `b` in `rsi`. In both, `x` is in the lower half and `y` in the upper half.
- The two `shrq` instructions shift by 32 bits, which moves each `y` into the lower half. The two `imull` instructions multiply, and `addl` adds the two products.
- The result is in `eax` when the function returns. The function does not set up any memory on the stack, checks nothing and calls nothing.

On arm64 the two structs arrive in `x0` and `x1` in the same way. The calling convention of Microsoft also passes a struct of 8 bytes in one register. It passes a `Box` as a pointer to a copy.

C can also call a function that is not exported, if you give C its address. `sort4` passes the address of `by_value` to `qsort`, and `qsort` calls it whenever it compares two elements. This is the machine code of both functions:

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

- C passes the two pointers in `rdi` and `rsi`, the first two registers for integers. `by_value` reads them there. Anti and C use the same registers, so no extra function is needed between them.
- The two `testq` instructions check for null. They come from the two `else` parts in the source. If a pointer is null, the code jumps to `retq` and returns 0, which `xorl` has put into `eax`.
- `movl` and `subl` read the two numbers and calculate `*x - *y`. The result is in `eax`, where `qsort` expects it.
- `by_value` calls no other function, so it does not have to set up a frame pointer, the register that marks its part of the stack.
- `sort4` puts the address of `by_value` into `rcx`, the register of the fourth argument. It sets the count and the size to 4 and jumps to `qsort`.

The next C program uses the library that the section "Libraries for C" builds from the module `geometry`.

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

It prints the following. The program was built on macos-arm64 with the pinned clang, the version that Anti itself is built with, and linked with `libgeometry.a`.

```text
dot 26
checked(21): NULL, out 42
checked(-1): negative
sorted 1 2 3 4
```

`checked(21, &doubled)` succeeds, so it returns null and stores 42 in `doubled`. `checked(-1, &doubled)` fails. The C program prints the text of the error and then calls `end_error` to delete it.

In the source of the compiler: `src/antic/sema_export.c` and `src/antic/sema_declare.c` check the types of an exported signature. `llvm_emit_linkage` in `src/antic/llvm_emit_call.c` writes `dso_local` or `internal`, and `target_c_symbol` in `src/antic/target.c` writes the C name. `src/antic/abi.c` decides where the arguments go, and `src/antic/header.c` writes the declarations of the header.

### What it costs

| What | Cost |
|---|---|
| A call from C to an `export fn` | one `call` |
| Conversion of the arguments | none |
| A floating point number that the function returns | one comparison and one selection, as for an argument of an `extern fn`. Nothing for a constant, for a number read from memory, or for one made from an integer |
| `size_of(Vec2)`, `size_of(Box)` | 8 and 24 bytes, the same sizes as in C |
| Memory reserved on the heap | none |
| Calls into the runtime | none for the call itself |
| A `may fail` function that fails | two blocks on the heap, for the error and for its message, as [chapter 6]({{% relref "06-errors" %}}) explains |
| Checks of a dev build inside the function | none, because a library for C is always a release build |
| Atomic operations and locks | none |
| Copies of code | one function for each `export fn`. The compiler may also copy its code into Anti functions that call it, but it keeps the function itself for C |

How a struct is passed depends on its size and on the target:

- A struct of up to 16 bytes is passed in registers. For a larger one, the caller makes a copy in memory.
- On windows-x86_64, a struct of 1, 2, 4 or 8 bytes is passed in a register. For any other size, the caller passes a pointer to a copy.
- On arm64, a struct that consists of three or four `f64` fields and nothing else is passed in vector registers.

If your functions use large structs, pass them by pointer, such as `*Box`. This takes one register.

A `may fail` function has one extra pointer parameter, and the C program has to check the result. It reserves its two blocks on the heap only when it fails.

### What to watch out for

If you know Java:

- When an `export fn` fails, it returns the error as a pointer. There is no exception that ends the calling function. The C program must check the result of every call.
- The error is an object on the heap, and its text is a second block. The C program must give the error back to a function such as `end_error`. If it calls `free` on the error, the memory of the text is never freed.

If you know C:

- An `int` in the signature becomes `int64_t` in the header. Write `c.int` if you want the `int` of C.
- Anti does not check a `*T` parameter for null. If C passes null, the function reads or writes at address 0.
- A `bool` has one byte, the same as `bool` in `<stdbool.h>`.

If you know C++:

- The types of the parameters are not part of the name, so two exported functions cannot have the same name.
- A struct passed by value is copied as plain bytes. No C++ constructor or destructor runs for it.
- When a C++ compiler reads the header, the declarations are inside `extern "C"`. For a struct with a set alignment, meaning that its address must be a multiple of some number, the header uses `alignas`.

## anti bind

### In short

`anti bind` reads a C header and writes an Anti module with the `extern fn` lines, the structs and the constants. This saves you the work of writing them by hand. You run it once for a library, and you keep the module together with your source code.

The example uses a library with one function. Its header is `tide.h`:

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

The command writes the module `src/com/example/tide.anti`, which contains these lines:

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

Your program `src/com/example/tides.anti` imports the module like any other.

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

The module only declares the function. The code of the function is still in the C library. So you must also give antic the compiled library, here the file `tide.o` that a C compiler made. The first command compiles the module, and the second compiles the program and links it with `tide.o`.

```sh
antic -I src -c src/com/example/tide.anti
antic -I src src/com/example/tides.anti tide.o -o tides
./tides
```

```text
2.1 m at 15
```

`anti bind --clang` uses the C compiler clang. clang is not part of the Anti package, so it must be installed on your computer. If you need only a few functions, it is faster to write the `extern fn` lines by hand.

Cost: none. The module contains only declarations, and a call costs the same as any call of an `extern fn`.

### Compared with Java, C and C++

In Java, the tool `jextract` generates the code to call a C library, or you write JNI code by hand. A C++ program includes the C header as it is. Many other languages have a tool that reads the header with a library of clang and writes declarations in their own syntax.

### All the rules

`anti bind` writes a binding module. That is a file with Anti source code that declares everything a C header declares. You run the command once and commit the file with your other source files.

| Command | What it reads |
|---|---|
| `anti bind --clang <header>...` | one or more C headers. clang reads them in this order, and the result is one module |
| `anti bind <api.json>` | a description of the library in JSON, in the format that the parser of raylib writes |

| Option | What it does |
|---|---|
| `-o <dir>` | the directory for the files that the command writes |
| `--module <path>` | the module path of the binding. Without this option it is `anti.<name of the header>` |
| `--target <t>` | reads the header for that target. Without this option it is your own computer |
| `-I <dir>`, `-D <name>[=<value>]` | gives clang a directory to search for headers, or defines a macro |

With `--clang`, the command runs the first `clang` that it finds on your `PATH`. This clang must have the same major version as the clang that Anti was built with. If it does not, the message tells you which version you need.

The next table shows what becomes of each part of a header.

| In C | In Anti |
|---|---|
| a function | a `pub extern fn`, where every pointer is `?*T` |
| a variadic function | a `pub extern fn` with `...` |
| a `static inline` function | a `pub extern fn`, and a C function with the same name in the shim, which is explained below |
| a struct, a union | a `pub struct`, a `pub union` with the same fields |
| a bitfield of a struct | a bitfield with the same number of bits, such as `a: c.uint : 3` |
| an enum | a `pub enum` with the same values |
| a `#define` with a constant expression | a `pub const` with the type that the expression has in C |
| a `typedef` | the type that it stands for |
| a function pointer type | `?fn(...)` with the same signature |
| `const`, `volatile`, `restrict` | left out |
| `int64_t`, `uint8_t` and the other names of `<stdint.h>` | `i64`, `u8` and the matching types, whatever computer you run the command on |

The values of an enum without a name become constants, such as `pub const LOOSE: c.int = 3;`. A parameter that is an array becomes a `?*T`, because C passes it as a pointer.

Some things cannot be translated. `anti bind` leaves them out and prints a warning for each:

- a macro with parameters
- a macro without a value
- a macro whose text is not a constant expression
- a variable
- a function that uses a type that Anti does not have, such as `long double`

A C name can be a reserved word in Anti. A type, a field, a parameter or a value of an enum with such a name gets a `_` at the end, so `struct class` becomes `pub struct class_`. A function with such a name is left out with a warning, because the name of an `extern fn` must be its exact symbol. A macro with such a name is left out as well.

In C, a struct and a function can have the same name, such as `struct stat` and the function `stat`. Anti does not allow this, so the struct becomes `stat_`. If the header declares a name that is not a valid C identifier, such as `a$b`, `anti bind` stops with an error.

The next example uses this header.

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

The command writes two files into the directory `out`: `shapes.anti` and `shim_shapes.c`. `shapes.anti` contains the following code.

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

The C type `ShapeVisitor` is not in the module. The function type that it stands for is written directly in `shapes_visit`, where the header used the name. The comments of the header are not copied.

To read a header, `--clang` also needs the headers of the target system, called its sysroot. They are part of the Anti package. If you run `anti` from a build directory without a package, pass the option `--runtime` with the runtime archive.

The second file is the shim. It is needed for inline functions. A `static inline` function exists only in the header, and no library contains a symbol for it. A call from Anti would therefore not link. The shim defines an ordinary C function with the same name that calls the inline one. You compile `shim_shapes.c` together with the library:

```c
#define point_length_squared anti_inline_point_length_squared
#include "shapes.h"
#undef point_length_squared

float point_length_squared(Point a0)
{
    return anti_inline_point_length_squared(a0);
}
```

### How the compiler implements it

`anti bind` is part of the tool `anti` and not of the compiler. It runs clang twice with the same options. With `-E -dD`, clang prints the macros and the `#pragma pack` lines. With `-fsyntax-only -Xclang -ast-dump=json`, it prints the declarations as JSON. The options tell clang to use the target and the headers of its sysroot in the package. The result is therefore the same on every computer.

Both kinds of input, headers and JSON descriptions, are read into the same data structure. It contains the structs, enums, functions and constants. It stores the C types by name and does not store their sizes. One part of the program then writes the module and the shim from this data. A header and a JSON description of the same library therefore give the same binding.

The binding module is compiled like every other module. A call of a function in it is the call of an `extern fn`, as the first section describes:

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

- A `Point` consists of two `float` fields and has 8 bytes. On this target, System V passes such a struct in one vector register. antic writes this as `<2 x float>`, two numbers side by side.
- The call goes to the function `point_length_squared` in the shim. The code of the inline function stays in C and is reached with one call.
- Either field can be a NaN, so both must get the fixed bit pattern before C reads them. `fcmp uno` and `select` do this for both numbers at the same time. antic writes the check for each field separately, and `opt`, the LLVM tool that makes the code faster, combines the two.

In the source of the compiler: `src/anti/bind.c` contains the command. In the same directory, `bindclang.c` reads a header and `bindapi.c` reads a JSON description. `bindtype.c` parses a C type, `bindexpr.c` calculates the value of a constant, and `bindwrite.c` writes the module and the shim.

### What it costs

A binding contains only declarations. It adds no code to a program, neither in a dev build nor in a release build.

| What | Cost |
|---|---|
| A function in the binding | one `declare` line in each module that calls it, and one `call` for each call. A floating point argument costs the same as for any `extern fn` |
| An inline function in the binding | one more call, to the function in the shim, because its code is in C |
| A struct in the binding | the same layout as in C. `size_of` in Anti gives the same number as `sizeof` in C |
| A constant in the binding | a constant of the module. The compiler puts its value where you use it |
| Memory reserved on the heap, calls into the runtime, atomic operations, locks, checks | none |
| Running `anti bind` | two runs of clang. You do this during development, and it is not part of a build |

Which way to choose depends on what you have:

- `anti bind --clang` reads the header exactly as clang does, including `#if` blocks and typedefs.
- `anti bind <api.json>` reads a description that a project such as raylib publishes. It does not need clang.
- For a few functions, write the declarations by hand.

### What to watch out for

If you know Java:

- The binding is a source file and not a jar. You commit it. When a new version of the library has a different header, you run `anti bind` again.
- Every pointer that a function in the binding returns can be `none`. `anti bind` cannot know which C functions never return null.

If you know C:

- A macro with parameters is not in the binding. Write a function in the shim or in Anti to replace it.
- The shim is C code. If your project uses an inline function from the binding, compile `shim_<name>.c` with a C compiler and link the object file.
- `const char *` becomes `?*byte`. The binding does not say whether C keeps the pointer after the call.

If you know C++:

- `anti bind` reads C headers. It cannot read a C++ header with classes or templates.
- A struct member without a name, which C11 allows, becomes a field with the name `anon0`, and you get a warning.
- If the header has `#if` blocks for different platforms, write one binding for each target. You choose the target with `--target`.

## Frameworks of macOS

### In short

macOS offers many of its services as frameworks. A framework is a library of Apple that comes with the system, such as `CoreFoundation` for dates and `CoreAudio` for sound. With a `link framework` line, a module says which framework it needs. Every project that uses the module then links the framework, and you do not have to name it in a build file.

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

Put the line in the same module as the `extern fn` lines for that framework. Any program in the project can then call `clock.seconds()`. Build the program with `anti build`, `anti run` or `anti test`, because these commands read the line. If you run the compiler `antic` directly, it ignores the line.

The Anti package does not contain the frameworks of Apple. To build such a program, your Mac needs the Command Line Tools of Apple.

The line only has an effect when you build for macOS. You do not need it for the C library, which is linked on every system. You also cannot use it to name a library for Linux or Windows.

Cost: the line adds no code to your program. The framework is part of macOS and not of your program.

### Compared with Java, C and C++

When you build a C or C++ program, you name the libraries on the command line of the linker, such as `-lX11` or `-framework CoreAudio`. The source code does not say which libraries it needs. The only exception is `#pragma comment(lib)`, which one compiler supports. A Java program names a native library while it runs, with `System.loadLibrary`.

### All the rules

A `link framework` line names a framework from Apple's SDK, the files you need to build programs for macOS. The program is linked with that framework. You write the line at the top level of a module, outside any function. It belongs in the module that declares the functions of the framework, which is most often a binding.

```anti
link framework "CoreAudio";
```

| Line | What it does |
|---|---|
| `link framework "Name";` | links a macOS program with the framework `Name` from Apple's SDK. A build for another system ignores the line |

The linker needs Apple's SDK to find the framework, and the Anti package does not contain it. There are two ways to get it:

- On a Mac, it is part of the Command Line Tools.
- On another system, you first run `anti sdk export` on a Mac, which packs the needed files into a bundle. Then you unpack the bundle with `anti sdk import`. [Chapter 20]({{% relref "20-targets" %}}) describes this.

Without the SDK the program is not linked, and the message names the frameworks that it needs.

There is no such line for the other systems. A Windows program is linked with the import libraries in the package. A Linux program that uses `anti.raylib` is linked with the system libraries that raylib needs, and `antic` adds these itself.

`anti build` and `anti test` read the `link` lines of every module that the program uses. This includes modules that are already compiled to library files. If your program imports a binding, the frameworks of the binding are therefore linked without any work from you. When you run `antic` directly, pass each name with `--framework <name>`.

On Linux, one import changes how the whole program is linked: `anti.raylib`. The modules `anti.graphics` and `anti.audio` import it, so they have the same effect.

- Without it, a Linux program is static. Everything it needs is inside the executable: the C library musl, the code that reserves memory, and the runtime. It does not need any file of the system.
- With it, a Linux program is dynamic. It loads libraries of the system when it starts, and it uses the C library glibc, version 2.35. The reason is that the system libraries libX11 and libGL need the C library of the system.

The next module calls one function of the framework `CoreGraphics`.

```anti
//! name: display
link framework "CoreGraphics";

extern fn CGMainDisplayID() -> u32;

export fn main_display() -> u32
{
	return CGMainDisplayID();
}
```

The compiler gives an error for each of the following mistakes.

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

An empty name is not allowed either. The same goes for a name with a space or a path separator in it.

### How the compiler implements it

A `link` line produces no code. When you call a function of the framework, the compiler treats it as any call of an `extern fn`. This is the LLVM IR of `main_display`:

```llvm excerpt=display target=macos-arm64 mode=release
define dso_local noundef i32 @main_display()
b0:
  %v0 = tail call i32 @CGMainDisplayID()
...
declare noundef i32 @CGMainDisplayID()
```

- The call has no arguments and returns an `i32`, which is a `u32` in Anti. It is the number of the main display.
- The `declare` line says that the function exists somewhere else. The IR does not say in which library. The names from the `link` lines are stored in the library file of the module, next to the list of its imports.

These names are then passed to lld, the linker in the package:

- On macOS, lld gets the option `-framework Name` and reads the framework from the SDK.
- On Linux, for a program with `anti.raylib`, lld links against the files of glibc that are in the package. It writes a position independent executable, which is a program that the system can load at any address. The executable names the libraries that it needs: the system libraries of raylib, libm and libc. It also names the dynamic linker, the part of the system that loads these libraries. The runtime in this program was compiled with the headers of glibc 2.35.

The next table compares the two kinds of Linux program. Both programs are release builds for linux-x86_64. The first imports `anti.raylib`, and prints `no click` with `io.println` when `raylib.IsMouseButtonPressed(0)` is false. The second only prints `a line`.

| Program | Bytes | Libraries it needs | Dynamic linker |
|---|---:|---|---|
| with `anti.raylib` | 1,207,776 | `libGL.so.1`, `libX11.so.6`, `libc.so.6`, `libm.so.6` | `/lib64/ld-linux-x86-64.so.2` |
| without | 204,592 | none | none |

You can look this up for your own program. The LLVM tool `llvm-readobj` prints the libraries with the option `--needed-libs`. The dynamic linker is stored in the `PT_INTERP` header of the program.

In the source of the compiler: `parser.c` and `sema_declare.c` in `src/antic/` read and check the line. `src/anti/units.c` collects the names from all modules. `src/antic/driver_link.c` and `src/antic/linker.c` link the program in both ways.

### What it costs

| What | Cost |
|---|---|
| A `link` line | no code and no data in the program |
| A call of a function in the library | one `call`. The dynamic linker connects it to the library |
| A Linux program that uses `anti.raylib` | it is dynamic and needs glibc 2.35 or newer. The dynamic linker of the system runs first when it starts |
| A Linux program that does not | it is static and contains musl and the code that reserves memory. The one in the example has about 200,000 bytes |
| Memory reserved on the heap, calls into the runtime, atomic operations, locks, checks | the line adds none |

A dynamic Linux program runs only on a system with glibc 2.35 or newer, where the libraries it needs are installed. A static program runs on any Linux kernel for its processor.

### What to watch out for

If you know Java:

- The library is connected when the program is linked, and it is loaded when the program starts. If `libX11.so.6` is missing, the program stops before `main` runs.
- The line does not set a directory to search for the library. The dynamic linker of the system finds it.

If you know C:

- `antic main.anti` ignores a `link` line in `main.anti`. Use `anti build`, which passes the names to the linker, or write `--framework` yourself.
- One import of `anti.raylib`, `anti.graphics` or `anti.audio` anywhere in the program changes the C library of the whole program from musl to glibc.
- The package contains the X11 and OpenGL libraries for linking. There is no line for a module that links another shared library of a Linux system.

If you know C++:

- The line gives the name of a framework and no version. The version comes from Apple's SDK on the computer that links the program.
- On other systems, `link framework` is ignored without a message. You can therefore use one binding for every target.

## C code in your own project

### In short

Your project can contain its own C files. You list them in `anti.toml`, together with the C compiler that you want to use. `anti build` then compiles them and links them with your Anti code. This is useful if you already have a function in C and do not want to write it again.

To try it, make a directory with four files. The first is the manifest `anti.toml`, the file that describes the project.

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

The source file `c/soften.c` defines it.

```c
#include "soften.h"

void soften(unsigned char *row, int count)
{
    for (int i = 0; i + 1 < count; i++) {
        row[i] = (unsigned char)((row[i] + row[i + 1]) / 2);
    }
}
```

The program `src/com/example/photo.anti` declares the function once more, this time for Anti, and calls it.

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

`anti run` prints `20 40 70 90`. Each number is now the mean of itself and the next one, and the last number did not change.

If you change `soften.c` or `soften.h`, the next build compiles the C file again. If you change neither, the next build does not start the C compiler.

Anti does not include a C compiler. The compiler that you name in `anti.toml` must be installed on your computer. A project without `.c` files does not need one.

Cost: your C compiler runs once for each C file that changed. A call takes one call instruction, as for every C function.

### Compared with Java, C and C++

In a makefile or a CMake project, you list the C files, the compiler and its flags. The build tool also reads the dep files that the compiler writes. A dep file is a list of the headers that a source file includes. The table `[c]` does the same for an Anti project. In Java, the native part of a program needs a separate build.

### All the rules

| Name in `[c]` | Meaning |
|---|---|
| `sources` | the `.c` files. Files with another ending are not accepted |
| `compiler` | the path of the compiler, or a name that `anti` looks up through `PATH` |
| `flags` | the flags for the compiler, each as a separate string. No shell reads them, so `"-I c"` is one flag that contains a space. The manifest has no escape character, so write a flag that contains a double quote as `'-DNAME="x"'` |
| `objects` | object files and archives that another build has already compiled. You need no `compiler` for these |

All paths start at the directory of the project. The compiler also runs in that directory, with this command:

```text
<compiler> <flags> -MD -MF <dep file> -c <source> -o <object>
```

- `anti` adds no other flags. For a macOS target, it sets the environment variable `MACOSX_DEPLOYMENT_TARGET` to 11.0 for the compiler. That is the oldest macOS that an Anti program runs on. If you have set the variable yourself, your value is used. `-mmacosx-version-min` in `flags` has priority over both.
- Do not write `-MMD -MP`, as you might in a makefile. `anti` asks for the dep file itself, and does not accept a flag that changes it.
- Write `-g` if you want to see the lines of the C code in a debugger. Write `-O2` for fast code. For a shared library on a Linux target, write `-fPIC`.
- `anti build`, `anti run` and `anti test` link the C code of a project, in a dev build and in a release build. `--lib static` and `--lib shared` put it into the library.
- `anti check`, `anti doc` and `anti fmt` do not compile C code.
- `anti test` with `-I` tests files outside a project, so it uses no C code.

The `compiler` and `objects` in `[c]` are for the computer that you build on. For another target, add a table with the name of that target. Each entry in it replaces the same entry of `[c]`. If the table has no `flags`, the flags of `[c]` are used.

```toml
[c.linux-x86_64]
compiler = "x86_64-linux-musl-gcc"
```

On a Mac, one compiler can build for both processors of a Mac, but you need a flag to choose the other one. On a Mac with Apple silicon, this table builds for `macos-x86_64`. The oldest macOS that the code runs on stays 11.0.

```toml
[c.macos-x86_64]
compiler = "clang"
flags = ["-O2", "-Wall", "-arch", "x86_64"]
```

You can also write `--target=x86_64-apple-macos11`. Then you must include the version.

If `[c]` lists objects but a target needs none, write `objects = []` in the table of that target. A Linux program that does not use `anti.raylib` is linked with the C library musl. Its C code must therefore be compiled with the headers of musl.

Only the `[c]` table of the project that you build is used. If a dependency has a `[c]` table, the build stops with an error. In this way, a package that you download cannot start a program on your computer through `[c]`.

A library project with a `[c]` table cannot be built into library files, because these files cannot contain C code. You can build it with `--lib static` and `--lib shared`.

| Mistake | Message |
|---|---|
| there is no program `clnag` | ``anti: ./anti.toml: `compiler` of [c] names `clnag`, which is no program that runs`` |
| an error in the C file | the messages of the compiler, and then `anti: the C compiler failed on c/soften.c` |
| a flag `@flags.txt` | `` anti: ./anti.toml: the flag @flags.txt of [c] names a file of flags, and anti would not see a change of it. Write its flags in `flags` `` |
| a flag `-MMD` | ``anti: ./anti.toml: the flag `-MMD` of [c] changes the dep file, which anti asks for itself. Leave it out`` |
| an archive that was made with the `T` option of `ar` | ``anti: ./anti.toml: `lib/libblur.a` of [c] is a thin archive, which holds no object itself. Make it without the `T` of ar`` |
| an object file that does not exist | ``anti: ./anti.toml: cannot read `lib/blur.o`, an object of [c]`` |
| `--target linux-x86_64` without a table for it | ``anti: ./anti.toml: [c] has sources, so a build for linux-x86_64 needs a `compiler` in [c.linux-x86_64]`` |

### How the compiler implements it

The compiled object files are stored in `obj/c-files/` inside the build directory. Next to each one, the compiler writes a dep file with the name of every header that the source file read. For each of these files `anti` calculates a digest, a short code that changes when the content of the file changes. The next build compares the digests. It compiles the source file again if one of these has changed:

- the source file or one of its headers
- the flags
- the compiler
- `MACOSX_DEPLOYMENT_TARGET`

A new header can also change the result. Suppose your flags contain `-Iinc1` and `-Iinc2`, and `#include <f.h>` finds `inc2/f.h`. If you now add `inc1/f.h`, the compiler would find that file first. The build looks for such new files and compiles the source file again. It looks in the directories of `-I`, `-iquote`, `-isystem` and `-idirafter`, and in the directories of the files that contain an `#include`.

Some compilers write no dep file for some source files. The object file is still linked. A message tells you that the source file is compiled again at every build.

`anti` recognizes a changed compiler by its path and by the size, the time and the identity of its file. There is one case that it cannot see. On macOS, `/usr/bin/clang` starts the compiler of the Xcode that you have selected, but the file `/usr/bin/clang` stays the same. If you select another Xcode, remove `build/`.

The linker gets the C object files after those of Anti. If you compile with `-g`, the debug information of the C code also goes into the symbols archive of a release build. This archive is the separate file with debug information.

In the source of the tool: `src/anti/ccode.c`.

### What it costs

| What | Cost |
|---|---|
| Compiling | the compiler runs once for each source file that changed, one file after the other |
| A build with no changes | the digest of each source file and of each header, including the headers of the system. Each file is read once per build |
| A call | one `call`. The code of a C function is never copied into Anti code, because its object file already contains machine code |

### What to watch out for

If you know Java:

- Nothing checks the C code. The memory checks of `anti run` do not notice a wrong write inside a C function.
- The declaration in Anti repeats what the header says, and no tool compares the two. `anti bind --clang c/soften.h` can write the declaration for you.

If you know C:

- If you change an environment variable such as `CPATH`, nothing is compiled again. `MACOSX_DEPLOYMENT_TARGET` is the exception.
- There are more changes that the build does not notice. Remove `build/` after one of these:
  - A file that `__has_include` did not find now exists.
  - There is a new header in a directory that the compiler knows in another way, such as `-F`, `-fmodules` or its own configuration.
  - A file that is used by `-fprofile-use` or by `.incbin` has changed.
- The program starts at `main` in the Anti code, so no C file of the project can define `main`.

If you know C++:

- `sources` accepts only `.c` files. Build your C++ code with another tool and list the object files in `objects`. The C++ library is not linked.

## Libraries for C

### In short

`antic --lib` makes a library from a module with `export` lines. A C program can link the library, and antic writes the header for it as well. The example builds the module `postage` from the section "Letting C call your functions" on macos-arm64.

```sh
antic --lib static postage.anti
```

```text
cc main.c libpostage.a <package>/lib/macos-arm64/armv8.5/anti_rt_license_stub.o <package>/lib/macos-arm64/armv8.5/libanti_rt.a
```

antic writes the files `libpostage.a` and `postage.h`. It also prints the command that builds a C program with the library, which is the output above. The header contains the struct, the function and its comment:

```c
typedef struct Parcel {
    int32_t grams;
    bool abroad;
} Parcel;

/** The postage in cents. */
int32_t postage(Parcel p);
```

There are two kinds of library:

- `--lib static` makes a static library. Its code becomes part of the C program. The C program must also be linked with the runtime from the Anti package, as the printed command shows.
- `--lib shared` makes a shared library, which is loaded when the program starts. It is one file that contains everything, including the runtime. Choose it for a program that you do not build yourself, or for a language other than C.

The C program does not have to call a function to start Anti. The library starts by itself. A static library does this before the `main` of the C program, and a shared library when it is loaded.

A C programmer cannot see from the header who must free the memory that a function returns. Say it in the comment of each function.

Cost: `libpostage.a` has 1,568 bytes, and the C program also gets the parts of the runtime that it uses. `libpostage.dylib` has 50,544 bytes, including the runtime. A call costs the same as a call from one C function to another.

### Compared with Java, C and C++

A library in C consists of a header and either an archive of object files or a shared library. A library in C++ must offer `extern "C"` functions if C programs are to call it. A C program reaches a Java library through JNI, and needs a virtual machine in the same process.

### All the rules

`antic --lib static` and `antic --lib shared` compile a module and everything it imports into a library for C, and write its header. For a project, use `anti build --lib static` or `anti build --lib shared`. A project without a `main` function is a library project.

| Option | What it makes |
|---|---|
| `--lib static` | an archive: `lib<name>.a`, or `<name>.lib` on Windows |
| `--lib shared` | a shared library: `lib<name>.so`, `lib<name>.dylib`, or `<name>.dll` together with its import library |

Both options write the header `<name>.h` next to the library. Every build writes it again. It contains every `export` item of the module: the enums, the structs and unions, the constants, and a declaration of each function. It also declares every `pub fn` of an exported struct. A `///` comment of an exported item becomes a `/** */` comment above it.

The runtime is not in the same place for the two kinds, so the C program must link different files.

| Option | Where the runtime is | What the C program links |
|---|---|---|
| `--lib static` | outside the archive | the files that antic prints: the archive, the small object file `anti_rt_license_stub.o`, and `libanti_rt.a` of the package, with `-lpthread -lm`. The stub contains an empty licence text, which the runtime needs |
| `--lib shared` | inside the shared library. None of its symbols are visible from outside | the shared library |

For a static library, antic prints the link command after it has written the library. The command contains the path where `antic` wrote the library, and every other file that the C program needs. If the library contains a pattern, these files include the two archives of PCRE2. On macOS the command does not contain `-lpthread -lm`, because the system library `libSystem` includes both.

`anti build --lib static` prints the same kind of command. The library that it names is in `build/<target>/<mode>/`, such as `build/macos-arm64/dev/libgeometry.a`. The directory is called `dev` if you build without `--release`, but the library in it is still a release build. The tool also copies the library and its header to `dist/<target>/<mode>/`.

A C program can use two static libraries made with Anti. They then share one `libanti_rt.a`.

The library starts its runtime with a constructor. In this context, a constructor is a function that the system calls when it loads a program or a library. An entry in the file tells the system about it, in `.init_array` on Linux and in `__mod_init_func` on macOS. A static library is part of the C program, so its constructor runs when the program starts, before `main`. For this reason, no exported function has to check whether the runtime has started.

Memory works as between two C libraries. The Anti library uses the `malloc` of the process in which it runs. `libgeometry.so`, for example, imports `malloc` and `free` from outside. If an exported function returns memory from `alloc` or a text on the heap, the C program can therefore free it with `free`. An error is different, because its text is a second block of memory. Export a function such as `end_error` that deletes it. Write in the doc comment of each exported function who frees what. The comment is copied into the header.

Objects of a class cannot be passed to C. The only exception is an error, and C sees it as `struct anti_Error *` without knowing its fields. Use exported structs for the data that C needs. The header declares their public functions as `<Struct>_<fn>`.

The next commands build the module `geometry` from the section "Letting C call your functions" as both kinds of library, for linux-x86_64.

```sh
antic --target linux-x86_64 --lib static geometry.anti
antic --target linux-x86_64 --lib shared geometry.anti
```

The first command prints how to link the C program:

```text
cc main.c libgeometry.a <package>/lib/linux-x86_64/v3/anti_rt_license_stub.o <package>/lib/linux-x86_64/v3/libanti_rt.a -lpthread -lm
```

For a Windows target, antic prints only the names of the libraries, such as `geometry.lib` and the `anti_rt.lib` of the target. A C compiler for Windows has its own syntax for them.

| File | Bytes | Contents |
|---|---:|---|
| `libgeometry.a`, static | 23,624 | `geometry.o` and `geometry.package.o` |
| `libgeometry.so` | 53,112 | the module and the runtime in one file |

Both libraries have the same header:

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

This is only a part of the header. Before these lines, it also declares `struct anti_Error;` without its fields. It includes `<stdbool.h>`, `<stddef.h>` and `<stdint.h>`. An include guard makes sure that the header is read only once, and an `extern "C"` block makes it work in C++.

A library for C is always a release build. If you ask for a dev build, antic gives an error.

| Command | Message |
|---|---|
| `--lib shared --dev` | `antic: --lib shared builds in release mode, without --dev` |
| `--lib static --dev` | `antic: --lib static builds in release mode, without --dev` |

A library without exports is of no use to a C program. If the module exports nothing, `--lib static` therefore gives the warning `nothing-exported`: ``the module exports nothing, and `--lib static` writes a library for C``. A release build does not accept any warning, so no library is written. If you want the library all the same, write `allow(nothing-exported, "reason")` at the top of the file. `--lib shared` does not give this warning. It writes a library that contains none of your functions.

A shared library is a little different on each system:

- On Linux, the file is `libgeometry.so`. It contains no soname, the name under which a program would look for it.
- On macOS, every library has the install name `@rpath/libgeometry.dylib`. A program looks for it in the directories of its rpath, a list that you set when you link the program.
- On Windows, the linker lld-link runs with the option `/Brepro`. If you link the same files twice, you get exactly the same bytes. Two builds of `geometry.dll` and `geometry.lib` for windows-x86_64 are equal.

### How the compiler implements it

A library is compiled in the same way as a program: the module and everything it imports are compiled together. In a program, the compiler keeps the code that `main` needs. A library has no `main`, so the compiler keeps the exported functions and the code that they need.

These lines are from the LLVM IR of the library.

```llvm excerpt=geometry target=linux-x86_64 mode=release
define dso_local noundef i32 @dot(i64 %p0.0, i64 %p1.0)
...
define internal noundef i32 @geometry.by_value(ptr
...
define dso_local void @sort4(ptr noundef %p0)
b0:
  tail call void @qsort(ptr %p0, i64 4, i64 4, ptr nonnull @geometry.by_value)
```

- The exported functions `dot` and `sort4` have their C names. They are not marked `internal`, so C can call them.
- `by_value` is not exported, so it is `internal`. The library still contains it, because `sort4` passes its address to `qsort`. Its name is not visible outside the object file.

A static library is an archive, and `llvm-ar` from the package writes it. The archive has a second file in it, `geometry.package.o`. It contains the package header of the library, which describes the package. The command `anti license --from-archive` reads it.

A shared library is linked by lld, with the runtime inside. Only a few names are visible from outside. The table of these symbols in `libgeometry.so` defines nine names:

- the seven exported functions of the module: `dot`, `width`, `parse`, `checked`, `error_message`, `end_error` and `sort4`
- two pieces of data that antic adds: `anti_rt_backtrace_default`, which says whether stack traces are on by default, and `anti_licenses`, the licence notice

The other 45 symbols in the table are functions of the C library that `libgeometry.so` needs, such as `malloc`, `qsort` and `pthread_mutex_lock`. The file also has an `.init_array` section. Its entry starts the runtime when the library is loaded.

The next table shows which C type the header uses for each Anti type.

| Anti | In the header |
|---|---|
| `i8` to `u64`, and the C types that are the same types | `int8_t` to `uint64_t` |
| `int`, `u64`, `f64` | `int64_t`, `uint64_t`, `double` |
| `c.long`, `c.ulong`, `c.wchar` | `long`, `unsigned long`, `wchar_t` |
| `bool`, `f32` | `bool`, `float` |
| `?*T`, such as `?*byte` | `T *`, such as `uint8_t *` |
| `*T`, such as `*byte` | `T * /* non-null */`, such as `uint8_t * /* non-null */` |
| a `?T` that is not a pointer, such as `?int` | a struct with the value and a `bool has`, such as `struct anti_opt_int` |
| a function pointer `q: fn(int) -> int` | `int64_t (*q)(int64_t)` |
| an array field `a: [2]int` | `int64_t a[2]` |
| a bitfield `flag: u32 : 3` | `uint32_t flag : 3` |
| a `packed` struct, which has no unused bytes between its fields | `#pragma pack(push, 1)` before it and `#pragma pack(pop)` after it |
| `align(N)` of a struct or a union that is not packed | `ANTI_ALIGNAS(N)` on its first field. This is `_Alignas` in C and `alignas` in C++ |
| `align(N)` of a packed type | `ANTI_ALIGNED(N)` on the type. This is `__attribute__((aligned(n)))`, or `__declspec(align(n))` for the Microsoft compiler MSVC. No `#pragma pack` can make this alignment smaller |

In the source of the compiler: `src/antic/header.c` writes the header, and `src/antic/driver_library.c` writes the archive. `src/antic/linker.c` links a shared library. `src/antic/llvm_emit.c` writes the constructor of a library, which calls `anti_rt_init` in `src/rt/init.c`.

### What it costs

| What | Cost |
|---|---|
| A call from C | one `call`, as the section "Letting C call your functions" shows |
| The static library of the example | 23,624 bytes. The C program also links `libanti_rt.a` once |
| The shared library of the example | 53,112 bytes, including the runtime |
| Starting the runtime | for static libraries, once in each process, before `main`. For shared libraries, once for each library, when it is loaded |
| Checks | none. A library is always a release build, also when you run `anti build` without `--release` |

The sizes are for linux-x86_64.

Choose the kind of library by how it will be used:

- `--lib static` is for a C program that you link with one or more Anti libraries. The libraries share one runtime, and you name `libanti_rt.a` in the link command.
- `--lib shared` is for a library that is loaded by another language, or by programs that are built separately. Each shared library has its own runtime. This includes its own threads and its own hash seed, the random number that its hash tables use.

### What to watch out for

If you know Java:

- A library for C needs no virtual machine, and you call no function to start it. The process contains one runtime for each shared Anti library.
- When an exported function fails, it returns a pointer to an error. The C program must check it, but Anti cannot force it to.

If you know C:

- A `c.char` parameter is `int8_t` in the header, and a `*byte` is `uint8_t *`. To pass a `char *`, you need a cast.
- A static library starts its runtime before the `main` of your C program, from a constructor in its object file. The exported functions therefore spend no time on it.
- If something goes wrong that Anti cannot report as an error, it calls `abort()`, which ends the process. The first lines of the header say this too.

If you know C++:

- The header is written for C. It does not declare any Anti class.
- If one process uses two shared Anti libraries, it has two runtimes, two groups of threads and two hash seeds.
- A static library contains the symbols of all its functions, including those you did not export. The names of these contain a dot, so they cannot clash with names in C.
