---
title: "The Anti programmer's manual"
description: "What Anti is, a tour of its features with examples, how to learn the language, and a list of the chapters."
summary: "An introduction to Anti: what the language is, a tour of its features with examples you can run, how to start learning, and what each chapter is about."
date: 2026-10-11T08:10:24+02:00
lastmod: 2026-12-28T18:00:00+01:00
draft: true
weight: 1
tags: [compilers, programming-languages]
keywords: [Anti language, introduction, manual, learn Anti, compiler, performance, Java, C, C++]
---

Anti is a programming language for writing fast programs. The compiler turns your source code into a native executable, which runs directly on the computer. No virtual machine is needed.

Anti has classes, interfaces, generics and closures, much like Java and C++. It has no garbage collector. The code itself determines when memory is freed, and the compiler inserts most of that work for you. When a function can fail, the compiler makes you handle the error.

This manual describes every feature of the language. For each feature you read what it is for, how to use it and how the compiler implements it. You also read how much memory and work it takes when the program runs. The examples are complete programs that you can copy and run.

This page gives a short overview. If you want to learn the language step by step, start with [Learn Anti]({{% relref "00-learning-anti" %}}).

## Reasons to learn Anti

Learning a language takes time, so you want to know what you get in return. These are the main reasons to learn Anti.

- **You write fast programs without managing all memory by hand.** Your program runs as native code, like a program in C. The compiler adds most of the code that frees memory. No garbage collector interrupts your program, which matters in a game or in audio.
- **You spend less time searching for bugs.** The compiler refuses a program that ignores an error or uses a value that may be missing. In many languages you find these mistakes when a user reports a crash. In Anti you find them before the program runs for the first time.
- **You know what your code costs.** This manual tells you for every feature how much memory and work it takes. When a program is too slow, you can find out why.
- **You can give your program to anyone.** The result is one executable file, and the user normally installs nothing else. You can also build it for macOS, Linux and Windows from one computer.
- **Graphics and sound are part of Anti.** With `import anti.graphics;` your program opens a window and draws shapes, text, images and animated figures. You do not search for a graphics library, install it or set it up. You can build the same source code for macOS, Linux and Windows, and the result is a native program without a virtual machine. Read more in [Graphics]({{% relref "22-graphics" %}}).
- **You can start right away.** One download contains the compiler, the build tool, the test tool and the standard library. Your first game needs no other packages.
- **You can use what you already know.** Classes, interfaces, generics and closures work much as in Java and C++. You can also call existing C libraries.

Here is a call that ignores an error. The function `save` can fail, but `main` does nothing with that. The program does not compile.

```anti refused
//! error: `save` may fail and its error is not handled
fn save(points: int) -> int may fail
{
	if points < 0 {
		fail "points cannot be negative";
	}
	return points;
}

fn main() -> int
{
	save(-1);
	return 0;
}
```

In the correct version, `main` handles the error with `catch`.

```anti
//! name: handled
import anti.io;

fn save(points: int) -> int may fail
{
	if points < 0 {
		fail "points cannot be negative";
	}
	return points;
}

fn main() -> int
{
	let saved = save(-1) catch e {
		io.println(f"not saved: {e.message}");
		yield 0;
	};
	io.println(f"points saved: {saved}");
	return 0;
}
```

```text output
not saved: points cannot be negative
points saved: 0
```

The block after `catch` runs only if `save` fails. It prints the message of the error. Then `yield 0` gives `saved` the value 0, and the program continues on the next line. If `save` succeeds, the block is skipped and `saved` contains the points.

### What you do not find in any of the three

