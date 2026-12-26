---
title: "The Anti programmer's manual"
description: "What Anti is, every feature of the language with an example and its cost, how to learn it, and the chapters of the manual."
summary: "An introduction to Anti: what the language is, a tour of its features with examples that run, what each one costs, where to start learning, and the chapters that describe every feature in depth."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-23T23:00:00+01:00
draft: true
weight: 1
tags: [compilers, programming-languages]
keywords: [Anti language, introduction, manual, learn Anti, compiler, performance, Java, C, C++]
---

Anti is a compiled language for programs whose cost you can read in the source. It has classes, interfaces, generics, closures and errors that the compiler makes you handle. It has no garbage collector and no virtual machine. A program is one native executable.

The manual describes every feature of the language. Each section says what the feature does, how the compiler builds it and what it costs in bytes, allocations and calls. The examples are programs that you can copy and run.

This page introduces the language and shows its features in short. [Learn Anti]({{% relref "00-learning-anti" %}}) teaches it step by step.

## A first look

The program keeps a list of scores and prints the best one.

```anti
//! name: tour
import anti.collection.{List};
import anti.io;

struct Score
{
	name: str,
	points: int,
}

fn best(scores: *List<Score>) -> ?Score
{
	let top = scores.get(0) else { return none; };
	for s in scores {
		if s.points > top.points {
			top = s;
		}
	}
	return top;
}

fn main() -> int
{
	let scores = List<Score> { };
	scores.push(Score { name: "ann", points: 120 });
	scores.push(Score { name: "bob", points: 95 });
	if let winner = best(&scores) {
		io.println(f"{winner.name} wins with {winner.points}");
	} else {
		io.println("nobody played");
	}
	return 0;
}
```

```text output
ann wins with 120
```

Most of the language shows in these lines.

- `import` names the modules a file uses. There are no header files and no preprocessor.
- `Score` is a struct, a plain value with the layout of C.
- `let` declares a variable, and its type comes from the value. `scores` is a `List<Score>`.
- `?Score` is a `Score` or nothing. The compiler refuses to read it before the program has tested it.
- `scores.get(0)` gives a `?Score`, since the list may be empty. `let ... else` takes the score out, or runs its block when there is none.
- `&scores` hands the list to `best` by its address, so nothing is copied.
- `f"{winner.name}"` puts values into a text. `io.println` writes the parts straight to the output, without building a text on the heap.
- The list frees its memory at the end of `main`. No line has to say so.

## The ideas behind Anti

### You see what a line costs

A heap allocation stands in the source as `alloc`, or in a library function whose documentation says so. A `fail` with a text allocates its error, and a pattern literal such as `re"[0-9]+"` takes its memory once, before `main` starts. An assignment and a call allocate nothing by themselves. A value that is copied is copied as its bytes, and an object of a class is never copied. [Chapter 21]({{% relref "21-performance" %}}) lists the cost of every feature in one table.

### Memory has one owner

A variable, a field marked `own` or the program itself ends each thing. The compiler ends what a variable or an `own` field holds, at a place you can point to in the source. It counts no references and never pauses the program.

### Absent values and errors are in the types

A plain pointer always points at something. A value that may be absent has a type with `?`, and a function that can fail says `may fail`. The compiler refuses a program that ignores either one.

### Two builds, one for finding mistakes and one for speed

A dev build stops at a mistake, such as an index past the end. It names the place in the source. A release build drops those checks and compiles the whole program at once. `anti run` and `anti test` also report memory that the program loses or uses after its end.

### C is a call away

Every function follows the calling convention of C, and every struct has the layout of C. A call into a C library is one call instruction, without a wrapper. A text needs a step before it: `text.to_c` makes a C string of a `str`.

## A tour of the features

Each part shows one example, says what it costs and names the chapters that hold every rule.

### Values and text

Numbers have a fixed size on every machine: `int` has 64 bits, `u8` has 8 and `f64` is a float of 64 bits. No number becomes another type without `as`. A `str` is a view of text in UTF-8, and a tuple such as `(3, "ann")` groups values without a name.

```anti
//! name: sums
import anti.io;

fn bonus(points: int, level: int) -> int
{
	return points + level * 10;
}

fn main() -> int
{
	let name = "ann";
	let points = bonus(120, 3);
	io.println(f"{name} has {points} points");
	return 0;
}
```

```text output
ann has 150 points
```

