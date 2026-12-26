---
title: "Performance"
description: "One table of the cost of every feature of the guide, Anti beside C, measuring a program, and the checks a release drops."
summary: "One table with the cost of every feature of the guide and a link to its section, four programs beside their twins in C, how to measure your own, and which checks of dev mode a release build drops."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 210
tags: [compilers, programming-languages]
keywords: [performance, benchmarks, checks, release build]
---

This chapter is about cost. It shows how to read it in the source, how to find where a program spends its time, and what every feature adds. The cost of a feature is a set of counts. They are the bytes of a value, the heap allocations, the calls into the runtime, the locks and the checks. A count is the same on every machine of one target, and a time is not.

| You want to | Section |
|---|---|
| judge a line while you write it | [Thinking about cost](#thinking-about-cost) |
| make a slow program faster | [Finding what is slow](#finding-what-is-slow) |
| look up one feature | [The cost of every feature](#the-cost-of-every-feature) |
| compare Anti with C, or time your own code | [Anti beside C](#anti-beside-c) |
| know what a release build no longer tests | [Checks of a release build](#checks-of-a-release-build) |

Three rules cover most programs.

- A heap allocation stands in the source as `alloc`, or in a library function whose documentation says so. A `fail` with a text allocates its error. A pattern literal takes three blocks at the start of the program. An assignment and a call allocate nothing by themselves.
- A check of a dev build is gone from a release build, so measure the release build.
- A generic function has one copy per set of types, which costs bytes and saves time.

## Thinking about cost

Ask two questions of a line: what does it do once, and how often does it run? A line that runs once may cost what it likes. The same line inside two loops of a thousand turns runs a million times.

What a line does once is one of these, from the cheapest to the dearest.

| Kind | Where you see it | What it costs |
|---|---|---|
| Arithmetic and tests | `+`, `<`, `if` | an instruction or a few |
| Reading and writing memory | `a[i]`, `p.x`, `for x in items` | one load or store. Elements side by side come in cheaper than objects spread over the heap |
| Copying | an assignment of a struct, `text.copy` | its bytes. A list and an object of a class are never copied by an assignment |
| A call | a function, or a dispatch through an interface | the call and the return, or nothing when a release build inlines it |
| A heap block | `alloc`, `text.format`, the growth of a list | a call of the allocator, and a second one that ends the block |
| A call of the system | reading a file, starting a thread, printing a line on a terminal | a switch to the operating system and back |

The program below builds the same text in two ways. `whole` makes a new text on every turn, and `pieces` adds to one buffer.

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

Both give the same text, and what they ask of the allocator differs. These counts are of a release build on macos-arm64.

| Function | Requests for memory | Bytes asked for |
|---|---:|---:|
| `whole(1000)` | 1,006 | 676,801 |
| `pieces(1000)` | 7 | 3,017 |

`whole` copies everything it has on every turn, so twice as many digits cost about four times as many bytes. The buffer of `pieces` doubles when it is full, so twice as many digits cost about twice as many bytes and one more request. That difference matters more than any detail of one line.

Write the clear form first. Choose the right collection and avoid work that grows faster than the data. Leave the rest until a measurement names a line.

## Finding what is slow

A guess about the slow part of a program is often wrong, so let the program tell you. Work in this order.

1. Build with `anti build --release`. A dev build spends its time on checks that the release build does not have.
2. Give the program real data, and enough of it that you notice the wait.
3. Read the clock around each large part, as the program below does. The part with the largest number is the one to read.
4. Look in that part for the causes of the table that follows, or time its halves in the same way.
5. Change one thing and measure again. Keep the change when the number says so, and undo it otherwise.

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

Start it as `parts times`, or with any other argument, and it also prints the three times. They go to the standard error, so they stay out of the result. `time.now()` gives a count of nanoseconds that never goes back.

The system has tools that look at a running program from outside. `sample` of macOS and `perf` of Linux stop it many times and count which function it was in. A release program for macOS or Linux keeps the names of its functions, so the report shows them. A function that the optimizer inlined has no entry, and its time counts for the function that called it.

These are causes to look for first.

| Found in a loop | What it costs | What to write instead |
|---|---|---|
| `text.format` that adds to a text | a copy of the whole text on every turn | a [`text.Builder`]({{% relref "03-values#text-and-bytes" %}}) |
| `io.println` for thousands of lines | a call of the C library per line of up to 256 bytes, and more for a longer one. On a terminal each is a call of the system as well | collect the lines in a `text.Builder` and print it once |
| a walk over a `List` to find an element | a compare per element | a [`Map` or a `Set`]({{% relref "16-collections" %}}), whose lookup does not grow with its size |
| `remove(0)` of a `List` | a move of every element behind it | `pop()` at the end, or an index that walks on |
| a new `List` or `Builder` on every turn | its blocks again | one before the loop, and `clear()` on each turn, which keeps the room |
| the same pattern search, or `group(1)` twice | a search of the text each time | a variable that holds the result |
| `alloc` of a small object that ends on the same turn | one block and its end | a value in a `let`, which lives in the frame |

When one part is slow and nothing in it is wasted, let more processors work on it with [`thread.parallel`]({{% relref "13-threads#workers" %}}).

## The cost of every feature

Look a feature up here when you know its name, and follow the link for the reason behind a number. You need not read the table from top to bottom.

A row gives the counts of a release build unless it names dev mode. "0" in a column means the feature adds none of its own, and the operations inside a body keep their own costs. The names with `anti_rt_` are functions of the runtime. A check "in both modes" is in every build and has no option.

| Feature | Bytes | Heap allocations | Calls into the runtime | Atomic operations and locks | Checks | Copies of code |
|---|---|---|---|---|---|---|
| [Source text]({{% relref "02-how-antic-works#source-text" %}}) | 0 in the program. The text of `///` and `//!` in the library file, which `--strip-docs` leaves out | 0 | 0 | 0 | none | none |
| [Types and literals]({{% relref "03-values#types-and-literals" %}}) | `bool` 1, `i16` 2, `i32` 4, `int` 8, `char` 4, a pointer 8 | 0 | 0 | 0 | dev: the range of a narrowing `as`, and the sign of one between a signed and an unsigned type | none |
| [Variables and constants]({{% relref "03-values#variables-and-constants" %}}) | a local: one stack slot in dev, a register in release. A scalar constant: 0 | 0 | 0 | 0 | none | none |
| [Operators]({{% relref "03-values#operators" %}}) | 0 | 0 | 0, apart from `==` and `<` on a `str` | 0 | none | none |
| [Integers]({{% relref "03-values#integers" %}}) | 1 to 8 | 0 | `anti_rt_check_failed`, on a failed check alone | 0 | dev: overflow of signed `+ - *`, of the least value divided by -1 and of unary `-` of it, a zero divisor, a shift count, a narrowing `as`, one between a signed and an unsigned type, and `as` to `char`. Release: none | none |
| [Floats]({{% relref "03-values#floats" %}}) | `f32` 4, `f64` 8 | 0 | `anti_rt_float_check_failed`, on a failed check alone | 0 | dev: the range of a float converted to an integer. In both modes a calculated float takes a compare and a select where it is stored through a pointer or given to C, for the NaN | none |
| [Text and bytes]({{% relref "03-values#text-and-bytes" %}}) | a `str` 16, a `char` 4 | `text.format` of an `f"..."`: one block of at least 32 bytes. `text.copy`, `join`, `lower`, `upper` and `split`: one block | `anti_rt_same_bytes` per `==`, one call per part of an `f"..."` | 0 | dev: the bounds of `s[i]` | none |
| [Pattern literals]({{% relref "03-values#pattern-literals" %}}) | `Regex` 16, `Match` 72, `?Match` 80. A program with a pattern links PCRE2 | per literal three blocks at start, kept to the end. Per search two blocks that the search frees. `split`: one block, which the program frees | one per search and step of `find_all` and `split` | 0 | none in either mode | none |
| [Tuples]({{% relref "03-values#tuples" %}}) | the C struct of the elements, padding included | 0 | 0 | 0 | none | none |
| [Type inference]({{% relref "03-values#type-inference" %}}) | as with the type written | 0 | 0 | 0 | none | none |
| [if and while]({{% relref "04-flow#if-and-while" %}}) | 0 | 0 | 0 | 0 | none | none |
| [for over ranges and collections]({{% relref "04-flow#for-over-ranges-and-collections" %}}) | the iterator in the frame, 40 for a `List<int>` | 0 | 0 | 0 | dev: the change check of a collection loop | none |
| [switch]({{% relref "04-flow#switch" %}}) | 0 | 0 | 0. A `str` `switch` of n values makes up to n calls of `anti_rt_same_bytes` | 0 | none | none |
| [break and continue]({{% relref "04-flow#break-and-continue" %}}) | 0 | 0 | 0 | 0 | none | one copy of each deferred statement per exit |
| [defer]({{% relref "04-flow#defer" %}}) | 0 in the frame | 0 | 0 | 0 | none | a `defer` once per exit of its block |
| [Paths that end a function]({{% relref "04-flow#paths-that-end-a-function" %}}) | 0 | 0 | 0 | 0 | none of their own. `n as Dir` keeps its dev check | none. A path the checker proves dead has no code |
| [Declaration and parameters]({{% relref "05-functions#declaration-and-parameters" %}}) | a struct of up to 16 bytes in two registers, a larger one as a copy | 0 | 0 | 0 | none | none |
| [Defaults]({{% relref "05-functions#defaults" %}}) | 0 | 0 | 0 | 0 | none | none |
| [never]({{% relref "05-functions#never" %}}) | 0 | 0 | 0 | 0 | none | none |
| [The calling convention]({{% relref "05-functions#the-calling-convention" %}}) | one more pointer argument for a function that may fail | 0 | 0 | 0 | none | none |
| [Inlining]({{% relref "05-functions#inlining" %}}) | 0 | 0 | a runtime call is inlined where lld chooses, under full LTO | 0 | none | one body per call site of an inlined function |
| [Anonymous functions and closures]({{% relref "05-functions#anonymous-functions-and-closures" %}}) | in the frame: 16 for the pair and 8 per captured variable | 0 | 0 | 0 | none | none |
| [Function values]({{% relref "05-functions#function-values" %}}) | 8 in a field, a local or a result, 16 at a parameter | 0 | 0 | 0 | none | none |
| [Failing functions]({{% relref "06-errors#failing-functions" %}}) | an error: 112 on the heap and its message | 0 for a call that does not fail, two calls of `malloc` per new error | per new error `anti_rt_backtrace_on`, and `anti_rt_delete` when it is handled | 0 | none | none |
| [try and handlers]({{% relref "06-errors#try-and-handlers" %}}) | 0 | 0 | `anti_rt_delete` when a handler runs | 0 | none | the `defer` statements of the blocks left, once per `try` |
| [Error origins and stack traces]({{% relref "06-errors#error-origins-and-stack-traces" %}}) | in the error 64 for the origin and 8 for the trace. 64 of read-only data per `fail` | a capture: 2, of 40 bytes and of 48 per frame. The first one that meets a module keeps a few more. Dev, and release with `--anti.backtrace` | `anti_rt_trace_walk`, and `anti_rt_trace_frame` per frame | 0 | none | none |
| [assert and the dev checks]({{% relref "06-errors#assert-and-the-dev-checks" %}}) | one text in the read-only data per assertion and per check site, in a build that keeps them | 0 | one call that does not return, on a failure alone | 0 | dev: all. Release: none | none |
| [Warnings and allow]({{% relref "06-errors#warnings-and-allow" %}}) | 0. A clause adds no code and no data | 0 | 0 | 0 | none at run time. A warning refuses a release build, and a safety check every build | none |
| [Nullable pointers]({{% relref "07-optionals#nullable-pointers" %}}) | `*T` 8, `?*T` 8 | 0 | 0 | 0 | none. The tests are the ones the program writes | none |
| [Optional values]({{% relref "07-optionals#optional-values" %}}) | the size of `T` and one byte, rounded up to the alignment of `T`. A `?T` of a pointer or a function: 8. A `?*I` of an interface: 16 | 0 | 0 | 0 | none | none |
| [Reading an optional]({{% relref "07-optionals#reading-an-optional" %}}) | one copy of the whole `?T` for `if let`, and of the `?T` and its value for `let ... else` | 0 | 0 | 0 | none | none |
| [Structs]({{% relref "08-structs-enums#structs" %}}) | the fields and the padding of C, and 0 beside them. Read-only, where something refers to it: a descriptor of 80 and 48 per field | 0 | 0. The default `==` and hash make one call per `str` field | 0 | none of its own | none |
| [packed and align]({{% relref "08-structs-enums#packed-and-align" %}}) | `Tight` 14 where `Loose` is 24. 64 for 8 bytes of fields at `align(64)` | 0 | 0 | 0 | none | none |
| [Unions and bitfields]({{% relref "08-structs-enums#unions-and-bitfields" %}}) | a union: its largest field. Bitfields: the bits, in units of the field types | 0 | 0 | 0. A write of a bitfield is not atomic | dev: one compare per write of a value that is no constant. Release: none, and a write truncates | none |
| [Enums]({{% relref "08-structs-enums#enums" %}}) | its underlying type: 1, 2, 4 or 8 | 0 | 0 on the passing path | 0 | dev: the test of `as` to an enum | none |
| [Classes and the object in memory]({{% relref "09-classes#classes-and-the-object-in-memory" %}}) | 8 for the table pointer, then the fields. Per class a table of 8 per entry and a descriptor | 0 for a class value, one `malloc` per `alloc T { }` | `anti_rt_delete` per `delete` | 0 | both modes: the zero table before a teardown. Dev: also before `as?` and a dispatch | none |
| [construct and destruct]({{% relref "09-classes#construct-and-destruct" %}}) | 0 | one `malloc` per `alloc T(args)`, one `free` per `delete` | `anti_rt_delete`, and one more per `own` pointer field | 0 | both modes: the zero table before each teardown, that of a local and of an inline field too | none |
| [Fields and methods]({{% relref "09-classes#fields-and-methods" %}}) | 8 per function with `self` in the table of every class of the chain below | 0 | 0 | 0 | dev: the zero table before a dispatch | none |
| [Interfaces and dispatch]({{% relref "09-classes#interfaces-and-dispatch" %}}) | per type and interface a table of 16 and 8 per function, and 8 in the table of a class. A pointer to an interface is 16 | 0 | 0 | 0 | dev: the zero table at the conversion of a class pointer | none |
| [Operators]({{% relref "09-classes#operators" %}}) | 0 | 0 | 0 | none | those of the arithmetic inside the function | none |
| [Descriptors]({{% relref "09-classes#descriptors" %}}) | read-only per class: a descriptor of 80, the name, and 8 per class of the chain. 0 per object | 0 | 0 | 0 | none | none |
| [JSON]({{% relref "24-json" %}}), `json.write` and `json.read` | read-only per type they reach: a shape of 168, 48 per field, and the names. 0 per object | `json.write`: none but what the sink makes. `json.read`: one block per object, per text and per slice. Without `own` it is freed after the copy into the `mem.Arena`, which has blocks of its own | one per `json.write` and per `json.read`, and one per call of a function of `Writer` or `Reader` | 0 | in both modes: those of `json.read` on the text | one copy per type argument |
| [Generic functions and classes]({{% relref "10-generics#generic-functions-and-classes" %}}) | the layout of its arguments: `Pair<u8, bool>` 2, `Pair<int, str>` 24 | 0 beyond the body | 0 beyond the body | 0 | none | one function per distinct set of arguments the program uses |
| [Constraints]({{% relref "10-generics#constraints" %}}) | 0 | 0 | 0 | 0 | none | none |
| [Classes as type arguments]({{% relref "10-generics#classes-as-type-arguments" %}}) | the table pointer and the fields of the object inside | 0 beyond the `alloc` of the program | 0 | 0 | none at run time | as for any type argument |
| [Copies per use]({{% relref "10-generics#copies-per-use" %}}) | per copy of a class one table, one descriptor and 48 per type argument | 0 | 0 | 0 | none | one per set of arguments. A release build merges identical copies: 15 functions in dev, 3 in release, in the example |
| [Generic declaration forms]({{% relref "10-generics#generic-declaration-forms" %}}) | one table entry per function with `self` in each copy of a class | 0 | 0 | 0 | none | one copy per set of arguments used |
| [Generics of library files]({{% relref "10-generics#generics-of-library-files" %}}) | the library file holds the trees of its generics: `shelf.antl` 2,644 bytes | 0 | 0 | 0 | none | dev: one copy per module that uses it, kept once by the link. Release: one per program |
| [own]({{% relref "11-ownership#own" %}}) | `own` adds 0. An `own` pointer field 8, an `own` slice field 16 | 0 | per teardown `anti_rt_delete` or none, with one `free` | 0 | both modes: the zero table in `anti_rt_delete` | none |
| [Values and class values]({{% relref "11-ownership#values-and-class-values" %}}) | a copy of a value is its bytes. A class value is never copied | 0 | 0 | 0 | none | none |
| [alloc and delete]({{% relref "11-ownership#alloc-and-delete" %}}) | 0 beside the value | one `malloc` per `alloc T { }`, one `malloc` or `calloc` per `alloc [n]T`, one `free` per `delete` | `anti_rt_delete` per object, `anti_rt_delete_interface` per pointer to an interface, `anti_rt_delete_text` per `str` or `[]byte`, `anti_rt_alloc_aligned` per `alloc [n]T` | 0 | both modes: the zero table in the `delete` of an object. Dev: the count of `alloc [n]T` | none |
| [Teardown]({{% relref "11-ownership#teardown" %}}) | no word for the teardown in an object | 0 | `anti_rt_delete` per `delete` | 0 | both modes: the zero table | one teardown sequence per exit of the block, per local that owns something |
| [The rules at a call]({{% relref "11-ownership#the-rules-at-a-call" %}}) | one copy of the value for a parameter by value. One register for a pointer | 0 | 0 at the call | 0 | none | none |
| [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) | 0 | 0 | 0 | 0 | none at run time: `escaping-local` refuses at compile time, in every mode | none |
| [Pointers]({{% relref "12-memory#pointers" %}}) | 8 | one `malloc` or `calloc` per `alloc`, one `free` per `delete` | `anti_rt_alloc_aligned` per `alloc [n]T`, and per `alloc T { }` of a type that `align(N)` raises above 16. The allocator is that of the C library, mimalloc on Linux with musl | 0 | dev: the count of `alloc [n]T`. `*p` has no check in either mode | none |
| [Slices and views]({{% relref "12-memory#slices-and-views" %}}) | a `[]T` 16, a `[N]T` `N` times the size of `T` | 0 | 0 | 0 | dev: two compares per part `a[lo..hi]`, as the next row counts | none |
| [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | the text of each check a build keeps, 36 bytes in the example | 0 | on a failure alone | 0 | dev: one compare and one branch per `s[i]` and `a[i]`, two per `s[lo..hi]`. Release: none | none |
| [`mem.Arena`]({{% relref "12-memory#memarena" %}}) | the unused end of each block | one block of 4096 for many texts, or a larger one for a larger text | one `anti_rt_text_slice` per copy, and one `anti_rt_alloc_aligned` per block | 0 | none of its own | none |
| [--memory-checks]({{% relref "12-memory#--memory-checks" %}}) | 0 in the values | `alloc` and `delete` of the AddressSanitizer runtime | `__asan_loadN` or `__asan_storeN` before every load, store and copy through a pointer, and `anti_rt_check_free` per `delete` | 0 | in `anti run` and `anti test` in dev mode, and in a build with the option. A build of antic without `--dev` that has it links without LTO unless `--lto` is given | none |
| [Workers]({{% relref "13-threads#workers" %}}) | a `Job<R>`: 16 | `parallel`: one for the results. `start` and `join`: two | one per `parallel`, `start` and `join` | a lock at most twice per chunk. Per job two in `start`, two in `join` and two in the thread that runs it | dev: the size of a chunk | one per type of element and result |
| [Atomics]({{% relref "13-threads#atomics" %}}) | an `Atomic<T>`: 16 | 0 | 0 | one instruction per operation. A loop on arm64 at `armv8.0`. No lock | none | one copy per integer type |
| [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) | a `Locked<T>`: 16 and the value | a `Channel<T>`: three. A `Locked<T>`: 0 | two per `with`, one per `send` and `recv` | one lock per call | in both modes: a `send` after `close`. Dev: a lock held twice, and the order of two locks | one copy per type |
| [Finding mistakes between threads]({{% relref "13-threads#finding-mistakes-between-threads" %}}) | the record of the locks, in a dev build | dev: one block at the first pair of locks, which doubles when it is half full. Release: 0 | dev: one per `with` | dev: one lock per `with` while the thread holds another | dev: the order of two locks. Release: none | none |
| [Files]({{% relref "14-files-time-system#files" %}}) | a `File`: 16 | `open`: three, one of which ends with the call, and the table of the handles at the first one. The first `read` or `write` of a file: the buffer of the C library. `read_file`: the result as well. `list`: a slice and one block per name | one per call | that of the table of the handles, once per call on a `File` | in both modes: a call on a closed file | none |
| [Time and random numbers]({{% relref "14-files-time-system#time-and-random-numbers" %}}) | a `Duration` 8, a `Random` 40 | 0 | `now`, `wall` and `sleep`: one | 0 | none | none |
| [The environment and the user's directories]({{% relref "14-files-time-system#the-environment-and-the-users-directories" %}}) | 0 | `os.env`: a copy of the name, freed at once. A directory: one text, which the program deletes | one per `os.args` and `os.program_dir`. `os.env`: one `anti_rt_delete_text`, and one `anti_rt_text_from_c` when the variable is set | 0 | none | none |
| [The command line]({{% relref "14-files-time-system#the-command-line" %}}) | a `Parser` 120 | two, with room for 8 options and 8 arguments, which double when full | 0 beyond those of its blocks | 0 | in both modes: the words of the line | none |
| [The options of the runtime]({{% relref "15-runtime-options#the-options-of-the-runtime" %}}) | the names and the messages of the three options, in every program | 0 | 0 | 0 | at start: every argument | none |
| [List]({{% relref "16-collections#list" %}}) | 104, and `size_of(T)` per element of room | 0 when empty, one block per growth, by doubling from 8 | `anti_rt_alloc_aligned` per growth | 0 | dev: the index of `l[i]`, `set`, `insert` and `remove`, and the overflow checks inside | one copy per element type: 28 functions for `List<int>` and its iterators in dev. Release keeps the ones that a program reaches and does not inline |
| [Map]({{% relref "16-collections#map" %}}) | 144. Per entry of room 56 for `Map<int, int>` | 0 when empty, three blocks per growth, none per entry | three of `anti_rt_alloc_aligned` per growth, `anti_rt_hash_seed` at the first room, `anti_rt_hash_bytes` per hash of a `str` key | one atomic load at the first room. No lock | dev: those of the arithmetic inside | one copy per pair of `K` and `V` |
| [Set]({{% relref "16-collections#set" %}}) | 144, and the bytes of a map per element | three blocks per growth | as a map | one atomic load at the first room. No lock | none of its own | one copy per element type |
| [Walking a collection]({{% relref "16-collections#walking-a-collection" %}}) | the iterator of a list 40 in the frame. 72 for the record of changes in every collection | 0 | 0 | 0 | dev: the walk check, one compare per turn | none |
| [Hashing and its seed]({{% relref "16-collections#hashing-and-its-seed" %}}) | the seed: 8 per program | 0 | `anti_rt_hash_bytes` per hash of a `str`, `anti_rt_hash_seed` when a hashing collection takes its first room | one atomic load in `anti_rt_hash_seed`. No lock | none | none |
| [Order and equality]({{% relref "16-collections#order-and-equality" %}}) | 0 | 0, also for `sort` | 0. `==` and `<` through a hook are calls of `eq` and `lt` | 0 | none | none |
| [The cost of each operation]({{% relref "16-collections#the-cost-of-each-operation" %}}) | one row per collection with its layout and its growth | per collection | per collection | 0 for the plain collections | per collection | per collection |
| [extern fn and C types]({{% relref "17-c-interop#extern-fn-and-c-types" %}}) | a C type: 1, 2, 4 or 8 | 0 | 0. `text.from_c` is one call of `anti_rt_text_from_c`. A float that the program calculated takes a compare and a select, as an argument or as a stored result | 0 | none | none. One `declare` per function and module |
| [The ABI of a call]({{% relref "17-c-interop#the-abi-of-a-call" %}}) | the sizes C computes | 0. Two blocks when a `may fail` function fails, the error and its message | 0 for the call. A calculated float result takes a compare and a select | 0 | none in a library for C, which is built in release mode | one function per `export fn` |
| [anti bind]({{% relref "17-c-interop#anti-bind" %}}) | the C layout of a bound struct | 0 | 0 | 0 | none | none. A bound inline function is one more call, into the shim |
| [link]({{% relref "17-c-interop#link" %}}) | a `link` line adds no code and no data. A static Linux program holds musl and the allocator | 0 | 0 | 0 | none | none |
| [Libraries for C]({{% relref "17-c-interop#libraries-for-c" %}}) | for linux-x86_64 in the example: the static archive 22,744, the shared library 48,128 | 0 for a call | the runtime starts once per process, before `main`, or once per shared library | 0 for a call | none, since every library is built in release mode | none |
| [Modules and imports]({{% relref "18-the-tool#modules-and-imports" %}}) | 0. An import adds no code and no data | 0 | 0 | 0 | none | a call across modules is a direct call. Dev never inlines it, and release may |
| [Visibility across modules]({{% relref "18-the-tool#visibility-across-modules" %}}) | 0. A function with `self` of a class takes one table entry of 8 bytes at either level | 0 | 0 | 0 | none, at compile time alone | none |
| [Library files]({{% relref "18-the-tool#library-files" %}}) | 0 in the program. The file of the example: 889 bytes, 737 with `--strip-docs`, one file for all six targets | 0 | 0 | 0 | none | a generic of the file is compiled again in each module that makes a copy |
| [tests blocks]({{% relref "19-tests#tests-blocks" %}}) | 0 in a build without `--tests`. 16 in the runtime for the name of the running test | 0 by the runner | per test one `anti_rt_test_running` | one lock of the runtime taken and given back per test | the assertions of a dev run. A run with `--release` has none | one function per test, in a test build alone |
| [The processor levels]({{% relref "20-targets#the-processor-levels" %}}) | a level changes no size and no layout | 0 | one check of the processor at start | an atomic operation is one instruction at `armv8.2` and above | at start, in every build: the level of the machine | one runtime per target and level in the archive |
| [-g and debugging]({{% relref "20-targets#-g-and-debugging" %}}) | the debug sections of the file. No instruction changes | 0 | 0 | 0 | none | none |
| [Graphics]({{% relref "22-graphics" %}}) | raylib in the executable | 0 in a frame | the calls of raylib that the canvas makes | that of the table of the handles, once per `texture` and twice per `text_ex` of a short text. The other shapes take none | in both modes: a call on a closed window | none |
| [Audio]({{% relref "23-audio" %}}) | raylib in the executable. A sound: 8 per sample of the device. Music: a buffer of two halves, 102,400 for an OGG in stereo at 48,000 | one set per sound, and 0 per `play` | the calls of raylib | that of its mixer and that of the table of the handles, once each per `play`. `audio.update()` takes that of the mixer once per playing piece of music, and holds it while it reads the file | in both modes: a call on an unloaded sound | none |

## Anti beside C

C is the measure here, since it adds nothing to what a program says. A ratio of 1.00 means that both took the same time, and 1.40 that Anti took 40 percent longer.

Four programs of `tests/bench` in the repository have a twin in C with the same data structures. The table gives the median time of five runs of each in release mode, for the target `macos-arm64`.

| Program | Work | Anti / C |
|---|---|---:|
| `scalar_loop` | sums a million integers 1,000 times | 0.95 |
| `objects` | 4,096 objects of two classes take two dispatched calls on each of 20,000 passes | 1.02 |
| `builder` | a `text.Builder` collects 50,000 entries, 200 times over | 1.40 |
| `map_work` | insertions, lookups and removals on a `Map<int, int>` | 1.38 |

A loop over numbers and a call through a table cost what they cost in C. A builder and a map do more than their twins, such as the record of changes that a walk checks. Other work ran beside the measurement, so a difference of a few hundredths shows nothing.

`cmake --build build/host --target bench` runs the four in a checkout of the repository. `tests/runners/run_bench.cmake` describes how to add one.

### Your own program

Read a clock around the work, in a release build, and print the result of the work. The optimizer removes work whose result nothing reads.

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

A loop that the optimizer can compute on its own takes no time at all, as a sum of the numbers up to `n`. Measure the work of the program on its real data.

## Checks of a release build

A dev build stops a program that goes wrong, and a release build goes on. The table says what happens then. Use it to decide which conditions your own code must test. An index that comes from a file or a user needs an `if`, since no release build looks at it.

Outside dev mode a program holds no check of that mode and no assertion. No option keeps them there. The build that compiles the program decides for every module in it. The standard library and the copies of its generics are among them.

| Check of dev mode | Section | In a release build | Without it |
|---|---|---|---|
| Overflow of signed `+ - *` | [Integers]({{% relref "03-values#integers" %}}) | dropped | the result wraps |
| The least value divided by -1, its remainder by -1 and unary `-` of it | [Integers]({{% relref "03-values#integers" %}}) | dropped | the least value, and 0 for the remainder |
| A zero divisor of `/` and `%` | [Integers]({{% relref "03-values#integers" %}}) | dropped | the division and the remainder give 0 |
| The count of `<<` and `>>` below zero or at the width | [Integers]({{% relref "03-values#integers" %}}) | dropped | the count is taken modulo the width |
| The range of a narrowing `as`, and the sign of one between a signed and an unsigned type | [Integers]({{% relref "03-values#integers" %}}) | dropped | the value is truncated, or its bits are read as the other type |
| The range of a float converted to an integer | [Floats]({{% relref "03-values#floats" %}}) | dropped | the nearest value of the type, and 0 for a NaN |
| `as` to `char` of a value outside the Unicode scalar values | [Integers]({{% relref "03-values#integers" %}}) | dropped | the `char` holds the value unchecked |
| A number converted to an enum | [Enums]({{% relref "08-structs-enums#enums" %}}) | dropped | a value outside the declared ones is undefined behaviour |
| A value written to a bitfield that does not fit its width | [Unions and bitfields]({{% relref "08-structs-enums#unions-and-bitfields" %}}) | dropped | the value is truncated to the width |
| The bounds of `s[i]` and `a[i]` | [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | dropped | an index out of range reads or writes other memory |
| The bounds of `s[lo..hi]` | [Bounds checks]({{% relref "12-memory#bounds-checks" %}}) | dropped | the slice reaches memory outside its value |
| The index of `l[i]`, `set`, `insert` and `remove` | [List]({{% relref "16-collections#list" %}}) | dropped | the same |
| A collection changed during a loop over it | [Walking a collection]({{% relref "16-collections#walking-a-collection" %}}) | dropped | the loop reads a block that a growth freed |
| The zero table before `as?` and a dispatch | [Classes and the object in memory]({{% relref "09-classes#classes-and-the-object-in-memory" %}}) | dropped | a zero table pointer is not reported before the dispatch reads through it |
| The count of `alloc [n]T` below zero | [Pointers]({{% relref "12-memory#pointers" %}}) | dropped | the program ends as when memory runs out |
| The size of a chunk of `parallel` below 1 | [Workers]({{% relref "13-threads#workers" %}}) | dropped | a chunk holds one element |
| A `with` on a lock that the thread holds, and the order of two locks | [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) | dropped | the thread waits for ever, and no order is reported |
| `assert` | [assert and the dev checks]({{% relref "06-errors#assert-and-the-dev-checks" %}}) | dropped with its condition | the condition is not evaluated |

These checks stand in every build, and no option of antic removes them.

| Check of every build | Section |
|---|---|
| The zero table in `delete` and before the teardown of an object, that of a local at the end of its block too | [Teardown]({{% relref "11-ownership#teardown" %}}) |
| A call of an abstract function that has no body, which the `destruct` of a base can make | [construct and destruct]({{% relref "09-classes#construct-and-destruct" %}}) |
| A call on a closed file, window, texture or sound, and a second `join` | [Files]({{% relref "14-files-time-system#files" %}}) |
| A `send` on a closed channel | [Locks and channels]({{% relref "13-threads#locks-and-channels" %}}) |
| The level of the processor at start | [The processor levels]({{% relref "20-targets#the-processor-levels" %}}) |

### Safety checks

A safety check is a proof of the compiler, and it costs nothing at run time. It refuses a program in every build until the code is right. [Chapter 6]({{% relref "06-errors#warnings-and-allow" %}}) lists them.

| Safety check | Section | Refuses |
|---|---|---|
| `escaping-local` | [References to locals and uses after the end]({{% relref "11-ownership#references-to-locals-and-uses-after-the-end" %}}) | a reference to a local that would outlive it, and a store of a parameter without `keep` |

### A check in the code

The program below reads one element of a slice in `pick` and sums a slice in `total`.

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

A release build writes `pick` as one load, and the loop of `total` as vector adds.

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

- `pick` loads `items[i]` and returns. No instruction reads `n`.
- One turn of the loop of `total` adds 16 elements, four in each of four registers of 256 bits. A signed `+` without its check wraps, so the optimizer may add the elements in any order.