- **A native program can draw in a window with only the standard library.** Java has graphics too, but its programs need a virtual machine. The standard libraries of C and C++ have no graphics, so there you choose a library and add it to your build for each system.
- **The compiler refuses every ignored error.** Java checks this for some exceptions, but not for a `RuntimeException`.
- **A function declares that it stores a pointer.** It does so with the word `keep`. If you pass the address of a local variable to such a function, the compiler gives an error. In C and C++ this mistake often shows up later, as a crash. Read more in [Ownership]({{% relref "11-ownership#passing-pointers-to-a-function" %}}).
- **The compiler checks text patterns.** A mistake in a regular expression such as `re"[0-9+"` is a compiler error. In the other languages you normally find out when the program runs.
- **`anti run` looks for memory mistakes.** It stops when your program uses memory that was already freed, and it reports memory that you forgot to free. For C and C++ you have to set up a separate check for this.
- **One tool can build for six kinds of computer.** These are macOS, Linux and Windows, each on arm64 and x86_64. You do not install a compiler or libraries for the other systems. The only exception is a macOS program with a window or sound, which needs files from Apple.

### If you know Java

- **Your program is one executable file.** The user does not need a Java runtime. The small project of [chapter 1]({{% relref "01-getting-started" %}}) is about 51 KB as a release build on a Mac.
- **There is no garbage collector.** Your program never pauses to clean up memory. An object is destroyed at a fixed moment that you can see in the code.
- **Data takes less space.** A `List` of structs stores the structs next to each other. A Java `ArrayList` stores references, and every object is a separate block of memory. An `int` in a `List` needs no wrapper object such as `Integer`.
- **A normal pointer is never `null`.** If a value can be missing, you see it in the type, and the compiler makes you check it.
- **You call C libraries directly.** You declare the function and call it.

### If you know C

- **Most memory is freed for you.** An object in a variable is destroyed at the end of its block, together with everything it owns. The compiler adds the code for that.
- **You cannot forget to check an error.** In C you can ignore the return value of a function. In Anti the compiler does not accept that for a function that may fail.
- **You get classes, interfaces, generics and closures.** The standard library has lists, maps, threads, files and JSON.
- **Calculations have a defined result.** If an `int` becomes too large in C, anything may happen. In Anti a dev build stops with a message, and a release build starts again at the lowest value.
- **There are no header files and no preprocessor.** You import a module by its name.

### If you know C++

- **An assignment never reserves memory.** In C++ `a = b` can call a copy constructor or an assignment operator that reserves memory. In Anti an assignment copies a struct byte by byte. The compiler does not let you copy an object of a class.
- **Errors are visible.** In C++ any function can throw an exception, and the call does not show it. In Anti the declaration says `may fail`, and the call says `try` or `catch`.
- **Generic code is checked where you write it.** A mistake in a C++ template often shows up only when somebody uses the template. Anti checks a generic function once, for all types that it allows.
- **There is less to write for a class.** Anti has no copy constructors, move constructors or header files.

### What you should know before you start

The compiler finds many mistakes with memory, but not all of them. For example, it does not see that you use an object after you deleted it. `anti run` and `anti test` find such a mistake when it happens. A release build has no checks for speed reasons, so it does not notice an index past the end of an array. Java does notice that in every program.

Anti is also a young language. Java, C and C++ have far more libraries, tools and people who can answer your questions.

### The languages side by side

| | Java | C | C++ | Anti |
|---|---|---|---|---|
| The program runs as | bytecode on a virtual machine | native code | native code | native code |
| Memory is freed | by the garbage collector | when you call `free` | at the end of a block, or when you call `delete` | at the end of a block, together with its owner, or when you call `delete` |
| Assigning an object | gives a second reference to the same object | copies the bytes | calls the copy constructor, which may reserve memory | copies a struct, and is not allowed for an object of a class |
| A missing value | `null`, possible for every reference | `NULL`, possible for every pointer | `nullptr` or `std::optional` | `none`, only possible if the type starts with `?` |
| An error | an exception | often a return value that you can forget to check | an exception | a result that you must handle |
| An `int` that becomes too large | starts again at the lowest value | undefined behaviour | undefined behaviour | stops a dev build, starts again at the lowest value in a release build |
| Graphics in a window | in the libraries of Java, on the virtual machine | a separate library | a separate library | in the standard library, in native code |
| Generic code | one copy that works on references | macros | one copy for each type, checked for each type | one copy for each type, checked once |

## A first look

This program keeps a list of scores and prints the highest one.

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

This small program already uses many features of the language.