Cost: a local lives in a register or on the stack. A `str` is 16 bytes, an address and a length. Passing one copies those 16 bytes and never the text.

Read more: [Values]({{% relref "03-values" %}}).

### Flow

`if`, `while`, `for` and `switch` take no parentheses. A `switch` on an enum names every value, unless it has an `else` for the rest. Without the `else`, a new value of the enum shows you each `switch` that must change. `defer` runs a statement at the end of its block, whichever way the block ends.

```anti
//! name: lights
import anti.io;

enum Light { Red, Amber, Green, }

fn seconds(light: Light) -> int
{
	switch light {
		Light.Red => return 30,
		Light.Amber => return 3,
		Light.Green => return 25,
	}
}

fn main() -> int
{
	let total = 0;
	for light in [Light.Red, Light.Amber, Light.Green] {
		total += seconds(light);
	}
	io.println(f"one round takes {total} s");
	return 0;
}
```

```text output
one round takes 58 s
```

Cost: tests and jumps, and no heap memory. A `switch` on a `str` compares texts.

Read more: [Flow]({{% relref "04-flow" %}}).

### Functions and closures

A function takes parameters with types, and the last ones may have a default. A short function can stand where it is used, as `fn(a, b) { return a.points > b.points; }`. It may read and change the variables around it.

```anti
//! name: sorted
import anti.collection.{List};
import anti.io;

struct Score
{
	name: str,
	points: int,
}

fn main() -> int
{
	let scores = List<Score> { };
	scores.push(Score { name: "ann", points: 120 });
	scores.push(Score { name: "bob", points: 150 });
	scores.push(Score { name: "cas", points: 95 });
	collection.sort_by(scores.items(), fn(a, b) { return a.points > b.points; });
	for s in scores {
		io.println(f"{s.name:<5}{s.points:>5}");
	}
	return 0;
}
```

```text output
bob    150
ann    120
cas     95
```

The import of `List` also makes its module reachable, as `collection`. So `collection.sort_by` is a function of `anti.collection`.

Cost: a call is a C call. A closure is 16 bytes on the stack and 8 for each variable it uses, with no heap block.

Read more: [Functions]({{% relref "05-functions" %}}).

### Optional values

`?T` holds a `T` or `none`. `if let` tests and names the value, `??` gives a value for the absent case, and `let ... else` leaves the block, the loop or the function when there is no value.

```anti
//! name: absent
import anti.collection.{List};
import anti.io;

struct Score
{
	name: str,
	points: int,
}

fn find(scores: *List<Score>, name: str) -> ?int
{
	for s in scores {
		if s.name == name {
			return s.points;
		}
	}
	return none;
}

fn main() -> int
{
	let scores = List<Score> { };
	scores.push(Score { name: "ann", points: 120 });
	if let points = find(&scores, "ann") {
		io.println(f"ann has {points}");
	}
	let absent = find(&scores, "dee") ?? 0;
	io.println(f"dee has {absent}");
	return 0;
}
```

```text output
ann has 120
dee has 0
```

The compiler refuses a read without a test.

```anti refused
//! error: the value may be `none`, test it before reading it
fn find(names: []str, wanted: str) -> ?int
{
	for i, name in names {
		if name == wanted {
			return i;
		}
	}
	return none;
}

fn after(names: []str, wanted: str) -> int
{
	return find(names, wanted) + 1;
}
```

Cost: no heap memory. An optional pointer is as large as a plain one. Any other `?T` takes a few bytes more than the value.

Read more: [Optionals]({{% relref "07-optionals" %}}).

### Errors

A function marked `may fail` gives a result or an error. `try` hands the error to the caller, and `catch` handles it where it stands. A call with neither is refused.

```anti
//! name: shares
import anti.io;

fn share(total: int, people: int) -> int may fail
{
	if people == 0 {
		fail "nobody to share with";
	}
	return total / people;
}

fn two_shares(total: int, people: int) -> int may fail
{
	let one = try share(total, people);
	return one * 2;
}

fn main() -> int
{
	for people in [4, 0] {
		let got = two_shares(12, people) catch e {
			io.println(f"failed: {e.message}");
			yield 0;
		};
		io.println(f"{people} people: {got}");
	}
	return 0;
}
```

```text output
4 people: 6
failed: nobody to share with
0 people: 0
```

