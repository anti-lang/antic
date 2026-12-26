---
title: "The memory model"
description: "Where every thing of a running program lies, what a copy copies, which lines allocate, and when each thing ends."
summary: "One picture of the memory of a running program: values and addresses, the five places a thing can be, a program followed line by line, the bytes of each form, the lines that allocate, the ways an address goes wrong and what threads may share."
date: 2026-12-26T09:00:00+01:00
lastmod: 2026-12-26T09:00:00+01:00
draft: true
weight: 250
tags: [compilers, programming-languages]
keywords: [memory model, stack, heap, lifetime, addresses, threads]
---

A program in Java or Python makes an object and forgets it. The object lies somewhere, and a collector takes it away at some moment. You can write good programs for years without asking where or when.

In Anti you decide both. A few rules cover every case. This chapter gives you one picture of the memory of a running program. With the picture in your head you can look at a line and say what it copies, what it allocates and when its result ends.

The chapter explains how memory works. [Chapter 26]({{% relref "26-choosing-memory" %}}) is about choosing: which form to take for which problem. [Chapter 11]({{% relref "11-ownership" %}}) and [chapter 12]({{% relref "12-memory" %}}) hold the complete rules, and this chapter links to them.

| You want to | Section |
|---|---|
| know what `=`, a call and a `return` copy | [Values and addresses](#values-and-addresses) |
| know where a thing lies and how large it may be | [The places](#the-places) |
| see frames and heap change line by line | [A program, step by step](#a-program-step-by-step) |
| know what a slice or a pointer is made of | [What each form is made of](#what-each-form-is-made-of) |
| find the lines that take memory | [The lines that allocate](#the-lines-that-allocate) |
| know when a thing ends, and what goes wrong | [How long a thing lives](#how-long-a-thing-lives) |
| use memory from more than one thread | [Memory and threads](#memory-and-threads) |

## Values and addresses

Memory is a long row of bytes. Each byte has a number, its **address**. An `int` takes 8 bytes side by side, and the address of the `int` is the address of its first byte.

A variable is a name for some of those bytes. In `let n = 5;` the name `n` stands for 8 bytes that hold a 5. There is nothing behind them, no object and no box. The bytes are the number.

A **pointer** is a variable whose bytes hold an address. `&n` gives the address of `n`, and its type is `*int`. The pointer is a second thing in memory, with 8 bytes of its own.

```text
let n = 5;          n   [ 5 ]
let p = &n;         p   [ address of n ] ----> n
```

So every variable is one of two kinds. Either it holds the thing itself, or it holds the address of the thing. Most questions about memory are the question which of the two you have.

| The variable holds the thing | The variable holds an address |
|---|---|
| a number, a `bool`, a `char`, an enum | a pointer `*T` and `?*T` |
| a struct, a tuple, an array `[4]int`, a `?int` | a slice `[]T` and a `str`, each with a length beside the address |
| an object of a class in a `let` | a pointer to an interface |

Java and Python have one rule for all objects: a variable holds the address. Anti lets you see it in the type. `Point` is the point, and `*Point` is the address of one.

### What a copy copies

`=`, an argument of a call and a `return` do the same thing. They copy the bytes of the variable, and nothing else. No code of yours runs, and no memory is taken from the heap.

What that means depends on what the bytes are. The program copies one variable of each kind and then writes through the copy.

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

- `moved` gets its own point. It changes that one and gives a copy back. `a` never moved.
- `other` is a second array. An array holds its elements, so a copy of the array copies them all.
- `same` is a second slice, and a slice holds an address and a length. Both slices lead to the elements of `row`, so the 70 shows everywhere.
- `again` is a second address of one player. Both calls reward the same player.

An object of a class is the one thing that no line copies. It may own memory, and two copies would both want to end it. The compiler refuses `let copy = ann;` and says to pass `&x`. [Values and class values]({{% relref "11-ownership#values-and-class-values" %}}) shows each refused form.

| The type | Bytes that one copy moves | After the copy |
|---|---:|---|
| `int` | 8 | two numbers |
| `struct Point { x: int, y: int }` | 16 | two points |
| `[1000]int` | 8000 | two arrays |
| `str`, `[]T` | 16 | two views of one row of bytes or elements |
| `*T` | 8 | two addresses of one thing |
| an object of a class | | refused |

Look at the third row again. `fn total(xs: [1000]int)` copies 8000 bytes at each call. `fn total(xs: []int)` copies 16.

## The places

A thing lies in one of five places. The place decides how long the thing lives and who ends it.

```text
memory of the whole run    literals, constants, module variables

frames                     one per call that runs now
  main                       its locals: numbers, structs, arrays, objects
  load                       its locals

heap                       blocks of `alloc` and of the library

inside another thing       a field, an element: it lies where its owner lies

frames of other threads    each thread has a row of frames of its own
```

### The frame of a function

A **frame** is the memory that one call of a function has while it runs. It holds the parameters and the locals. The next call puts its frame behind the frame of its caller, and a `return` takes it away. So the frames lie like plates in a stack, and that is why this memory is called the **stack**.

```text
main calls load, load calls trim

main    [ path ][ count ]
load    [ name ][ room, 4096 bytes ]
trim    [ low ][ high ]              <- the newest, the first to go
```

- **Who makes it.** You do, with `let`. A number, a struct, an array and an object of a class all lie in the frame when a `let` makes them.
- **When it ends.** A local ends with its block, at the closing brace. An object is torn down there. The bytes of the frame go when the function returns.
- **What it costs.** The frame is taken whole at the call, by moving one address. No local costs a call of the allocator, however many there are.
- **How large it may be.** The system sets one limit for all frames of a thread together. macOS gives the first thread about 8 megabytes and each further thread 512 kilobytes. Other systems give other numbers.

Two things reach the limit: one very large local, and a function that calls itself without an end.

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

Each call of `deep` holds 800 bytes of `room` until the call below it returns. `deep(1000)` is fine. `deep(100000000)` is not. `anti run` stops it with this report, shortened here:

```text
==66765==ERROR: AddressSanitizer: stack-overflow on address 0x00016d5d3ed0
    #0 0x00010203098c in com.example.depth.deep com/example/depth.anti:3
    #1 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
    #2 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
    #3 0x0001020309c8 in com.example.depth.deep com/example/depth.anti:7
```

The same line again and again is the sign of a call without an end. A release build has no such report. The system ends the program with a signal, and your shell writes `Segmentation fault`, or `Bus error` when it was a worker. Anti cannot catch it, and no `catch` sees it.

Keep locals small, then: up to a few kilobytes without a thought, and up to some hundred in a function that calls little. Larger things belong on the heap.

### Memory of the whole run

Some things are part of the program itself. They are there before `main` starts and stay until the program ends.

- **A literal**, such as `"ann"` and `b"abc"`. Its bytes lie in the program file, in memory that no line may write. A `str` with that text holds their address. So a `str` of a literal stays good for the whole run, wherever you store it.
- **A constant**, `const LIMIT: int = 64;`. A number has no place at all, since the compiler writes it into the instruction that uses it. `&LIMIT` is refused for that reason.
- **A module variable**, `let calls: int = 0;` outside every function. It has one place for the whole run, and each function of the module reads and writes it. With `pub` before it, other modules do too.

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

`slots` keeps its four prices between the calls, which a local of `price` could not do. `price` returns the address of nothing. It hands out a number, and a copy of a number needs no owner.

Nobody ends a module variable, and it allocates nothing. Its value is a constant expression, so it cannot start with the result of a call. Three limits follow.

- It holds no object of a class: "a module variable holds no class value". An object has a teardown, and no block would end this one.
- A pointer in one is a `?*T` and starts as `none`. What you later put behind it is memory of the heap, which you still delete.
- One array in the value of a module variable has at most 1,048,576 elements. The compiler refuses a longer one.

### The heap

The **heap** is the memory that a program asks for while it runs. A piece of it is a **block**. The program gets a block from the allocator of the C library and gives it back there. The allocator is the code that remembers which bytes are in use.

- **Who makes it.** `alloc`, and the functions of the library that say so. [The lines that allocate](#the-lines-that-allocate) lists them.
- **When it ends.** At its `delete`, and not a moment before. No block of your source ends it, and no `return` does. That is the point of the heap: a thing there may outlive the function that made it.
- **Who ends it.** The program, with `delete`, or an object that holds the pointer in an `own` field.
- **What it costs.** One call of the allocator to take the block and one to give it back. The allocator also keeps notes on each block, which take a few bytes beside it.
- **How large it may be.** As large as the system allows, which is far more than a frame.

When the system gives no more memory, the program ends. It writes how much it asked for and stops:

```text
anti: out of memory for 4000000000000000 bytes
```

`alloc` therefore never gives `none`, and you write no test after it. A program that asks for a size it read from a file or a user should check that number first.

### Inside another thing

A field lies inside its object, and an element inside its array. Neither has a place or an end of its own. It lies where the owner lies: in a frame, on the heap or in the memory of the whole run. It ends with the owner.

```text
struct Point { x: int, y: int }
class Unit { pub at: Point, pub kind: int = 0, }

let row = [Unit { }, Unit { }];     one piece of the frame, 64 bytes

row  [ table | at.x | at.y | kind ][ table | at.x | at.y | kind ]
       row[0]                        row[1]
```

This is the largest difference from Java and Python. There a field that holds an object holds an address, and an array of a thousand points is a thousand and one objects. In Anti it is one piece of memory. Reading along it touches bytes that lie side by side, which a processor does well.

The elements of a `List<Point>` lie in one block of the heap in the same way. The list object itself lies where you made it. So a list in a `let` has two parts, one in the frame and one on the heap.

```text
frame                                  heap
points [ table | block | len | room | .. ] ----> [ x y ][ x y ][ x y ][     ]
```

Put the thing itself inside when it is always there. Put a pointer inside when the thing may be absent, or is shared, or is of the same type as its owner. A `Node` cannot hold a `Node`, but it holds a `?*Node`.

A long chain of `own` pointers ends by one call inside the other. A million of them overflow the stack. [A tree]({{% relref "26-choosing-memory#a-tree" %}}) in chapter 26 shows the way out.

### The frames of another thread

Each thread has a stack of its own. A `worker fn` that runs on another thread has its locals there, and no other thread sees them. So locals are safe without a lock, and nothing about them changes in a worker.

The room is smaller. A large local that is fine in `main` may be too large for a worker. A worker with an array of 100,000 `int` in a `let` takes 800 kilobytes and passes the 512 that macOS gives.

Such a worker may even run well in one run and stop in the next. `join` runs a job itself when no thread has begun it, and then the worker stands on the larger stack of `main`. So take a large room in a worker from the heap.

### The places side by side

| | Frame | Whole run | Heap |
|---|---|---|---|
| Made by | `let`, a parameter | a literal, `const`, a `let` of the module | `alloc`, the library |
| Ends | at the end of the block | with the program | at `delete` |
| Ended by | the compiler | nobody | you, or an `own` field |
| Cost | none beyond the bytes | none | two calls of the allocator |
| Size | fixed when you write it, small | fixed when you write it | any, chosen while it runs |
| At the limit | the system ends the program | the compiler refuses | the program ends with a message |

A field and an element follow the column of their owner.

## A program, step by step

The program below packs crates for a truck. It uses a frame, a call, a return, the heap, an `own` field and a `delete`. Read it once, and then follow the drawings.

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

**`let stops = 3;` and `let truck = ...;`** Both lie in the frame of `main`. The truck is an object, and it lies there with all its fields. Its `driver` is an address of the literal and a length. Nothing is on the heap.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   none
```

**`pack(10)`, inside the call.** `pack` has a frame of its own behind that of `main`. The 10 was copied into its parameter. `alloc` has made a block, and its address waits to be returned.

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

**`truck.crate = pack(10);`, after the return.** The frame of `pack` is gone, with `weight` and `straw`. The crate is still there, because no block of the source ends a thing on the heap. The `return` copied 8 bytes, the address, and `=` stored them in the field.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
```

**`let spare = pack(20);`** A second call, a second frame that comes and goes, and a second block. `spare` is a local that holds an address. The crate it leads to is not in the frame.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
  spare   --------------------------> [ Crate, weight 22 ]
```

**`delete(spare);`** The `destruct` of the crate runs, and then its block goes back. The variable `spare` still exists and still holds the address. That address leads nowhere now, and the program must not use it again.

```text
frame of main                       heap
  stops   3
  truck   driver  -> "ann", 3
          crate   ------------------> [ Crate, weight 12 ]
  spare   --------------------------> (given back)
```

**`return 0;`** The block of `main` ends, so its objects end. The truck is one, and its teardown deletes what its `own` field holds. That is the last line of the output. `stops` and `spare` are values, and a value has nothing to end. If you had left out `delete(spare)`, nothing would have ended the second crate.

```text
frame of main (gone)                heap (empty)
```

Two sentences hold the whole walk. What lies in a frame goes with its block. What lies on the heap goes when a `delete` runs, whether you wrote it or an `own` field did.

## What each form is made of

A slice, a `str` and a `List` look like things, and each is a few words that lead to bytes somewhere else. Once you know the words, most rules explain themselves.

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

| Form | Its own bytes | Where the bytes it leads to lie |
|---|---|---|
| `*T` | 8: an address | wherever the thing is |
| `?*T` | 8: an address, or 0 for `none` | the same |
| `[]T` | 16: the address of the first element, and the number of elements | in an array of a frame, in a block of the heap, inside a list |
| `str` | 16: the address of the first byte, and the number of bytes | in the program for a literal, in a block for a heap text, or inside a longer text |
| `*Shape`, a pointer to an interface | 16: the address of the object, and the address of a table of functions | the object wherever it is, the table in the memory of the whole run |
| `?int`, and `?T` of any value | the value and a flag, 16 here | it leads nowhere, the value is inside |
| a function value | 8 in a field or a local: the address of the code | in the program |
| a function at a parameter | 16: the code, and the address of the captured variables | the variables in the frame of the function that wrote the literal |
| an object of a class | 8 for the table of its class, then its fields | |
| `List<T>` | 104: the table, the address of its block, two counts, and a record of the last change | the elements in one block of the heap |

An empty `List` has no block. The first `push` takes one, with room for 8 elements.

The table explains three things that surprise at first.

**A slice does not know its owner.** Two words say where and how many. They do not say whether the elements lie in a frame or on the heap. So `delete` of a slice is right for a slice that `alloc` gave and wrong for a part of an array. The program knows which one it has, and the slice does not.

**A part of a text is free.** `name[0..3]` makes a new address and a new length. It copies no letter. That is also why the part ends when the text ends.

**A function literal sees the variables themselves.** It holds the address of the frame, so it reads and writes the caller's variables. For the same reason it may stand as an argument alone, and never in a field.

## The lines that allocate

"To allocate" means to take a block from the heap. It is the one cost of memory that you want to see in the source, so Anti shows it. In the language itself only three things allocate.

1. **`alloc`**, one block each time: `alloc T { }`, `alloc T(args)` and `alloc [n]T`.
2. **`fail "text"` and `fail f"..."`**, two blocks: the error, and its copy of the message. With stack traces on, as in every dev build, each error takes two more, and the first one a few beside them. A call that does not fail allocates nothing.
3. **A pattern literal** `re"..."`, three blocks before `main` starts. They stay for the whole run.

Everything else on this list never allocates by itself.

- `=`, an argument, a `return`, a struct literal and an array literal, whatever their size
- a `let` of an object, `T { }`, also of a `List`, a `Map` and a `Builder`
- `&x`, `a[1..3]`, `p as *U`, `as?` and a conversion to an interface
- a function literal, and a call through a function value or an interface
- `f"..."` as an argument. It writes its parts straight into what receives them
- a `for`, a `switch`, a `defer` and the end of a block

Some of these run a function that you do not see in the line. An operator on your own type calls its `operator fn`. A `for` over your own type calls `iter` and `next`. The end of a block calls a `destruct`, and `f"{x}"` calls a `to_text`. Such a function may allocate when its body does. The specification lists every such place, and a test holds the compiler to the list.

The library allocates where its work needs memory. This table holds all of it but graphics and audio.

| In the library | Blocks |
|---|---|
| `text.copy`, `to_c`, `lower`, `upper`, `join`, `split` | one, yours to delete |
| `text.format` | one that grows for a longer text, yours to delete |
| `text.Builder`, `add` and `write` | one, which doubles when it is full, from 32 bytes. The builder ends it |
| `List`, `push` and `insert` | one, which doubles when it is full, from 8 elements. The list ends it |
| `Map.set`, `Set.add` | three, which double when they are full, from 8 entries. The map ends them |
| `mem.Arena`, `copy` and `mem.slice` | one of 4096 bytes when the last one is full, or a larger one for a larger copy |
| `io.read_line`, `io.read_all`, `fs.read_file` | the result, yours to delete, and a few that end with the call |
| `fs.list` | the slice and one per name, all yours to delete, and a few that end with the call |
| `fs.open`, `fs.write_file` and the other functions of `anti.fs` | a few, which the call, the `close` or the end of the program ends |
| `os.env`, and the directories of `anti.os` | one, and for the directories of the user a few that end with the call. A directory is yours to delete |
| `regex.compile` | four. A search takes two more and gives them back |
| `json.read` | one per object, text and slice, and a few that end with the call. The block of a text or a slice without `own` ends with the call too, since the `Arena` takes a copy |
| `json.write` | none, beyond the growth of what it writes into |
| `args.Parser` | two, which double when they are full |
| `thread.start` | two per job, until `join`. The first use of the pool takes one per thread, and one for the table of the handles |
| `thread.parallel` | the results, yours to delete, and the same few at the first use |
| `thread.Channel` | three, when it is made |
| `f"{list}"` of a `List`, a `Map` or a `Set` | one per element, key and value for its text, given back at once |

These never allocate:

- `io.print` and `io.println` of numbers and texts
- `text.trim`, `find`, `equal`, `starts_with`, `ends_with`, `chars`, `from_c`, `from_bytes`, `to_bytes`, `parse_int` and `parse_float`, when they do not fail
- reading a collection, walking it, `pop`, `remove`, `clear`, `sort` and `sort_by`
- `File.read` and `File.write` of an open file, after the first one, for which the C library takes a buffer
- `thread.Atomic`, `send` and `recv`, and in a release build `thread.Locked`. A dev build takes one block for its record of the locks when a thread first holds two at once
- `anti.math`, `anti.random` and `anti.time`

Two things take blocks outside your code. The runtime keeps the arguments and the environment of the program in blocks of its own from the start. The C library takes one block at the first text you print.

[A loop that allocates nothing]({{% relref "26-choosing-memory#a-loop-that-allocates-nothing" %}}) shows how to count the blocks of a program of your own.

## How long a thing lives

The time between the making of a thing and its end is its **lifetime**. For everything outside the heap you read it off the page: the thing lives until the closing brace of its block. The end runs in one fixed order, the last thing made first.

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

- `torch` ends with the inner block, long before `main` does.
- At the end of `main` the last thing made goes first. `house` was made after the `defer`, and the `defer` after `street`.
- The house ends from the outside in. First its own `destruct` runs, which still finds everything in place. Then its `own` fields are deleted, and then its inline objects end. This work is the **teardown** of the object.

The order is what makes it safe to use an earlier thing from a later one. `house` could hold the address of `street`, because `street` ends after it.

The same happens on every way out of a block: a `return` in the middle, a `break`, a `try` that forwards an error. The one exception is a program that stops at once, through `io.exit`, a `catch fatal` that catches an error, a failed check or a crash. Nothing is torn down then, and the system takes all memory back.

[Teardown]({{% relref "11-ownership#teardown" %}}), [own]({{% relref "11-ownership#own" %}}) and [defer]({{% relref "04-flow#defer" %}}) hold the rules in full.

### Four ways an address goes wrong

An address is a number. It does not know whether the thing it leads to is still there. Four mistakes come from that most often.

**A leak.** Nobody deletes a block. The program works, and its memory grows. A leak in code that runs once does little harm. One in a loop ends the program some day.

**A dangling address.** The thing has ended, and the address is still in use. For a local that is a pointer that outlived its block. For the heap it is a pointer that was used after the `delete`.

**A double delete.** Two places believe that they own one block, and both delete it. That damages the notes of the allocator, and the program may stop there, or somewhere else, later.

**A view into something that moved.** This one is a dangling address in disguise. No `delete` stands in the source.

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

`view` holds the address of the block with 8 scores. The ninth `push` finds that block full. The list takes a larger one, copies the scores and gives the old block back. `view` still leads to the old one.

```text
before push(9)    view ----> [ 1 2 3 4 5 6 7 8 ]
                  scores --> the same block

after push(9)     view ----> (given back)
                  scores --> [ 1 2 3 4 5 6 7 8 9 . . . . . . . ]
```

The right answer is 1. A release build gave 4 on one Mac, and it may give anything. `anti run` stops at the last line. These lines of its report name the read and the `push` that ended the block:

```text
==66742==ERROR: AddressSanitizer: heap-use-after-free on address 0x6060000005c0
READ of size 8 at 0x6060000005c0 thread T0
    #0 0x00010251cb04 in com.example.grew.first_score com/example/grew.anti:11
freed by thread T0 here:
    #1 0x00010251e45c in anti.collection.List<int>.grow anti/collection.anti:352
    #2 0x00010251cc50 in anti.collection.List<int>.push anti/collection.anti:167
    #3 0x00010251cad0 in com.example.grew.first_score com/example/grew.anti:10
```

In the library `items()` and `refs()` of a list give such a view, and so does `text()` of a `text.Builder`. Each is good until the next change of its owner. Take the view after the change, and take a new one after the next change.

### Who finds each mistake

| Mistake | The compiler | A dev build | `--memory-checks` | A release build |
|---|---|---|---|---|
| a pointer to a local that leaves its block | refuses it, in every build, where one function shows it | | does not see it | runs on |
| a leak | | | reports it at the end of the run | runs on |
| a read or a write after `delete` | | | stops there | runs on |
| a second `delete` | | | stops there | runs on, or stops somewhere |
| `delete` of a local, or of a literal | refuses it where the line shows it | | stops there | runs on, or stops somewhere |
| an old view into a list that grew | | | stops at the use | runs on |
| a list changed inside a `for` over it | | stops there | | runs on |
| an index past the end | refuses a constant one of an array | stops there | stops there for a block of the heap | runs on |

`anti run` and `anti test` are dev builds with `--memory-checks`, so they have three of the four columns. The checks see what a run does. A test that reaches a line is what makes them find its mistakes.

One leak passes the checks. A block that a module variable still points at when the program ends is not lost, so no report names it. The same holds for all that such a block leads to.

"Runs on" is the bad entry of the table. A program that runs on after such a mistake gives a wrong answer, or a right one until the day it does not. So run your tests with the checks on before you ship.

### Lending, and keep

You pass addresses to functions all day, and most of them are safe for a plain reason. The call ends before your variable does. A function that gets a pointer has it **lent** for the time of the call.

The danger is a function that stores the address somewhere. Then the thing must live on after the call, and the caller has to know. The word `keep` in the signature says so.

```anti
class Lamp { pub on: bool = false, }

class Room
{
	lamp: ?*Lamp = none,

	pub fn hang(self, keep lamp: *Lamp) { self.lamp = lamp; }
}

fn press(lamp: *Lamp) { lamp.on = !lamp.on; }
```

`press` borrows the lamp. `hang` keeps it. The compiler refuses a `hang` without the word, and it refuses the address of a local at a `keep` parameter. So the word is a check and not a comment. It does not say who deletes the lamp. That question stays yours, and [chapter 26]({{% relref "26-choosing-memory#one-object-several-users" %}}) answers it.

[The rules at a call]({{% relref "11-ownership#the-rules-at-a-call" %}}) has every rule of `keep`, and [What the compiler does not find]({{% relref "11-ownership#what-the-compiler-does-not-find" %}}) its limits.

## Memory and threads

With one thread, the next read of some bytes finds what the last write put there. With two threads that is no longer true by itself. One thread may write half of a struct while the other reads it. A processor may show the writes of one core to another in a different order. A program that depends on such a moment has a **race**, and its result differs from run to run.

Anti keeps you away from most of it with one idea: threads share almost nothing. A `worker fn` gets copies. What it takes and gives must be **sendable**, and that means values without an address in them.

```text
main                                  worker
  its locals                            its locals
  its heap blocks                       the heap blocks it makes
      |                                     |
      +------> a copy of a number, <--------+
               a struct, an array

      both ------> Atomic, Locked, Channel <------ both
```

| May cross to another thread | May not cross |
|---|---|
| a number, a `bool`, a `char`, an enum | a `str`, a slice, a pointer to anything else |
| a struct, a tuple, an array and a `?T` of such parts | an object of a class |
| `*thread.Atomic<T>`, `*thread.Locked<T>` and `*thread.Channel<T>` of such a `T` | a file, a window, a job |
| a `*thread.Locked` of a `List`, a `Map` or a `Set` of such elements | the `List`, `Map` or `Set` itself |

One slice may cross: the chunk that `thread.parallel` hands to its worker. No two chunks overlap, and `parallel` waits for all of them. So a worker may write into its chunk, and the caller finds the result afterwards.

The three shared types each make one promise about writes.

- **`Atomic<T>`**: every operation happens as a whole. All threads see all operations on all atomics in one order.
- **`Locked<T>`**: one thread at a time is inside `with`. It finds the value as the thread before it left it, all fields together.
- **`Channel<T>`**: each value sent is a copy, and one receiver gets it, the oldest first.

`join` belongs to the same list. It waits for the job, and then gives its result as a copy. The other direction holds as well. A worker finds what stood in memory before the `thread.start` or `thread.parallel` that began it.

Apart from what stood before the start, each promise is about one value: the one that is locked, sent or returned. It says nothing about other memory that a thread wrote around the same time.

The promise ends here. The compiler checks what you hand to a worker, what you send, and what the worker names itself. It does not follow the functions that the worker calls. A function that changes a module variable may be called from two workers, and nothing refuses that. In one run of such a program 200,000 calls counted 136,194. So keep module variables out of the functions that workers use, or set them before the first `thread.start` or `parallel` and only read them after that.

The heap itself is safe. Two threads may `alloc` and `delete` at the same time.

[Chapter 13]({{% relref "13-threads" %}}) shows each type with a program, and how to find a race.

## Beside other languages

| Question | Java, Python | C | C++ | Rust | Anti |
|---|---|---|---|---|---|
| What does `b = a` copy for an object? | the address | the bytes | what the copy constructor does | it moves the owner | refused, `&a` gives the address |
| Where does a local object lie? | on the heap | in the frame | in the frame | in the frame | in the frame |
| Who frees the heap? | a collector, or a count of references | you | a destructor | the owner | you, or an `own` field |
| When? | some time later | at `free` | at the end of a scope | at the end of a scope | at `delete`, or with the owner |
| Is a dangling address possible? | no | yes | yes | refused | refused for a local in most cases, possible on the heap |
| Who finds a mistake on the heap? | | a tool | a tool | the compiler | `anti run`, while the program runs |

**For a reader from Java or Python.** A variable of a struct type is the thing and not a name for it. Nothing keeps a heap object alive for you: a pointer to it is not a claim on it. In return an object ends at a line you can point at, and a `destruct` replaces `finally` and `with`.

**For a reader from C.** Frames, heap and addresses are what you know. Three things are new. An object ends by itself, an `own` field frees its block, and the compiler refuses a pointer to a local that escapes.

**For a reader from C++.** No copy constructor and no move exists. A class stays where it was made. An `own` field is close to `unique_ptr`, with one difference. `=` into it does not delete the old object, so you write the `delete` yourself. There is no `shared_ptr`.

**For a reader from Rust.** A program has one owner per object, as you are used to. But a borrow is checked inside one function and through signatures with `keep`, without lifetimes. So the compiler misses mistakes that Rust refuses, and `anti run` is there to find them.

Anti has no collector, and it counts no references. Nothing runs in the background, and no `=` has a hidden cost. The price is one question that you answer for each thing on the heap: who ends it?

## The picture in ten lines

1. A variable holds the thing, or it holds the address of the thing. The type says which.
2. `=`, an argument and a `return` copy the bytes of the variable and nothing behind them.
3. An object of a class is never copied. Pass its address.
4. A `let` puts a thing in the frame, and the thing ends with its block.
5. `alloc` puts a thing on the heap, and it ends at its `delete`.
6. A field and an element lie inside their owner and end with it.
7. Literals and module variables are there for the whole run.
8. A slice and a `str` lead to bytes that somebody else holds.
9. The last thing made ends first.
10. Threads get copies. What they share is an `Atomic`, a `Locked` or a `Channel`.
