---
title: "Choosing memory"
description: "Which form of memory to take for which problem: locals, fields, alloc, own, lists, an `Arena` and pools, with counted examples."
summary: "A short list of questions that leads to a form, one section per form with its cost and its limits, six problems solved in two or three ways with counted allocations, one owner for a thing with several users, loops that allocate nothing, and the common mistakes."
date: 2026-12-26T09:00:00+01:00
lastmod: 2026-12-26T09:00:00+01:00
draft: true
weight: 260
tags: [compilers, programming-languages]
keywords: [memory, alloc, own, List, Arena, pool, allocation]
---

You are about to write a `let`, an `alloc` or a `List`, and you wonder which. This chapter answers that. [Chapter 25]({{% relref "25-memory-model" %}}) explains how memory works: the frame, the heap, the memory of the whole run, and when each thing ends. Here you choose.

One rule covers most programs. **Take the first form that works, from the top of the list.** The forms near the top end by themselves. The first four allocate nothing. Each step down gives you more freedom, and asks you to look after something.

## Start with these questions

One question comes before the others. **Do two threads use the thing?** Then take a `Locked`, an `Atomic` or a `Channel` from `alloc`, as [Things that threads share](#things-that-threads-share) shows. Most things belong to one thread. For those, ask in this order, and stop at the first yes.

| Ask about the thing | Take | Section |
|---|---|---|
| Is it used in one block alone? | a `let` | [A local](#a-local) |
| Is it a few values of a number you know now? | an array `[N]T` in a `let` | [An array in the frame](#an-array-in-the-frame) |
| Is it a part that its object always has? | a field that holds it | [An inline field](#an-inline-field) |
| Is it one value for the whole program, such as a count? | a module variable | [A module variable](#a-module-variable) |
| Is it a row that grows, or do you search by a name? | `List`, `Map` or `Set` | [A collection](#a-collection) |
| Is it a row whose length you learn once, while the program runs? | `alloc [n]T` | [A row of a computed length](#a-row-of-a-computed-length) |
| Is it a part that may be absent, or that you replace? | `alloc` and an `own` field | [An own field](#an-own-field) |
| Do other objects store its address? | `alloc` and `defer delete` | [An object from alloc](#an-object-from-alloc) |
| Is it one of many copies that all end together? | a `mem.Arena` | [`mem.Arena`](#memarena) |

A text has questions of its own, in [Texts](#texts). Memory from a C library has them too, in [Memory that C gave](#memory-that-c-gave).

Two more questions help when you hesitate.

- **Does somebody store its address?** Then it must lie still and live long enough. That rules out a local, and an element of a `List` that grows.
- **How many will there be?** One allocation is nothing to think about. One per element of a million is.

## The forms

### A local

Use a `let` for everything that one block needs: a number, a struct, a list you fill and read, an object with a `destruct`. This is the normal case, also for objects of a class. A reader from Java looks for `new` here and needs none.

```anti
//! name: ticket
import anti.collection.{List};
import anti.io;

struct Item { name: str, cents: int }

fn main() -> int
{
	let items = List<Item> { };
	items.push(Item { name: "tea", cents: 180 });
	items.push(Item { name: "cake", cents: 350 });
	let sum = 0;
	for item in items {
		sum += item.cents;
	}
	io.println(f"{items.len()} items, {sum} cents");
	return 0;
}
```

```text output
2 items, 530 cents
```

`items`, `sum` and `item` are locals. The list gives its block back at the end of `main`, and no line says so.

- **Cost.** Nothing for the local itself. The list takes one block when the first item comes.
- **Not when** the thing must outlive the block, or when a `keep` parameter wants its address. The compiler refuses both.
- **When you outgrow it.** To hand a struct to the caller, return it. To hand out an object of a class, make it with [`alloc`](#an-object-from-alloc). Or let the caller make the object and pass its address: `fn fill(items: *List<Item>)`. That last form allocates least, and the caller keeps the choice.

### An array in the frame

Use `[N]T` for a few values whose number you know while you write. Examples are the days of a week, the corners of a box and a buffer for reading a file in parts.

```anti
//! name: week
import anti.io;

fn warmest(days: []int) -> int
{
	let best = 0;
	for i, degrees in days {
		if degrees > days[best] {
			best = i;
		}
	}
	return best;
}

fn main() -> int
{
	let week = [12, 14, 13, 17, 15, 11, 9];
	let day = warmest(week[0..week.len]);
	io.println(f"day {day + 1} with {week[day]} degrees");
	return 0;
}
```

```text output
day 4 with 17 degrees
```

`warmest` takes a slice, so it works for a row of any length and copies no element.

- **Cost.** None beyond its bytes.
- **Not when** it is large. All frames of a thread share a few megabytes, and a worker has less. Hold an array in a frame of `main` below some hundred kilobytes. In a worker, stay below some ten.
- **When you outgrow it.** For a length known at run time take [`alloc [n]T`](#a-row-of-a-computed-length). For a row that grows take a [`List`](#a-collection). The functions that take a slice need no change.

An array beside a count is also a small list with a fixed limit, `room: [8]Item` and `used: int`. It allocates nothing, and you decide what happens when it is full.

### An inline field

Put a part into its object when every object has it. `pub engine: Engine` is the engine itself, made with the car and ended with it.

```anti
//! name: inline
import anti.collection.{List};
import anti.io;

class Engine
{
	pub power: int = 90,
}

class Car
{
	pub engine: Engine,
	pub seats: List<str>,

	pub fn seat(self, keep name: str) { self.seats.push(name); }
}

fn main() -> int
{
	let car = Car { };
	car.engine.power += 10;
	car.seat("ann");
	car.seat("bob");
	io.println(f"{car.engine.power} and {car.seats}, {size_of(Car)} bytes");
	return 0;
}
```

```text output
100 and ["ann", "bob"], 128 bytes
```

Neither `engine` nor `seats` needs a line to make it or to end it.

- **Cost.** No allocation, and no address to follow. The object is as large as its parts together.
- **Not when** the part may be absent, is of the same type as the object, or is shared with others. A struct holds no object of a class, so its holder has to be a class.
- **When you outgrow it.** Change the field to `own engine: *Engine` or `own engine: ?*Engine`. `car.engine.power` reads the same for a `*Engine`.

### A module variable

Use a `let` outside every function for a value that belongs to the whole program: a count of calls, a setting, a small table of results.

```anti
//! name: verbose
import anti.io;

pub let verbose: bool = false;
pub let notes: int = 0;

fn note(what: str)
{
	notes += 1;
	if verbose {
		io.println(what);
	}
}

fn main() -> int
{
	note("start");
	verbose = true;
	note("work");
	io.println(f"{notes} notes");
	return 0;
}
```

```text output
work
2 notes
```

- **Cost.** No allocation. The bytes are there for the whole run.
- **Not when** a worker thread changes it, since nothing guards it. And not for the state of the program, because a function that reads it does not say so in its signature. A test cannot hand it another one either.
- **When you outgrow it.** Collect the variables in a class, make one object in `main`, and pass its address. An object of a class cannot stand in a module variable anyway.

### An object from alloc

Use `alloc` when a thing outlives the function that makes it, or when other objects store its address. Write the end right below the line that receives it, `defer delete(p);`.

```anti
//! name: world
import anti.io;

class Player
{
	pub name: str,
	pub gold: int = 0,
}

class Camera
{
	target: ?*Player = none,

	pub fn follow(self, keep who: *Player) { self.target = who; }

	pub fn show(self)
	{
		if let who = self.target {
			io.println(f"{who.name} with {who.gold} gold");
		}
	}
}

fn main() -> int
{
	let player = alloc Player { name: "ann" };
	defer delete(player);
	let camera = Camera { };
	camera.follow(player);
	player.gold += 30;
	camera.show();
	return 0;
}
```

```text output
ann with 30 gold
```

The camera stores the address of the player, and says so with `keep`. A `let player = Player { ... };` is refused at that call. The compiler cannot know how long the camera keeps the address.

- **Cost.** One call of the allocator to make it and one to end it.
- **Not when** one block uses the thing and nobody stores its address. Then a `let` does the same with less.
- **When you outgrow it.** When a second `delete` seems to be needed somewhere, the thing wants an owner. Put it in an [`own` field](#an-own-field) of the object that decides about it.

The state of a whole program often has this form: one object of a class `Game` or `App`, made with `alloc` in `main` with one `defer`. Everything else hangs below it.

### Things that threads share

Two threads must not write to the same plain value. Use an `Atomic` for a number, a `Locked` for anything larger, and a `Channel` for values that move from one thread to another. Take each from `alloc`. A worker keeps its address, and a local could end first.

Here two jobs take numbers from one list until it is empty, and add to one sum.

```anti
//! name: shared
import anti.collection.{List};
import anti.io;
import anti.thread;

worker fn work(shared: (*thread.Locked<List<int>>, *thread.Atomic<int>)) -> int
{
	let (todo, sum) = shared;
	let done = 0;
	while true do {
		let next: ?int = none;
		todo.with(fn(list) { next = list.pop(); });
		let n = next else { break; };
		sum.add(n * n);
		done += 1;
	}
	return done;
}

fn main() -> int
{
	let todo = alloc thread.Locked<List<int>> { };
	defer delete(todo);
	let sum = alloc thread.Atomic<int> { };
	defer delete(sum);
	todo.with(fn(list) {
		for n in 1..101 {
			list.push(n);
		}
	});
	let one = thread.start(work, (todo, sum));
	let two = thread.start(work, (todo, sum));
	let done = one.join() + two.join();
	io.println(f"{done} done, sum {sum.load()}");
	return 0;
}
```

```text output
100 done, sum 338350
```

`main` owns both things, and the workers borrow them. So `main` waits with `join` for every job before its block ends and the `defer` lines run. A `return` between `start` and `join` would delete what a job still uses. With `let sum = thread.Atomic<int> { };` and `&sum`, the compiler refuses the `start`.

- **Cost.** One allocation for a `Locked` or an `Atomic`, four for a `Channel`, and none for a `with`, a `send` or a `recv` in a release build. A `List` inside a `Locked` still takes its own blocks as it grows.
- **Not when** the threads can work apart. `thread.parallel` gives each worker its own part of a slice and collects the results, and nothing is shared.
- **When you outgrow it.** Jobs that wait for one lock most of the time gain little. Let each collect its own result, and put the results together after `join`.

[Chapter 13]({{% relref "13-threads" %}}) shows all three.

### An own field

Use `own` before a pointer field when the object decides about the thing behind it, and an inline field will not do. The part may be absent, it may be replaced, or its class may differ from object to object.

```anti
//! name: hands
import anti.io;

abstract class Tool
{
	pub abstract fn use_once(self) -> str;
}

class Hammer inherits Tool
{
	concrete fn use_once(self) -> str { return "bang"; }
}

class Saw inherits Tool
{
	concrete fn use_once(self) -> str { return "zzz"; }
}

class Worker
{
	own tool: ?*Tool = none,

	pub fn take(self, keep tool: *Tool)
	{
		if self.tool == tool {
			return;
		}
		delete(self.tool);
		self.tool = tool;
	}

	pub fn work(self) -> str
	{
		let tool = self.tool else { return "nothing to do"; };
		return tool.use_once();
	}
}

fn main() -> int
{
	let bob = Worker { };
	io.println(bob.work());
	bob.take(alloc Hammer { });
	io.println(bob.work());
	bob.take(alloc Saw { });
	io.println(bob.work());
	return 0;
}
```

```text output
nothing to do
bang
zzz
```

`take` deletes the old tool before it stores the new one. `=` into an `own` field deletes nothing by itself. `delete` of `none` does nothing, so the first `take` works too. The test at the top is for a worker that gets the tool it holds already. Without it, `take` would delete the tool and then keep its address.

- **Cost.** One allocation per part, and 8 bytes in the object.
- **Not when** another object owns the thing already. Two owners delete it twice.
- **When you outgrow it.** For many parts take an `own` list of pointers. For parts that never differ in class take a list of structs.

### A row of a computed length

Use `alloc [n]T` when you learn the length once and it never changes: the pixels of a picture, the cells of a board.

```anti
//! name: board
import anti.io;

class Board
{
	pub width: int,
	pub height: int,
	own cells: []int,

	pub fn at(self, x: int, y: int) -> *int
	{
		return &self.cells[y * self.width + x];
	}
}

fn board(width: int, height: int) -> *Board
{
	return alloc Board { width: width, height: height, cells: alloc [width * height]int };
}

fn main() -> int
{
	let b = board(40, 30);
	defer delete(b);
	*b.at(39, 29) = 5;
	*b.at(39, 29) += 1;
	io.println(f"{*b.at(39, 29)} in a board of {b.width * b.height}");
	return 0;
}
```

```text output
6 in a board of 1200
```

One block holds all 1200 cells, row after row. A list of 30 rows, each a list of its own, takes 30 objects and many more blocks. It gives nothing for them when every row has the same length.

- **Cost.** One allocation, whatever `n` is. Every element starts with its default.
- **Not when** the row grows. A slice has no `push`.
- **When you outgrow it.** Take a `List<T>`. Code that reads the slice reads `items()` of the list in the same way.

It works for objects of a class too. `alloc [100]Enemy` is one block with a hundred enemies, and one `delete` ends them all. A `List<Enemy>` does not exist, since a list copies its elements.

### A collection

Use a `List` for a row that grows, a `Map` to find a value by a name, and a `Set` to know whether a value came before. You write no size and no growth. [Chapter 16]({{% relref "16-collections" %}}) has all their functions.

The choice that matters is what the elements are.

| The elements | Take | Who ends them |
|---|---|---|
| numbers, small structs, views of texts | `List<int>`, `List<Item>`, `List<str>` | nobody, they own nothing |
| objects that this list decides about | `own all: List<*Enemy>` in a class | the object with the field |
| objects that another object owns | `List<*Enemy>` without `own` | the other object |
| texts that the list must keep | `own names: List<str>`, filled with `text.copy` | the object with the field |

`own` stands on a field of a class alone. A list in a `let` that holds the only pointers to its objects needs `collection.delete_all(&all);` in a `defer`.

```anti
//! name: wave
import anti.collection.{List};
import anti.io;

class Enemy
{
	pub hp: int,

	fn destruct(self) { io.println(f"  enemy of {self.hp} ends"); }
}

class Wave
{
	own all: List<*Enemy>,

	pub fn add(self, hp: int) { self.all.push(alloc Enemy { hp: hp }); }

	pub fn strongest(self) -> ?*Enemy
	{
		let best = self.all.get(0) else { return none; };
		for e in self.all {
			if e.hp > best.hp {
				best = e;
			}
		}
		return best;
	}
}

fn main() -> int
{
	let wave = Wave { };
	wave.add(3);
	wave.add(8);
	if let e = wave.strongest() {
		io.println(f"strongest {e.hp}");
	}
	return 0;
}
```

```text output
strongest 8
  enemy of 8 ends
  enemy of 3 ends
```

- **Cost.** An empty collection allocates nothing. A list takes a new block each time it is full, twice as large as the last. A thousand `push` take 8 blocks in turn.
- **Not when** the number is fixed. An array or one `alloc [n]T` is smaller and has no growth.
- **When you outgrow it.** When finding an element in a list takes the time, add a `Map` beside it. When the growth itself is in the way, make a [pool](#things-that-come-and-go).

### `mem.Arena`

Use a `mem.Arena` for many small texts or rows that all end at one moment, such as the names of one document. Copy into it and forget the copies. The `Arena` ends them all.

An `Arena` often stands in the object that uses its copies, so both end together.

```anti
//! name: names
import anti.collection.{List};
import anti.io;
import anti.mem;

class Names
{
	texts: mem.Arena,
	pub all: List<str>,

	pub fn add(self, name: str) { self.all.push(self.texts.copy(name)); }
}

fn main() -> int
{
	let names = Names { };
	let line = "ann;bob;cleo";
	names.add(line[0..3]);
	names.add(line[4..7]);
	names.add(line[8..12]);
	io.println(f"{names.all}");
	return 0;
}
```

```text output
["ann", "bob", "cleo"]
```

`all` has no `own`, because the `Arena` ends the texts. With `own` both would free them. The class is needed for another reason too. With the `Arena` and the list as two locals of `main`, the compiler refuses the `push`, since the text could outlive its `Arena`.

- **Cost.** One block of 4096 bytes for as many small copies as fit.
- **Not when** single copies must go early. An `Arena` gives nothing back before its end. One that lives as long as the program and takes copies in a loop grows without end.
- **When you outgrow it.** Give the `Arena` a shorter life: one per document, one per level, one per request.

An `Arena` takes texts and slices of values. It makes no objects of a class.

### Texts

A `str` is an address and a length, so ask where its letters lie.

| The text | Where its letters lie | Take it when |
|---|---|---|
| a literal, `"ann"` | in the program, for the whole run | you know it while you write |
| a view: `s[0..3]`, `text.trim(s)`, a part of `text.split` | inside the longer text | the longer text lives longer than the view |
| a copy: `text.copy(s)`, `text.format(f"...")` | in a block of its own | it must outlive what it came from |
| a copy in an `Arena` | in a block of the `Arena` | many of them end together |
| a `text.Builder` | in the block of the builder | you put it together from parts |

Many programs need none of the copies. To print or to write a text into a file, hand the `f"..."` over as it is. It allocates nothing.

```anti
//! name: greeting
import anti.io;
import anti.text;

class Person
{
	pub own name: str = "",

	pub fn rename(self, name: str)
	{
		let fresh = text.copy(name);
		delete(self.name);
		self.name = fresh;
	}
}

fn main() -> int
{
	let input = "  ada lovelace ";
	let whole = text.trim(input);
	let space = text.find(whole, " ") ?? whole.len;

	let ada = Person { };
	ada.rename(whole[0..space]);

	let out = text.Builder { };
	for i in 0..3 {
		out.add(f"{ada.name}{i} ");
	}
	io.println(f"{out.text()}from {whole.len} letters");
	return 0;
}
```

```text output
ada0 ada1 ada2 from 12 letters
```

`whole` and the part before the space are views, and they cost nothing. The person keeps the name for longer than `main` knows, so `rename` copies it. It copies first and deletes the old name after that, because `name` may be a part of the old name, as in `ada.rename(ada.name[0..2])`. The `""` of a new person may be deleted too.

A field for a text has two honest forms. `own name: str` with a copy works for every text, and costs one block. `keep name: str` in a plain field costs nothing, and asks the caller for a text that lives long enough. Take the first unless you know that the texts are literals.

### Memory that C gave

A C library that gives you memory also has a function that takes it back. Call that function, and never `delete`. Put the pointer in a class of your own, and its `destruct` makes the call for you.

```anti
//! name: pixels
import anti.c;
import anti.io;

extern fn calloc(count: c.size_t, size: c.size_t) -> ?*byte;
extern fn free(p: ?*byte);

class Pixels
{
	room: ?*byte = none,
	len: int = 0,

	fn construct(self, len: int) may fail
	{
		self.room = calloc(len as c.size_t, 1 as c.size_t);
		if self.room == none {
			fail "no memory for the pixels";
		}
		self.len = len;
	}

	pub fn all(self) -> []byte { return []byte { ptr: self.room, len: self.len }; }

	fn destruct(self) { free(self.room); }
}

fn main() -> int
{
	let p = Pixels(4) catch fatal;
	for at in &p.all() {
		*at = 7;
	}
	io.println(f"{p.all()[3]} in the last of {p.all().len} pixels");
	return 0;
}
```

```text output
7 in the last of 4 pixels
```

Here `calloc` and `free` of the C library stand for the two functions of a library. The field has no `own`, since `own` would call `delete`. The slice of `all` gives the memory a length, so a dev build checks each index.

- **Cost.** What the C library takes. The class adds nothing.
- **Not when** the memory belongs to C and C ends it, such as a text that a C function lends. Read it, or copy it with `text.copy(text.from_c(p))`.

[Chapter 17]({{% relref "17-c-interop" %}}) shows how to call C.

## Six problems, counted

A choice is easier to judge with numbers. Each problem below is solved in two or three ways, and the tables count the requests for memory. The counts are of release builds on macos-arm64, without the blocks that the runtime and the system take before `main`. There is one for each variable of the environment among them. The one block of the first print is left out too. The bytes are what the program asked for in all requests together.

### Many small records

A program reads a thousand measurements of 24 bytes each. The struct can lie in the list itself. The other way is a list of pointers, with each record in a block of its own.

```anti
//! name: records
import anti.collection.{List};
import anti.io;

struct Reading
{
	hour: int,
	low: f64,
	high: f64,
}

fn main() -> int
{
	let all = List<Reading> { };
	for hour in 0..1000 {
		all.push(Reading { hour: hour, low: (hour % 7) as f64, high: 20.0 });
	}
	for r in all.refs() {
		r.high -= r.low;
	}
	let sum = 0.0;
	for r in all {
		sum += r.high;
	}
	io.println(f"{all.len()} readings, mean {sum / 1000.0:.2}");
	return 0;
}
```

```text output
1000 readings, mean 17.00
```

| Form | Requests | Bytes |
|---|---:|---:|
| `List<Reading>` of structs | 8 | 48,960 |
| `own` `List<*Reading>`, with `alloc` per record | 1,008 | 40,320 |
| one `alloc [1000]Reading` | 1 | 24,000 |

Take the list of structs. The records lie side by side, and nothing needs an end. `refs()` gives the address of each record for a change in place. Take one `alloc [n]` when you know the number before you start.

Take pointers when the elements are objects of a class, or when something stores their addresses. A list that grows moves its structs, and an address of one is then wrong.

### A tree

Each node of a tree has parts of its own type, so a node cannot hold them inline. The plain form is an `own` pointer for each branch.

```anti
//! name: tree
import anti.io;

class Leaf
{
	pub word: str,
	pub own left: ?*Leaf = none,
	pub own right: ?*Leaf = none,
}

class Tree
{
	own root: ?*Leaf = none,

	pub fn add(self, keep word: str)
	{
		let made = alloc Leaf { word: word };
		let at = self.root else {
			self.root = made;
			return;
		};
		while true do {
			if word < at.word {
				let next = at.left else {
					at.left = made;
					return;
				};
				at = next;
			} else {
				let next = at.right else {
					at.right = made;
					return;
				};
				at = next;
			}
		}
	}

	pub fn print(self) { walk(self.root); }
}

fn walk(leaf: ?*Leaf)
{
	if let l = leaf {
		walk(l.left);
		io.print(f" {l.word}");
		walk(l.right);
	}
}

fn main() -> int
{
	let tree = Tree { };
	for word in ["pear", "fig", "plum", "apple", "kiwi"] {
		tree.add(word);
	}
	io.print("words:");
	tree.print();
	io.println("");
	return 0;
}
```

```text output
words: apple fig kiwi pear plum
```

One `Tree` ends, and every leaf below it ends too. No line says how.

The second form keeps all nodes in one list and names them by their index. A node is then a struct, `left` and `right` are an `int`, and -1 means that there is none.

```anti
import anti.collection.{List};

struct Twig { word: str, left: int = -1, right: int = -1 }

class Twigs
{
	pub all: List<Twig>,

	pub fn add(self, keep word: str)
	{
		let made = self.all.len();
		self.all.push(Twig { word: word });
		if made == 0 {
			return;
		}
		let twigs = self.all.items();
		let at = 0;
		while true do {
			let twig = &twigs[at];
			let side = &twig.right;
			if word < twig.word {
				side = &twig.left;
			}
			if *side < 0 {
				*side = made;
				return;
			}
			at = *side;
		}
	}
}
```

`items()` stands after the `push`, because the `push` may move all twigs.

| Form, for 1000 nodes | Requests | Bytes |
|---|---:|---:|
| `own` pointers, 40 bytes per leaf | 1,000 | 40,000 |
| indexes into a `List`, 32 bytes per twig | 8 | 65,440 |

Take the pointers first. They are easy to read, and a branch can be cut off and deleted. Take the indexes for a tree of very many nodes that is built once and ends as a whole.

`own` pointers have one limit. The end of a leaf calls the end of the leaf below it, and each call has a frame. `walk` calls itself in the same way. The tree above does not balance itself. Words in random order give a depth of a few dozen. Words that arrive sorted give a chain, with every leaf on the right of the one before.

A chain is as deep as it is long. One of a million nodes overflowed the stack at its end, in a release build on a Mac. One of 100,000 did so under `anti run`. So use a `List` for a long row. Or end the chain in a loop, in the `destruct` of the object that holds it:

```anti
//! name: long_chain
import anti.io;

class Node
{
	pub n: int,
	pub own next: ?*Node = none,
}

class Chain
{
	own first: ?*Node = none,

	pub fn add(self, n: int)
	{
		let made = alloc Node { n: n };
		made.next = self.first;
		self.first = made;
	}

	fn destruct(self)
	{
		while true do {
			let node = self.first else { break; };
			self.first = node.next;
			node.next = none;
			delete(node);
		}
	}
}

fn main() -> int
{
	let chain = Chain { };
	for n in 0..1000000 {
		chain.add(n);
	}
	io.println("a million nodes");
	return 0;
}
```

```text output
a million nodes
```

The line `node.next = none;` is the one that matters. It takes the rest of the chain out of the node, so `delete(node)` ends one node and no more.

### A buffer that is used again

A loop makes a line of text on every turn, writes it somewhere and needs it no more.

```anti
//! name: lines
import anti.io;
import anti.text;

fn main() -> int
{
	let letters = 0;
	let line = text.Builder { };
	for i in 0..1000 {
		line.clear();
		line.add(f"line {i}");
		letters += line.len();
	}
	io.println(f"{letters} letters");
	return 0;
}
```

```text output
7890 letters
```

| Form | Requests |
|---|---:|
| `text.format` and `delete` on every turn | 1,000 |
| a `text.Builder` made inside the loop | 1,000 |
| one before the loop, with `clear()` on every turn | 1 |

`clear()` forgets the letters and keeps the room. A `List`, a `Map` and a `Set` do the same. So move the `let` of a buffer above the loop, and clear it at the start of each turn. It is often the cheapest improvement a program can get.

### A cache

A cache keeps results, so that a slow function runs once per question. The easy form is a `Map` from question to answer. Its problem is that nothing ever leaves it.

```anti
//! name: cache
import anti.collection.{Map};
import anti.io;

const MOST: int = 64;

fn slow(n: int) -> int
{
	let steps = 0;
	while n != 1 do {
		if n % 2 == 0 {
			n /= 2;
		} else {
			n = 3 * n + 1;
		}
		steps += 1;
	}
	return steps;
}

class Cache
{
	known: Map<int, int>,
	pub misses: int = 0,

	pub fn steps(self, n: int) -> int
	{
		if let found = self.known.get(n) {
			return found;
		}
		if self.known.len() == MOST {
			self.known.clear();
		}
		self.misses += 1;
		let made = slow(n);
		self.known.set(n, made);
		return made;
	}
}

fn main() -> int
{
	let cache = Cache { };
	let sum = 0;
	for i in 0..10000 {
		sum += cache.steps(1 + i % 50);
	}
	io.println(f"sum {sum}, computed {cache.misses} times");
	return 0;
}
```

```text output
sum 213200, computed 50 times
```

| Form, for 1000 different questions | Requests | Bytes |
|---|---:|---:|
| a `Map` without a limit | 24 | 114,336 |
| a `Map` that is cleared at 64 entries | 12 | 6,768 |
| an array of 64 slots, `slots[n % 64]` | 0 | 0 |

A cache needs a limit from the start. The one above throws everything away when it is full, which is crude and works. The array of slots allocates nothing. Each question has one slot, and a new answer replaces the old one there. `whole_run` in [chapter 25]({{% relref "25-memory-model#memory-of-the-whole-run" %}}) is such a cache.

When the answers are objects or texts, the cache owns them. Hold the map in an `own` field, and empty it with `collection.delete_all(&self.known)`. `clear()` would lose them. Two things follow.

- An answer that you handed out ends when the cache is emptied. The caller uses it at once, or copies it.
- An `own` map deletes its keys too. So make a key of type `str` with `text.copy`.

### Texts read from a file

A program reads a file of a thousand lines and keeps the lines. The whole file is one block already. So the lines can be views into it.

```anti
//! name: lines_of_file
import anti.fs;
import anti.io;
import anti.text;

class Lines
{
	own bytes: []byte,
	pub all: []str,

	fn construct(self, path: str) may fail
	{
		self.bytes = try fs.read_file(path);
		let whole = try text.from_bytes(self.bytes);
		self.all = text.split(whole, "\n");
	}

	fn destruct(self) { delete(self.all); }
}

fn main() -> int
{
	fs.write_file("fruit.txt", b"apple\nfig\nplum") catch fatal;
	let lines = Lines("fruit.txt") catch fatal;
	fs.remove("fruit.txt") catch fatal;
	for line in lines.all {
		io.println(f"{line.len} {line}");
	}
	return 0;
}
```

```text output
5 apple
3 fig
4 plum
```

The program removes the file at once, since the object holds its bytes. The bytes and the views stand in one object, so they end together. `all` has no `own`. An `own []str` would delete each text, and these are parts of `bytes`. So `destruct` deletes the slice alone.

| Form, for 1000 lines after the file is read | Requests | What it needs |
|---|---:|---|
| views into the file, from `text.split` | 1 | the whole file stays in memory |
| each line copied into a `mem.Arena`, and a list | 11 | the file may go |
| each line copied with `text.copy`, in an `own` list | 1,009 | the file may go, and each line may go alone |

The lines had six or seven letters. Each row counts the one request of `text.split`. Take the views when you need most of the file. Take the `Arena` when you keep a little of a large file, such as one name per line. Take the copies when lines come and go one by one.

### Things that come and go

Shots, sparks, connections: things appear and end all the time, and never more than some number at once. The usual form in Java is an object per thing. The better one is a **pool**, an array made up front with a count of the things alive.

```anti
//! name: shots
import anti.io;

const MOST: int = 64;

struct Shot { x: int = 0, left: int = 0 }

struct Shots
{
	room: [MOST]Shot = [Shot { }; MOST],
	live: int = 0,

	fn fire(self, x: int) -> bool
	{
		if self.live == MOST {
			return false;
		}
		self.room[self.live] = Shot { x: x, left: 5 + x % 7 };
		self.live += 1;
		return true;
	}

	fn step(self)
	{
		let i = 0;
		while i < self.live do {
			let shot = &self.room[i];
			shot.x += 1;
			shot.left -= 1;
			if shot.left > 0 {
				i += 1;
				continue;
			}
			self.live -= 1;
			self.room[i] = self.room[self.live];
		}
	}
}

fn main() -> int
{
	let shots = Shots { };
	let fired = 0;
	let most = 0;
	for turn in 0..250 {
		for k in 0..4 {
			if shots.fire(4 * turn + k) {
				fired += 1;
			}
		}
		shots.step();
		if shots.live > most {
			most = shots.live;
		}
	}
	io.println(f"{fired} fired, at most {most} at once, {shots.live} left");
	return 0;
}
```

```text output
1000 fired, at most 28 at once, 28 left
```

The first `live` places hold the shots that exist. A shot that ends gives its place to the last one:

```text
live 5     [ a ][ b ][ c ][ d ][ e ][   ][   ]
b ends     [ a ][ e ][ c ][ d ][   ][   ][   ]     live 4
```

The loop does not step `i` after a swap, since the shot that moved in has not had its turn. It never asks whether a place is empty, because the count answers that.

| Form, for 1000 shots | Requests |
|---|---:|
| `alloc` per shot, `delete` at its end, in a `List<*Shot>` | 1,003 |
| the pool | 0 |

The swap changes the order. Where the order matters, move the later things down by one place. A pool of large things, or of thousands, belongs in one block of `alloc [n]T` in place of the frame. And a shot has no lasting address, so nobody may store one.

## One object, several users

A ship stands in the list of the fleet, on the radar and in the hands of its captain. In Python all three hold it, and it goes when the last one lets go. Rust and C++ can count the users, with `Rc` and `shared_ptr`. Anti has no such count.

So choose one owner. Ask who decides that the ship is gone. The radar does not, and the captain does not. The fleet does. The fleet owns the ship, and the others **borrow** it: they hold a plain pointer, and never delete.

One rule keeps the borrowers right. **The owner tells them before it deletes.**

```anti
//! name: fleet
import anti.collection.{List};
import anti.io;

class Ship
{
	pub name: str,

	fn destruct(self) { io.println(f"  {self.name} is gone"); }
}

class Radar
{
	pub target: ?*Ship = none,

	pub fn forget(self, ship: *Ship)
	{
		if self.target == ship {
			self.target = none;
		}
	}
}

class Fleet
{
	own ships: List<*Ship>,
	pub radar: Radar,

	pub fn launch(self, keep name: str) -> *Ship
	{
		let ship = alloc Ship { name: name };
		self.ships.push(ship);
		return ship;
	}

	pub fn sink(self, ship: *Ship)
	{
		self.radar.forget(ship);
		for i, s in self.ships.items() {
			if s == ship {
				self.ships.remove(i);
				break;
			}
		}
		delete(ship);
	}
}

fn main() -> int
{
	let fleet = alloc Fleet { };
	defer delete(fleet);
	fleet.launch("Argo");
	let beagle = fleet.launch("Beagle");
	fleet.radar.target = beagle;
	fleet.sink(beagle);
	io.println(f"radar empty: {fleet.radar.target == none}");
	return 0;
}
```

```text output
  Beagle is gone
radar empty: true
  Argo is gone
```

`own` stands once, on the list of the fleet. Every way to end a ship goes through `sink`, which tells the radar, takes the ship off the list and deletes it. The local `beagle` holds an old address after that call, and `main` leaves it alone.

The fleet itself comes from `alloc`. The compiler takes the pointer that `launch` gives for one that may lead into the fleet. With a `let` for the fleet it would refuse to store that pointer in the radar and then call `sink`.

This works while the borrowers are few and the owner knows them. With many borrowers, hold a number in place of a pointer.

```anti
//! name: harbor
import anti.collection.{List};
import anti.io;

struct Ship { name: str, afloat: bool = true }

class Harbor
{
	ships: List<Ship>,

	pub fn launch(self, keep name: str) -> int
	{
		self.ships.push(Ship { name: name });
		return self.ships.len() - 1;
	}

	pub fn sink(self, at: int) { self.ships.items()[at].afloat = false; }

	pub fn find(self, at: int) -> ?Ship
	{
		let ship = self.ships.get(at) else { return none; };
		if !ship.afloat {
			return none;
		}
		return ship;
	}
}

fn main() -> int
{
	let harbor = Harbor { };
	let argo = harbor.launch("Argo");
	let beagle = harbor.launch("Beagle");
	harbor.sink(beagle);
	for at in [argo, beagle] {
		if let ship = harbor.find(at) {
			io.println(f"{at}: {ship.name}");
		} else {
			io.println(f"{at}: no such ship");
		}
	}
	return 0;
}
```

```text output
0: Argo
1: no such ship
```

A place in the list is a number that anybody may store. It stays right when the list grows and moves. A user asks the harbor each time and gets a `?Ship`, so the compiler makes it handle a ship that is gone.

Two things belong to this form. A place is never removed, only marked, because `remove` would shift the places behind it. And a place that you use again needs a second number, a count of its uses, that the user stores beside the place. Otherwise an old number finds the new ship. The files, sounds and jobs of the library work in that way.

| | Owner and pointers | Places in a list |
|---|---|---|
| Reading | direct, `ship.name` | through the owner |
| A user of something gone | reads freed memory, and `anti run` reports it | gets `none` |
| The owner must | tell each borrower | mark the place |
| Good for | a few users with a clear end | many users, or saving to a file |

## A loop that allocates nothing

A game computes a picture sixty times a second. An allocation in that loop takes a time that nobody can promise, and memory that runs out there ends the game in the middle. The same holds for a program that answers requests all day, or fills a buffer with sound.

So split the program in two. Before the loop, make everything. In the loop, use what is there.

| In the loop, leave out | Make before the loop |
|---|---|
| `alloc` for each thing that appears | a pool with room for the most there can be |
| `text.format` | a `text.Builder` with `clear()`, or an `f"..."` handed on directly |
| a new `List` or `Map` on each turn | one, with `clear()` on each turn |
| `push` without a limit | a pool, or a list that has reached its size |
| `text.split` | a loop with `text.find` over the text |
| `fs.read_file` | `fs.open` once, and `read` into an array |

A `List` has no function that reserves places in advance. Two ways replace it. Take `alloc [n]T` and a count, as the pool does. Or `push` the most elements there can be before the loop and call `clear()`, which keeps the room.

A program that cannot get its memory then says so at the start, and never later. [A frame]({{% relref "22-graphics#a-frame" %}}) of chapter 22 does this for a game with a window.

### See that it is true

Do not trust your eyes for this. Count. The memory checks can print how often a program asked for memory. So run the loop for a hundred turns and for a hundred thousand, and compare.

```anti
//! name: frames
import anti.io;
import anti.text;

fn frame(line: *text.Builder, n: int) -> int
{
	line.clear();
	line.add(f"frame {n}");
	return line.len();
}

fn main(args: []str) -> int
{
	let frames = 100;
	if args.len > 1 {
		frames = text.parse_int(args[1]) catch fatal;
	}
	let line = text.Builder { };
	let letters = 0;
	for n in 0..frames {
		letters += frame(&line, n);
	}
	io.println(f"{frames} frames, {letters} letters");
	return 0;
}
```

```text output
100 frames, 790 letters
```

Set two options of the checks for one run, here in a shell of macOS:

```sh
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100
ASAN_OPTIONS=print_stats=1:atexit=1 anti run -- 100000
```

Each run writes a long report at its end. Read the first line that starts with `Stats:`, and leave the rest:

```text
100 frames, 790 letters
Stats: 0M malloced (0M for red zones) by 260 calls

100000 frames, 1088890 letters
Stats: 0M malloced (0M for red zones) by 260 calls
```

Both runs asked 260 times. Those are the runtime, the checks themselves and the builder. The other 99,900 turns added none, so the loop allocates nothing. With `text.format` in `frame` the loop asks once per turn, and the second run shows it:

```text
100000 frames, 1088890 letters
Stats: 3M malloced (1M for red zones) by 100259 calls
```

Give the loop of your own program such an argument, and you can ask at any time. The number 260 is of one machine. The difference between two runs is what counts.

## Common mistakes

Each of these has a message or a report. Read it for the first line that names a file of yours.

### Refused by the compiler

**Handing out the address of a local.** The local ends with the function.

```anti refused
//! error: `&best` refers to the local `best`, which ends at line
struct Score { points: int }

fn best_of(a: int, b: int) -> *Score
{
	let best = Score { points: a };
	if b > a {
		best.points = b;
	}
	return &best;
}
```

Return the struct itself, `-> Score` and `return best;`. It is 8 bytes.

**Putting a local into something that keeps it.** Every `push` keeps.

```anti refused
//! error: `&ann` refers to the local `ann`, which ends at line
import anti.collection.{List};

class Player { pub name: str, }

fn main() -> int
{
	let ann = Player { name: "ann" };
	let all = List<*Player> { };
	all.push(&ann);
	return 0;
}
```

Write `let ann = alloc Player { name: "ann" };` with `defer delete(ann);`, and push `ann`.

**Storing a parameter in silence.** The signature has to say it.

```anti refused
//! error: `name` is not marked `keep` and cannot be stored [escaping-local]
class Label
{
	text: str = "",

	pub fn set(self, name: str) { self.text = name; }
}
```

Store `text.copy(name)` in an `own` field. Or write `keep name: str`, when every caller has a text that lives on.

**A literal in an `own` field.** The object would free memory of the program itself.

```anti refused
//! error: an `own` place holds heap text, write `text.copy("zed")`
class Player
{
	pub own name: str = "",
}

fn main() -> int
{
	let p = Player { name: "zed" };
	return 0;
}
```

**A list of objects.** A list copies its elements, and an object is never copied.

```anti refused
//! error: `List<T>` copies `T` in `push`, so `Enemy` is no type argument of it, write `List<*Enemy>`
import anti.collection.{List};

class Enemy { pub hp: int = 10, }

class Wave
{
	pub all: List<Enemy>,
}
```

Make `Enemy` a struct when it owns nothing. Otherwise write `own all: List<*Enemy>`.

### Found by anti run

These compile. The memory checks find them in a run that reaches them.

| Mistake | The report starts with | The mend |
|---|---|---|
| no `delete` for an `alloc` | `LeakSanitizer: detected memory leaks` | `defer delete(p);` below the `alloc`, or an `own` field |
| `self.tool = new;` over an old tool in an `own` field | `LeakSanitizer: detected memory leaks` | `delete(self.tool);` before the `=`, after a test that the new one is another |
| a `try` that fails between `alloc` and `return p` | `LeakSanitizer: detected memory leaks` | `check(n) catch e { delete(p); fail e; };` in place of the `try` |
| `clear()`, `remove` or `set` on an `own` list, which drops the pointer | `LeakSanitizer: detected memory leaks` | `collection.delete_all(&l)`, or `delete` what `remove` gives |
| one object in two `own` fields | `heap-use-after-free` in `anti_rt_delete` | one `own`, and a plain pointer in the other |
| the old text deleted before the new one is copied from it | `heap-use-after-free` in a function of yours | `text.copy` first, `delete` after |
| `items()`, `refs()` or `text()` used after the next change | `heap-use-after-free` in a function of yours | take the view after the change |
| `delete` of a part, `delete(row[1..3])` | `attempting free on address which was not malloc()-ed` | `delete(row)`, the slice that `alloc` gave |

A leak report names the line of the `alloc`, not the line where the `delete` is missing. From there ask who should have ended the thing.

### Found by nobody

- **An `Arena` or a list that only grows.** Every block has an owner, so no report comes. Watch the memory of a program that runs for long, and give each growing thing a limit.
- **A block that a module variable holds at the end.** The checks count it as in use.
- **A frame that is too large in a run you did not try.** A worker has the least room. Move large arrays to the heap before that happens.
- **A dangling address on a path that no test takes.** Write the test.

## The short version

1. A `let` first, also for objects. It ends by itself.
2. Parts inline, in the object that always has them.
3. Structs in a `List`. Pointers when addresses are stored.
4. `alloc` when a thing outlives its function or others store its address, with `defer delete` on the next line.
5. An `own` field when one object decides about a thing. One owner, and every other user borrows.
6. One `Arena` for many copies with one end.
7. A `Locked`, an `Atomic` or a `Channel` from `alloc` for what threads share, deleted after the last `join`.
8. Buffers above the loop, and `clear()` inside it.
9. A pool for things that come and go.
10. `anti run` and `anti test` on everything, before you ship.