- `import` makes the functions and types of another module available. Anti has no header files and no preprocessor.
- `Score` is a struct. It groups a name and its points into one value.
- `let` declares a variable. You do not have to write its type, because the compiler sees it from the value. Here `scores` is a `List<Score>`.
- `?Score` is the type of a value that is either a `Score` or nothing. You must check that there is a score before you can use it. Otherwise the program does not compile.
- `scores.get(0)` returns the first score. Its type is `?Score`, because the list can be empty. With `let ... else` you say what happens in that case. Here the function returns `none`.
- `&scores` passes the address of the list to `best`. The list itself is not copied.
- `f"{winner.name}"` is a text with values filled in. `io.println` prints it.
- The list uses memory. The compiler adds the code that frees it at the end of `main`, so you do not write anything for it.

## The ideas behind Anti

### Little happens behind your back

Reserving memory takes time, so it helps to know where your program does it. In Anti you ask for memory with the word `alloc`. A library function that reserves memory says so in its documentation. An assignment such as `a = b` and the call of a function never reserve memory by themselves.

There are two exceptions. A `fail` with a text reserves memory for the error. A pattern such as `re"[0-9]+"` reserves its memory once, before `main` starts.

[Chapter 21]({{% relref "21-performance" %}}) has a table with the cost of every feature.

### Every object has one owner

Memory that a program reserves must be freed at some point. In Java the garbage collector does this while the program runs. In Anti every object has one owner, and the object is destroyed together with its owner. The owner can be a variable or a field that is marked with `own`. The compiler adds the code that destroys the object.

You can also reserve memory without giving it an owner. Then you free it yourself with `delete`.

### Missing values and errors cannot be ignored

In many languages any reference can be `null`, and you find out when the program crashes. In Anti a normal pointer always points to something. If a value can be missing, its type starts with a `?`. If a function can fail, its declaration says `may fail`. The compiler gives an error when your code ignores one of these.

### One build for development and one for release

While you work on a program, you use a dev build. It checks for mistakes while the program runs, such as reading past the end of an array. When it finds one, it stops and tells you the line. A release build leaves these checks out and is optimized for speed.

`anti run` and `anti test` also find memory that you forgot to free, and memory that you use after it was freed.

### You can use C libraries

An Anti program can call functions of a C library directly. Functions are called in the same way as in C, and a struct has the same layout in memory. Text is the exception. C expects a text in another form, so you convert a `str` with `text.to_c` first.

## A tour of the features

Each part below shows one feature with an example. It also says what the feature costs, and which chapter explains it in full.

### Values and text

A number type has the same size on every computer. An `int` has 64 bits, a `u8` has 8 bits, and an `f64` is a floating point number of 64 bits. Anti never converts one number type to another by itself. You write the conversion with `as`. The type `str` is for text, which is stored as UTF-8. A tuple such as `(3, "ann")` groups a few values without giving the group a name.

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

Cost: a local variable is stored in a register of the processor or on the stack. A `str` is 16 bytes: the address of the text and its length. When you pass a `str` to a function, only these 16 bytes are copied. The text itself stays where it is.

Read more: [Values]({{% relref "03-values" %}}).

### Flow

`if`, `while`, `for` and `switch` work much as in Java and C, but you write no parentheses around the condition. A `switch` on an enum must handle every value of the enum, or have an `else`. If you later add a value to the enum, the compiler shows you every `switch` without an `else` that must be extended. A statement after `defer` runs at the end of the block, even if the block ends early with a `return`.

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

Cost: only comparisons and jumps. No memory is reserved. A `switch` on a `str` compares texts.

Read more: [Flow]({{% relref "04-flow" %}}).

### Functions and closures

You write the type of every parameter of a function. The last parameters can have a default value. You can also write a small function at the place where you need it, such as `fn(a, b) { return a.points > b.points; }`. Such a function can use and change the variables around it, and is then called a closure.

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

The program imports `List` from the module `anti.collection`. You can then also use the other functions of that module, with `collection.` in front of the name. `collection.sort_by` is one of them.

Cost: a function call is the same as a call in C. A closure takes 16 bytes on the stack, plus 8 bytes for each variable it uses. No heap memory is reserved for it.

Read more: [Functions]({{% relref "05-functions" %}}).