Cost: a call that does not fail pays one compare and one branch. A new error takes two blocks on the heap, the object and its message. A dev build adds two for the stack trace. Nothing unwinds the stack.

Read more: [Errors]({{% relref "06-errors" %}}).

### Structs, enums and classes

A struct is a value: assigning it copies its bytes. A class is an object with an identity. It stays where it was made, it may have a base class, and other code reaches it through a pointer. `construct` and `destruct` run at its start and its end.

An interface is a list of functions. A class or a struct that has them says `implements`, and a function that takes a pointer to the interface works with all of them.

```anti
//! name: shapes
import anti.io;

interface Shape
{
	fn area(self) -> f64;
}

class Square implements Shape
{
	side: f64 = 1.0,

	pub fn area(self) -> f64 { return self.side * self.side; }
}

struct Circle implements Shape
{
	radius: f64,

	pub fn area(self) -> f64 { return 3.14159 * self.radius * self.radius; }
}

fn show(s: *Shape)
{
	io.println(f"{s.area():.2}");
}

fn main() -> int
{
	let square = Square { side: 3.0 };
	let circle = Circle { radius: 2.0 };
	show(&square);
	show(&circle);
	return 0;
}
```

```text output
9.00
12.57
```

Cost: a struct has no hidden bytes. An object of a class starts with one pointer of 8 bytes. A call through an interface first looks up which function to run, in a table of the type. A release build calls the function directly wherever the program has only one that fits.

Read more: [Structs and enums]({{% relref "08-structs-enums" %}}) and [Classes]({{% relref "09-classes" %}}).

### Ownership and memory

An object in a `let` ends with its block. An object behind an `own` field ends with the object that holds the field. What the program makes with `alloc` and gives to nobody ends at a `delete`.

```anti
//! name: books
import anti.io;

class Page
{
	number: int = 0,

	fn destruct(self) { io.println(f"page {self.number} is gone"); }
}

class Book
{
	own cover: *Page,
}

fn main() -> int
{
	let book = Book { cover: alloc Page { number: 1 } };
	let loose = alloc Page { number: 2 };
	io.println(f"cover {book.cover.number}, loose {loose.number}");
	delete(loose);
	return 0;
}
```

```text output
cover 1, loose 2
page 2 is gone
page 1 is gone
```

The cover ends with its book, and the loose page ends at `delete`. The compiler refuses a pointer to a local that would outlive it.

```anti refused
//! error: `&c` refers to the local `c`
class Count
{
	n: int = 0,
}

fn made() -> *Count
{
	let c = Count { };
	return &c;
}
```

Cost: `alloc` is one `malloc` and `delete` one `free`. A pointer is one machine address, without a counter.

Read more: [Ownership]({{% relref "11-ownership" %}}) and [Memory]({{% relref "12-memory" %}}).

### Generics

A generic function or class works for many types. A constraint such as `T: lt` says what the type must offer, here the operator `<`. The compiler checks the body once, against the constraints.

```anti
//! name: larger
import anti.io;

fn larger<T: lt>(a: T, b: T) -> T
{
	if a < b {
		return b;
	}
	return a;
}

fn main() -> int
{
	let name = larger("ann", "bob");
	io.println(f"{larger(3, 8)} {name}");
	return 0;
}
```

```text output
8 bob
```

Cost: one copy of the code for each set of types, as if you had written each by hand. A release build merges the copies whose code is equal.

Read more: [Generics]({{% relref "10-generics" %}}).

### Collections

`List`, `Map` and `Set` hold their elements by value, in the order they came in. The `List` of the first program is one of them.

Cost: an empty collection allocates nothing. A list doubles its room when it is full. Reading an element takes the same few steps for a list of any length. A `Map` and a `Set` find theirs by a hash, without a walk over the others.

Read more: [Collections]({{% relref "16-collections" %}}).

### Threads

A `worker fn` runs on another thread. The compiler refuses a parameter that is not safe to hand to another thread, and a module variable in the body of the worker. It does not look into the functions that the worker calls. `thread.parallel` cuts a slice into parts and runs the worker over each.

```anti
//! name: parts
import anti.io;
import anti.thread;

worker fn sum(part: []int) -> int
{
	let total = 0;
	for x in part {
		total += x;
	}
	return total;
}

fn main() -> int
{
	let numbers = [1, 2, 3, 4, 5, 6];
	let sums = thread.parallel(numbers[0..6], 3, sum);
	defer delete(sums);
	io.println(f"{sums[0]} and {sums[1]}");
	return 0;
}
```

