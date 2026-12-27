---
title: "Performance"
description: "How to judge the cost of your code, how to find what is slow, tables with the cost of every feature, and the checks that a release build leaves out."
summary: "How to judge what your code costs and how to find the slow part of a program. Tables give the cost of every feature of the manual, with links to the sections. You also read how fast four programs are compared with C, and which checks of a dev build are missing in a release build."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 210
tags: [compilers, programming-languages]
keywords: [performance, benchmarks, checks, release build]
---

This chapter is about the cost of your code: how much memory it needs and how much work it does. You learn to judge the cost while you write, and to find the slow part of a program. You can also look up what each feature of the language costs.

The chapter gives the cost of a feature as numbers that you can count. These are the bytes of a value, how often memory is reserved on the heap, the calls into the runtime, the locks and the checks. Such a number is the same on every computer of one target. The time that something takes is different on every computer. The heap is the memory that a program reserves and frees while it runs. The runtime is the library that is part of every Anti program.

| You want to | Section |
|---|---|
| judge a line while you write it | [What makes a program slow](#what-makes-a-program-slow) |
| make a slow program faster | [Finding what is slow](#finding-what-is-slow) |
| look up one feature | [The cost of every feature](#the-cost-of-every-feature) |
| compare Anti with C, or measure the time of your own code | [Anti compared with C](#anti-compared-with-c) |
| know what a release build does not check | [Checks of a release build](#checks-of-a-release-build) |

Three rules are enough for most programs.

- You can see where a program reserves memory on the heap. It does so where you write `alloc`, or where you call a library function whose documentation says that it reserves memory. There are two exceptions. A `fail` with a text reserves memory for its error. A pattern literal reserves memory three times when the program starts. An assignment or a call by itself never reserves memory.
- A dev build contains checks that a release build does not have. So always measure the release build.
- The compiler makes one copy of a generic function for each set of types that you use it with. This makes the program larger, but faster.

## What makes a program slow

For each line, ask two questions. How much does it cost to run it once? And how often does it run? If a line runs once, its cost hardly matters. If the same line is inside two loops of a thousand turns each, it runs a million times.

The table shows the kinds of work that a line can do, from the cheapest to the most expensive.

| Kind of work | Where you see it | What it costs |
|---|---|---|
| Arithmetic and comparisons | `+`, `<`, `if` | one or a few instructions of the processor |
| Reading and writing memory | `a[i]`, `p.x`, `for x in items` | one read or write. Elements that are next to each other are cheaper to read than objects that are spread over the heap |
| Copying | an assignment of a struct, `text.copy` | depends on the number of bytes. An assignment never copies a list or an object of a class |
| A call | a function, or a function of an interface | the call and the return. It costs nothing when a release build puts the code of the function at the place of the call, which is called inlining |
| Reserving memory on the heap | `alloc`, `text.format`, a list that grows | one call to reserve the memory, and a second one to free it |
| A call of the operating system | reading a file, starting a thread, printing a line on a terminal | the processor has to switch to the operating system and back |

The next program builds the same text of a thousand digits in two ways. `whole` makes a new text in every turn of its loop. `pieces` adds each digit to one `text.Builder`.

```anti
//! name: digits
import anti.io;
import anti.text;

fn whole(n: int) -> str
{
	let all = text.copy("");
	for i in 0..n {
		let next = text.format(f"{all}{i % 10}");
		delete(all);
		all = next;
	}
	return all;
}

fn pieces(n: int) -> str
{
	let out = text.Builder { };
	for i in 0..n {
		out.add(f"{i % 10}");
	}
	return text.copy(out.text());
}

fn main() -> int
{
	let a = whole(1000);
	defer delete(a);
	let b = pieces(1000);
	defer delete(b);
	io.println(f"{a.len} digits, equal: {a == b}");
	return 0;
}
```

```text output
1000 digits, equal: true
```

Both functions return the same text, but `whole` reserves far more memory. These numbers are from a release build on macos-arm64.

| Function | How often it reserves memory | Bytes in total |
|---|---:|---:|
| `whole(1000)` | 1,006 | 676,801 |
| `pieces(1000)` | 7 | 3,017 |

`whole` copies the whole text in every turn. If you double the number of digits, it needs about four times as many bytes.

`pieces` uses a buffer, which is a piece of memory with some space left at the end. When the buffer is full, it is replaced by one that is twice as large. If you double the number of digits, `pieces` needs about twice as many bytes and reserves memory only one more time. A difference like this matters more than any detail in one line.

First write the code that is easiest to read. Choose the right collection, and avoid work that grows faster than your data. Change other things only when a measurement shows you which line is slow.

## Finding what is slow

If you guess which part of a program is slow, you are often wrong. So measure it. Follow these steps.

1. Build the program with `anti build --release`. A dev build spends time on checks that the release build does not have.
2. Run it with real data, and with so much data that you notice the wait.
3. Read the clock before and after each large part, as the program below does. Look at the part that takes the most time.
4. Search in that part for the causes in the table below. Or divide the part in two and measure both halves.
5. Change one thing and measure again. Keep the change if the time is better, and otherwise undo it.

```anti
//! name: parts
import anti.collection.{List, Set};
import anti.io;
import anti.time;

fn report(timed: bool, what: str, start: int)
{
	if !timed {
		return;
	}
	let span = time.Duration.between(start, time.now());
	io.eprintln(f"{what:<8}{span.as_seconds() * 1000.0:>10.3} ms");
}

fn main(args: []str) -> int
{
	let timed = args.len > 1;
	let start = time.now();
	let numbers = List<int> { };
	for i in 0..20000 {
		numbers.push(i * 7919 % 10007);
	}
	report(timed, "make", start);

	start = time.now();
	let seen = Set<int> { };
	for n in numbers {
		seen.add(n);
	}
	report(timed, "count", start);

	start = time.now();
	collection.sort(numbers.items());
	report(timed, "sort", start);

	io.println(f"{seen.len()} different, largest {numbers[numbers.len() - 1]}");
	return 0;
}
```

```text output
10007 different, largest 10006
```

If you start the program without arguments, it only prints its result. If you start it as `parts times`, or with any other argument, it also prints the time of the three parts. These lines go to the standard error, so they do not mix with the result. `time.now()` returns the time in nanoseconds, and that number never goes backwards.

The operating system also has tools that look at a running program from the outside. On macOS this is `sample` and on Linux it is `perf`. The tool stops the program many times and counts in which function it was. A release program for macOS or Linux still contains the names of its functions, so the report shows them. If the compiler inlined a function, it has no line of its own in the report. Its time is added to the function that called it.

Look for these causes first.

| What you find in a loop | What it costs | What to write instead |
|---|---|---|
| `text.format` that adds something to a text | the whole text is copied in every turn | a [`text.Builder`]({{% relref "03-values#text-and-bytes" %}}) |
| `io.println` for thousands of lines | one call of the C library for each line of up to 256 bytes, and more calls for a longer line. On a terminal, each of them is also a call of the operating system | collect the lines in a `text.Builder` and print it once |
| a loop over a `List` to find an element | one comparison for each element | a [`Map` or a `Set`]({{% relref "16-collections" %}}). There, a search does not take longer when the collection grows |
| `remove(0)` on a `List` | all other elements move one place | `pop()` at the end, or an index that you increase |
| a new `List` or `Builder` in every turn | memory is reserved again in every turn | make one before the loop and call `clear()` in each turn. `clear()` keeps the memory |
| the same pattern search twice, or `group(1)` twice | the text is searched each time | store the result in a variable |
| `alloc` of a small object that you delete in the same turn | memory is reserved and freed in each turn | declare the object with `let`. It is then stored on the stack, the memory that a function has for its local variables |

Sometimes one part is slow although it does no unnecessary work. Then you can divide the work over more processor cores with [`thread.parallel`]({{% relref "13-threads#workers" %}}).

## The cost of every feature

Use these tables to look up a feature. The link in the first column leads to the section that explains the numbers. You do not have to read the tables from top to bottom.

The numbers are for a release build, unless a cell says "dev". A 0 means that the feature itself adds nothing. The code that you write inside a function or a block still has its own cost.

There is one table for each subject. If a table has no column for a kind of cost, the features in it do not have that cost. The sentence before the table says so.

These words occur often in the tables.

- Reserving memory: the column counts how often the program asks for memory on the heap. A block is the memory that it gets for one such request.
- Atomic operation: a change of a number in memory that other threads can never see half done.
- Lock: something that makes sure that only one thread at a time uses certain data. A thread that wants the lock waits until it is free.
- Table pointer: the first 8 bytes of an object of a class. They contain the address of the table with the functions of the class.
- Table check: a check that the table pointer is not zero. It is zero, for example, when C code has cleared the object.
- Teardown: the work that is done when an object is destroyed.
- Descriptor: read-only data in the program that describes a type.
- Table of handles: a list in the runtime. It contains the files, windows and sounds that the program has open.
- "dev" and "release": the cell is only about that kind of build. "All builds" means that the check is always there, and that no option removes it.

The names that start with `anti_rt_` are functions of the runtime.

The first table contains the features that do no work while the program runs. They reserve no memory, call nothing in the runtime, use no lock and check nothing.

| Feature | What it adds to the program |
|---|---|
| [Source text]({{% relref "02-how-antic-works#source-text" %}}) | 0. The library file contains the text of `///` and `//!`, unless you use `--strip-docs` |
| [Type inference]({{% relref "03-values#type-inference" %}}) | the same as when you write the type |
| [if and while]({{% relref "04-flow#if-and-while" %}}) | 0 |
| [Defaults]({{% relref "05-functions#defaults" %}}) | 0 |
| [never]({{% relref "05-functions#never-functions-that-do-not-return" %}}) | 0 |
| [Constraints]({{% relref "10-generics#constraints" %}}) | 0 |
| [Warnings, and how to silence them]({{% relref "06-errors#warnings-and-how-to-silence-them" %}}) | 0. An `allow` adds no code and no data. The compiler does the work: a release build is refused if there is a warning, and every build is refused if a safety check fails |
| [Pointers that may be none]({{% relref "07-optionals#pointers-that-may-be-none" %}}) | a `*T` is 8 bytes and a `?*T` is 8 bytes. The only tests are the ones that you write yourself |
| [Pointers to something that no longer exists]({{% relref "11-ownership#pointers-to-something-that-no-longer-exists" %}}) | 0. The compiler checks this with `escaping-local`, in every build |
| [Visibility across modules]({{% relref "18-the-tool#visibility-across-modules" %}}) | 0. Only the compiler checks this. A function with `self` in a class needs one table entry of 8 bytes, whether it is public or not |
| [link]({{% relref "17-c-interop#frameworks-of-macos" %}}) | a `link` line adds no code and no data. A static Linux program contains musl and the code that reserves memory |
| [-g and debugging]({{% relref "20-targets#-g-and-debugging" %}}) | the debug information in the file. No instruction changes |

The next table is about values. Only text and patterns reserve memory. None of these features uses an atomic operation or a lock, and none of them makes extra copies of code.

| Feature | Size in bytes | How often memory is reserved | Calls into the runtime | Checks while the program runs |
|---|---|---|---|---|
| [Types and literals]({{% relref "03-values#types-and-literals" %}}) | `bool` 1, `i16` 2, `i32` 4, `int` 8, `char` 4, a pointer 8 | 0 | 0 | dev: whether the value fits when `as` converts to a smaller type, and the sign when `as` converts between a signed and an unsigned type |
| [Variables and constants]({{% relref "03-values#variables-and-constants" %}}) | a local variable: one place on the stack in dev, a register of the processor in release. A constant that is one number: 0 | 0 | 0 | none |
| [Operators]({{% relref "03-values#operators" %}}) | 0 | 0 | 0, except for `==` and `<` on a `str` | none |
| [Integers]({{% relref "03-values#integers" %}}) | 1 to 8 | 0 | `anti_rt_check_failed`, only when a check fails | dev: overflow, division by zero, the count of a shift and conversions. [Checks of a release build](#checks-of-a-release-build) lists each of them. Release: none |
| [Floats]({{% relref "03-values#floats" %}}) | `f32` 4, `f64` 8 | 0 | `anti_rt_float_check_failed`, only when a check fails | dev: whether a float fits when it is converted to an integer. All builds: one comparison and one selection for a calculated float that is stored through a pointer or passed to C. They give every NaN the same bits |
| [Text and bytes]({{% relref "03-values#text-and-bytes" %}}) | a `str` 16, a `char` 4 | `text.format` of an `f"..."`: once, at least 32 bytes. `text.copy`, `join`, `lower`, `upper` and `split`: once | `anti_rt_same_bytes` for each `==`, and one call for each part of an `f"..."` | dev: the index of `s[i]` |
| [Pattern literals]({{% relref "03-values#pattern-literals" %}}) | `Regex` 16, `Match` 80, `?Match` 88. A program with a pattern also contains the library PCRE2 | when the program starts: three times for each literal, until the program ends. For each search: twice, and the search frees it again. `split`: once, and your program frees that | one for each search, and one for each step of `find_all` and `split` | none in any build |
| [Tuples]({{% relref "03-values#tuples" %}}) | the same as a C struct with these elements, including the unused bytes between them | 0 | 0 | none |
| [Optional values]({{% relref "07-optionals#optional-values" %}}) | the size of `T` plus one byte, rounded up to the alignment of `T`. Alignment means that the address must be a multiple of a certain number. A `?T` of a pointer or a function: 8. A `?*I` of an interface: 16 | 0 | 0 | none |
| [Reading an optional]({{% relref "07-optionals#reading-an-optional" %}}) | `if let` copies the whole `?T` once. `let ... else` copies the `?T` and its value | 0 | 0 | none |

The next table is about loops, blocks and functions. None of these features reserves memory or uses a lock.

| Feature | Size in bytes | Calls into the runtime | Checks while the program runs | Copies of the code |
|---|---|---|---|---|
| [for: counting and going through a collection]({{% relref "04-flow#for-counting-and-going-through-a-collection" %}}) | the iterator on the stack, 40 for a `List<int>`. The iterator remembers where the loop is | 0 | dev: whether the collection changed during the loop | none |
| [switch]({{% relref "04-flow#switch" %}}) | 0 | 0. A `switch` on a `str` with n values makes up to n calls of `anti_rt_same_bytes` | none | none |
| [break and continue]({{% relref "04-flow#break-and-continue" %}}) | 0 | 0 | none | one copy of each deferred statement for each place where the block is left |
| [defer]({{% relref "04-flow#defer" %}}) | 0 on the stack | 0 | none | one copy of a `defer` for each place where its block is left |
| [When a function needs a return]({{% relref "04-flow#when-a-function-needs-a-return" %}}) | 0 | 0 | none of their own. `n as Dir` keeps its check in dev | none. If the compiler proves that code can never run, it leaves the code out |
| [Declaration and parameters]({{% relref "05-functions#declaration-and-parameters" %}}) | a struct of up to 16 bytes is passed in two registers. A larger one is passed as a copy | 0 | none | none |
| [How arguments are passed]({{% relref "05-functions#how-arguments-are-passed" %}}) | one extra pointer argument for a function that can fail | 0 | none | none |
| [Inlining]({{% relref "05-functions#inlining" %}}) | 0 | with full LTO, the linker lld can inline a call of the runtime. LTO is the step in which the whole program is optimized together | none | one copy of an inlined function for each call |
| [Anonymous functions and closures]({{% relref "05-functions#anonymous-functions-and-closures" %}}) | on the stack: 16, and 8 for each variable from outside that it uses | 0 | none | none |
| [Storing a function in a variable]({{% relref "05-functions#storing-a-function-in-a-variable" %}}) | 8 in a field, a local variable or a result, 16 as a parameter | 0 | none | none |

The next table is about errors. A call that does not fail reserves no memory for them. None of these features uses a lock.

| Feature | Size in bytes | How often memory is reserved | Calls into the runtime | Checks or copies of the code |
|---|---|---|---|---|
| [Failing functions]({{% relref "06-errors#failing-functions" %}}) | an error: 112 on the heap, and its message | 0 for a call that does not fail. Twice for each new error, with `malloc` | for each new error `anti_rt_backtrace_on`, and `anti_rt_delete` when the error has been handled | none |
| [Handling an error with try and catch]({{% relref "06-errors#handling-an-error-with-try-and-catch" %}}) | 0 | 0 | `anti_rt_delete` when a handler runs | for each `try`, one copy of the `defer` statements of the blocks that it leaves |
| [Finding where an error came from]({{% relref "06-errors#finding-where-an-error-came-from" %}}) | in the error, 64 for the place of the `fail` and 8 for the stack trace. 64 of read-only data for each `fail` | twice for each stack trace: 40 bytes, and 48 bytes for each function in the trace. The first trace that contains a function of a certain executable or shared library reserves a few more. Only in dev, and in release with `--anti.backtrace` | `anti_rt_trace_walk`, and `anti_rt_trace_frame` for each function in the trace | none |
| [assert and the checks of a dev build]({{% relref "06-errors#assert-and-the-checks-of-a-dev-build" %}}) | one text in the read-only data for each assertion and each check, in a build that contains them | 0 | one call that does not return, only when a check fails | dev: all checks. Release: none |

The next table is about structs, enums and classes. Only `alloc` reserves memory for them. None of these features uses an atomic operation or a lock, and none of them makes extra copies of code.

| Feature | Size in bytes | How often memory is reserved | Calls into the runtime | Checks while the program runs |
|---|---|---|---|---|
| [Structs]({{% relref "08-structs-enums#structs" %}}) | the fields and the same unused bytes as in C, and nothing else. If something refers to it, also read-only data: a descriptor of 80, and 48 for each field | 0 | 0. The default `==` and the default hash make one call for each `str` field | none of its own |
| [Controlling the layout with packed and align]({{% relref "08-structs-enums#controlling-the-layout-with-packed-and-align" %}}) | `Tight` 14, where `Loose` is 24. 64 for 8 bytes of fields with `align(64)` | 0 | 0 | none |
| [Unions and bitfields]({{% relref "08-structs-enums#unions-and-bitfields" %}}) | a union: the size of its largest field. Bitfields: the bits, in units of the types of the fields. Writing a bitfield is not atomic | 0 | 0 | dev: one comparison each time you write a value that is not a constant. Release: none, and bits that do not fit are cut off |
| [Enums]({{% relref "08-structs-enums#enums" %}}) | the size of the integer type that it uses: 1, 2, 4 or 8 | 0 | 0, unless a check fails | dev: whether the enum has a value for the number, when you convert with `as` |
| [Classes and the object in memory]({{% relref "09-classes#classes-and-the-object-in-memory" %}}) | 8 for the table pointer, then the fields. For each class, a table with 8 per entry, and a descriptor | 0 for an object in a variable. Once for each `alloc T { }`, with `malloc` | `anti_rt_delete` for each `delete` | all builds: the table check before a teardown. Dev: also before `as?` and before a call through the table |
| [construct and destruct]({{% relref "09-classes#construct-and-destruct" %}}) | 0 | once for each `alloc T(args)`, with `malloc`. One `free` for each `delete` | `anti_rt_delete`, and one more for each `own` pointer field | all builds: the table check before each teardown. This includes objects in local variables and in fields |
| [Fields and methods]({{% relref "09-classes#fields-and-methods" %}}) | 8 for each function with `self`, in the table of the class and of every class that extends it | 0 | 0 | dev: the table check before a call through the table |
| [Interfaces]({{% relref "09-classes#interfaces" %}}) | for each type and interface, a table of 16 and 8 for each function, and 8 in the table of a class. A pointer to an interface is 16 | 0 | 0 | dev: the table check when a pointer to a class is converted to a pointer to an interface |
| [Operators]({{% relref "09-classes#operators" %}}) | 0 | 0 | 0 | those of the arithmetic inside the function |
| [Asking an object for its class]({{% relref "09-classes#asking-an-object-for-its-class" %}}) | read-only for each class: a descriptor of 80, the name, and 8 for the class itself and each class that it extends. 0 for each object | 0 | 0 | none |

The next table is about generics. A generic function or class has the costs of the code that you write inside it. Generics themselves add no memory on the heap, no calls into the runtime, no locks and no checks. Their cost is the size of the program, because the compiler makes copies.

| Feature | Size in bytes | Copies of the code |
|---|---|---|
| [Generic functions and classes]({{% relref "10-generics#generic-functions-and-classes" %}}) | depends on the type arguments: `Pair<u8, bool>` 2, `Pair<int, str>` 24 | one function for each different set of type arguments that the program uses |
| [Classes as type arguments]({{% relref "10-generics#classes-as-type-arguments" %}}) | the table pointer and the fields of the object inside. Memory is only reserved by an `alloc` that you write yourself | the same as for every other type argument |
| [How many copies the compiler makes]({{% relref "10-generics#how-many-copies-the-compiler-makes" %}}) | for each copy of a class: one table, one descriptor, and 48 for each type argument | one for each set of type arguments. A release build joins copies that are identical. The example has 15 functions in dev and 3 in release |
| [Generics with other features]({{% relref "10-generics#generics-with-other-features" %}}) | one entry in the table for each function with `self`, in each copy of a class | one copy for each set of type arguments that is used |
| [Generics in libraries]({{% relref "10-generics#generics-in-libraries" %}}) | the library file contains the code of its generics in the form of a tree. `shelf.antl` is 2,672 bytes | dev: one copy for each module that uses it, of which the linker keeps one. Release: one for the program |

The next table is about memory, and about who frees it. None of these features uses an atomic operation or a lock. Only teardown makes copies of code.

| Feature | Size in bytes | How often memory is reserved or freed | Calls into the runtime | Checks while the program runs |
|---|---|---|---|---|
| [own]({{% relref "11-ownership#own-objects-that-belong-to-another-object" %}}) | the word `own` adds 0. An `own` pointer field is 8, an `own` slice field is 16 | reserved: 0 | for each teardown, one `anti_rt_delete` or none, with one `free` | all builds: the table check in `anti_rt_delete` |
| [What is copied and what is not]({{% relref "11-ownership#what-is-copied-and-what-is-not" %}}) | copying a value copies all its bytes. An object of a class is never copied | 0 | 0 | none |
| [alloc and delete]({{% relref "11-ownership#alloc-and-delete" %}}) | 0 in addition to the value | one `malloc` for each `alloc T { }`. One `malloc` or `calloc` for each `alloc [n]T`. One `free` for each `delete` | `anti_rt_delete` for each object, `anti_rt_delete_interface` for each pointer to an interface, `anti_rt_delete_text` for each `str` or `[]byte`, `anti_rt_alloc_aligned` for each `alloc [n]T` | all builds: the table check when you `delete` an object. Dev: the count in `alloc [n]T` |
| [Teardown: what happens when an object is destroyed]({{% relref "11-ownership#teardown-what-happens-when-an-object-is-destroyed" %}}) | an object contains no extra data for its teardown. For each local variable that owns something, there is one copy of its teardown at each place where the block is left | 0 | `anti_rt_delete` for each `delete` | all builds: the table check |
| [Passing pointers to a function]({{% relref "11-ownership#passing-pointers-to-a-function" %}}) | a parameter that is a value: one copy of the value. A pointer: one register | 0 | 0 for the call | none |
| [Pointers]({{% relref "12-memory#pointers" %}}) | 8 | one `malloc` or `calloc` for each `alloc`, one `free` for each `delete`. The memory comes from the C library. On Linux with musl it comes from mimalloc | `anti_rt_alloc_aligned` for each `alloc [n]T`, and for each `alloc T { }` of a type whose `align(N)` is more than 16 | dev: the count in `alloc [n]T`. `*p` is not checked in any build |
| [Slices and views]({{% relref "12-memory#slices-and-views" %}}) | a `[]T` 16, a `[N]T` `N` times the size of `T` | 0 | 0 | dev: two comparisons for each part `a[lo..hi]`. The next row counts the same two |
| [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | in a build with these checks, the text of each check. In the example this is 36 bytes | 0 | only when a check fails | dev: one comparison and one branch for each `s[i]` and `a[i]`, and two for each `s[lo..hi]`. Release: none |
| [`mem.Arena`]({{% relref "12-memory#memarena" %}}) | the unused bytes at the end of each block | one block of 4096 bytes for many texts, or a larger block for a larger text | one `anti_rt_text_slice` for each copy, and one `anti_rt_alloc_aligned` for each block | none of its own |
| [--memory-checks]({{% relref "12-memory#--memory-checks" %}}) | 0 in the values | `alloc` and `delete` use the runtime of AddressSanitizer, a tool that finds mistakes with memory | `__asan_loadN` or `__asan_storeN` before every read, write and copy through a pointer, and `anti_rt_check_free` for each `delete` | in `anti run` and `anti test` in dev mode, and in every build with this option. If you use it with `antic` but without `--dev`, the program is linked without LTO, unless you also give `--lto` |

The next table is about threads. It has a column for locks, because a thread may have to wait for a lock. All sizes are in bytes.

| Feature | Size and memory | Calls into the runtime | Atomic operations and locks | Checks while the program runs | Copies of the code |
|---|---|---|---|---|---|
| [Workers]({{% relref "13-threads#workers" %}}) | a `Job<R>`: 16. `parallel` reserves memory once, for the results. `start` and `join`: twice | one for each `parallel`, `start` and `join` | `parallel`: at most two locks for each chunk. A chunk is the part of the data that one thread handles at a time. For each job, two in `start`, two in `join` and two in the thread that runs it | dev: the size of a chunk | one for each combination of the type of the elements and the type of the result |
| [Atomics]({{% relref "13-threads#atomics" %}}) | an `Atomic<T>`: 16. No memory on the heap | 0 | one instruction for each operation. On arm64 with the level `armv8.0`, a loop. No lock | none | one copy for each integer type |
| [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) | a `Locked<T>`: 16 and the value, and no memory on the heap. A `Channel<T>` reserves memory three times | two for each `with`, one for each `send` and `recv` | one lock for each call | all builds: a `send` after `close`. Dev: whether a thread takes a lock that it already has, and the order of two locks | one copy for each type |
| [Finding mistakes between threads]({{% relref "13-threads#finding-mistakes-between-threads" %}}) | dev: a record of the locks. Its block is reserved when a thread first has two locks at once, and doubles when it is half full. Release: 0 | dev: one for each `with` | dev: one lock for each `with` in a thread that already has another lock | dev: the order of two locks. Release: none | none |

The next table is about collections. A collection reserves memory when it grows, and not for each element. No collection uses a lock.

| Feature | Size in bytes | How often memory is reserved | Calls into the runtime | Checks while the program runs | Copies of the code |
|---|---|---|---|---|---|
| [List]({{% relref "16-collections#list" %}}) | 104, and `size_of(T)` for each element that it has space for | 0 when it is empty. Once each time it grows. It starts with space for 8 and doubles | `anti_rt_alloc_aligned` each time it grows | dev: the index of `l[i]`, `set`, `insert` and `remove`, and the overflow checks inside | one copy for each type of element. In dev, these are 28 functions for `List<int>` and its iterators. Release keeps only functions that the program uses and that are not inlined |
| [Map]({{% relref "16-collections#map" %}}) | 144. For each entry that it has space for, 56 in a `Map<int, int>` | 0 when it is empty. Three times each time it grows. None for a single entry | `anti_rt_alloc_aligned` three times when it grows. `anti_rt_hash_seed` when it first gets memory, with one atomic read. `anti_rt_hash_bytes` for each hash of a `str` key | dev: those of the arithmetic inside | one copy for each combination of `K` and `V` |
| [Set]({{% relref "16-collections#set" %}}) | 144, and for each element the same bytes as a map | three times each time it grows | the same as a map, with the one atomic read | none of its own | one copy for each type of element |
| [Going through a collection]({{% relref "16-collections#going-through-a-collection" %}}) | 40 on the stack for the iterator of a list. Every collection contains 72 to record its changes | 0 | 0 | dev: whether the collection changed, one comparison for each turn | none |
| [Hashing and its seed]({{% relref "16-collections#hashing-and-its-seed" %}}) | the seed: 8 for the program. The seed is a random number that is part of every hash | 0 | `anti_rt_hash_bytes` for each hash of a `str`. `anti_rt_hash_seed` when a map or a set first gets memory, with one atomic read | none | none |
| [Order and equality]({{% relref "16-collections#order-and-equality" %}}) | 0 | 0, also for `sort` | 0. If a type defines `==` and `<` itself, these are calls of its functions `eq` and `lt` | none | none |

For the cost of a single operation, such as `push` or a search, read [The cost of each operation]({{% relref "16-collections#the-cost-of-each-operation" %}}). It has one row for each collection, with its layout and how it grows.

The next table is about files, the system and the larger libraries. Most of them make one call into the runtime for each thing that you ask.

| Feature | Size in bytes | How often memory is reserved | Calls into the runtime, and locks | Checks while the program runs |
|---|---|---|---|---|
| [Files]({{% relref "14-files-time-system#files" %}}) | a `File`: 16 | `open`: three times, and one of these blocks is freed before `open` returns. The first `open` also makes the table of handles. The first `read` or `write` of a file: the buffer of the C library. `read_file`: the same, and the result. `list`: a slice, and one block for each name | one for each call. Each call on a `File` takes the lock of the table of handles once | all builds: a call on a closed file |
| [Time and random numbers]({{% relref "14-files-time-system#time-and-random-numbers" %}}) | a `Duration` 8, a `Random` 40 | 0 | `now`, `wall` and `sleep`: one. No lock | none |
| [The environment and the user's directories]({{% relref "14-files-time-system#the-environment-and-the-users-directories" %}}) | 0 | `os.env`: a copy of the name, which is freed immediately. A directory: one text, which your program deletes | one for each `os.args` and `os.program_dir`. `os.env`: one `anti_rt_delete_text`, and one `anti_rt_text_from_c` if the variable is set. No lock | none |
| [The command line]({{% relref "14-files-time-system#the-command-line" %}}) | a `Parser` 120 | twice, with space for 8 options and 8 arguments. They double when they are full | none, except those for its memory. No lock | all builds: the words of the command line |
| [The options of the runtime]({{% relref "15-runtime-options#the-options-of-the-runtime" %}}) | the names and the messages of the three options, in every program | 0 | 0 | when the program starts: every argument |
| [JSON]({{% relref "24-json" %}}), `json.write` and `json.read` | read-only for each type that they use: a description, called a shape, of 168, 48 for each field, and the names. 0 for each object. One copy of the code for each type argument | `json.write`: none, but the sink that receives the text may reserve memory. `json.read`: once for each object, each text and each slice. Without `own`, the content is copied into the `mem.Arena` and this memory is freed. The `mem.Arena` has blocks of its own | one for each `json.write` and `json.read`, and one for each call of a function of `Writer` or `Reader`. No lock | all builds: `json.read` checks the text |
| [Graphics]({{% relref "22-graphics" %}}) | the library raylib in the executable | 0 in a frame, which is one picture on the screen | the calls of raylib that the canvas makes. The lock of the table of handles: once for each `texture`, and twice for each `text_ex` with a short text. The other shapes use no lock | all builds: a call on a closed window |
| [Audio]({{% relref "23-audio" %}}) | the library raylib in the executable. A sound: 8 for each sample of the device. Music: a buffer of two halves, 102,400 for an OGG in stereo at 48,000 samples per second | once for each sound, for a set of blocks. 0 for each `play` | the calls of raylib. Each `play` takes the lock of the mixer and the lock of the table of handles, once each. The mixer adds all sounds together. `audio.update()` takes the lock of the mixer once for each playing piece of music, and keeps it while it reads the file | all builds: a call on a sound that was unloaded |

The last table is about calls between Anti and C, about modules and about the build.

| Feature | Size in bytes | Work while the program runs | Checks while the program runs | Copies of the code |
|---|---|---|---|---|
| [extern fn and C types]({{% relref "17-c-interop#extern-fn-and-c-types" %}}) | a C type: 1, 2, 4 or 8 | 0. `text.from_c` is one call of `anti_rt_text_from_c`. A calculated float needs one comparison and one selection, as an argument and as a stored result | none | none. One `declare` for each function and module |
| [Letting C call your functions]({{% relref "17-c-interop#letting-c-call-your-functions" %}}) | the same sizes as in C | 0 for the call. When a `may fail` function fails, memory is reserved twice: for the error and its message. A calculated float result needs one comparison and one selection | none in a library for C, because it is always a release build | one function for each `export fn` |
| [anti bind]({{% relref "17-c-interop#anti-bind" %}}) | a struct from C has the same layout as in C | 0. An inline function of C costs one more call, because it is called through a small extra C function | none | none |
| [Libraries for C]({{% relref "17-c-interop#libraries-for-c" %}}) | the example for linux-x86_64: the static library is 23,624, the shared library is 53,112 | 0 for a call. The runtime starts once: before `main`, or once for each shared library | none, because every library is a release build | none |
| [Modules and imports]({{% relref "18-the-tool#modules-and-imports" %}}) | 0. An import adds no code and no data | 0. A call of a function in another module is a direct call. Dev never inlines it, and release can | none | none |
| [Library files]({{% relref "18-the-tool#library-files" %}}) | 0 in the program. The file in the example: 903 bytes, or 739 with `--strip-docs`. One file works for all six targets | 0 | none | a generic in the file is compiled again in each module that uses it |
| [Writing tests]({{% relref "19-tests#writing-tests" %}}) | 0 in a build without `--tests`. 16 in the runtime, for the name of the test that is running | no memory is reserved for running the tests. For each test, one call of `anti_rt_test_running` and one lock of the runtime | the assertions in a dev run. A run with `--release` has none | one function for each test, only in a test build |
| [The processor levels]({{% relref "20-targets#the-processor-levels" %}}) | a level does not change any size or layout | one check of the processor when the program starts. An atomic operation is one instruction with `armv8.2` and above | all builds: the level of the processor, when the program starts | the package contains one runtime for each target and level |

## Anti compared with C

This section compares the speed of Anti with that of C. C is a good measure, because a C compiler adds almost nothing to what you write. A ratio of 1.00 means that both programs took the same time. With 1.40, the Anti program took 40 percent longer.

The directory `tests/bench` of the repository contains four programs that were written in both languages, with the same data structures. Each one ran five times as a release build, for the target `macos-arm64`. The table uses the median, which is the middle one of the five times.

| Program | What it does | Anti / C |
|---|---|---:|
| `scalar_loop` | adds a million integers, 1,000 times | 0.95 |
| `objects` | goes through 4,096 objects of two classes 20,000 times, and calls two functions of each object through its table | 1.02 |
| `builder` | collects 50,000 entries in a `text.Builder`, 200 times | 1.40 |
| `map_work` | adds, finds and removes entries in a `Map<int, int>` | 1.38 |

A loop over numbers and a call through a table cost the same as in C. The builder and the map in Anti do more than those in the C programs. For example, they record their changes, so that a loop can detect them. Other programs were running on the computer during the measurement. So a difference of a few hundredths tells you nothing.

If you have the source code of Anti, you can run the four programs with `cmake --build build/host --target bench`. `tests/runners/run_bench.cmake` describes how to add another one.

### Your own program

To measure your own code, read the clock before and after the work, in a release build. Also use the result of the work, for example by printing it. If nothing uses the result, the optimizer removes the work and you measure nothing. The optimizer is the part of the compiler that makes the program faster.

```anti
import anti.io;
import anti.time;

fn measured(words: []str) -> int
{
	let start = time.now();
	let letters = 0;
	for w in words {
		letters += w.len;
	}
	let span = time.Duration.between(start, time.now());
	io.eprintln(f"{span.as_seconds() * 1000.0:.3} ms");
	return letters;
}
```

The optimizer can also calculate some loops in advance, such as the sum of the numbers up to `n`. Such a loop then takes no time at all. So measure the real work of your program, with real data.

## Checks of a release build

When something goes wrong, for example an index that is too large, a dev build stops the program with a message. A release build does not check this and continues. The table shows what happens then.

Use it to decide what your own code has to check. For example, if an index comes from a file or from the user, test it with an `if`, because a release build does not check it.

Only a dev build contains these checks and the assertions. No option adds them to a release build. The build of the program decides this for all modules in it, including the standard library and its generics.

| What a dev build checks | Section | In a release build | What happens without the check |
|---|---|---|---|
| Overflow of signed `+ - *` | [Integers]({{% relref "03-values#integers" %}}) | not checked | the result wraps around, so it can become negative |
| The smallest value divided by -1, its remainder by -1, and unary `-` of it | [Integers]({{% relref "03-values#integers" %}}) | not checked | the result is the smallest value, and 0 for the remainder |
| `/` and `%` by zero | [Integers]({{% relref "03-values#integers" %}}) | not checked | the result is 0 |
| The count of `<<` and `>>` is below zero, or not smaller than the number of bits | [Integers]({{% relref "03-values#integers" %}}) | not checked | the count modulo the number of bits is used |
| `as` to a smaller type when the value does not fit, and `as` between a signed and an unsigned type when the sign does not fit | [Integers]({{% relref "03-values#integers" %}}) | not checked | the extra bits are cut off, or the bits are read as the other type |
| A float that does not fit when it is converted to an integer | [Floats]({{% relref "03-values#floats" %}}) | not checked | the result is the nearest value of the type, and 0 for a NaN |
| `as` to `char` of a number that is not a Unicode character | [Integers]({{% relref "03-values#integers" %}}) | not checked | the `char` contains that number |
| A number converted to an enum | [Enums]({{% relref "08-structs-enums#enums" %}}) | not checked | if the enum has no such value, the behaviour is undefined, so anything can happen |
| A value that does not fit in a bitfield | [Unions and bitfields]({{% relref "08-structs-enums#unions-and-bitfields" %}}) | not checked | the bits that do not fit are cut off |
| The index of `s[i]` and `a[i]` | [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | not checked | a wrong index reads or writes other memory |
| The range of `s[lo..hi]` | [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | not checked | the slice refers to memory outside its value |
| The index of `l[i]`, `set`, `insert` and `remove` | [List]({{% relref "16-collections#list" %}}) | not checked | a wrong index reads or writes other memory |
| A collection that changes during a loop over it | [Going through a collection]({{% relref "16-collections#going-through-a-collection" %}}) | not checked | the loop reads memory that was freed when the collection grew |
| The table check before `as?` and before a call through the table | [Classes and the object in memory]({{% relref "09-classes#classes-and-the-object-in-memory" %}}) | not checked | the program reads through the zero pointer without a message |
| A count below zero in `alloc [n]T` | [Pointers]({{% relref "12-memory#pointers" %}}) | not checked | the program ends in the same way as when there is no memory left |
| The size of a chunk of `parallel` is below 1 | [Workers]({{% relref "13-threads#workers" %}}) | not checked | each chunk has one element |
| A `with` on a lock that the thread already has, and the order of two locks | [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) | not checked | the thread waits forever, and a wrong order is not reported |
| `assert` | [assert and the checks of a dev build]({{% relref "06-errors#assert-and-the-checks-of-a-dev-build" %}}) | left out together with its condition | the condition is not calculated |

The next checks are in every build. No option of `antic` removes them.

| What every build checks | Section |
|---|---|
| The table check in `delete` and before every teardown, also for a local object at the end of its block | [Teardown: what happens when an object is destroyed]({{% relref "11-ownership#teardown-what-happens-when-an-object-is-destroyed" %}}) |
| A call of an abstract function that has no body. The `destruct` of a base class can make such a call | [construct and destruct]({{% relref "09-classes#construct-and-destruct" %}}) |
| A call on a closed file, window, texture or sound, and a second `join` | [Files]({{% relref "14-files-time-system#files" %}}) |
| A `send` on a closed channel | [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) |
| The level of the processor when the program starts | [The processor levels]({{% relref "20-targets#the-processor-levels" %}}) |

### Safety checks

A safety check is done by the compiler, so it costs nothing while the program runs. If it finds a mistake, no build is made until you have corrected the code. This is true for dev builds and release builds. [Chapter 6]({{% relref "06-errors#warnings-and-how-to-silence-them" %}}) lists these checks.

| Safety check | Section | What is not allowed |
|---|---|---|
| `escaping-local` | [Pointers to something that no longer exists]({{% relref "11-ownership#pointers-to-something-that-no-longer-exists" %}}) | a reference to a local variable that can exist longer than the variable, and storing a parameter that is not marked with `keep` |

### A check in the code

The next program shows that a release build really contains no bounds checks. `pick` reads one element of a slice, and `total` adds all elements of a slice.

```anti
//! name: kept
import anti.io;

export fn pick(p: *int, n: int, i: int) -> int
{
	let items = []int { ptr: p, len: n };
	return items[i];
}

export fn total(p: *int, n: int) -> int
{
	let items = []int { ptr: p, len: n };
	let t = 0;
	for i in 0..items.len {
		t += items[i];
	}
	return t;
}

fn main() -> int
{
	let a: [4]int = [3, 5, 8, 13];
	io.println(f"pick {pick(&a[0], 4, 2)}, total {total(&a[0], 4)}");
	return 0;
}
```

```text output
pick 8, total 29
```

This is what a release build makes of the two functions. The excerpt is in assembly, the readable form of the instructions of the processor.

```asm excerpt=kept target=linux-x86_64 mode=release
<pick>:
movq (%rdi,%rdx,8), %rax
retq
...
<total>:
...
vpaddq (%rdi,%rax,8), %ymm0, %ymm0
vpaddq 0x20(%rdi,%rax,8), %ymm1, %ymm1
vpaddq 0x40(%rdi,%rax,8), %ymm2, %ymm2
vpaddq 0x60(%rdi,%rax,8), %ymm3, %ymm3
addq $0x10, %rax
cmpq %rax, %rcx
jne
```

- `pick` consists of two instructions. `movq` reads `items[i]` from memory into a register, a storage place inside the processor. `retq` returns. `n` contains the length of the slice, and no instruction reads it. So the index is not compared with the length.
- In `total` you see the loop. Each `vpaddq` adds four numbers at once, in a register of 256 bits. There are four of them, so one turn of the loop adds 16 elements. The optimizer may change the order of the additions, because a signed `+` without its check wraps around, and the order does not change the result.