### Optional values

A value of type `?T` is either a `T` or `none`. There are three common ways to use one. `if let` runs a block only if there is a value, and gives the value a name. `??` gives a default for when there is no value. `let ... else` leaves the function, the loop or the block when there is no value.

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

If you use the value without checking it first, the compiler gives an error.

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

Cost: no heap memory is reserved. An optional pointer is as large as a normal pointer. Every other `?T` is a few bytes larger than the value.

Read more: [Optionals]({{% relref "07-optionals" %}}).

### Errors

A function marked `may fail` returns either a result or an error. When you call it, you choose what happens with the error. `try` passes the error on to the function that called yours. `catch` handles it on the spot. The compiler does not accept a call without one of the two.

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

Cost: when nothing goes wrong, a call takes one extra comparison and one branch. When a function fails, the program reserves memory twice: for the error and for its message. A dev build does so two more times, for the stack trace.

Read more: [Errors]({{% relref "06-errors" %}}).

### Structs, enums and classes

A struct is a value, like a number. When you assign a struct to another variable, you get a copy.

An object of a class is never copied. It stays at the same place in memory, and other code uses it through a pointer. A class can extend another class. You can write a function `construct` that runs when an object is made, and a function `destruct` that runs when it is destroyed.

An interface is a list of functions. A class or a struct that has these functions declares this with `implements`. A function that accepts the interface then works with all of them. In the example, `show` prints the area of any `Shape`.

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

Cost: a struct contains only its own fields. An object of a class has one extra pointer of 8 bytes at its start. When you call a function through an interface, the program first looks up in a table which function to run. A release build skips this step when only one function is possible.

Read more: [Structs and enums]({{% relref "08-structs-enums" %}}) and [Classes]({{% relref "09-classes" %}}).

### Ownership and memory

An object that you declare with `let` is destroyed at the end of its block. An object in an `own` field is destroyed together with the object that has the field. An object that you make with `alloc`, without giving it an owner, is destroyed when you call `delete`.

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

The cover belongs to the book, so it is destroyed together with the book at the end of `main`. The loose page has no owner, so the program calls `delete` itself.

A function cannot return a pointer to its own local variable, because that variable no longer exists after the function returns. The compiler reports this mistake.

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

Cost: `alloc` calls `malloc` once, and `delete` calls `free` once. A pointer is an address of 8 bytes. Anti does not count how many pointers refer to an object.

Read more: [Ownership]({{% relref "11-ownership" %}}) and [Memory]({{% relref "12-memory" %}}).

### Generics

A generic function or class works with many types. You can say what a type must be able to do. In the example, `T: lt` means that values of the type `T` can be compared with `<`.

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

Cost: the compiler makes a separate copy of the function for each type you use it with. Such a copy is as fast as a function you write for that type by hand. A release build merges copies that turn out to be the same.

Read more: [Generics]({{% relref "10-generics" %}}).

### Collections

The standard library has three collections. A `List` holds elements in a row, a `Map` finds a value by its key, and a `Set` holds each element once. All three remember the order in which you added the elements.

Cost: an empty collection reserves no memory. When a list is full, it reserves twice as much space. Reading an element takes the same time in a short list as in a long one. A `Map` and a `Set` use a hash table, so they do not search through all elements.

Read more: [Collections]({{% relref "16-collections" %}}).

### Threads

A program can do several things at the same time by using threads. A function that runs on another thread is declared with `worker fn`. Two threads that change the same data can damage it. The compiler therefore checks which parameters a worker takes, and it does not let the worker use variables of the module. It does not check the functions that the worker calls.

In the example, `thread.parallel` splits six numbers into parts of three and adds up each part on its own.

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

Cost: memory is reserved once, for the results. Each part takes a lock at most twice. The first call also starts the threads.

Read more: [Threads]({{% relref "13-threads" %}}).

### C libraries

With `extern fn` you declare a function that is written in C, and then you can call it. For a larger library, `anti bind` reads the C header and writes these declarations for you. It also works the other way round: `antic --lib` makes a library from your Anti code that a C program can use.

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