```text output
6 and 15
```

Cost: one allocation for the results, and a lock taken at most twice per part. The first call also starts the threads.

Read more: [Threads]({{% relref "13-threads" %}}).

### C libraries

`extern fn` declares a function of C. `anti bind` writes the declarations of a whole C header, and `antic --lib` makes a C library of Anti code.

```anti
//! name: absolute
import anti.c;
import anti.io;

extern fn abs(n: c.int) -> c.int;

fn main() -> int
{
	io.println(f"{abs(-5)}");
	return 0;
}
```

```text output
5
```

Cost: the call. A float that the program calculated takes two short instructions more.

Read more: [C interop]({{% relref "17-c-interop" %}}).

### The library and the tool

The standard library reads and writes [files]({{% relref "14-files-time-system" %}}) and saves objects as [JSON]({{% relref "24-json" %}}). It opens a window with [graphics]({{% relref "22-graphics" %}}) and plays [audio]({{% relref "23-audio" %}}). The one tool `anti` builds, runs and [tests]({{% relref "19-tests" %}}) a project, and formats and documents its source. A build for another operating system takes one option and no other installation. A macOS program with a window or sound is the exception on another system. It needs files of Apple, which `anti sdk` packs on a Mac.

Read more: [The standard library]({{% relref "/standard-library" %}}) and [the build tool]({{% relref "/build-tool" %}}).

## Anti beside languages you know

| | Java | C | C++ | Anti |
|---|---|---|---|---|
| Runs as | bytecode on a virtual machine | native code | native code | native code |
| Memory ends | when the collector finds it | at `free` | at the end of a scope or at `delete` | at the end of a block, with its owner or at `delete` |
| A copy of an object | a second reference | its bytes | the copy constructor, which may allocate | refused for a class, the bytes for a struct |
| An absent value | `null` in any reference | `NULL` in any pointer | `nullptr`, or `std::optional` | `none`, in a type with `?` alone |
| An error | an exception | a code you may forget to test | an exception | a result you must handle |
| Overflow of an `int` | wraps | undefined | undefined | stops a dev build, wraps in a release build |
| A generic | one copy that works on references | macros | one copy per use, checked per use | one copy per use, checked once |

## How to learn Anti

[Learn Anti]({{% relref "00-learning-anti" %}}) is the place to start. It builds one program in nine steps, from a line of output to a tested program that saves its data. Each step adds one idea and names the chapter that holds the rest.

Read the chapters in this order the first time, and of each section the part "In short". The numbers are for looking things up later.

| Read | For |
|---|---|
| [Learn Anti]({{% relref "00-learning-anti" %}}) and [chapter 1]({{% relref "01-getting-started" %}}) | the main ideas of the language, and how to build and run |
| Chapters [3]({{% relref "03-values" %}}) to [9]({{% relref "09-classes" %}}) | values, flow, functions, errors, optional values, structs and classes |
| Chapter [11]({{% relref "11-ownership" %}}), then [10]({{% relref "10-generics" %}}) and [12]({{% relref "12-memory" %}}) | who ends each object, then generics and memory |
| What your program needs of [13]({{% relref "13-threads" %}}) to [24]({{% relref "24-json" %}}) | threads, files, collections, C, tests, graphics, sound and JSON |
| Chapters [25]({{% relref "25-memory-model" %}}) to [29]({{% relref "29-a-whole-program" %}}) | how to write programs: where things live in memory, which form to take, how to design a program, and patterns |
| Chapter [2]({{% relref "02-how-antic-works" %}}) | how the compiler works, when you want to know it |

How fast you go depends on what you know.

| You come from | Read first | Then take care with |
|---|---|---|
| Java, C#, Python or JavaScript | [Learn Anti]({{% relref "00-learning-anti" %}}), then [chapter 1]({{% relref "01-getting-started" %}}) and the order above | [Ownership]({{% relref "11-ownership" %}}), since no collector cleans up for you |
| C | [Learn Anti]({{% relref "00-learning-anti" %}}), then chapters 6, 7 and 9 | [Errors]({{% relref "06-errors" %}}) and [Optionals]({{% relref "07-optionals" %}}), which the compiler makes you handle |
| C++ | [chapter 1]({{% relref "01-getting-started" %}}), then chapters 7, 9 and 11 | [Ownership]({{% relref "11-ownership" %}}), since objects of a class are never copied or moved |

