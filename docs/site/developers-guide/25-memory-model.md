---
title: "The memory model"
description: "Where a running program stores its data, what a copy copies, which lines reserve memory, and when each object is destroyed."
summary: "How the memory of a running program works: values and addresses, the three places where data can be stored, a program followed line by line, what each type is made of, the lines that reserve memory, the ways an address goes wrong and what threads may share."
date: 2026-12-26T09:00:00+01:00
lastmod: 2026-12-27T12:00:00+01:00
draft: true
weight: 250
tags: [compilers, programming-languages]
keywords: [memory model, stack, heap, lifetime, addresses, threads]
---

In Java or Python you create an object and never think about its memory again. The object is stored somewhere, and a garbage collector frees it at some later moment. You can write good programs for years without asking where or when.

In Anti you decide both: where an object is stored, and when its memory is freed. A few rules cover every case, and this chapter explains them. When you know them, you can look at a line of code and say three things about it. You know what it copies, whether it reserves memory, and when its result is destroyed.

This chapter explains how memory works. [Chapter 26]({{% relref "26-choosing-memory" %}}) helps you choose the right way to store something for a given problem. The complete rules are in [chapter 11]({{% relref "11-ownership" %}}) and [chapter 12]({{% relref "12-memory" %}}), and this chapter links to them.