Cost: only the call itself. If you pass a floating point number that the program calculated, two short instructions are added.

Read more: [C interop]({{% relref "17-c-interop" %}}).

### The library and the tool

The standard library can read and write [files]({{% relref "14-files-time-system" %}}) and save objects as [JSON]({{% relref "24-json" %}}). It can also open a window for [graphics]({{% relref "22-graphics" %}}) and play [audio]({{% relref "23-audio" %}}).

You use one tool for everything: `anti`. It builds, runs and [tests]({{% relref "19-tests" %}}) your project. It also formats your source code and makes documentation from it.

You can build a program for another operating system without installing anything else. There is one exception. To build a macOS program with a window or sound on another system, you need files from Apple. You collect these on a Mac with `anti sdk`.

Read more: [The standard library]({{% relref "/standard-library" %}}) and [the build tool]({{% relref "/build-tool" %}}).

## How to learn Anti

Start with [Learn Anti]({{% relref "00-learning-anti" %}}). You build one program in nine steps. It starts with one line of output and ends as a tested program that saves its data. Every step introduces one new idea and tells you which chapter to read for more.

After that, read the chapters in the order below. Most sections start with a part called "In short". The first time, you only need to read those parts. You can look up the rest when you need it.

| Read | To learn about |
|---|---|
| [Learn Anti]({{% relref "00-learning-anti" %}}) and [chapter 1]({{% relref "01-getting-started" %}}) | the main ideas of the language, and how to build and run a program |
| Chapters [3]({{% relref "03-values" %}}) to [9]({{% relref "09-classes" %}}) | values, flow, functions, errors, optional values, structs and classes |
| Chapter [11]({{% relref "11-ownership" %}}), then [10]({{% relref "10-generics" %}}) and [12]({{% relref "12-memory" %}}) | when objects are destroyed, then generics and memory |
| The chapters you need from [13]({{% relref "13-threads" %}}) to [24]({{% relref "24-json" %}}) | threads, files, collections, C, tests, graphics, sound and JSON |
| Chapters [25]({{% relref "25-memory-model" %}}) to [29]({{% relref "29-a-whole-program" %}}) | how to design and write a whole program |
| Chapter [2]({{% relref "02-how-antic-works" %}}) | how the compiler works, if you are curious |

Where you start can also depend on the languages you know.

| You know | Read first | Pay attention to |
|---|---|---|
| Java, C#, Python or JavaScript | [Learn Anti]({{% relref "00-learning-anti" %}}), then [chapter 1]({{% relref "01-getting-started" %}}) and the order above | [Ownership]({{% relref "11-ownership" %}}), because Anti has no garbage collector |
| C | [Learn Anti]({{% relref "00-learning-anti" %}}), then chapters 6, 7 and 9 | [Errors]({{% relref "06-errors" %}}) and [Optionals]({{% relref "07-optionals" %}}), because the compiler makes you handle both |
| C++ | [chapter 1]({{% relref "01-getting-started" %}}), then chapters 7, 9 and 11 | [Ownership]({{% relref "11-ownership" %}}), because an object of a class is never copied or moved |

If you want to draw on the screen, read [chapter 1]({{% relref "01-getting-started" %}}), then chapters 3, 4, 5 and 7, and then [chapter 22]({{% relref "22-graphics" %}}).

Three tips for the first days:

- Run your program with `anti run`, because it checks for the most mistakes. Use `--release` when you measure the speed or give the program to others.
- When the compiler reports several errors, start with the first one. It shows the line and says what is wrong.
- Read the part "What it costs" of a section only when speed matters to you.

## Chapters

Start with [Learn Anti]({{% relref "00-learning-anti" %}}), which builds one program in nine steps.