A reader who wants to draw goes from [chapter 1]({{% relref "01-getting-started" %}}) to chapters 3, 4, 5 and 7, and then to [chapter 22]({{% relref "22-graphics" %}}).

Three habits help from the first day.

- Run with `anti run`, which has every check on. Build with `--release` when you measure or deliver.
- Read the first error of the compiler and fix that one. It names the line and what it expected.
- Look up a feature in its chapter when a program uses it, and read the part "What it costs" when speed matters.

## Chapters

[Learn Anti]({{% relref "00-learning-anti" %}}) comes first. It builds one program in nine steps and names the chapter behind each.

1. [Getting started]({{% relref "01-getting-started" %}}): Install the package, and write a first program. Programs that read their input and their arguments, and a first project with a test. `anti build` and `anti run`, dev and release, and where the files go.
2. [How antic works]({{% relref "02-how-antic-works" %}}): The passes from source to executable with the files that run them. The source text, the IR of antic and the LLVM module. Dev and release builds, whole-program compilation and the LTO of the runtime. The runtime archive, the allocator and mimalloc on musl, and what an executable holds beside the program. Reading and making the excerpts with the `--dump-*` options and `--keep-llvm`.
3. [Values]({{% relref "03-values" %}}): Types, literals, variables and constants, and the constants the checker refuses for their range. The operators and the order of evaluation. Integers that wrap by `+%` and the overflow checks. Floats, text and bytes and their layout, `f"..."` and its format specifications, pattern literals, tuples and type inference.
4. [Flow]({{% relref "04-flow" %}}): `if`, `while`, `for` over ranges and collections, `switch` on values and on `str` and what they compile to. `break` and `continue`, `defer`, the paths that end a function and the checks of the paths.
5. [Functions]({{% relref "05-functions" %}}): Declaration, parameters, defaults, `never`, the calling convention and inlining. Anonymous functions and closures with their captures, function values and their layout.
6. [Errors]({{% relref "06-errors" %}}): `may fail`, `fail`, `try`, `catch`, `yield` and `catch fatal`, and how an error travels back. Error origins and stack traces and their cost, `assert` and the dev checks. Warnings with their names, `allow`, `--warnings-as-errors`.
7. [Optionals]({{% relref "07-optionals" %}}): Nullable pointers, `?T` of a value and its layout, narrowing, `if let`, `let ... else`, `??` and the refusals of the checker.
8. [Structs and enums]({{% relref "08-structs-enums" %}}): Structs and their layout, `packed` and `align`, unions and bitfields. Enums and the constant expressions of their values, the default `==` and hash.
9. [Classes]({{% relref "09-classes" %}}): Classes and the object in memory, `construct` and `destruct`, fields, methods and dispatch through interfaces. Constants and their bare names, operators and the language hooks, and the descriptor of a class.
10. [Generics]({{% relref "10-generics" %}}): Generic functions and classes, constraints, classes as type arguments, inference through the base classes, and one copy per use. Generics of library files, what can be generic, and the size of the code.
11. [Ownership]({{% relref "11-ownership" %}}): `own`, values and class values, `alloc` and `delete`, teardown, the rules at a call, the safety check `escaping-local`, and what the checker refuses.
12. [Memory]({{% relref "12-memory" %}}): Pointers, slices and views, the aliasing of views, the bounds checks of each mode, `mem.Arena` for texts that end together, and `--memory-checks`.
13. [Threads]({{% relref "13-threads" %}}): `worker fn` and `anti.thread`: a slice worked on in parts, jobs, atomics, locks and channels. What the checker refuses, and how to find mistakes between threads.
14. [Files, time and the system]({{% relref "14-files-time-system" %}}): `anti.fs`, `anti.time`, `anti.random`, `anti.os` and `anti.args`. Files whole and in parts, clocks, random numbers, the environment, the options of a command line, and a whole tool that uses them.
15. [Runtime options]({{% relref "15-runtime-options" %}}): The three options that the runtime of a program takes from its command line.
16. [Collections]({{% relref "16-collections" %}}): `List`, `Map` and `Set`. Their layout, their growth and the cost of each operation in one table. Walking, the change check of dev mode, hashing and its seed, order and equality.
17. [C interop]({{% relref "17-c-interop" %}}): `extern fn`, the C types, the ABI of a call, `anti bind`, `link`, and libraries for C with `--lib`.
18. [The tool]({{% relref "18-the-tool" %}}): Modules, imports and direct imports, visibility across modules, library files, `anti.toml`, dependencies and the lock file, `anti build` and its cache, `anti check`, `anti fmt`, `anti doc`, `anti license`, `anti symbols`.
19. [Tests]({{% relref "19-tests" %}}): `tests` blocks, `anti test`, expected output, and memory checks in tests.
20. [Targets]({{% relref "20-targets" %}}): The six targets, `--target` and `--cpu` and the processor levels, and cross-building. `-g` and debugging, the build id, and what a release build does with LLVM.
21. [Performance]({{% relref "21-performance" %}}): How to judge the cost of a line, and how to find what is slow. One table of the cost of every feature of the guide, with a link to its section. Four programs beside their twins in C, and how to measure your own. Which checks of dev mode a release build drops.
22. [Graphics]({{% relref "22-graphics" %}}): `anti.graphics`. A window, the unit square, shapes and colours. Input and a game loop of fixed steps. A canvas that is moved, turned and scaled, images and fonts. Tests of a drawing without a window, and a complete game.
23. [Audio]({{% relref "23-audio" %}}): `anti.audio`. Tones, sounds from files, volume, pitch and pan, music, tests of what a program plays, and a complete game with sound.
24. [JSON]({{% relref "24-json" %}}): `anti.json`. Saving a value with all it owns and loading it back. What each kind of field becomes, texts of an older version, and a form of your own.
25. [The memory model]({{% relref "25-memory-model" %}}): The places where a thing can lie, and what a copy copies. A program followed line by line, with drawings of its memory. Which lines allocate, when each thing ends, and what threads may share.
26. [Choosing memory]({{% relref "26-choosing-memory" %}}): Every form of memory with when to take it, when not, and its cost. Common problems with their allocations counted, one object with several users, and a loop that allocates nothing.
27. [Designing a program]({{% relref "27-designing-programs" %}}): From a problem to types, functions, errors and modules. Wrong states that cannot be written, logic that can be tested, and a bad program improved step by step.
28. [Patterns]({{% relref "28-patterns" %}}): Answers to problems that return, such as a tree, a state machine, events, undo, a parser and a queue of work. Habits of other languages that do not fit.
29. [A program from start to end]({{% relref "29-a-whole-program" %}}): A command line program of several modules, with its tests and its mistakes. It goes from the idea to the release build.