| You want to | Section |
|---|---|
| know what `=`, a call and a `return` copy | [Values and addresses](#values-and-addresses) |
| know where something is stored and how large it may be | [Where data is stored](#where-data-is-stored) |
| see how the memory of a program changes line by line | [A program, step by step](#a-program-step-by-step) |
| know what a slice or a pointer consists of | [What each type is made of](#what-each-type-is-made-of) |
| find the lines that reserve memory | [The lines that reserve heap memory](#the-lines-that-reserve-heap-memory) |
| know when something is destroyed, and which mistakes are possible | [How long an object exists](#how-long-an-object-exists) |
| use memory from more than one thread | [Memory and threads](#memory-and-threads) |

## Values and addresses

The memory of a computer is a long row of bytes. Each byte has a number, which is called its address. An `int` uses 8 bytes next to each other. The address of the `int` is the address of the first of these bytes.

A variable is a name for some of those bytes. After `let n = 5;`, the name `n` refers to 8 bytes that contain the number 5. The variable is the number itself. There is no separate object somewhere else that contains the number.

A pointer is a variable that contains an address. The expression `&n` gives you the address of `n`, and its type is `*int`. The pointer is a variable of its own, so it uses another 8 bytes.

To get from the pointer to the value, you write a star. If `p` contains the address of `n`, then `*p` is `n`, and `*p = 6;` changes `n`. You need no star to reach a field. If `who` is a pointer to a player, you write `who.score`.

```text
let n = 5;          n   [ 5 ]
let p = &n;         p   [ address of n ] ----> n
```

So there are two kinds of variables. Some contain the data itself, and some contain the address of the data. Most questions about memory come down to which of the two you have. This table shows it for each type. A slice in the second column refers to a row of elements that is stored somewhere else, such as a part of an array.

| The variable contains the data itself | The variable contains an address |
|---|---|
| a number, a `bool`, a `char`, an enum | a pointer `*T` and `?*T` |
| a struct, a tuple, an array `[4]int`, a `?int` | a slice `[]T` and a `str`, which also contain a length |
| an object of a class in a `let`, also a `List`, a `Map` and a `Builder` | a pointer to an interface |

Java and Python have one rule for all objects: a variable contains the address of the object. In Anti the type tells you which kind you have. A variable of type `Point` contains the point, and a variable of type `*Point` contains the address of a point.

There is another difference with Java and Python. There an object is kept as long as some variable refers to it. In Anti a pointer does not keep an object in memory. The object can be destroyed while a pointer still contains its address.

### What a copy copies

An assignment with `=`, an argument of a call and a `return` all do the same thing. They copy the bytes of the variable, and nothing else. None of your functions runs for the copy, and no memory is reserved on the heap. The heap is the memory that a program asks for while it runs, and [The heap](#the-heap) explains it.

What such a copy means depends on what the bytes are. If they are the data, you get a second copy of the data. If they are an address, you get a second address of the same data. The program below copies one variable of each kind and then changes something through the copy.

```anti
//! name: copies
import anti.io;

struct Point { x: int, y: int }

class Player
{
	pub score: int = 0,
}

fn moved(p: Point) -> Point
{
	p.x += 100;
	return p;
}

fn reward(who: *Player)
{
	who.score += 10;
}

fn main() -> int
{
	let a = Point { x: 1, y: 2 };
	let b = moved(a);
	io.println(f"struct: a.x {a.x}, b.x {b.x}");

	let row = [1, 2, 3];
	let other = row;
	other[0] = 50;
	io.println(f"array:  row[0] {row[0]}, other[0] {other[0]}");

	let part = row[0..2];
	let same = part;
	same[0] = 70;
	io.println(f"slice:  row[0] {row[0]}, part[0] {part[0]}");

	let ann = Player { };
	let again = &ann;
	reward(again);
	reward(&ann);
	io.println(f"object: score {ann.score}");
	return 0;
}
```

```text output
struct: a.x 1, b.x 101
array:  row[0] 1, other[0] 50
slice:  row[0] 70, part[0] 70
object: score 20
```

- The struct: the function `moved` gets its own copy of the point. It changes that copy and returns it. The variable `a` keeps its old value, so `a.x` is still 1.
- The array: `other` is a second array. The array contains its elements, so copying the array copies all of them. The change of `other[0]` has no effect on `row`.
- The slice: `same` is a second slice, but a slice contains only an address and a length. Both slices refer to the elements of `row`. So the 70 appears in `row` and in `part` as well.
- The object: `again` contains the address of `ann`, and `&ann` is the same address. Both calls of `reward` therefore change the same player, and the score becomes 20.

An object of a class can never be copied. The reason is that an object may own memory. With two copies, both would free the same memory when they are destroyed. For `let copy = ann;` the compiler gives an error and tells you to pass `&x` instead. [What is copied and what is not]({{% relref "11-ownership#what-is-copied-and-what-is-not" %}}) shows every place where such a copy is not allowed.

The next table shows how many bytes one copy moves, and what you have afterwards.

| The type | Bytes copied | After the copy you have |
|---|---:|---|
| `int` | 8 | two numbers |
| `struct Point { x: int, y: int }` | 16 | two points |
| `[1000]int` | 8000 | two arrays |
| `str`, `[]T` | 16 | two addresses with a length, which refer to the same text or elements |
| `*T` | 8 | two addresses of the same data |
| an object of a class | | nothing, because the compiler gives an error |

This matters when you choose the type of a parameter. A call of `fn total(xs: [1000]int)` copies 8000 bytes. A call of `fn total(xs: []int)` copies 16 bytes and works on the same numbers.

## Where data is stored

A program stores its data in one of three places. The place decides how long the data exists and who frees it.

- Memory that exists for the whole run of the program. It contains literals and module variables. A literal is a value that you write in the source, such as `"ann"`. A module variable is a variable outside every function.
- The frames. Each call of a function has a frame, which contains the local variables of that call.
- The heap. It contains the memory that `alloc` and the library ask for.

```text
memory of the whole run    literals, constants, module variables

frames                     one per call that runs now
  main                       its locals: numbers, structs, arrays, objects
  load                       its locals

heap                       blocks of `alloc` and of the library
```

A field of an object is stored inside that object, so it is in the same place as the object. Each thread has its own frames.

### The frame of a function

A frame is the memory that one call of a function uses while it runs. It contains the parameters and the local variables of that call. When the function calls another function, a new frame is added after the frame of the caller. When a function returns, its frame is removed.

So the frame that was added last is always removed first. Programmers call such a row a stack, and this part of the memory is called the stack. In the drawing, the newest frame is at the bottom.

```text
main calls load, load calls trim

main    [ path ][ count ]
load    [ name ][ room, 4096 bytes ]
trim    [ low ][ high ]              <- the newest, the first to go
```

- **How you use it.** You declare a variable with `let`. Numbers, structs, arrays and objects of a class are all stored in the frame when you declare them this way.
- **When it is freed.** A local variable exists until the closing brace of its block. If it is an object of a class with a `destruct` function, that function runs there. Then everything the object owns is deleted. This work is called the teardown of the object. The memory of the whole frame is released when the function returns.
- **What it costs.** The program reserves the whole frame in one step at the start of the call, by changing one address. This takes the same time for one local variable as for many. No memory is requested from the heap.
- **How large it may be.** The operating system sets a limit for all frames of a thread together. On macOS the first thread gets about 8 megabytes, and every other thread gets 512 kilobytes. Other systems have other limits.

There are two common ways to reach that limit. One is a local variable that is too large. The other is a function that calls itself too many times, as `deep` can do here:

```anti
fn deep(n: int) -> int
{
	let room: [100]int = [n; 100];
	if n == 0 {
		return 0;
	}
	return deep(n - 1) + room[n % 100];
}
```

`[n; 100]` is an array of 100 elements that all have the value `n`. So `room` uses 800 bytes, and each call of `deep` has its own `room`. None of these calls can finish before the call that it made has returned. That is no problem for `deep(1000)`. For `deep(100000000)` the stack is far too small.

You see the mistake when you use `anti run`. It makes a dev build, which is a build with extra checks for use during development. It also turns on the memory checks, which you can turn on for other commands with `--memory-checks`. The reports of these checks start with the name AddressSanitizer or LeakSanitizer. For a call that goes too deep, the report starts like this. It is shortened here:

```text
==66765==ERROR: AddressSanitizer: stack-overflow on address 0x00016d5d3ed0
    #0 0x00010203098c in com.example.depth.deep com/example/depth.anti:3
    #1 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
    #2 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
    #3 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
```

The same line appears again and again, because `deep` calls itself on that line. When you see such a report, look for a function that never stops calling itself.

A release build, which is the build that you give to others, prints no such report. The operating system ends the program, and your shell prints `Segmentation fault`. If it happened in a worker, which is a function that runs on another thread, the shell prints `Bus error`. Your program cannot handle this with a `catch`.

So keep local variables small. A few kilobytes are never a problem, and in `main` you can go up to 100 kilobytes. Store larger data on the heap.

### Data that exists as long as the program runs

Some data is part of the program itself. It exists before `main` starts, and it stays until the program ends. There are three kinds.

- **A literal**, such as `"ann"`. Its bytes are in the program file and are loaded into memory that cannot be changed. A `str` with that text contains the address of those bytes. So you can store this `str` anywhere, and it stays valid until the program ends.
- **A constant**, such as `const LIMIT: int = 64;`. A constant number is not stored in memory at all. The compiler writes the number into each instruction that uses it. So a constant number has no address, and the compiler gives an error for `&LIMIT`.
- **A module variable**, such as `let calls: int = 0;` outside every function. It exists once for the whole run, and every function of the module can read and change it. If you write `pub` in front of it, other modules can do that too.

The next program uses two module variables. The function `price` remembers the prices it has calculated, so it does not calculate the same price twice.

```anti
//! name: whole_run
import anti.io;

struct Slot { id: int = -1, price: int = 0 }

const SLOTS: int = 4;

pub let calls: int = 0;
pub let slots: [SLOTS]Slot = [Slot { }; SLOTS];

fn price(id: int) -> int
{
	let slot = &slots[id % SLOTS];
	if slot.id != id {
		calls += 1;
		slot.id = id;
		slot.price = id * id;
	}
	return slot.price;
}

fn main() -> int
{
	let sum = 0;
	for id in [3, 3, 5, 3, 5] {
		sum += price(id);
	}
	io.println(f"sum {sum}, computed {calls} times");
	return 0;
}
```

```text output
sum 77, computed 2 times
```

The array `slots` keeps up to four prices between the calls of `price`. A local variable of `price` could not do that, because it is gone when the function returns. The program asks for a price five times, but there are only two different numbers, 3 and 5. So `calls` is 2 at the end.

The function returns a number and not the address of a slot. The caller gets its own copy of the number, so nobody has to free anything.

A module variable reserves no heap memory, and it is never destroyed. Its first value must be a constant expression, which the compiler can calculate. You cannot start it with the result of a call. This leads to three limits.

- A module variable cannot be an object of a class. The compiler says "a module variable holds no class value". This also rules out a `List` and a `Map`. The reason is that an object needs a teardown, and a module variable has no block at whose end the teardown could run.
- A pointer in a module variable has the type `?*T` and starts as `none`. Later you can store the address of heap memory in it. You still have to free that memory yourself with `delete`.
- One array in the value of a module variable can have at most 1,048,576 elements. For a longer array the compiler gives an error.

### The heap

The heap is the memory that a program asks for while it runs. One piece of heap memory is called a block. The program gets a block from the allocator, and later gives it back. The allocator is the code that keeps track of which bytes are in use. It is a part of the C library, a set of basic functions that every Anti program uses.

- **How you use it.** You write `alloc`, or you call a library function that reserves memory. [The lines that reserve heap memory](#the-lines-that-reserve-heap-memory) lists them.
- **When it is freed.** The block is freed when `delete` is called for it, and never earlier. The end of a block of code does not free it, and neither does a `return`. This is why you use the heap: an object there can exist longer than the function that made it.
- **Who frees it.** Either your program calls `delete`, or an object does it. An object deletes what its `own` fields point to. An `own` field is a field that is marked with the word `own`.
- **What it costs.** One call of the allocator to get the block, and one call to give it back. The allocator also stores some information about each block, which uses a few extra bytes.
- **How large it may be.** As large as the operating system allows. That is far more than a frame can be.

If the system has no more memory, the program prints how much memory it asked for, and stops:

```text
anti: out of memory for 4000000000000000 bytes
```

So `alloc` never returns `none`, and you do not have to check its result. But if your program reads a size from a file or from a user, check that number before you reserve so much memory.

### Fields and elements

A field is stored inside its object, and an element is stored inside its array. They are in the same place as the object or the array that contains them. This can be a frame, the heap or the memory of the whole run. They are also destroyed together with it.

In this drawing, an array contains two objects, and each object contains a point:

```text
struct Point { x: int, y: int }
class Unit { pub at: Point, pub kind: int = 0, }

let row = [Unit { }, Unit { }];     one piece of the frame, 64 bytes

row  [ table | at.x | at.y | kind ][ table | at.x | at.y | kind ]
       row[0]                        row[1]
```

The word `table` in the drawing stands for 8 bytes at the start of every object of a class. They contain the address of a table with the functions of that class.

This is the largest difference from Java and Python. In those languages, a field for an object contains only the address of that object. An array of a thousand points is then a thousand and one objects. In Anti the whole array is one piece of memory. The points are next to each other, and a processor reads such memory faster than objects that are spread out.

The elements of a `List<Point>` are also stored next to each other, in one block of the heap. The list object itself is stored where you declared it. So a list that you declare with `let` has two parts. The list object is in the frame, and its elements are on the heap.

```text
frame                                  heap
points [ table | block | len | room | .. ] ----> [ x y ][ x y ][ x y ][     ]
```

In this drawing, `block` is the address of the elements and `len` is their number. `room` is the number of elements that fit in the block.

When should a field contain the object, and when a pointer to it? Store the object itself if it is always there. Use a pointer in these cases:

- The object can be missing.
- Other objects use it too.
- It has the same type as the object that contains it. A `Node` cannot contain another `Node`, because that one would contain a third, without an end. It can contain a `?*Node`.

There is one risk with `own` pointers. Suppose you have a long chain of objects, where each object owns the next one. When the first object is destroyed, it destroys the second one. The second one destroys the third, and this continues to the end of the chain. Each step is a call inside the call before it, and each call needs a frame. So a chain of a million objects uses up the stack. [A tree]({{% relref "26-choosing-memory#a-tree" %}}) in chapter 26 shows how to avoid this.

### The frames of another thread

Each thread has its own stack. If a `worker fn` runs on another thread, its local variables are on the stack of that thread. No other thread uses them. So you need no lock for local variables, and they work in a worker as they do in any function.

But the stack of a worker is smaller. A large local variable that fits in `main` may be too large for a worker. For example, an array of 100,000 `int` in a `let` uses 800 kilobytes. That is more than the 512 kilobytes that macOS gives to such a thread.

This mistake can be hard to notice, because the worker may work in one run and crash in the next. So reserve a large array in a worker on the heap, and keep its local variables below 10 kilobytes.

### All places compared

This table compares the three places. A field or an element belongs in the column of the object or array that contains it.

| | Frame | Whole run | Heap |
|---|---|---|---|
| You use it with | `let`, a parameter | a literal, `const`, a `let` outside every function | `alloc`, or a library function |
| It exists until | the end of the block | the end of the program | `delete` is called |
| It is freed by | code that the compiler adds | nobody | you, or an object with an `own` field |
| Cost | only the bytes themselves | none | two calls of the allocator |
| Size | small, and fixed when you write the program | fixed when you write the program | any size, chosen while the program runs |
| If it is too large | the system ends the program | the compiler gives an error | the program stops with a message |

## A program, step by step

The next program puts crates on a truck. It uses everything from the last section: a frame, a call, a return, the heap, an `own` field and a `delete`. Read the program once, and then follow the drawings below it. They show the memory after each step.

```anti
//! name: walk
import anti.io;

class Crate
{
	pub weight: int,

	fn destruct(self) { io.println(f"  crate of {self.weight} ends"); }
}

class Truck
{
	pub driver: str,
	pub own crate: ?*Crate = none,
}

fn pack(weight: int) -> *Crate
{
	let straw = 2;
	return alloc Crate { weight: weight + straw };
}

fn main() -> int
{
	let stops = 3;
	let truck = Truck { driver: "ann" };
	truck.crate = pack(10);
	let spare = pack(20);
	io.println(f"{truck.driver} has {stops} stops, spare {spare.weight}");
	delete(spare);
	io.println("end of main");
	return 0;
}
```

```text output
ann has 3 stops, spare 22
  crate of 22 ends
end of main
  crate of 12 ends
```

**`let stops = 3;` and `let truck = ...;`** Both variables are stored in the frame of `main`. The truck is an object of a class, and all its fields are stored in the frame with it. The field `driver` contains the address of the literal `"ann"` and its length. There is nothing on the heap yet.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   none
```

**`pack(10)`, inside the call.** The function `pack` now has its own frame, after the frame of `main`. The number 10 was copied into its parameter `weight`. The `alloc` has reserved a block on the heap for the new crate. Its weight is 12, because `pack` adds the 2 of `straw`. The address of that block is ready to be returned.

```text
frame of main                       heap
  stops   3                           [ Crate, weight 12 ]
  truck   driver  -> "ann", 3               ^
          crate   none                      |
frame of pack                               |
  weight  10                                |
  straw   2                                 |
  result  ----------------------------------+
```

**`truck.crate = pack(10);`, after the return.** The frame of `pack` is gone, and with it `weight` and `straw`. The crate is still there, because memory on the heap stays reserved until `delete` is called. The `return` copied only the address of the crate, which is 8 bytes. Then the `=` stored that address in the field `crate`.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
```

**`let spare = pack(20);`** The program calls `pack` a second time. Again a frame is added and removed, and again a block is reserved on the heap. The variable `spare` is in the frame of `main`, and it contains an address. The crate itself is on the heap.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
  spare   --------------------------> [ Crate, weight 22 ]
```

**`delete(spare);`** First the `destruct` of this crate runs and prints its line. Then the block is given back to the allocator. The variable `spare` still exists, and it still contains the same address. But there is no crate at that address any more, so the program must not use it again.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
  spare   --------------------------> (given back)
```

**`return 0;`** The block of `main` ends here, so the objects in its frame are destroyed. The truck is one of them. Its teardown deletes the crate in its `own` field, which prints the last line of the output.

The variables `stops` and `spare` are a number and an address. Nothing has to be done for them at the end of the block. This also means that nobody would free the second crate if you left out `delete(spare)`.

```text
frame of main (gone)                heap (empty)
```

You can remember this program in two sentences. Data in a frame is destroyed at the end of its block. Data on the heap is destroyed when `delete` is called, either by your own code or by an object with an `own` field.

## What each type is made of

A slice, a `str` and a `List` consist of a few numbers. One of them is the address of the elements or the letters, which are stored somewhere else. When you know these numbers, it is easier to understand the rules for each type.

The next program prints the size of some types in bytes, with `size_of`. One of the types is a pointer to an interface. An interface is a list of functions, and a pointer to it can refer to an object of any class that has those functions.

```anti
//! name: sizes
import anti.collection.{List};
import anti.io;

class Node { pub n: int = 0, }

interface Shape { fn area(self) -> f64; }

struct Hook { run: ?fn(int) }

fn main() -> int
{
	io.println(f"*Node {size_of(*Node)}, ?*Node {size_of(?*Node)}, *Shape {size_of(*Shape)}");
	io.println(f"str {size_of(str)}, []int {size_of([]int)}, [4]int {size_of([4]int)}");
	io.println(f"int {size_of(int)}, ?int {size_of(?int)}, ?str {size_of(?str)}");
	io.println(f"Hook {size_of(Hook)}, Node {size_of(Node)}, List<int> {size_of(List<int>)}");
	return 0;
}
```

```text output
*Node 8, ?*Node 8, *Shape 16
str 16, []int 16, [4]int 32
int 8, ?int 16, ?str 24
Hook 8, Node 16, List<int> 104
```

The table explains these sizes.

| Type | What it contains, in bytes | Where the data is that it refers to |
|---|---|---|
| `*T` | 8: an address | wherever that data was stored |
| `?*T` | 8: an address, or 0 for `none` | the same |
| `[]T` | 16: the address of the first element, and the number of elements | in an array in a frame, in a block of the heap, or inside a list |
| `str` | 16: the address of the first byte, and the number of bytes | in the program for a literal, in a block for a text on the heap, or inside a longer text |
| `*Shape`, a pointer to an interface | 16: the address of the object, and the address of a table of functions | the object can be anywhere, and the table exists for the whole run |
| `?int`, and `?T` of any value | the value, and a mark that says whether there is one. Here that makes 16 | it refers to nothing, because the value is inside |
| a function value | 8 in a field or a local variable: the address of the code | in the program |
| a function that is passed as an argument | 16: the address of the code, and the address of the variables that it uses from the function around it | the variables are in the frame of the function that contains the function literal |
| an object of a class | 8 for the address of the table of its class, and then its fields | |
| `List<T>` | 104: the address of the table, the address of its block, two counts, and information about the last change | the elements are in one block of the heap |

An empty `List` has reserved no block yet. The first `push` reserves one that has space for 8 elements.

The table explains three rules that surprise many people at first.

**A slice does not know who owns its elements.** It contains an address and a count. These do not tell you whether the elements are in a frame or on the heap. You may call `delete` on a slice that came from `alloc`, but not on a slice that is a part of an array. You have to know which one you have, because the slice itself does not contain that information.

**A part of a text needs no new block.** `name[0..3]` creates a new address and a new length, and it copies no letters. The letters still belong to the original text, so you can no longer use the part after the original text is freed.

**A function literal uses the original variables.** It contains the address of the frame around it. So it reads and changes the variables of that function. That frame is gone when the function returns. For this reason, such a function literal is only allowed as an argument of a call. You can never store it in a field.

## The lines that reserve heap memory

To allocate means to reserve a block of memory on the heap. This takes time, so it is useful if you can see in the source where it happens. In the language itself, only three things allocate.

1. **`alloc`** reserves one block each time. This is true for `alloc T { }`, `alloc T(args)` and `alloc [n]T`.
2. **`fail "text"` and `fail f"..."`** reserve two blocks: one for the error and one for its copy of the message. In a program that records stack traces, such as every dev build, each error reserves two more. A stack trace is the list of calls that led to the error. The first error there also reserves a few extra blocks. If a function does not fail, nothing is reserved.
3. **A pattern literal** `re"..."` of `anti.regex` reserves three blocks before `main` starts. They stay reserved for the whole run.

The following never allocate by themselves:

- `=`, an argument, a `return`, a struct literal and an array literal, whatever their size
- declaring an object with `let` and `T { }`, also a `List`, a `Map` or a `Builder`
- `&x`, `a[1..3]`, a cast of a pointer, and a conversion to an interface
- a function literal, and a call through a function value or an interface
- `f"..."` as an argument, because its parts are written directly to the place where they are needed
- a `for`, a `switch`, a `defer` and the end of a block

Some of these lines run a function that you do not see in the line itself:

- An operator on your own type calls the `operator fn` that you wrote.
- A `for` over your own type calls its functions `iter` and `next`.
- The end of a block calls the `destruct` of the objects in it.
- `f"{x}"` calls the function `to_text` of `x`, if it has one.

If the body of such a function allocates, then the line allocates too.

Many functions of the library also need heap memory. You will use these three most often. `text.copy` reserves one block, which you must delete. A `List` reserves a block at the first `push`. Each time that block is full, the list reserves a new one that is twice as large. A `text.Builder` works in the same way. The section [What the library allocates](#what-the-library-allocates) at the end of this chapter lists the rest.

You can also count how many blocks your own program reserves. [A loop that allocates nothing]({{% relref "26-choosing-memory#a-loop-that-allocates-nothing" %}}) shows how.

## How long an object exists

The time between the moment something is made and the moment it is destroyed is called its lifetime. For a local variable you can see the lifetime in the source, because the variable exists until the closing brace of its block.

If a block has more than one object, they are destroyed in reverse order. The object that was made last is destroyed first. This program shows the order.

```anti
//! name: endings
import anti.io;

class Lamp
{
	pub name: str,

	fn destruct(self) { io.println(f"{self.name} off"); }
}

class House
{
	pub hall: Lamp = Lamp { name: "hall" },
	pub own porch: ?*Lamp = none,

	fn destruct(self) { io.println("house locked"); }
}

fn main() -> int
{
	let street = Lamp { name: "street" };
	defer io.println("defer runs");
	let house = House { };
	house.porch = alloc Lamp { name: "porch" };
	{
		let torch = Lamp { name: "torch" };
		io.println("inner block ends");
	}
	io.println("main ends");
	return 0;
}
```

```text output
inner block ends
torch off
main ends
house locked
porch off
hall off
defer runs
street off
```

- The object `torch` is destroyed at the end of the inner block, long before `main` ends.
- At the end of `main`, the program goes back from the last line to the first. `house` was made last, so it is destroyed first. Then the `defer` runs, and then `street` is destroyed.
- The teardown of the house has three steps. First its own `destruct` runs, while all fields still exist. Then the objects in its `own` fields are deleted, which is `porch`. Finally the objects that are stored inside it are destroyed, which is `hall`.

Because of this order, an object can safely use another object that was made before it. For example, a field of `house` could contain the address of `street`. That is safe, because `street` still exists when `house` is destroyed.

The same work is done however the program leaves the block. It may be a `return` in the middle, a `break`, or a `try` that passes on an error.

There is one exception: a program that stops at once. This happens with `io.exit`, with a `catch fatal` that catches an error, with a failed check and with a crash. Then no teardown runs, and the operating system takes back all the memory of the program.

The complete rules are in [Teardown: what happens when an object is destroyed]({{% relref "11-ownership#teardown-what-happens-when-an-object-is-destroyed" %}}), [own]({{% relref "11-ownership#own-objects-that-belong-to-another-object" %}}) and [defer]({{% relref "04-flow#defer" %}}).

### Four ways an address goes wrong

An address is only a number. It does not tell you whether the object at that address still exists. This leads to four common mistakes.

**A leak.** A block is never deleted. The program still works, but it uses more memory than it needs. If this happens in a loop, the memory runs out at some point and the program stops.

**A dangling address.** The object is gone, but the program still uses its address. With a local variable, this happens when a pointer exists longer than the block of the variable. With heap memory, it happens when you use a pointer after the `delete`.

**A double delete.** Two parts of the program both treat a block as their own, and both delete it. This damages the information that the allocator keeps about its blocks. The program may crash at that moment, or later at an unrelated place.

**A view into something that moved.** This is also a dangling address, but it is harder to see, because there is no `delete` in the source. A view is a slice or a `str` that refers to data of something else. Here `view` refers to the elements of a list:

```anti
import anti.collection.{List};

fn first_score() -> int
{
	let scores = List<int> { };
	for n in 1..9 {
		scores.push(n);
	}
	let view = scores.items();
	scores.push(9);
	return view[0];
}
```

The list has 8 scores, and its block has space for exactly 8. `view` contains the address of that block. The ninth `push` finds the block full. So the list reserves a larger block, copies the scores into it and frees the old one. But `view` still contains the address of the old block.

```text
before push(9)    view ----> [ 1 2 3 4 5 6 7 8 ]
                  scores --> the same block

after push(9)     view ----> (given back)
                  scores --> [ 1 2 3 4 5 6 7 8 9 . . . . . . . ]
```

The correct answer is 1. A release build returned 4 on one Mac, and it can return any number, because the freed memory may contain anything.

With `anti run` the program stops at the last line of the function. The report names the line that reads the freed memory. It also names the `push` that caused the block to be freed. These are the lines to look for:

```text
==66742==ERROR: AddressSanitizer: heap-use-after-free on address 0x6060000005c0
READ of size 8 at 0x6060000005c0 thread T0
    #0 0x00010251cb04 in com.example.grew.first_score com/example/grew.anti:11
freed by thread T0 here:
    #1 0x00010251e45c in anti.collection.List<int>.grow anti/collection.anti:352
    #2 0x00010251cc50 in anti.collection.List<int>.push anti/collection.anti:167
    #3 0x00010251cad0 in com.example.grew.first_score com/example/grew.anti:10
```

In the library, the functions `items()` and `refs()` of a list return such a view, and so does `text()` of a `text.Builder`. A view is valid until the next change of the list or the builder. So get the view after you have made your changes. If you change the list or the builder again, get a new view.

### Who finds each mistake

Some mistakes are found by the compiler, and some only while the program runs. In this table, "no" means that the mistake is not found.

| Mistake | The compiler | `anti run` | A release build |
|---|---|---|---|
| a pointer to a local variable is used outside its block | gives an error, if it can see this inside the function that does it | no | no |
| a leak | no | reports it when the program ends | no |
| a read or a write after `delete` | no | stops there | no |
| a second `delete` | no | stops there | no, but it may crash |
| `delete` of a local variable, or of a literal | gives an error if the line shows it | stops there | no, but it may crash |
| an old view into a list that has grown | no | stops when the view is used | no |
| a list is changed inside a `for` over it | no | stops there | no |
| an index past the end | gives an error for a constant index of an array | stops there | no |

`anti test` finds the same mistakes as `anti run`. Both can only check the lines that the program really runs. So a mistake is found only if a run or a test reaches that line.

There is one kind of leak that these checks do not report. If a module variable still contains the address of a block when the program ends, the block does not count as lost. The same is true for everything that can be reached from that block.

A release build does not notice such a mistake and continues. It may give a wrong answer. It may also give the right answer for a long time and then fail one day. So run your tests with the checks on before you give the program to others.

### Lending, and keep

You will often pass an address to a function. Most of the time this is safe, because the call is over before your variable is destroyed. The pointer is lent to the function for the time of the call, and the function borrows the object.

It becomes dangerous if the function stores the address somewhere. Then the object must continue to exist after the call, and the caller has to know that. So the function must say it in its declaration, with the word `keep`.

```anti
class Lamp { pub on: bool = false, }

class Room
{
	lamp: ?*Lamp = none,

	pub fn hang(self, keep lamp: *Lamp) { self.lamp = lamp; }
}

fn press(lamp: *Lamp) { lamp.on = !lamp.on; }
```

The function `press` borrows the lamp, because it only uses the lamp during the call. The function `hang` stores the address in a field, so its parameter is marked with `keep`.

The compiler checks this in two ways. Without the word `keep`, it gives an error for `hang`. It also gives an error when you pass the address of a local variable to a `keep` parameter.

You can still store the address of a local variable in a field yourself. Suppose `room` and `lamp` are two local variables of the same block, and `lamp` is declared first. If the field is `pub`, `room.lamp = &lamp;` compiles. The compiler sees both variables in that line, so it knows that `lamp` exists longer than `room`.

But `room.hang(&lamp);` is not allowed. The word `keep` tells the compiler that the address is stored, but not where. It could be stored in a place that exists longer than the block. So the compiler does not accept the address of any local variable there.

`keep` does not say who has to delete the lamp. You have to decide that yourself, and [chapter 26]({{% relref "26-choosing-memory#one-object-several-users" %}}) shows how.

You find every rule of `keep` in [Passing pointers to a function]({{% relref "11-ownership#passing-pointers-to-a-function" %}}). [What the compiler does not find]({{% relref "11-ownership#what-the-compiler-does-not-find" %}}) describes its limits.

## Memory and threads

A program with one thread always reads what it wrote last. With two threads this is no longer certain. For example, one thread can read a struct while the other has written only half of it. If the result of a program depends on such timing, it has a race. The result can then differ from run to run.

Anti prevents most races, because threads share almost no data. A `worker fn` gets copies of its arguments. The types of its parameters and of its result must be sendable. A sendable type contains no address, apart from the exceptions in this table.

| You can pass this to another thread | You cannot pass this |
|---|---|
| a number, a `bool`, a `char`, an enum | a `str`, a slice, a pointer to anything else |
| a struct, a tuple, an array and a `?T`, if all their parts are sendable | an object of a class |
| `*thread.Atomic<T>`, `*thread.Locked<T>` and `*thread.Channel<T>`, if `T` is sendable | a file, a window, a job |
| a `*thread.Locked` of a `List`, a `Map` or a `Set`, if the elements are sendable | the `List`, `Map` or `Set` itself |

There is one slice that a worker can get. `thread.parallel` splits a slice into chunks and passes one chunk to each worker. The chunks never overlap, and `parallel` waits until all workers are done. So a worker can write into its own chunk, and the caller can read the result afterwards.

If threads need to share data, you use one of three types. Each of them guarantees something about writing.

- **`Atomic<T>`** contains one value that several threads can change. Each operation is done as a whole, so no thread ever sees half of a change. All threads see all operations on all atomics in the same order.
- **`Locked<T>`** contains data that only one thread at a time can use, inside a `with`. That thread sees all changes that the thread before it made, in all fields.
- **`Channel<T>`** passes values from one thread to another. Each value is copied when it is sent, and exactly one receiver gets it. The oldest value is received first. If the value contains a pointer, the object behind it is complete when the receiver gets it.

`thread.start` and `thread.parallel` give a guarantee as well. A worker sees everything that was written to memory before the call that started it. The caller sees everything that the worker wrote, once `join` or `parallel` has returned.

There are no other guarantees. For any other memory, you cannot know when one thread sees what another thread has written. So send the data itself through a channel, or put it in a `Locked`. Do not write the data to ordinary memory and then use an `Atomic` to say that it is ready.

The compiler checks what you pass to a worker, what you send, and which variables the worker itself uses. It does not check the functions that the worker calls. Such a function could change a module variable, and two workers could call it at the same time. The compiler gives no error for this.

The result is wrong: in one run of such a program, 200,000 calls counted only 136,194. So do not use module variables in functions that workers call. If you need one there, set it before the first `thread.start` or `parallel`, and after that only read it.

The heap itself is safe to use. Two threads can call `alloc` and `delete` at the same time.

[Chapter 13]({{% relref "13-threads" %}}) shows each type in a program, and explains how to find a race.

## Compared with other languages

| Question | Java, Python | C | C++ | Rust | Anti |
|---|---|---|---|---|---|
| What does `b = a` copy for an object? | the address | the bytes | whatever the copy constructor copies | it moves the object to `b` | not allowed, `&a` gives the address |
| Where is a local object stored? | on the heap | in the frame | in the frame | in the frame | in the frame |
| Who frees heap memory? | a garbage collector, or a count of the references | you | a destructor | the owner | you, or an object with an `own` field |
| Can you use an address after the object is gone? | no | yes | yes | the compiler gives an error | for a local variable the compiler gives an error in most cases, on the heap it is possible |

In Java and Python you write a `finally` or a `with` to close a file or free a resource. In Anti an object is destroyed at a fixed line of the program, and its `destruct` does that work.

In C and C++ a function can return a pointer to its own local variable. In Anti the compiler gives an error for that. But if you know C++, be careful with an `own` field. When you assign a new pointer to it with `=`, the old object is not deleted. A `unique_ptr` in C++ would delete it.

Rust checks more than Anti. Its compiler finds mistakes with heap memory that Anti finds only when you use `anti run`.

Anti has no garbage collector and does not count references. So no extra work runs in the background, and an `=` does nothing except copy bytes. In return, you have to answer one question yourself for each object on the heap: who deletes it?

## The memory model in ten lines

1. A variable contains either the data itself or the address of the data. The type tells you which.
2. `=`, an argument and a `return` copy the bytes of the variable. They never copy the data that an address refers to.
3. An object of a class is never copied. Pass its address instead.
4. With `let` you store something in the frame. It is destroyed at the end of its block.
5. With `alloc` you store something on the heap. It is destroyed when `delete` is called for it.
6. A field and an element are stored inside the object or array they belong to, and are destroyed together with it.
7. Literals and module variables exist for the whole run.
8. A slice and a `str` refer to bytes that belong to something else.
9. The object that was made last is destroyed first.
10. Threads get copies. To share data, they use an `Atomic`, a `Locked` or a `Channel`.

## What the library allocates

Use this list to look things up. It covers the whole library except graphics and audio. It says how many blocks each function reserves and who frees them.

| In the library | Blocks it reserves | Who frees them |
|---|---|---|
| `text.copy`, `to_c`, `lower`, `upper`, `join`, `split` | one | you delete the result |
| `text.format` | one, which grows for a longer text | you delete the result |
| `text.Builder`, `add` and `write` | one, which starts at 32 bytes and doubles when it is full | the builder |
| `List`, `push` and `insert` | one, which starts with space for 8 elements and doubles when it is full | the list |
| `Map.set`, `Set.add` | three, which start with space for 8 entries and double when they are full | the map or the set |
| `mem.Arena`, `copy` and `mem.slice` | one of 4096 bytes each time the last one is full, or a larger one for a larger copy | the `Arena`, when it is destroyed |
| `io.read_line`, `io.read_all`, `fs.read_file` | one for the result, and a few for the call itself | you delete the result |
| `fs.list` | one for the slice, one for each name, and a few for the call itself | you delete the slice and the names |
| `fs.open`, `fs.write_file` and the other functions of `anti.fs` | a few | the library, at the end of the call, at `close` or at the end of the program |
| `os.env` | one for the call itself | the library |
| the directories of `anti.os`, such as `os.program_dir` | one for the result. The directories of the user need a few more for the call itself | you delete the result |
| `regex.compile` | four. Each search reserves two more | the pattern frees the four, and a search frees its own two |
| `json.read` | one for each text, each slice and each object that is reached through a pointer, and a few for the call itself | you delete the result. See below for texts and slices |
| `json.write` | none, but the place it writes to may have to grow | |
| `args.Parser` | two, which double when they are full | the parser |
| `thread.start` | two for each job. See below for the first call | `join` |
| `thread.parallel` | one for the results. See below for the first call | you delete the results |
| `thread.Channel` | three when it is made, besides the one of its `alloc` | the channel |
| `f"{list}"` of a `List`, a `Map` or a `Set` | one for the text of each element, key and value | the library, at once |

The blocks "for the call itself" are freed before the function returns, so you never see them.

Two rows need more explanation:

- **`json.read`** makes objects from a text in the JSON format. You pass it a `mem.Arena`, which is an object that stores copies and frees them all together. Each text and each slice first gets a block of its own. If its field is marked with `own`, the object keeps that block and frees it later. If not, `json.read` copies the data into the `Arena` and frees the block before it returns.
- **`thread.start` and `thread.parallel`** use a group of threads that the library starts when you first need them. For each of these threads the library reserves one block. The first `thread.start` also reserves a block for a table, in which the library keeps track of the jobs that are not joined yet.

These never allocate:

- `io.print` and `io.println` of numbers and texts
- `text.trim`, `find`, `equal`, `starts_with`, `ends_with`, `chars`, `from_c`, `from_bytes`, `to_bytes`, `parse_int` and `parse_float`, when they do not fail
- reading a collection, a `for` over it, `pop`, `remove`, `clear`, `sort` and `sort_by`
- `File.read` and `File.write` of an open file, except the first time, when the C library reserves a buffer
- `thread.Atomic`, `send` and `recv`, and in a release build `thread.Locked`. In a dev build, one block is reserved when a thread has two locks at once for the first time. It records the locks
- `anti.math`, `anti.random` and `anti.time`

Two more things reserve memory outside your own code. When the program starts, the runtime stores the arguments and the environment of the program in blocks of its own. The runtime is the code that is part of every Anti program and starts `main`. The C library also reserves one block when you print the first text.