1. [Getting started]({{% relref "01-getting-started" %}}): Install Anti, write your first program and set up a project with a test.
2. [How antic works]({{% relref "02-how-antic-works" %}}): The steps the compiler takes from your source code to an executable. How to look at the result of each step.
3. [Values]({{% relref "03-values" %}}): Numbers, text, bytes, variables, constants, operators and tuples. How to put values into a text with `f"..."`.
4. [Flow]({{% relref "04-flow" %}}): `if`, `while`, `for`, `switch`, `break`, `continue` and `defer`.
5. [Functions]({{% relref "05-functions" %}}): Parameters, default values, closures, and functions that you store in a variable.
6. [Errors]({{% relref "06-errors" %}}): Functions that can fail, and how you handle or pass on an error. Stack traces, `assert`, and the warnings of the compiler.
7. [Optionals]({{% relref "07-optionals" %}}): Values that can be missing, and how you check for them.
8. [Structs and enums]({{% relref "08-structs-enums" %}}): How to group values, how a struct is stored in memory, and types with a fixed set of values.
9. [Classes]({{% relref "09-classes" %}}): Objects with fields and methods, base classes, interfaces, and your own operators.
10. [Generics]({{% relref "10-generics" %}}): Functions and classes that work with many types.
11. [Ownership]({{% relref "11-ownership" %}}): Who destroys an object, and when. `alloc`, `delete`, `own`, and the mistakes that the compiler finds.
12. [Memory]({{% relref "12-memory" %}}): Pointers, slices, and `mem.Arena` for many texts that you free at the same moment. How to find memory mistakes with `--memory-checks`.
13. [Threads]({{% relref "13-threads" %}}): Doing several things at the same time, with workers, jobs, locks, atomics and channels.
14. [Files, time and the system]({{% relref "14-files-time-system" %}}): Reading and writing files, clocks, random numbers, and the options of a command line.
15. [Runtime options]({{% relref "15-runtime-options" %}}): Three options that every Anti program accepts on its command line.
16. [Collections]({{% relref "16-collections" %}}): `List`, `Map` and `Set`, and the cost of each operation.
17. [C interop]({{% relref "17-c-interop" %}}): Calling C from Anti, and making a library in Anti that C can use.
18. [The tool]({{% relref "18-the-tool" %}}): Modules, projects, dependencies and every command of `anti`.
19. [Tests]({{% relref "19-tests" %}}): How to write tests and run them.
20. [Targets]({{% relref "20-targets" %}}): Building for another operating system or processor, and debugging.
21. [Performance]({{% relref "21-performance" %}}): How to find out what is slow, and a table with the cost of every feature.
22. [Graphics]({{% relref "22-graphics" %}}): Opening a window, drawing, images, fonts, input, and a complete game.
23. [Audio]({{% relref "23-audio" %}}): Tones, sound files, music, and a complete game with sound.
24. [JSON]({{% relref "24-json" %}}): Saving objects as JSON and loading them again.
25. [The memory model]({{% relref "25-memory-model" %}}): Where your data is stored, what is copied and when memory is freed. One program is explained line by line, with drawings.
26. [Choosing memory]({{% relref "26-choosing-memory" %}}): The different ways to store data, and how to choose between them.
27. [Designing a program]({{% relref "27-designing-programs" %}}): How to get from a problem to types, functions and modules. A bad program is improved step by step.
28. [Patterns]({{% relref "28-patterns" %}}): Solutions for common problems, such as a tree, a state machine, undo and a parser.
29. [A program from start to end]({{% relref "29-a-whole-program" %}}): A complete command line program, from the idea to the release build.

## How a chapter is built

Most sections about a feature have the same parts, in the same order.

- **In short**: what the feature is for, with a small program.
- **Compared with Java, C and C++**: how Java, C and C++ do the same thing.
- **All the rules**: every way to use it, every rule, and examples of code that the compiler does not accept.
- **How the compiler implements it**: what the compiler makes of your code, and where the data is stored in memory. You can skip this part if you only want to use the feature.
- **What it costs**: how much memory and extra work the feature takes, in a dev build and in a release build. It ends with advice on when to choose something else.
- **What to watch out for**: where the feature may surprise you if you know Java, C or C++.

Chapters about the standard library have a part "How it works" in place of "How the compiler implements it". The chapters about the tool, tests and targets have their own headings after "In short".

All examples in this manual are tested. Every program compiles and prints the output that is shown below it. In examples of mistakes, the first line shows the error message of the compiler.

If you want to see all the syntax of the language on one page, read `docs/anti-syntax-overview.md` in the repository.