## How a chapter is built

A section about a feature of the language or the library has these parts, in this order. The first is for a reader who meets the feature, and the others hold the detail. The chapters about the tool, the tests and the targets keep the first part, and describe the rest under headings of their own.

- In short: what the feature is for in plain words, one small program with its output, and what it costs.
- What you know: how Java, C and C++ handle the subject, as far as it bears on the difference.
- The feature: every form, every rule the checker applies, the edge cases and the refusals, with examples that run and examples the checker refuses. A reader who has read it needs no other page to use the feature.
- How antic builds it: what happens when the program runs, first as a model in plain words. Where the value lives: on the stack, in a register, inline in its owner or on the heap. What is copied and what is passed by address. Which indirections a use goes through, and which calls into the runtime it makes. Then the layout in memory, what dev mode adds and what a release build removes. An excerpt of the LLVM IR or the machine code antic produces for an example proves the model. The prose explains the excerpt line by line. A line "Where it lives:" names the source files and functions.
- What it costs: in dev and in release, the bytes per value shown by `size_of`, the heap allocations and the calls into the runtime. The atomic operations and the locks. The checks inserted in each mode, and what a release build gives up without them. The copies of code a use makes. A time comes only from `tests/bench`, beside its C twin. The part closes with the choice: the other forms of Anti that do the same job, and when each is the better one.
- Pitfalls: where the feature behaves other than a programmer of each of the three languages expects.

A chapter about modules of the standard library has the part "How it works" in place of "How antic builds it". antic builds a library as it builds any code.

[Chapter 2]({{% relref "02-how-antic-works" %}}) explains the passes of antic, the model that part builds on and how to read an excerpt.

Every `anti` block of a page compiles, every program prints what its output block shows, and every excerpt stands in the code antic writes. The test `guide_examples` of the suite checks each page. The overview, `docs/anti-syntax-overview.md` of the repository, shows every form of the language on one page.
